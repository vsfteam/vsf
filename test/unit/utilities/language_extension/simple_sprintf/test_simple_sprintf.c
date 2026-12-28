#include "utilities/vsf_utilities_cfg.h"
#include "utilities/compiler/compiler.h"
#include "component/test/vsf_test/vsf_test.h"

#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern int vsf_snprintf(char *str, size_t size, const char *format, ...);

static void __assert_oracle_fmt(vsf_test_ctx_t *runner, size_t cap, const char *fmt, ...)
{
    char vbuf[128];
    char hbuf[128];
    memset(vbuf, 0x5A, sizeof(vbuf));
    memset(hbuf, 0x5A, sizeof(hbuf));

    va_list ap1, ap2;
    va_start(ap1, fmt);
    va_copy(ap2, ap1);
    extern int vsf_vsnprintf(char *str, size_t size, const char *format, va_list ap);
    int vr = vsf_vsnprintf(vbuf, cap, fmt, ap1);
    int hr = vsnprintf(hbuf, cap, fmt, ap2);
    va_end(ap2);
    va_end(ap1);

    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    if (cap > 0u) {
        VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(vbuf, hbuf), 0);
    }
    for (size_t i = cap; i < sizeof(vbuf); i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, (unsigned char)vbuf[i], 0x5Au);
        VSF_TEST_ASSERT_EQ_CTX(runner, (unsigned char)hbuf[i], 0x5Au);
    }
}

static void __run_width_prec_cases(vsf_test_ctx_t *runner)
{
    __assert_oracle_fmt(runner, 32u, "%05d", -42);
    __assert_oracle_fmt(runner, 32u, "%-5d", -42);
    __assert_oracle_fmt(runner, 32u, "%+05d", 42);
    __assert_oracle_fmt(runner, 32u, "% 5d", 42);
    __assert_oracle_fmt(runner, 32u, "%+ 5d", 42);
    __assert_oracle_fmt(runner, 32u, "%5.2d", 7);
    __assert_oracle_fmt(runner, 32u, "%05.2d", -7);
    __assert_oracle_fmt(runner, 32u, "%.0d", 0);
    __assert_oracle_fmt(runner, 32u, "%#x %#X %#x", 0xABu, 0xABu, 0u);
    __assert_oracle_fmt(runner, 32u, "%#06x", 0x1Au);
    __assert_oracle_fmt(runner, 32u, "%#o %#o %#.0o", 012u, 0u, 0u);
    __assert_oracle_fmt(runner, 32u, "%5.2s|%-4.2s", "hello", "world");
    __assert_oracle_fmt(runner, 32u, "%3c|%-3c", 'A', 'B');
    __assert_oracle_fmt(runner, 32u, "%*d|%.*s", -5, 12, -2, "xyz");
    __assert_oracle_fmt(runner, 16u, "%*d", -12, 9);
}

static void __run_percent_tail_bounds_cases(vsf_test_ctx_t *runner)
{
    for (size_t cap = 0u; cap <= 6u; cap++) {
        __assert_oracle_fmt(runner, cap, "%%");
        __assert_oracle_fmt(runner, cap, "a%%");
        __assert_oracle_fmt(runner, cap, "%02X%%", 0x5Au);
        __assert_oracle_fmt(runner, cap, "%%%03X", 0xFu);
    }

    char vbuf[8];
    memset(vbuf, 0x5A, sizeof(vbuf));
    int vr = vsf_snprintf(NULL, 0u, "hi%%");
    int hr = snprintf(NULL, 0u, "hi%%");
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_snprintf(NULL, 16u, "hi%%"), 3);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_snprintf(vbuf, sizeof(vbuf), NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, (unsigned char)vbuf[0], 0x5Au);
}

static void __assert_subfmt_cap(vsf_test_ctx_t *runner, size_t cap, const char *expected, const char *fmt, const void *arg, int width)
{
    char vbuf[64];
    memset(vbuf, 0x5A, sizeof(vbuf));

    int vr = (width >= 0) ? vsf_snprintf(vbuf, cap, fmt, width, arg)
                          : vsf_snprintf(vbuf, cap, fmt, arg);
    int exp_len = (int)strlen(expected);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, exp_len);
    if (cap > 0u) {
        size_t keep = ((size_t)exp_len < cap - 1u) ? (size_t)exp_len : (cap - 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, strlen(vbuf), keep);
        VSF_TEST_ASSERT_EQ_CTX(runner, memcmp(vbuf, expected, keep), 0);
        VSF_TEST_ASSERT_EQ_CTX(runner, vbuf[keep], '\0');
    }
    for (size_t i = cap; i < sizeof(vbuf); i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, (unsigned char)vbuf[i], 0x5Au);
    }
}

static void __run_p_subfmt_underflow_cases(vsf_test_ctx_t *runner)
{
    static const uint8_t mac[6] = { 0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xABu };
    static const uint8_t ipv4[4] = { 192u, 168u, 1u, 42u };
    static const uint8_t hex4[4] = { 0xDEu, 0xADu, 0xBEu, 0xEFu };
    static const uint8_t uuid[16] = {
        0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
        0x88u, 0x99u, 0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu, 0xFFu,
    };

    const size_t caps[] = { 0u, 1u, 2u, 5u, 10u, 40u };
    for (size_t i = 0u; i < dimof(caps); i++) {
        size_t c = caps[i];
        /* Prefix length already exceeds cap on small caps -> exercises remain_size == 0 path */
        __assert_subfmt_cap(runner, c, "mac=01:23:45:67:89:AB", "mac=%pM", mac, -1);
        __assert_subfmt_cap(runner, c, "ip=192.168.1.42", "ip=%pI4", ipv4, -1);
        __assert_subfmt_cap(runner, c, "h=DE-AD-BE-EF", "h=%*phD", hex4, 4);
        __assert_subfmt_cap(runner, c, "u=00112233-4455-6677-8899-aabbccddeeff", "u=%pUb", uuid, -1);
    }
}

static void __run_llong_min_and_n_cases(vsf_test_ctx_t *runner)
{
    __assert_oracle_fmt(runner, 32u, "%lld", LLONG_MIN);
    __assert_oracle_fmt(runner, 32u, "%+lld", LLONG_MIN);
    __assert_oracle_fmt(runner, 32u, "%022lld", LLONG_MIN);
    __assert_oracle_fmt(runner, 32u, "%-22lld", LLONG_MIN);
    __assert_oracle_fmt(runner, 10u, "%lld", LLONG_MIN);
    __assert_oracle_fmt(runner, 32u, "%llu|%llx", ULLONG_MAX, ULLONG_MAX);

    char vbuf[32];
    signed char v_hhn = -1;
    short v_hn = -1;
    int v_n = -1;
    long v_ln = -1;
    long long v_lln = -1;
    int vr = vsf_snprintf(vbuf, sizeof(vbuf), "ab%hhncd%hnef%ngh%lnij%lln",
                          &v_hhn, &v_hn, &v_n, &v_ln, &v_lln);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, 10);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(vbuf, "abcdefghij"), 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_hhn, 2);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_hn, 4);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_n, 6);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_ln, 8);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_lln, 10);
#if !defined(_WIN32)
    /* UCRT disables %n by default unless _set_printf_count_output(1) is enabled */
    char hbuf[32];
    signed char h_hhn = -1;
    short h_hn = -1;
    int h_n = -1;
    long h_ln = -1;
    long long h_lln = -1;
    int hr = snprintf(hbuf, sizeof(hbuf), "ab%hhncd%hnef%ngh%lnij%lln",
                      &h_hhn, &h_hn, &h_n, &h_ln, &h_lln);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(vbuf, hbuf), 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_hhn, h_hhn);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_hn, h_hn);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_n, h_n);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_ln, h_ln);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_lln, h_lln);
#endif
}

static void __vsf_test_simple_sprintf_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0: __run_width_prec_cases(runner); break;
    case 1: __run_percent_tail_bounds_cases(runner); break;
    case 2: __run_p_subfmt_underflow_cases(runner); break;
    case 3: __run_llong_min_and_n_cases(runner); break;
    default: VSF_TEST_SKIP_CTX(runner, "invalid_case"); break;
    }
}

const vsf_test_suite_t vsf_test_simple_sprintf_unit = {
    .name       = "simple_sprintf_unit",
    .tags       = "unit,utilities,simple_sprintf",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 4u,
    .run_fn     = __vsf_test_simple_sprintf_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_simple_sprintf_unit);
