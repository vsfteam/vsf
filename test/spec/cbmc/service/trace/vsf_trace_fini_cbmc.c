/* @cbmc-json {"sources": ["source/service/trace/vsf_trace.c", "source/service/simple_stream/vsf_simple_stream.c"], "flags": ["-include", "source/service/simple_stream/vsf_simple_stream.h", "-std=gnu11"], "unwind": 8, "cfg_dir": "test/spec/cbmc/service/trace", "lower_plooc": true} */
/* Direct-link CBMC proof for VSF service/trace/vsf_trace.c trace_fini/output fixes:
 * 1) __vsf_trace_output checks __vsf_trace.stream != NULL inside vsf_trace_protect(),
 *    so preemption by vsf_trace_fini() right before entering protect returns 0 without
 *    dereferencing a NULL stream.
 * 2) vsf_trace_fini() snapshots and clears __vsf_trace.stream = NULL inside
 *    vsf_trace_protect() before calling vsf_stream_disconnect_tx() outside protect,
 *    so VSF_STREAM_ON_DISCONNECT observes protect_depth == 0 and reentrant
 *    __vsf_trace_output() writes 0 bytes safely.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#include "service/simple_stream/vsf_simple_stream.h"
#include "service/trace/vsf_trace.h"

extern uint_fast32_t __vsf_trace_output(const char *buff, uint_fast32_t size);

static int s_protect_depth;
static int s_protect_enters;
static int s_protect_leaves;
static bool s_preempt_fini_on_protect;
static int s_write_calls;
static int s_write_outside_protect;
static int s_disconnect_calls;
static int s_disconnect_inside_protect;
static uint_fast32_t s_reentrant_ret;

static uint8_t s_buf[32];
static uint32_t s_buf_len;

uint32_t vsf_protect_test_custom(void)
{
    if (s_preempt_fini_on_protect) {
        s_preempt_fini_on_protect = false;
        vsf_trace_fini();
    }
    s_protect_enters++;
    s_protect_depth++;
    return 0u;
}

void vsf_unprotect_test_custom(uint32_t orig)
{
    (void)orig;
    s_protect_depth--;
    s_protect_leaves++;
}

static void __stream_init(vsf_stream_t *stream)
{
    (void)stream;
    s_buf_len = 0u;
}

static uint_fast32_t __stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    s_write_calls++;
    if (s_protect_depth <= 0) {
        s_write_outside_protect++;
    }
    uint32_t avail = (uint32_t)sizeof(s_buf) - s_buf_len;
    uint32_t n = (size < avail) ? (uint32_t)size : avail;
    for (uint32_t i = 0u; i < n; i++) {
        s_buf[s_buf_len + i] = buf[i];
    }
    s_buf_len += n;
    return (uint_fast32_t)n;
}

static uint_fast32_t __stream_get_data_length(vsf_stream_t *stream)
{
    (void)stream;
    return (uint_fast32_t)s_buf_len;
}

static uint_fast32_t __stream_get_avail_length(vsf_stream_t *stream)
{
    (void)stream;
    return (uint32_t)(sizeof(s_buf) - s_buf_len);
}

static const vsf_stream_op_t s_stream_op = {
    .init             = __stream_init,
    .write            = __stream_write,
    .get_data_length  = __stream_get_data_length,
    .get_avail_length = __stream_get_avail_length,
};

static vsf_stream_t s_stream = {
    .op = &s_stream_op,
};

static void __rx_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    (void)stream;
    (void)param;
    if (evt == VSF_STREAM_ON_DISCONNECT) {
        s_disconnect_calls++;
        if (s_protect_depth > 0) {
            s_disconnect_inside_protect++;
        }
        s_reentrant_ret = __vsf_trace_output("re", 2u);
    }
}

static void __reset_env(void)
{
    s_protect_depth = 0;
    s_protect_enters = 0;
    s_protect_leaves = 0;
    s_preempt_fini_on_protect = false;
    s_write_calls = 0;
    s_write_outside_protect = 0;
    s_disconnect_calls = 0;
    s_disconnect_inside_protect = 0;
    s_reentrant_ret = 999u;

    memset(&s_stream, 0, sizeof(s_stream));
    s_stream.op = &s_stream_op;
    vsf_stream_init(&s_stream);
    s_stream.rx.evthandler = __rx_evthandler;
    vsf_stream_connect_rx(&s_stream);
    vsf_trace_init(&s_stream);
}

static void __check_fini_order_and_reentrancy(void)
{
    __reset_env();

    uint_fast32_t w1 = __vsf_trace_output("hi", 2u);
    __CPROVER_assert(w1 == 2u, "output succeeds while connected");
    __CPROVER_assert(s_write_calls == 1 && s_write_outside_protect == 0,
                     "stream write occurs inside protect");

    int enters_before = s_protect_enters;
    vsf_trace_fini();

    __CPROVER_assert(s_protect_enters > enters_before, "fini protects stream pointer clear");
    __CPROVER_assert(s_protect_enters == s_protect_leaves && s_protect_depth == 0,
                     "protect depth stays balanced across fini");
    __CPROVER_assert(s_disconnect_calls == 1 && s_disconnect_inside_protect == 0,
                     "disconnect occurs once outside protect");
    __CPROVER_assert(s_reentrant_ret == 0u && s_write_calls == 1,
                     "reentrant output during disconnect observes cleared stream");

    vsf_trace_fini();
    __CPROVER_assert(s_disconnect_calls == 1, "second fini is idempotent");
    __CPROVER_assert(__vsf_trace_output("no", 2u) == 0u && s_write_calls == 1,
                     "post-fini output returns 0 without writing");
}

static void __check_preempted_output_race(void)
{
    __reset_env();

    /* Simulate ISR/thread calling vsf_trace_fini() right before __vsf_trace_output()
     * enters vsf_trace_protect(). On unfixed code, stream != NULL was already read
     * outside protect, so vsf_stream_write(NULL, ...) crashes after protect.
     */
    s_preempt_fini_on_protect = true;
    uint_fast32_t w = __vsf_trace_output("race", 4u);

    __CPROVER_assert(w == 0u, "preempted output sees NULL stream inside lock and returns 0");
    __CPROVER_assert(s_write_calls == 0, "preempted output performs zero stream writes");
    __CPROVER_assert(s_disconnect_calls == 1, "preempting fini disconnected stream once");
    __CPROVER_assert(s_protect_enters == s_protect_leaves && s_protect_depth == 0,
                     "protect balance holds under preemption race");
}

int main(void)
{
    uint8_t sel;
    __CPROVER_havoc_object(&sel);
    if ((sel & 1u) == 0u) {
        __check_fini_order_and_reentrancy();
    } else {
        __check_preempted_output_race();
    }
    return 0;
}
