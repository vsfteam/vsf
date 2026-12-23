#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__

#include "hal/arch/vsf_arch.h"
#include "service/simple_stream/vsf_simple_stream.h"
#include "service/trace/vsf_trace.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

static int s_protect_depth = 0;
static int s_protect_enters = 0;
static int s_protect_leaves = 0;

static int s_write_calls = 0;
static int s_write_outside_protect = 0;
static int s_disconnect_calls = 0;
static int s_disconnect_inside_protect = 0;
static uint_fast32_t s_reentrant_output_ret = 999u;

uint32_t vsf_protect_test_custom(void)
{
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

static char s_buf[256];
static size_t s_buf_len = 0;

static void __stream_init(vsf_stream_t *stream)
{
    (void)stream;
    s_buf_len = 0;
    s_buf[0] = '\0';
}

static uint_fast32_t __stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    s_write_calls++;
    if (s_protect_depth <= 0) {
        s_write_outside_protect++;
    }
    size_t avail = sizeof(s_buf) - 1u - s_buf_len;
    size_t n = (size < avail) ? (size_t)size : avail;
    if ((n > 0u) && (buf != NULL)) {
        memcpy(s_buf + s_buf_len, buf, n);
        s_buf_len += n;
        s_buf[s_buf_len] = '\0';
    }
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
    return (uint_fast32_t)(sizeof(s_buf) - 1u - s_buf_len);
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
        /* Reentrant trace output during disconnect must observe stream == NULL */
        s_reentrant_output_ret = __vsf_trace_output("reentrant", 9u);
    }
}

static void __test_trace_fini_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)case_idx;
    (void)inst;
    (void)kv;

    s_protect_depth = 0;
    s_protect_enters = 0;
    s_protect_leaves = 0;
    s_write_calls = 0;
    s_write_outside_protect = 0;
    s_disconnect_calls = 0;
    s_disconnect_inside_protect = 0;
    s_reentrant_output_ret = 999u;

    vsf_stream_init(&s_stream);
    s_stream.rx.evthandler = __rx_evthandler;
    vsf_stream_connect_rx(&s_stream);
    vsf_trace_init(&s_stream);

    VSF_TEST_ASSERT_EQ_CTX(ctx, __vsf_trace_output("hello", 5u), 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_write_calls, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_write_outside_protect, 0);

    int enters_before_fini = s_protect_enters;
    vsf_trace_fini();

    /* fini must enter/leave protect, clear stream before disconnect, and not hold protect during disconnect */
    VSF_TEST_ASSERT_CTX(ctx, s_protect_enters > enters_before_fini);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_protect_enters, s_protect_leaves);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_protect_depth, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_disconnect_calls, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_disconnect_inside_protect, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_reentrant_output_ret, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_write_calls, 1);

    /* Second fini and subsequent output must be safe no-ops */
    vsf_trace_fini();
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_disconnect_calls, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __vsf_trace_output("after", 5u), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_write_calls, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_protect_enters, s_protect_leaves);
}

const vsf_test_suite_t vsf_test_service_trace_fini = {
    .name          = "service.unit.trace_fini",
    .tags          = "unit,service,trace",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 1u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_trace_fini_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_trace_fini);
