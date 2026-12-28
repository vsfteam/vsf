#include "utilities/vsf_utilities_cfg.h"
#include "utilities/compiler/compiler.h"
#include "component/test/vsf_test/vsf_test.h"

#include <limits.h>
#include <locale.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern int vsf_sscanf(const char *str, const char *format, ...);
extern int vsf_snscanf(const char *str, size_t size, const char *format, ...);

static void __run_suppress_cases(vsf_test_ctx_t *runner)
{
    int va = -1, vb = -1, ha = -1, hb = -1;
    int vr = vsf_sscanf("10 20 30", "%*d %d %d", &va, &vb);
    int hr = sscanf("10 20 30", "%*d %d %d", &ha, &hb);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vb, hb);

    char vs[16] = "XXXXXXXXXXXXXXX", hs[16] = "XXXXXXXXXXXXXXX";
    vr = vsf_sscanf("skip_me keep", "%*s %s", vs);
    hr = sscanf("skip_me keep", "%*s %s", hs);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(vs, hs), 0);

    char vc = 0, hc = 0;
    vr = vsf_sscanf("abcZ", "%*3c%c", &vc);
    hr = sscanf("abcZ", "%*3c%c", &hc);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, vc, hc);

    va = -1;
    ha = -1;
    vr = vsf_sscanf("abc123", "%*[a-z]%d", &va);
    hr = sscanf("abc123", "%*[a-z]%d", &ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);

    unsigned vx = 0, hx = 0;
    vr = vsf_sscanf("0x10 ff", "%*i %x", &vx);
    hr = sscanf("0x10 ff", "%*i %x", &hx);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, vx, hx);
}

static void __run_len_mod_cases(vsf_test_ctx_t *runner)
{
    signed char v_sc[3] = { 0x5A, 0, 0x5A };
    signed char h_sc[3] = { 0x5A, 0, 0x5A };
    int vr = vsf_sscanf("-42", "%hhd", &v_sc[1]);
    int hr = sscanf("-42", "%hhd", &h_sc[1]);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_sc[1], h_sc[1]);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_sc[0], 0x5A);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_sc[2], 0x5A);

    unsigned char v_uc[3] = { 0xA5u, 0u, 0xA5u };
    unsigned char h_uc[3] = { 0xA5u, 0u, 0xA5u };
    vr = vsf_sscanf("0xff", "%hhi", &v_uc[1]);
    hr = sscanf("0xff", "%hhi", &h_uc[1]);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, (unsigned)v_uc[1], (unsigned)h_uc[1]);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_uc[0], 0xA5u);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_uc[2], 0xA5u);

    short v_s[3] = { 0x5A5A, 0, 0x5A5A };
    short h_s[3] = { 0x5A5A, 0, 0x5A5A };
    vr = vsf_sscanf("-12345", "%hd", &v_s[1]);
    hr = sscanf("-12345", "%hd", &h_s[1]);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_s[1], h_s[1]);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_s[0], 0x5A5A);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_s[2], 0x5A5A);

    unsigned short v_us = 0, h_us = 0;
    vr = vsf_sscanf("BEEF", "%hx", &v_us);
    hr = sscanf("BEEF", "%hx", &h_us);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_us, h_us);

    long v_l = 0, h_l = 0;
    unsigned long v_ul = 0, h_ul = 0;
    vr = vsf_sscanf("-1000000 777", "%ld %lo", &v_l, &v_ul);
    hr = sscanf("-1000000 777", "%ld %lo", &h_l, &h_ul);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_l, h_l);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_ul, h_ul);

    long long v_ll = 0, h_ll = 0;
    unsigned long long v_ull = 0, h_ull = 0;
    vr = vsf_sscanf("-9000000000000 18000000000000", "%lld %llu", &v_ll, &v_ull);
    hr = sscanf("-9000000000000 18000000000000", "%lld %llu", &h_ll, &h_ull);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_ll, h_ll);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_ull, h_ull);
}

static void __run_n_and_isspace_cases(vsf_test_ctx_t *runner)
{
    int va = 0, ha = 0, vn = -1, hn = -1;
    int vr = vsf_sscanf("  42 rest", "%d %n", &va, &vn);
    int hr = sscanf("  42 rest", "%d %n", &ha, &hn);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vn, hn);

    signed char v_hhn[3] = { 0x5A, -1, 0x5A };
    signed char h_hhn[3] = { 0x5A, -1, 0x5A };
    short v_hn = -1, h_hn = -1;
    long v_ln = -1, h_ln = -1;
    long long v_lln = -1, h_lln = -1;
    int vb = 0, hb = 0;
    vr = vsf_sscanf("1 2 3 4 5", "%d%hhn %d%hn %*d%ln %*d%lln",
                        &va, &v_hhn[1], &vb, &v_hn, &v_ln, &v_lln);
    hr = sscanf("1 2 3 4 5", "%d%hhn %d%hn %*d%ln %*d%lln",
                    &ha, &h_hhn[1], &hb, &h_hn, &h_ln, &h_lln);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_hhn[1], h_hhn[1]);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_hhn[0], 0x5A);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_hhn[2], 0x5A);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_hn, h_hn);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_ln, h_ln);
    VSF_TEST_ASSERT_EQ_CTX(runner, v_lln, h_lln);

    vn = -1;
    hn = -1;
    vr = vsf_sscanf("", "%n", &vn);
    hr = sscanf("", "%n", &hn);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, vn, hn);

    /* High-bit bytes (negative signed char): isspace((unsigned char)) safety */
    const char *hi_in = " \x80\xff\xe4\xb8\xad 99";
    unsigned char vs[16] = { 0 }, hs[16] = { 0 };
    vr = vsf_sscanf(hi_in, "%s %d", (char *)vs, &va);
    hr = sscanf(hi_in, "%s %d", (char *)hs, &ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp((const char *)vs, (const char *)hs), 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);
}

static void __run_bounds_and_scanset_cases(vsf_test_ctx_t *runner)
{
    char vbuf[8], hbuf[8];
    memset(vbuf, 0x5A, sizeof(vbuf));
    memset(hbuf, 0x5A, sizeof(hbuf));

    int vr = vsf_sscanf("abcdef", "%3s", vbuf);
    int hr = sscanf("abcdef", "%3s", hbuf);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(vbuf, hbuf), 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, (unsigned char)vbuf[4], 0x5Au);

    memset(vbuf, 0x5A, sizeof(vbuf));
    memset(hbuf, 0x5A, sizeof(hbuf));
    vr = vsf_sscanf("]ab012", "%[]a-z]", vbuf);
    hr = sscanf("]ab012", "%[]a-z]", hbuf);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(vbuf, hbuf), 0);

    memset(vbuf, 0x5A, sizeof(vbuf));
    memset(hbuf, 0x5A, sizeof(hbuf));
    vr = vsf_sscanf("abc123", "%2[^0-9]", vbuf);
    hr = sscanf("abc123", "%2[^0-9]", hbuf);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(vbuf, hbuf), 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, (unsigned char)vbuf[3], 0x5Au);

    /* Scanset mismatch must not write NUL or increment return count */
    memset(vbuf, 0x5A, sizeof(vbuf));
    memset(hbuf, 0x5A, sizeof(hbuf));
    vr = vsf_sscanf("999", "%[a-z]", vbuf);
    hr = sscanf("999", "%[a-z]", hbuf);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, (unsigned char)vbuf[0], 0x5Au);

    /* Dangling '%' and '%%' literal matching */
    int va = -1, ha = -1;
    const char *dangling_fmt = "%d%";
    vr = vsf_sscanf("42", dangling_fmt, &va);
    hr = sscanf("42", dangling_fmt, &ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);

    va = -1;
    ha = -1;
    vr = vsf_sscanf("%77", "%%%d", &va);
    hr = sscanf("%77", "%%%d", &ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);

    /* C99 §7.19.6.2 para 8: '%%' skips leading white-space (UCRT omits this) */
    va = -1;
    vr = vsf_sscanf("  %77", "%%%d", &va);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, 1);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, 77);
#if !defined(_WIN32)
    ha = -1;
    hr = sscanf("  %77", "%%%d", &ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);
#endif

    /* Malformed scanset returns -1 cleanly without OOB */
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("abc", "%[z-a]", vbuf), -1);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("abc", "%[abc", vbuf), -1);
}

static void __run_base0_and_eof_cases(vsf_test_ctx_t *runner)
{
    int va = -1, ha = -1, vb = -1, hb = -1, vc = -1, hc = -1;
    int vr = vsf_sscanf("42 -077 +0x1F", "%i %i %i", &va, &vb, &vc);
    int hr = sscanf("42 -077 +0x1F", "%i %i %i", &ha, &hb, &hc);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vb, hb);
    VSF_TEST_ASSERT_EQ_CTX(runner, vc, hc);

    va = 777;
    ha = 777;
    vr = vsf_sscanf("0xz", "%i", &va);
    hr = sscanf("0xz", "%i", &ha);
    VSF_TEST_ASSERT_EQ_CTX(runner, vr, hr);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, ha);

    /* EOF (-1) vs match failure (0) vs partial match (1) */
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("", "%d", &va), sscanf("", "%d", &ha));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("   \t\n", "%d", &va), sscanf("   \t\n", "%d", &ha));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("   ", "%s", (char[4]){0}), sscanf("   ", "%s", (char[4]){0}));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("ab", "%3c", (char[4]){0}), sscanf("ab", "%3c", (char[4]){0}));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("", "%%"), sscanf("", "%%"));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("abc", "%d", &va), sscanf("abc", "%d", &ha));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("12", "%d %d", &va, &vb), sscanf("12", "%d %d", &ha, &hb));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_sscanf("", ""), sscanf("", ""));

    /* Bounded snscanf: must stop strictly at size (no NUL required at size) */
    const char raw_no_nul[4] = { '1', '2', '3', '4' };
    va = -1;
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_snscanf(raw_no_nul, 0, "%d", &va), -1);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_snscanf(raw_no_nul, 2, "%d", &va), 1);
    VSF_TEST_ASSERT_EQ_CTX(runner, va, 12);

    char sbuf[4] = { 0 };
    const char raw_str[3] = { 'a', 'b', 'c' };
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_snscanf(raw_str, 2, "%s", sbuf), 1);
    VSF_TEST_ASSERT_EQ_CTX(runner, strcmp(sbuf, "ab"), 0);
}

static void __vsf_test_simple_sscanf_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    setlocale(LC_ALL, "C");

    switch (case_idx) {
    case 0: __run_suppress_cases(runner); break;
    case 1: __run_len_mod_cases(runner); break;
    case 2: __run_n_and_isspace_cases(runner); break;
    case 3: __run_bounds_and_scanset_cases(runner); break;
    case 4: __run_base0_and_eof_cases(runner); break;
    default: VSF_TEST_SKIP_CTX(runner, "invalid_case"); break;
    }
}

const vsf_test_suite_t vsf_test_simple_sscanf_unit = {
    .name       = "simple_sscanf_unit",
    .tags       = "unit,utilities,simple_sscanf",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 5u,
    .run_fn     = __vsf_test_simple_sscanf_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_simple_sscanf_unit);
