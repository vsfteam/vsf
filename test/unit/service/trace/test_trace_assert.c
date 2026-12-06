#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__

#include "hal/arch/vsf_arch.h"
#include "service/simple_stream/vsf_simple_stream.h"
#include "service/trace/vsf_trace.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char s_output_buf[1024];
static size_t s_output_len = 0;

static bool s_jump_on_write = false;
static jmp_buf s_assert_jmp;

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

static vsf_protect_t test_protect_none_enter(void)
{
    return 0;
}

static void test_protect_none_leave(vsf_protect_t orig)
{
    (void)orig;
}

const vsf_protect_region_t vsf_protect_region_none = {
    .enter = test_protect_none_enter,
    .leave = test_protect_none_leave,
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

static int verify_assert_case(const char *expr, const char *file, int line, const char *func,
                              const char *expected)
{
    reset_capture();
    s_jump_on_write = true;
    if (setjmp(s_assert_jmp) == 0) {
        vsf_trace_assert(expr, file, line, func);
        fprintf(stderr, "FAIL: vsf_trace_assert returned unexpectedly\n");
        return 1;
    }

    if (strcmp(s_output_buf, expected) != 0) {
        fprintf(stderr, "FAIL: expected '%s', got '%s'\n", expected, s_output_buf);
        return 1;
    }

    return 0;
}

int main(void)
{
    vsf_stream_init(&s_test_stream);
    vsf_trace_init(&s_test_stream);

    if (verify_assert_case("expr", NULL, 42, NULL,
                           "?:42 ? -- assertion failed on expr" VSF_TRACE_CFG_LINEEND) != 0) {
        return EXIT_FAILURE;
    }

    if (verify_assert_case("expr", "foo.c", 10, NULL,
                           "foo.c:10 ? -- assertion failed on expr" VSF_TRACE_CFG_LINEEND) != 0) {
        return EXIT_FAILURE;
    }

    if (verify_assert_case(NULL, NULL, 99, NULL,
                           "?:99 ? -- assertion failed on unknown" VSF_TRACE_CFG_LINEEND) != 0) {
        return EXIT_FAILURE;
    }

    if (verify_assert_case("a == b", "foo.c", 12, "bar",
                           "foo.c:12 bar -- assertion failed on a == b" VSF_TRACE_CFG_LINEEND) != 0) {
        return EXIT_FAILURE;
    }

    vsf_trace_fini();
    return EXIT_SUCCESS;
}
