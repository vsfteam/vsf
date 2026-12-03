#define __VSF_SIMPLE_STREAM_CLASS_IMPLEMENT

#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "service/simple_stream/vsf_simple_stream.h"
#include "service/trace/vsf_trace.h"

#define TRACE_DIFF_CAP          16
#define TRACE_DIFF_SINK_MAX     256

typedef enum {
    ASSERT_ABORT = 0,
    ASSERT_CATCH,
    ASSERT_IGNORE,
} assert_mode_t;

typedef enum {
    FMT_MODE_REAL = 0,
    FMT_MODE_TRUNC,
    FMT_MODE_FAIL,
} fmt_mode_t;

typedef struct {
    vsf_stream_t base;
    uint8_t data[TRACE_DIFF_SINK_MAX];
    size_t cap;
    size_t len;
    bool tx_connected;
} mock_sink_t;

static assert_mode_t g_assert_mode = ASSERT_ABORT;
static bool g_assert_hit = false;
static const char *g_assert_expr = NULL;
static int g_assert_line = 0;
static jmp_buf g_assert_jmp;

static fmt_mode_t g_fmt_mode = FMT_MODE_REAL;
static int g_forced_fmt_ret = 0;
static int g_last_fmt_ret = 0;
static size_t g_last_fmt_cap = 0;
static size_t g_last_fmt_gen = 0;
static uint8_t g_last_fmt_buf[TRACE_DIFF_CAP];

static uint32_t g_sink_calls = 0;
static uint_fast32_t g_last_sink_req = 0;
static size_t g_last_sink_got = 0;
static uint8_t g_last_sink_bytes[TRACE_DIFF_CAP];

void trace_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_assert_mode == ASSERT_CATCH) {
        g_assert_hit = true;
        g_assert_expr = expr;
        g_assert_line = line;
        longjmp(g_assert_jmp, 1);
    }
    if (g_assert_mode == ASSERT_IGNORE) {
        g_assert_hit = true;
        g_assert_expr = expr;
        g_assert_line = line;
        return;
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

static void check_fail(const char *msg, int line)
{
    fprintf(stderr, "FAIL line %d: %s\n", line, msg);
    exit(1);
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            check_fail(#cond, __LINE__);                                        \
        }                                                                       \
    } while (0)

int trace_diff_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap)
{
    g_last_fmt_cap = cap;
    memset(g_last_fmt_buf, 0, sizeof(g_last_fmt_buf));

    if (g_fmt_mode == FMT_MODE_REAL) {
        int r = vsnprintf(buf, cap, fmt, ap);
        g_last_fmt_ret = r;
        if (r < 0) {
            g_last_fmt_gen = 0;
        } else if ((size_t)r < cap) {
            g_last_fmt_gen = (size_t)r;
        } else {
            g_last_fmt_gen = cap > 0 ? cap - 1 : 0;
        }
        if (g_last_fmt_gen > 0) {
            size_t n = g_last_fmt_gen < sizeof(g_last_fmt_buf) ? g_last_fmt_gen : sizeof(g_last_fmt_buf);
            memcpy(g_last_fmt_buf, buf, n);
        }
        return r;
    }

    if (g_fmt_mode == FMT_MODE_TRUNC) {
        size_t gen = cap > 0 ? cap - 1 : 0;
        for (size_t i = 0; i < gen; i++) {
            buf[i] = (char)('A' + (i % 26));
        }
        if (cap > 0) {
            buf[gen] = '\0';
        }
        g_last_fmt_ret = g_forced_fmt_ret;
        g_last_fmt_gen = gen;
        if (gen > 0) {
            size_t n = gen < sizeof(g_last_fmt_buf) ? gen : sizeof(g_last_fmt_buf);
            memcpy(g_last_fmt_buf, buf, n);
        }
        return g_forced_fmt_ret;
    }

    g_last_fmt_ret = -1;
    g_last_fmt_gen = 0;
    return -1;
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    if (stream != NULL) {
        ((mock_sink_t *)stream)->tx_connected = true;
    }
}

void vsf_stream_disconnect_tx(vsf_stream_t *stream)
{
    if (stream != NULL) {
        ((mock_sink_t *)stream)->tx_connected = false;
    }
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    mock_sink_t *sink = (mock_sink_t *)stream;
    g_sink_calls++;
    g_last_sink_req = size;
    g_last_sink_got = 0;
    memset(g_last_sink_bytes, 0, sizeof(g_last_sink_bytes));

    if (sink == NULL || !sink->tx_connected) {
        return 0;
    }

    size_t safe_len = size < TRACE_DIFF_CAP ? (size_t)size : TRACE_DIFF_CAP;
    size_t avail = sink->cap > sink->len ? sink->cap - sink->len : 0;
    size_t to_copy = safe_len < avail ? safe_len : avail;
    if (to_copy > 0) {
        memcpy(&sink->data[sink->len], buf, to_copy);
        memcpy(g_last_sink_bytes, buf, to_copy);
        sink->len += to_copy;
    }
    g_last_sink_got = to_copy;
    return (uint_fast32_t)to_copy;
}

static void reset_obs(void)
{
    g_assert_hit = false;
    g_assert_expr = NULL;
    g_assert_line = 0;
    g_last_fmt_ret = 0;
    g_last_fmt_cap = 0;
    g_last_fmt_gen = 0;
    memset(g_last_fmt_buf, 0, sizeof(g_last_fmt_buf));
    g_sink_calls = 0;
    g_last_sink_req = 0;
    g_last_sink_got = 0;
    memset(g_last_sink_bytes, 0, sizeof(g_last_sink_bytes));
}

static void sink_reset(mock_sink_t *s, size_t cap)
{
    memset(s, 0, sizeof(*s));
    s->cap = cap <= TRACE_DIFF_SINK_MAX ? cap : TRACE_DIFF_SINK_MAX;
}

static bool check_fmt_sink_contract(int fmt_ret, size_t cap, size_t gen,
                                    bool sink_called, uint_fast32_t sink_req,
                                    const uint8_t *gen_buf,
                                    const uint8_t *sink_buf, size_t sink_got)
{
    if (cap == 0 || gen > cap - 1) {
        return false;
    }
    if (fmt_ret < 0) {
        if (gen != 0) {
            return false;
        }
        return !sink_called || (sink_req == 0 && sink_got == 0);
    }
    if ((size_t)fmt_ret < cap) {
        if (gen != (size_t)fmt_ret) {
            return false;
        }
        if (!sink_called || sink_req != gen || sink_got > sink_req) {
            return false;
        }
        return sink_got == 0 || memcmp(sink_buf, gen_buf, sink_got) == 0;
    }
    if (gen != cap - 1) {
        return false;
    }
    if (!sink_called) {
        return true;
    }
    if (sink_req > gen || sink_got > sink_req) {
        return false;
    }
    return sink_got == 0 || memcmp(sink_buf, gen_buf, sink_got) == 0;
}

static void test_complete_and_sink_short_write(void)
{
    mock_sink_t sink;
    sink_reset(&sink, 64);
    vsf_trace_init(&sink.base);
    CHECK(sink.tx_connected);

    g_assert_mode = ASSERT_ABORT;
    g_fmt_mode = FMT_MODE_REAL;

    reset_obs();
    vsf_trace(VSF_TRACE_INFO, "hello %d", 42);
    CHECK(!g_assert_hit);
    CHECK(g_last_fmt_ret == 8);
    CHECK(g_last_fmt_gen == 8);
    CHECK(g_sink_calls == 1);
    CHECK(g_last_sink_req == 8);
    CHECK(g_last_sink_got == 8);
    CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                  g_sink_calls > 0, g_last_sink_req,
                                  g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));

    reset_obs();
    vsf_trace(VSF_TRACE_INFO, "0123456789abcde");
    CHECK(g_last_fmt_ret == 15);
    CHECK(g_last_fmt_gen == 15);
    CHECK(g_last_sink_req == 15);
    CHECK(g_last_sink_got == 15);
    CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                  g_sink_calls > 0, g_last_sink_req,
                                  g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));

    vsf_trace_fini();
    sink_reset(&sink, 4);
    vsf_trace_init(&sink.base);
    reset_obs();
    vsf_trace(VSF_TRACE_INFO, "abcdef");
    CHECK(g_last_fmt_ret == 6);
    CHECK(g_last_fmt_gen == 6);
    CHECK(g_last_sink_req == 6);
    CHECK(g_last_sink_got == 4);
    CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                  g_sink_calls > 0, g_last_sink_req,
                                  g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));

    reset_obs();
    vsf_trace(VSF_TRACE_INFO, "xyz");
    CHECK(g_last_fmt_ret == 3);
    CHECK(g_last_fmt_gen == 3);
    CHECK(g_last_sink_req == 3);
    CHECK(g_last_sink_got == 0);
    CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                  g_sink_calls > 0, g_last_sink_req,
                                  g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));

    vsf_trace_fini();
    CHECK(!sink.tx_connected);
    printf("[PASS] test_complete_and_sink_short_write\n");
}

static bool run_trace_expect_assert(const char *msg)
{
    if (setjmp(g_assert_jmp) == 0) {
        vsf_trace(VSF_TRACE_INFO, "%s", msg);
    }
    return g_assert_hit;
}

static void test_truncation_with_assert_and_release_bug(void)
{
    mock_sink_t sink;
    sink_reset(&sink, 64);
    vsf_trace_init(&sink.base);

    g_fmt_mode = FMT_MODE_TRUNC;
    g_forced_fmt_ret = TRACE_DIFF_CAP + 4;
    g_assert_mode = ASSERT_CATCH;
    reset_obs();
    CHECK(run_trace_expect_assert("ignored"));
    CHECK(g_assert_expr != NULL && strstr(g_assert_expr, "print_buffer") != NULL);
    CHECK(g_assert_line > 0);
    CHECK(g_last_fmt_ret == TRACE_DIFF_CAP + 4);
    CHECK(g_last_fmt_gen == TRACE_DIFF_CAP - 1);
    CHECK(g_sink_calls == 0);
    CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                  g_sink_calls > 0, g_last_sink_req,
                                  g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));

    g_assert_mode = ASSERT_IGNORE;
    reset_obs();
    vsf_trace(VSF_TRACE_INFO, "ignored");
    CHECK(g_assert_hit);
    CHECK(g_last_fmt_ret == TRACE_DIFF_CAP + 4);
    CHECK(g_last_fmt_gen == TRACE_DIFF_CAP - 1);
    CHECK(g_sink_calls == 1);
    CHECK(g_last_sink_req == (uint_fast32_t)(TRACE_DIFF_CAP + 4));
    CHECK(!check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                   g_sink_calls > 0, g_last_sink_req,
                                   g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));
    printf("[BUG CONFIRMED] vsf_trace.c:151-157 truncation passes fmt_ret=%d > gen=%zu as sink_req=%lu when assert disabled\n",
           g_last_fmt_ret, g_last_fmt_gen, (unsigned long)g_last_sink_req);

    vsf_trace_fini();
    printf("[PASS] test_truncation_with_assert_and_release_bug\n");
}

static void test_format_fail_with_assert_and_release_bug(void)
{
    mock_sink_t sink;
    sink_reset(&sink, 64);
    vsf_trace_init(&sink.base);

    g_fmt_mode = FMT_MODE_FAIL;
    g_assert_mode = ASSERT_CATCH;
    reset_obs();
    CHECK(run_trace_expect_assert("ignored"));
    CHECK(g_assert_expr != NULL && strstr(g_assert_expr, "print_buffer") != NULL);
    CHECK(g_assert_line > 0);
    CHECK(g_last_fmt_ret == -1);
    CHECK(g_last_fmt_gen == 0);
    CHECK(g_sink_calls == 0);
    CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                  g_sink_calls > 0, g_last_sink_req,
                                  g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));

    g_assert_mode = ASSERT_IGNORE;
    reset_obs();
    vsf_trace(VSF_TRACE_INFO, "ignored");
    CHECK(g_assert_hit);
    CHECK(g_last_fmt_ret == -1);
    CHECK(g_last_fmt_gen == 0);
    CHECK(g_sink_calls == 1);
    CHECK(g_last_sink_req == (uint_fast32_t)(-1));
    CHECK(!check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                   g_sink_calls > 0, g_last_sink_req,
                                   g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));
    printf("[BUG CONFIRMED] vsf_trace.c:151-157 vsnprintf(-1) wraps to unsigned sink_req=%lu when assert disabled\n",
           (unsigned long)g_last_sink_req);

    vsf_trace_fini();
    printf("[PASS] test_format_fail_with_assert_and_release_bug\n");
}

static void test_sink_len_tamper_detection(void)
{
    uint8_t content[TRACE_DIFF_CAP] = "ABCDEFGHIJKLMNO";

    CHECK(check_fmt_sink_contract(8, TRACE_DIFF_CAP, 8, true, 8, content, content, 8));
    CHECK(!check_fmt_sink_contract(8, TRACE_DIFF_CAP, 8, true, 9, content, content, 8));
    CHECK(!check_fmt_sink_contract(8, TRACE_DIFF_CAP, 8, true, 7, content, content, 7));

    CHECK(check_fmt_sink_contract(20, TRACE_DIFF_CAP, 15, true, 15, content, content, 15));
    CHECK(!check_fmt_sink_contract(20, TRACE_DIFF_CAP, 15, true, 16, content, content, 15));
    CHECK(!check_fmt_sink_contract(20, TRACE_DIFF_CAP, 15, true, 20, content, content, 15));

    CHECK(check_fmt_sink_contract(-1, TRACE_DIFF_CAP, 0, true, 0, content, content, 0));
    CHECK(!check_fmt_sink_contract(-1, TRACE_DIFF_CAP, 0, true, 1, content, content, 0));
    CHECK(!check_fmt_sink_contract(-1, TRACE_DIFF_CAP, 0, true, (uint_fast32_t)(-1), content, content, 0));

    printf("[PASS] test_sink_len_tamper_detection\n");
}

static uint32_t rng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_random_differential_fuzz(void)
{
    uint32_t rng = 0x7A5C3E19u;
    mock_sink_t sink;
    bool inited = false;
    uint8_t ref_log[TRACE_DIFF_SINK_MAX];
    size_t ref_cap = 0;
    size_t ref_len = 0;

    g_assert_mode = ASSERT_CATCH;

    for (uint32_t step = 0; step < 2000; step++) {
        uint32_t op = rng_next(&rng) % 6;
        if (op == 0) {
            if (inited) {
                vsf_trace_fini();
            }
            ref_cap = (size_t)(rng_next(&rng) % 40u);
            sink_reset(&sink, ref_cap);
            ref_len = 0;
            vsf_trace_init(&sink.base);
            inited = true;
        } else if (op == 1) {
            vsf_trace_fini();
            inited = false;
        } else if (op == 2 || op == 3) {
            size_t n = 1u + (rng_next(&rng) % (TRACE_DIFF_CAP - 1));
            char msg[TRACE_DIFF_CAP];
            for (size_t i = 0; i < n; i++) {
                msg[i] = (char)('a' + (rng_next(&rng) % 26));
            }
            msg[n] = '\0';
            g_fmt_mode = FMT_MODE_REAL;
            reset_obs();
            vsf_trace(VSF_TRACE_INFO, "%s", msg);
            CHECK(!g_assert_hit);
            CHECK(g_last_fmt_ret == (int)n);
            CHECK(g_last_fmt_gen == n);
            if (inited) {
                CHECK(g_sink_calls == 1);
                CHECK(g_last_sink_req == n);
                size_t avail = ref_cap > ref_len ? ref_cap - ref_len : 0;
                size_t exp_got = n < avail ? n : avail;
                CHECK(g_last_sink_got == exp_got);
                if (exp_got > 0) {
                    memcpy(&ref_log[ref_len], msg, exp_got);
                    ref_len += exp_got;
                }
                CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                              true, g_last_sink_req,
                                              g_last_fmt_buf, g_last_sink_bytes, g_last_sink_got));
            } else {
                CHECK(g_sink_calls == 0);
            }
        } else if (op == 4) {
            g_fmt_mode = FMT_MODE_TRUNC;
            g_forced_fmt_ret = TRACE_DIFF_CAP + (int)(rng_next(&rng) % 10u);
            reset_obs();
            CHECK(run_trace_expect_assert("t"));
            CHECK(g_sink_calls == 0);
            CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                          false, 0, g_last_fmt_buf, g_last_sink_bytes, 0));
        } else {
            g_fmt_mode = FMT_MODE_FAIL;
            reset_obs();
            CHECK(run_trace_expect_assert("f"));
            CHECK(g_sink_calls == 0);
            CHECK(check_fmt_sink_contract(g_last_fmt_ret, g_last_fmt_cap, g_last_fmt_gen,
                                          false, 0, g_last_fmt_buf, g_last_sink_bytes, 0));
        }

        if (inited) {
            CHECK(sink.len == ref_len);
            CHECK(ref_len == 0 || memcmp(sink.data, ref_log, ref_len) == 0);
        }
    }

    if (inited) {
        vsf_trace_fini();
    }
    printf("[PASS] test_random_differential_fuzz (2000 steps)\n");
}

int main(void)
{
    test_complete_and_sink_short_write();
    test_truncation_with_assert_and_release_bug();
    test_format_fail_with_assert_and_release_bug();
    test_sink_len_tamper_detection();
    test_random_differential_fuzz();

    printf("ALL TRACE DIFFERENTIAL TESTS PASSED\n");
    return 0;
}
