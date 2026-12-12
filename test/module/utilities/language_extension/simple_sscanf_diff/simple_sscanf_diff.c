#include <ctype.h>
#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

jmp_buf vsf_sscanf_diff_jmp;
int vsf_sscanf_diff_jmp_armed = 0;

static int glibc_sscanf(const char *str, const char *fmt, ...)
{
    va_list ap;
    int r;
    va_start(ap, fmt);
    r = vsscanf(str, fmt, ap);
    va_end(ap);
    return r;
}

#define vsnscanf vsf_test_vsnscanf
#define vsscanf  vsf_test_vsscanf
#define snscanf  vsf_test_snscanf
#define sscanf   vsf_test_sscanf

#include SIMPLE_SSCANF_SOURCE

#undef vsnscanf
#undef vsscanf
#undef snscanf
#undef sscanf

static uint64_t rng_state = 0x2026120155CAFE01ULL;

static uint64_t rng_next(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

typedef struct diff_stat_t {
    int total;
    int agree;
    int diverge;
    int cls_eof_ret;
    int cls_fail_write;
    int cls_init_ws;
    int cls_fmt_ws;
    int cls_i_base;
    int cls_width_base0;
    int cls_width_ws;
    int cls_star;
    int cls_lenmod;
    int cls_char;
    int cls_str;
    int cls_n;
    int cls_pct;
    int cls_lone_pct;
    int cls_scanset;
    int cls_size_limit;
    int cls_assert;
    int cls_unknown;
} diff_stat_t;

static diff_stat_t st_dir;
static diff_stat_t st_rand;

static void record_dir(const char *tag, int match, int *cls_counter,
                       const char *fmt, const char *inp,
                       const char *detail)
{
    st_dir.total++;
    if (match) {
        st_dir.agree++;
    } else {
        st_dir.diverge++;
        if (cls_counter != NULL) {
            (*cls_counter)++;
        } else {
            st_dir.cls_unknown++;
        }
        printf("DIFF %-18s fmt=\"%s\" inp=\"%s\" %s\n", tag, fmt, inp, detail);
    }
}

static void pad_str(char *dst, size_t dst_sz, const char *src, char tail_fill)
{
    size_t len = strlen(src);
    memset(dst, (unsigned char)tail_fill, dst_sz);
    if (len >= dst_sz) {
        len = dst_sz - 1;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
    dst[dst_sz - 1] = '\0';
}

static void check_int1(const char *tag, const char *fmt, const char *inp,
                       int *cls_counter)
{
    char buf[128];
    pad_str(buf, sizeof(buf), inp, '\0');
    int r_ref = -999, r_vsf = -999;
    int v_ref = 0x5A5A5A5A, v_vsf = 0x5A5A5A5A;
    int jumped = 0;

    r_ref = glibc_sscanf(buf, fmt, &v_ref);
    vsf_sscanf_diff_jmp_armed = 1;
    if (setjmp(vsf_sscanf_diff_jmp) == 0) {
        r_vsf = vsf_test_sscanf(buf, fmt, &v_vsf);
    } else {
        jumped = 1;
    }
    vsf_sscanf_diff_jmp_armed = 0;

    int ok = (!jumped) && (r_ref == r_vsf) && (v_ref == v_vsf);
    char det[160];
    if (jumped) {
        snprintf(det, sizeof(det), "ref=(ret=%d,v=%d) vsf=VSF_ASSERT", r_ref, v_ref);
    } else {
        snprintf(det, sizeof(det), "ref=(ret=%d,v=%d) vsf=(ret=%d,v=%d)",
                 r_ref, v_ref, r_vsf, v_vsf);
    }
    record_dir(tag, ok, cls_counter, fmt, inp, det);
}

static void check_uint1(const char *tag, const char *fmt, const char *inp,
                        int *cls_counter)
{
    char buf[128];
    pad_str(buf, sizeof(buf), inp, '\0');
    int r_ref = -999, r_vsf = -999;
    unsigned int v_ref = 0x5A5A5A5Au, v_vsf = 0x5A5A5A5Au;
    int jumped = 0;

    r_ref = glibc_sscanf(buf, fmt, &v_ref);
    vsf_sscanf_diff_jmp_armed = 1;
    if (setjmp(vsf_sscanf_diff_jmp) == 0) {
        r_vsf = vsf_test_sscanf(buf, fmt, &v_vsf);
    } else {
        jumped = 1;
    }
    vsf_sscanf_diff_jmp_armed = 0;

    int ok = (!jumped) && (r_ref == r_vsf) && (v_ref == v_vsf);
    char det[160];
    if (jumped) {
        snprintf(det, sizeof(det), "ref=(ret=%d,u=%u) vsf=VSF_ASSERT", r_ref, v_ref);
    } else {
        snprintf(det, sizeof(det), "ref=(ret=%d,u=%u) vsf=(ret=%d,u=%u)",
                 r_ref, v_ref, r_vsf, v_vsf);
    }
    record_dir(tag, ok, cls_counter, fmt, inp, det);
}

static void check_int2(const char *tag, const char *fmt, const char *inp,
                       int *cls_counter)
{
    char buf[128];
    pad_str(buf, sizeof(buf), inp, '\0');
    int a_ref = 0x5A5A5A5A, b_ref = 0x5A5A5A5A;
    int a_vsf = 0x5A5A5A5A, b_vsf = 0x5A5A5A5A;
    int r_ref = glibc_sscanf(buf, fmt, &a_ref, &b_ref);
    int r_vsf = vsf_test_sscanf(buf, fmt, &a_vsf, &b_vsf);

    int ok = (r_ref == r_vsf) && (a_ref == a_vsf) && (b_ref == b_vsf);
    char det[192];
    snprintf(det, sizeof(det), "ref=(ret=%d,a=%d,b=%d) vsf=(ret=%d,a=%d,b=%d)",
             r_ref, a_ref, b_ref, r_vsf, a_vsf, b_vsf);
    record_dir(tag, ok, cls_counter, fmt, inp, det);
}

static void check_char1(const char *tag, const char *fmt, const char *inp,
                        int *cls_counter)
{
    char buf[128];
    pad_str(buf, sizeof(buf), inp, '\0');
    char c_ref[8], c_vsf[8];
    memset(c_ref, 0x5A, sizeof(c_ref));
    memset(c_vsf, 0x5A, sizeof(c_vsf));
    int r_ref = glibc_sscanf(buf, fmt, c_ref);
    int r_vsf = vsf_test_sscanf(buf, fmt, c_vsf);

    int ok = (r_ref == r_vsf) && (memcmp(c_ref, c_vsf, sizeof(c_ref)) == 0);
    char det[192];
    snprintf(det, sizeof(det),
             "ref=(ret=%d,c0=0x%02x,c1=0x%02x) vsf=(ret=%d,c0=0x%02x,c1=0x%02x)",
             r_ref, (unsigned char)c_ref[0], (unsigned char)c_ref[1],
             r_vsf, (unsigned char)c_vsf[0], (unsigned char)c_vsf[1]);
    record_dir(tag, ok, cls_counter, fmt, inp, det);
}

static void check_str1(const char *tag, const char *fmt, const char *inp,
                       int *cls_counter)
{
    char buf[128];
    pad_str(buf, sizeof(buf), inp, ' ');
    char s_ref[64], s_vsf[64];
    memset(s_ref, 0x5A, sizeof(s_ref));
    memset(s_vsf, 0x5A, sizeof(s_vsf));
    int r_ref = glibc_sscanf(buf, fmt, s_ref);
    int r_vsf = vsf_test_sscanf(buf, fmt, s_vsf);

    int ok = (r_ref == r_vsf) &&
             ((r_ref <= 0) ? (memcmp(s_ref, s_vsf, sizeof(s_ref)) == 0)
                           : (strcmp(s_ref, s_vsf) == 0));
    char det[192];
    snprintf(det, sizeof(det), "ref=(ret=%d,s=\"%.20s\") vsf=(ret=%d,s=\"%.20s\")",
             r_ref, (r_ref > 0) ? s_ref : "<unwritten>",
             r_vsf, (r_vsf > 0) ? s_vsf : "<unwritten>");
    record_dir(tag, ok, cls_counter, fmt, inp, det);
}

static void phase_directed(void)
{
    check_int1("empty_d", "%d", "", &st_dir.cls_eof_ret);
    check_int1("ws_only_d", "%d", "   ", &st_dir.cls_eof_ret);
    check_uint1("empty_u", "%u", "", &st_dir.cls_eof_ret);
    check_uint1("empty_x", "%x", "", &st_dir.cls_eof_ret);
    check_uint1("empty_o", "%o", "", &st_dir.cls_eof_ret);
    check_int1("empty_i", "%i", "", &st_dir.cls_eof_ret);

    check_int1("fail_d", "%d", "abc", &st_dir.cls_fail_write);
    check_int2("fail_d2", "%d %d", "1 abc", &st_dir.cls_fail_write);
    check_int1("dec_pos", "%d", "42", NULL);
    check_int1("dec_neg", "%d", "-12345", NULL);
    check_int1("dec_plus", "%d", "+99", NULL);
    check_int1("dec_ws", "%d", "  -7", NULL);
    check_int1("dec_min", "%d", "-2147483648", NULL);
    check_int1("dec_max", "%d", "2147483647", NULL);

    check_int1("i_dec", "%i", "42", NULL);
    check_int1("i_oct", "%i", "010", &st_dir.cls_i_base);
    check_int1("i_hex", "%i", "0x1a", &st_dir.cls_i_base);
    check_int1("i_hex_neg", "%i", "-0X20", &st_dir.cls_i_base);

    check_uint1("u_max", "%u", "4294967295", NULL);
    check_uint1("x_lower", "%x", "dead", NULL);
    check_uint1("x_pref", "%x", "0xBEEF", NULL);
    check_uint1("X_upper", "%X", "0X1a", NULL);
    check_uint1("o_val", "%o", "077", NULL);
    check_uint1("o_fail8", "%o", "8", &st_dir.cls_fail_write);

    check_int1("w_2d", "%2d", "1234", NULL);
    check_int2("w_1d1d_ws", "%1d%1d", "1 2", &st_dir.cls_width_ws);
    check_int1("w_010d_oct", "%010d", "1234567890", &st_dir.cls_width_base0);
    check_int1("w_08d_bad", "%08d", "12345678", &st_dir.cls_width_base0);
    check_int1("w_32d_assert", "%32d", "12345", &st_dir.cls_assert);

    check_int1("star_d", "%*d %d", "10 20", &st_dir.cls_star);
    check_int1("star_u", "%*u %d", "7 8", &st_dir.cls_star);

    {
        char buf[64];
        pad_str(buf, sizeof(buf), "12345", '\0');
        short h_ref = 0x5A5A, h_vsf = 0x5A5A;
        int r_ref = glibc_sscanf(buf, "%hd", &h_ref);
        int r_vsf = vsf_test_sscanf(buf, "%hd", &h_vsf);
        char det[128];
        snprintf(det, sizeof(det), "ref=(ret=%d,h=%d) vsf=(ret=%d,h=%d)",
                 r_ref, (int)h_ref, r_vsf, (int)h_vsf);
        record_dir("lenmod_hd", (r_ref == r_vsf) && (h_ref == h_vsf),
                   &st_dir.cls_lenmod, "%hd", "12345", det);
    }
    {
        char buf[64];
        pad_str(buf, sizeof(buf), "1234567890", '\0');
        long l_ref = 0x5A5A5A5AL, l_vsf = 0x5A5A5A5AL;
        int r_ref = glibc_sscanf(buf, "%ld", &l_ref);
        int r_vsf = vsf_test_sscanf(buf, "%ld", &l_vsf);
        char det[128];
        snprintf(det, sizeof(det), "ref=(ret=%d,l=%ld) vsf=(ret=%d,l=%ld)",
                 r_ref, l_ref, r_vsf, l_vsf);
        record_dir("lenmod_ld", (r_ref == r_vsf) && (l_ref == l_vsf),
                   &st_dir.cls_lenmod, "%ld", "1234567890", det);
    }

    check_char1("char_basic", "%c", "a", NULL);
    check_char1("char_lead_ws", "%c", " a", &st_dir.cls_init_ws);
    check_char1("char_empty", "%c", "", &st_dir.cls_char);
    check_char1("char_w3", "%3c", "abc", &st_dir.cls_char);

    check_str1("str_w3", "%3s", "abcdef", &st_dir.cls_str);
    check_str1("str_w1", "%1s", "abcdef", &st_dir.cls_str);
    {
        char buf[64];
        pad_str(buf, sizeof(buf), "1 abc", ' ');
        int d_ref = 0, d_vsf = 0;
        char s_ref[32], s_vsf[32];
        memset(s_ref, 0x5A, sizeof(s_ref));
        memset(s_vsf, 0x5A, sizeof(s_vsf));
        int r_ref = glibc_sscanf(buf, "%d%4s", &d_ref, s_ref);
        int r_vsf = vsf_test_sscanf(buf, "%d%4s", &d_vsf, s_vsf);
        char det[160];
        snprintf(det, sizeof(det),
                 "ref=(ret=%d,d=%d,s=\"%s\") vsf=(ret=%d,d=%d,s=\"%s\")",
                 r_ref, d_ref, s_ref, r_vsf, d_vsf, s_vsf);
        record_dir("str_after_d_ws",
                   (r_ref == r_vsf) && (d_ref == d_vsf) && (strcmp(s_ref, s_vsf) == 0),
                   &st_dir.cls_str, "%d%4s", "1 abc", det);
    }

    check_str1("scanset_ws", "%[a-z]", " abc", &st_dir.cls_init_ws);
    check_str1("scanset_zero", "%[a-z]", "123", &st_dir.cls_scanset);

    check_int1("lit_lead_ws", "a%d", " a5", &st_dir.cls_init_ws);
    check_int2("fmt_tab_ws", "%d\t%d", "1 2", &st_dir.cls_fmt_ws);
    check_int2("fmt_nl_ws", "%d\n%d", "1 2", &st_dir.cls_fmt_ws);

    check_int2("spec_n", "%d%n", "123 abc", &st_dir.cls_n);
    check_int1("spec_pct_lead", "%%%d", "%42", &st_dir.cls_pct);
    check_int1("spec_pct_trail", "%d%%", "42%", NULL);

    {
        char fmt_buf[16];
        memset(fmt_buf, 0, sizeof(fmt_buf));
        fmt_buf[0] = '%';
        fmt_buf[1] = 'd';
        fmt_buf[2] = '%';
        fmt_buf[3] = '\0';
        fmt_buf[4] = '%';
        fmt_buf[5] = 'd';
        fmt_buf[6] = '\0';
        int a_vsf = 0x5A5A5A5A, b_vsf = 0x5A5A5A5A;
        int r_vsf = vsf_test_sscanf("42 99", fmt_buf, &a_vsf, &b_vsf);
        char det[160];
        snprintf(det, sizeof(det),
                 "expected=(ret=1,a=42,b=unwritten) vsf=(ret=%d,a=%d,b=%d)",
                 r_vsf, a_vsf, b_vsf);
        record_dir("lone_pct_oob", (r_vsf == 1) && (a_vsf == 42) && (b_vsf == 0x5A5A5A5A),
                   &st_dir.cls_lone_pct, "%d%\\0%d", "42 99", det);
    }

    {
        int v_vsf = 0x5A5A5A5A;
        int r_vsf = vsf_test_snscanf("12345", 2, "%d", &v_vsf);
        char det[128];
        snprintf(det, sizeof(det), "expected=(ret=1,v=12) vsf=(ret=%d,v=%d)",
                 r_vsf, v_vsf);
        record_dir("snscanf_size2", (r_vsf == 1) && (v_vsf == 12),
                   &st_dir.cls_size_limit, "%d (size=2)", "12345", det);
    }
    {
        int v_vsf = 0x5A5A5A5A;
        int r_vsf = vsf_test_snscanf("12345", 0, "%d", &v_vsf);
        char det[128];
        snprintf(det, sizeof(det), "expected=(ret=-1,v=unwritten) vsf=(ret=%d,v=%d)",
                 r_vsf, v_vsf);
        record_dir("snscanf_size0", (r_vsf == -1) && (v_vsf == 0x5A5A5A5A),
                   &st_dir.cls_size_limit, "%d (size=0)", "12345", det);
    }
}

static void gen_rand_input(char *out, size_t cap)
{
    static const char *tokens[] = {
        "", " ", "  ", "\t", "0", "1", "7", "8", "42", "-7", "+9",
        "010", "077", "0x1a", "-0x10", "0XFF", "dead", "abc", "z",
        "12345", ":1", "%5", "a", "ab", "abcd",
    };
    int n_tok = (int)(rng_next() % 4);
    out[0] = '\0';
    for (int i = 0; i < n_tok; i++) {
        if (i > 0 && (rng_next() % 3) != 0) {
            size_t cur = strlen(out);
            if (cur + 2 < cap) {
                out[cur] = ((rng_next() % 4) == 0) ? '\t' : ' ';
                out[cur + 1] = '\0';
            }
        }
        const char *t = tokens[rng_next() % (sizeof(tokens) / sizeof(tokens[0]))];
        size_t cur = strlen(out);
        size_t tl = strlen(t);
        if (cur + tl + 1 < cap) {
            memcpy(out + cur, t, tl + 1);
        }
    }
}

static void phase_random(int count)
{
    static const char *int1_fmts[] = {
        "%d", "%i", "%2d", "%4d", "%08d", "%%%d", ":%d", "%*d %d",
    };
    static const char *uint1_fmts[] = {
        "%u", "%x", "%X", "%o", "%3x", "%3o",
    };
    static const char *int2_fmts[] = {
        "%d %d", "%d\t%d", "%d:%d", "%1d%1d", "%d%n",
    };

    for (int i = 0; i < count; i++) {
        char inp[64];
        char buf[128];
        gen_rand_input(inp, sizeof(inp));
        pad_str(buf, sizeof(buf), inp, '\0');

        int cat = (int)(rng_next() % 5);
        st_rand.total++;

        if (cat == 0) {
            int fi = (int)(rng_next() % (sizeof(int1_fmts) / sizeof(int1_fmts[0])));
            const char *fmt = int1_fmts[fi];
            int v_ref = 0x5A5A5A5A, v_vsf = 0x5A5A5A5A;
            int r_ref = glibc_sscanf(buf, fmt, &v_ref);
            int r_vsf = vsf_test_sscanf(buf, fmt, &v_vsf);
            if ((r_ref == r_vsf) && (v_ref == v_vsf)) {
                st_rand.agree++;
            } else {
                st_rand.diverge++;
                if (fi == 1) st_rand.cls_i_base++;
                else if (fi == 4) st_rand.cls_width_base0++;
                else if (fi == 5) st_rand.cls_pct++;
                else if (fi == 6 && isspace((unsigned char)buf[0])) st_rand.cls_init_ws++;
                else if (fi == 7) st_rand.cls_star++;
                else if (r_ref == EOF) st_rand.cls_eof_ret++;
                else if (r_ref == 0) st_rand.cls_fail_write++;
                else if (fi == 2 || fi == 3) st_rand.cls_width_ws++;
                else st_rand.cls_unknown++;
            }
        } else if (cat == 1) {
            int fi = (int)(rng_next() % (sizeof(uint1_fmts) / sizeof(uint1_fmts[0])));
            const char *fmt = uint1_fmts[fi];
            unsigned int v_ref = 0x5A5A5A5Au, v_vsf = 0x5A5A5A5Au;
            int r_ref = glibc_sscanf(buf, fmt, &v_ref);
            int r_vsf = vsf_test_sscanf(buf, fmt, &v_vsf);
            if ((r_ref == r_vsf) && (v_ref == v_vsf)) {
                st_rand.agree++;
            } else {
                st_rand.diverge++;
                if (r_ref == EOF) st_rand.cls_eof_ret++;
                else if (r_ref == 0) st_rand.cls_fail_write++;
                else if (fi >= 4) st_rand.cls_width_ws++;
                else st_rand.cls_unknown++;
            }
        } else if (cat == 2) {
            int fi = (int)(rng_next() % (sizeof(int2_fmts) / sizeof(int2_fmts[0])));
            const char *fmt = int2_fmts[fi];
            int a_ref = 0x5A5A5A5A, b_ref = 0x5A5A5A5A;
            int a_vsf = 0x5A5A5A5A, b_vsf = 0x5A5A5A5A;
            int r_ref = glibc_sscanf(buf, fmt, &a_ref, &b_ref);
            int r_vsf = vsf_test_sscanf(buf, fmt, &a_vsf, &b_vsf);
            if ((r_ref == r_vsf) && (a_ref == a_vsf) && (b_ref == b_vsf)) {
                st_rand.agree++;
            } else {
                st_rand.diverge++;
                if (fi == 4) st_rand.cls_n++;
                else if (fi == 1) st_rand.cls_fmt_ws++;
                else if (fi == 3) st_rand.cls_width_ws++;
                else if (r_ref == EOF) st_rand.cls_eof_ret++;
                else st_rand.cls_fail_write++;
            }
        } else if (cat == 3) {
            const char *fmt = ((rng_next() % 2) == 0) ? "%c" : "%2c";
            char c_ref[8], c_vsf[8];
            memset(c_ref, 0x5A, sizeof(c_ref));
            memset(c_vsf, 0x5A, sizeof(c_vsf));
            int r_ref = glibc_sscanf(buf, fmt, c_ref);
            int r_vsf = vsf_test_sscanf(buf, fmt, c_vsf);
            int ok = (r_ref == r_vsf) &&
                     ((r_ref <= 0) ? (c_vsf[0] == 0x5A || memcmp(c_ref, c_vsf, sizeof(c_ref)) == 0)
                                   : (memcmp(c_ref, c_vsf, sizeof(c_ref)) == 0));
            if (ok) {
                st_rand.agree++;
            } else {
                st_rand.diverge++;
                if (isspace((unsigned char)buf[0])) st_rand.cls_init_ws++;
                else st_rand.cls_char++;
            }
        } else {
            pad_str(buf, sizeof(buf), inp, ' ');
            const char *fmt = ((rng_next() % 2) == 0) ? "%3s" : "%[a-z]";
            char s_ref[64], s_vsf[64];
            memset(s_ref, 0x5A, sizeof(s_ref));
            memset(s_vsf, 0x5A, sizeof(s_vsf));
            int r_ref = glibc_sscanf(buf, fmt, s_ref);
            int r_vsf = vsf_test_sscanf(buf, fmt, s_vsf);
            int ok = (r_ref == r_vsf) &&
                     ((r_ref <= 0) ? (memcmp(s_ref, s_vsf, sizeof(s_ref)) == 0)
                                   : (strcmp(s_ref, s_vsf) == 0));
            if (ok) {
                st_rand.agree++;
            } else {
                st_rand.diverge++;
                if (fmt[1] == '[') {
                    if (isspace((unsigned char)buf[0])) st_rand.cls_init_ws++;
                    else st_rand.cls_scanset++;
                } else {
                    st_rand.cls_str++;
                }
            }
        }
    }
}

static int run_asan_probe(const char *mode)
{
    if (strcmp(mode, "asan_s_oob") == 0) {
        char *inp = (char *)malloc(4);
        char out[64];
        memcpy(inp, "abc", 4);
        int r = vsf_test_sscanf(inp, "%s", out);
        printf("PROBE asan_s_oob ret=%d\n", r);
        free(inp);
        return 0;
    }
    if (strcmp(mode, "asan_lone_pct") == 0) {
        char *fmt = (char *)malloc(2);
        fmt[0] = '%';
        fmt[1] = '\0';
        int r = vsf_test_sscanf("1", fmt);
        printf("PROBE asan_lone_pct ret=%d\n", r);
        free(fmt);
        return 0;
    }
    if (strcmp(mode, "asan_width_memcpy") == 0) {
        char *inp = (char *)malloc(2);
        int v = 0;
        inp[0] = '1';
        inp[1] = '\0';
        int r = vsf_test_sscanf(inp, "%5d", &v);
        printf("PROBE asan_width_memcpy ret=%d v=%d\n", r, v);
        free(inp);
        return 0;
    }
    if (strcmp(mode, "asan_skip_size0") == 0) {
        char *p = (char *)malloc(1);
        int v = 0;
        p[0] = '1';
        int r = vsf_test_snscanf(p + 1, 0, "%d", &v);
        printf("PROBE asan_skip_size0 ret=%d v=%d\n", r, v);
        free(p);
        return 0;
    }
    if (strcmp(mode, "asan_seqnot_oob") == 0) {
        char *inp = (char *)malloc(3);
        char out[64];
        memcpy(inp, "bc", 3);
        int r = vsf_test_sscanf(inp, "%[^a]", out);
        printf("PROBE asan_seqnot_oob ret=%d\n", r);
        free(inp);
        return 0;
    }
    fprintf(stderr, "unknown probe: %s\n", mode);
    return 2;
}

static void print_stat(const char *name, const diff_stat_t *s)
{
    printf("STAT %-8s total=%d agree=%d diverge=%d unknown=%d\n",
           name, s->total, s->agree, s->diverge, s->cls_unknown);
    printf("  classes: eof=%d fail_wr=%d init_ws=%d fmt_ws=%d i_base=%d w_base0=%d w_ws=%d star=%d lenmod=%d char=%d str=%d n=%d pct=%d lone_pct=%d scanset=%d size=%d assert=%d\n",
           s->cls_eof_ret, s->cls_fail_write, s->cls_init_ws, s->cls_fmt_ws,
           s->cls_i_base, s->cls_width_base0, s->cls_width_ws, s->cls_star,
           s->cls_lenmod, s->cls_char, s->cls_str, s->cls_n, s->cls_pct,
           s->cls_lone_pct, s->cls_scanset, s->cls_size_limit, s->cls_assert);
}

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc > 1) {
        return run_asan_probe(argv[1]);
    }

    phase_directed();
    phase_random(100000);

    print_stat("DIRECTED", &st_dir);
    print_stat("RANDOM", &st_rand);

    int total_unknown = st_dir.cls_unknown + st_rand.cls_unknown;
    int total_diverge = st_dir.diverge + st_rand.diverge;
    printf("SUMMARY total_diverge=%d unknown=%d\n", total_diverge, total_unknown);
    printf("VERDICT %s\n", (total_diverge > 0 || total_unknown > 0) ? "FAIL" : "PASS");
    return (total_diverge > 0 || total_unknown > 0) ? 1 : 0;
}
