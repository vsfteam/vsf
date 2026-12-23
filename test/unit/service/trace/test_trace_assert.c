#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__

#include "hal/arch/vsf_arch.h"
#include "service/simple_stream/vsf_simple_stream.h"
#include "service/trace/vsf_trace.h"
#include "component/test/vsf_test/vsf_test.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct trace_assert_case_t {
    const char *expr;
    const char *file;
    int         line;
    const char *func;
    const char *expected;
} trace_assert_case_t;

static char s_output_buf[1024];
static size_t s_output_len = 0;

static bool s_jump_on_write = false;
static jmp_buf s_assert_jmp;

void vsf_trace_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

static vsf_protect_t __trace_protect_none_enter(void)
{
    return 0;
}

static void __trace_protect_none_leave(vsf_protect_t orig)
{
    (void)orig;
}

const vsf_protect_region_t vsf_protect_region_none = {
    .enter = __trace_protect_none_enter,
    .leave = __trace_protect_none_leave,
};

static void test_stream_init(vsf_stream_t *stream)
{
    (void)stream;
    s_output_len = 0;
    s_output_buf[0] = '\0';
}

static uint_fast32_t test_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    size_t avail = sizeof(s_output_buf) - 1 - s_output_len;
    size_t to_copy = (size < avail) ? (size_t)size : avail;
    if (to_copy > 0 && buf != NULL) {
        memcpy(s_output_buf + s_output_len, buf, to_copy);
        s_output_len += to_copy;
        s_output_buf[s_output_len] = '\0';
    }
    if (s_jump_on_write) {
        s_jump_on_write = false;
        longjmp(s_assert_jmp, 1);
    }
    return (uint_fast32_t)to_copy;
}

static uint_fast32_t test_stream_get_data_length(vsf_stream_t *stream)
{
    (void)stream;
    return (uint_fast32_t)s_output_len;
}

static uint_fast32_t test_stream_get_avail_length(vsf_stream_t *stream)
{
    (void)stream;
    return (uint_fast32_t)(sizeof(s_output_buf) - 1 - s_output_len);
}

static const vsf_stream_op_t s_test_stream_op = {
    .init = test_stream_init,
    .write = test_stream_write,
    .get_data_length = test_stream_get_data_length,
    .get_avail_length = test_stream_get_avail_length,
};

static vsf_stream_t s_test_stream = {
    .op = &s_test_stream_op,
};

static void reset_capture(void)
{
    s_output_len = 0;
    s_output_buf[0] = '\0';
    s_jump_on_write = false;
}

static const trace_assert_case_t s_trace_assert_cases[] = {
    { "expr",   NULL,    42, NULL,  "?:42 ? -- assertion failed on expr" VSF_TRACE_CFG_LINEEND },
    { "expr",   "foo.c", 10, NULL,  "foo.c:10 ? -- assertion failed on expr" VSF_TRACE_CFG_LINEEND },
    { NULL,     NULL,    99, NULL,  "?:99 ? -- assertion failed on unknown" VSF_TRACE_CFG_LINEEND },
    { "a == b", "foo.c", 12, "bar", "foo.c:12 bar -- assertion failed on a == b" VSF_TRACE_CFG_LINEEND },
};

static bool __vsf_test_trace_assert_setup(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    vsf_stream_init(&s_test_stream);
    vsf_trace_init(&s_test_stream);
    return true;
}

static void __vsf_test_trace_assert_teardown(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    vsf_trace_fini();
}

static void __vsf_test_trace_assert_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    const trace_assert_case_t *tc = (const trace_assert_case_t *)runner->params;
    VSF_TEST_ASSERT_CTX(runner, tc != NULL);

    reset_capture();
    s_jump_on_write = true;
    bool jumped = false;
    if (setjmp(s_assert_jmp) == 0) {
        vsf_trace_assert(tc->expr, tc->file, tc->line, tc->func);
    } else {
        jumped = true;
    }

    VSF_TEST_ASSERT_CTX(runner, jumped);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(s_output_buf, tc->expected), 0);
}

const vsf_test_suite_t vsf_test_trace_assert_unit = {
    .name          = "trace_assert_unit",
    .tags          = "unit,service,trace",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = (uint16_t)dimof(s_trace_assert_cases),
    .params_stride = sizeof(s_trace_assert_cases[0]),
    .params_table  = s_trace_assert_cases,
    .setup         = __vsf_test_trace_assert_setup,
    .run_fn        = __vsf_test_trace_assert_run,
    .teardown      = __vsf_test_trace_assert_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_trace_assert_unit);
