#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int vsf_uut_vsnprintf(char *str, size_t size, const char *format, va_list ap);
int vsf_uut_snprintf(char *str, size_t size, const char *format, ...);

static uint64_t g_rng = 0x9e3779b97f4a7c15ULL;

static uint64_t rng_next(void)
{
    uint64_t x = g_rng;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    g_rng = x;
    return x * 2685821657736338717ULL;
}

static uint32_t g_pass_count = 0;
static uint32_t g_fail_count = 0;

static void check_case_v(const char *tag, bool str_null, size_t size, const char *fmt, va_list ap_ref, va_list ap_uut)
{
    const uint8_t CANARY = 0xA5;
    size_t alloc_sz = size > 0 ? size : 1;
    char *ref_buf = str_null ? NULL : (char *)malloc(alloc_sz);
    char *uut_buf = str_null ? NULL : (char *)malloc(alloc_sz);
    if (!str_null) {
        memset(ref_buf, CANARY, alloc_sz);
        memset(uut_buf, CANARY, alloc_sz);
    }

    int ref_ret = vsnprintf(ref_buf, str_null ? 0 : size, fmt, ap_ref);
    int uut_ret = vsf_uut_vsnprintf(uut_buf, size, fmt, ap_uut);

    bool ok = (ref_ret == uut_ret);
    if (ok && !str_null) {
        if (size == 0) {
            if ((uint8_t)uut_buf[0] != CANARY) {
                ok = false;
            }
        } else {
            size_t cmp_len = (size_t)ref_ret < size - 1 ? (size_t)ref_ret : size - 1;
            if (memcmp(ref_buf, uut_buf, cmp_len) != 0) {
                ok = false;
            }
            if (uut_buf[cmp_len] != '\0') {
                ok = false;
            }
            for (size_t i = cmp_len + 1; i < size; i++) {
                if ((uint8_t)uut_buf[i] != CANARY) {
                    ok = false;
                    break;
                }
            }
        }
    }

    if (ok) {
        g_pass_count++;
    } else {
        g_fail_count++;
        fprintf(stderr, "FAIL [%s] null=%d size=%zu fmt=\"%s\" ref_ret=%d uut_ret=%d",
            tag, str_null ? 1 : 0, size, fmt, ref_ret, uut_ret);
        if (!str_null && size > 0) {
            fprintf(stderr, " ref=\"%.*s\" uut=\"%.*s\"",
                (int)(size - 1), ref_buf, (int)(size - 1), uut_buf);
        }
        fprintf(stderr, "\n");
    }

    free(ref_buf);
    free(uut_buf);
}

static void check_case(const char *tag, bool str_null, size_t size, const char *fmt, ...)
{
    va_list ap1, ap2;
    va_start(ap1, fmt);
    va_copy(ap2, ap1);
    check_case_v(tag, str_null, size, fmt, ap1, ap2);
    va_end(ap2);
    va_end(ap1);
}

static void check_all_sizes(const char *tag, const char *fmt, ...)
{
    static const size_t sizes[] = { 0, 1, 2, 3, 4, 5, 8, 16, 32, 64 };
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        va_list ap1, ap2;
        va_start(ap1, fmt);
        va_copy(ap2, ap1);
        check_case_v(tag, false, sizes[i], fmt, ap1, ap2);
        va_end(ap2);
        va_end(ap1);
    }
    {
        va_list ap1, ap2;
        va_start(ap1, fmt);
        va_copy(ap2, ap1);
        check_case_v(tag, true, 0, fmt, ap1, ap2);
        va_end(ap2);
        va_end(ap1);
    }
    {
        va_list ap1, ap2;
        va_start(ap1, fmt);
        va_copy(ap2, ap1);
        check_case_v(tag, true, 16, fmt, ap1, ap2);
        va_end(ap2);
        va_end(ap1);
    }
}

static void run_directed_safe_suite(void)
{
    check_all_sizes("empty", "");
    check_all_sizes("literal", "hello, world!");
    check_all_sizes("pct_mid", "100%% ok");
    check_all_sizes("pct_two_mid", "a%%b%%c");
    check_all_sizes("pct_end", "%%");
    check_all_sizes("pct_tail", "100%%");

    check_all_sizes("int_zero", "%d", 0);
    check_all_sizes("int_pos", "%d", 123456);
    check_all_sizes("int_neg", "%d", -123456);
    check_all_sizes("int_max", "%d", INT_MAX);
    check_all_sizes("int_min", "%d", INT_MIN);
    check_all_sizes("int_i", "%i", -42);
    check_all_sizes("uint_zero", "%u", 0u);
    check_all_sizes("uint_max", "%u", UINT_MAX);
    check_all_sizes("hex_lo", "%x", 0xdeadbeefu);
    check_all_sizes("hex_hi", "%X", 0xDEADBEEFu);
    check_all_sizes("hex_zero", "%x", 0u);
    check_all_sizes("oct_val", "%o", 0755u);
    check_all_sizes("oct_zero", "%o", 0u);

    check_all_sizes("hhd_min", "%hhd", -128);
    check_all_sizes("hhd_wrap", "%hhd", 255);
    check_all_sizes("hhu_wrap", "%hhu", 0x1ffu);
    check_all_sizes("hd_min", "%hd", -32768);
    check_all_sizes("hu_max", "%hu", 65535u);
    check_all_sizes("ld_pos", "%ld", 123456789012L);
    check_all_sizes("ld_neg", "%ld", -123456789012L);
    check_all_sizes("lu_max", "%lu", ULONG_MAX);
    check_all_sizes("lld_max", "%lld", LLONG_MAX);
    check_all_sizes("lld_min", "%lld", LLONG_MIN);
    check_all_sizes("lld_near_min", "%lld", LLONG_MIN + 1);
    check_all_sizes("llu_max", "%llu", ULLONG_MAX);
    check_all_sizes("llx_max", "%llx", ULLONG_MAX);
    check_all_sizes("llX_max", "%llX", ULLONG_MAX);
    check_all_sizes("llo_max", "%llo", ULLONG_MAX);
    check_all_sizes("zu_val", "%zu", (size_t)4096);
    check_all_sizes("td_val", "%td", (ptrdiff_t)-1024);
    check_all_sizes("jd_val", "%jd", (intmax_t)-9876543210LL);

    check_all_sizes("w_space_pos", "%8d", 42);
    check_all_sizes("w_space_neg", "%8d", -42);
    check_all_sizes("w_zero_pos", "%08d", 42);
    check_all_sizes("w_zero_neg", "%05d", -5);
    check_all_sizes("w_zero_plus", "%+05d", 5);
    check_all_sizes("w_zero_hex", "%08x", 0x1au);
    check_all_sizes("w_left_pos", "%-8d", 42);
    check_all_sizes("w_left_neg", "%-8d", -42);
    check_all_sizes("w_plus_pos", "%+8d", 42);
    check_all_sizes("w_plus_left", "%+-8d", 42);
    check_all_sizes("w_space_flag", "% d", 5);
    check_all_sizes("w_space_neg_f", "% d", -5);
    check_all_sizes("star_w", "%*d", 6, 77);
    check_all_sizes("star_w_neg", "%*d", -5, 1);
    check_all_sizes("prec_only_pos", "%.5d", 42);
    check_all_sizes("prec_only_hex", "%.6x", 0x1fu);
    check_all_sizes("int_wp", "%8.4d", 5);
    check_all_sizes("int_wp_neg", "%8.4d", -5);
    check_all_sizes("int_prec0_zero", "%.0d", 0);
    check_all_sizes("prec_dec_010", "%.010d", 1);
    check_all_sizes("prec_dec_08", "%.08d", 1);
    check_all_sizes("alt_hex_zero", "%#x", 0u);
    check_all_sizes("alt_hex_val", "%#x", 0x1fu);
    check_all_sizes("alt_hex_hi", "%#X", 0x1fu);
    check_all_sizes("alt_hex_w", "%#8x", 1u);
    check_all_sizes("alt_hex_0w", "%#08x", 1u);
    check_all_sizes("alt_oct", "%#o", 8u);
    check_all_sizes("alt_oct_zero", "%#o", 0u);
    check_all_sizes("alt_oct_p0", "%#.0o", 0u);

    check_all_sizes("str_empty", "%s", "");
    check_all_sizes("str_plain", "%s", "vsf_sprintf");
    check_all_sizes("str_w_right", "%10s", "abc");
    check_all_sizes("str_w_left", "%-10s", "abc");
    check_all_sizes("str_prec_trunc", "%.4s", "abcdef");
    check_all_sizes("str_prec_zero", "%.0s", "abcdef");
    check_all_sizes("str_prec_gt", "%.10s", "abc");
    check_all_sizes("str_wp_right", "%8.3s", "hello");
    check_all_sizes("str_wp_left", "%-8.3s", "hello");
    check_all_sizes("str_wp_zero", "%8.0s", "hello");

    check_all_sizes("char_a", "%c", 'A');
    check_all_sizes("char_w_right", "%5c", 'a');
    check_all_sizes("char_w_left", "%-5c", 'a');
    check_all_sizes("char_nul", "a%cb", '\0');
    check_all_sizes("multi", "id=%04u tag=%-6s val=%d hex=%X ch=%c", 7u, "ok", -99, 0xABu, 'Z');

    if (vsf_uut_snprintf(NULL, 0, NULL) != 0) {
        g_fail_count++;
        fprintf(stderr, "FAIL [null_fmt] expected 0\n");
    } else {
        g_pass_count++;
    }

    {
        uint8_t mac[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
        uint8_t ip4[4] = { 192, 168, 1, 10 };
        uint8_t uuid[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
        static const size_t psizes[] = { 0, 1, 2, 5, 17, 18, 40 };
        for (size_t i = 0; i < sizeof(psizes) / sizeof(psizes[0]); i++) {
            size_t sz = psizes[i];
            char *b = (char *)malloc(sz > 0 ? sz : 1);
            int r1 = vsf_uut_snprintf(b, sz, "%pM", mac);
            int r2 = vsf_uut_snprintf(b, sz, "%pI4", ip4);
            int r3 = vsf_uut_snprintf(b, sz, "%4phC", ip4);
            int r4 = vsf_uut_snprintf(b, sz, "%pUb", uuid);
            if (r1 == 17 && r2 == 12 && r3 == 11 && r4 == 36) {
                g_pass_count += 4;
            } else {
                g_fail_count++;
                fprintf(stderr, "FAIL [p_ext_trunc] sz=%zu r=(%d,%d,%d,%d)\n", sz, r1, r2, r3, r4);
            }
            free(b);
        }
        if (vsf_uut_snprintf(NULL, 0, "%pM", mac) == 17 &&
            vsf_uut_snprintf(NULL, 0, "%pI4", ip4) == 12 &&
            vsf_uut_snprintf(NULL, 0, "%4phC", ip4) == 11 &&
            vsf_uut_snprintf(NULL, 0, "%pUb", uuid) == 36) {
            g_pass_count += 4;
        } else {
            g_fail_count++;
            fprintf(stderr, "FAIL [p_ext_null]\n");
        }
    }

    {
        char b[80];
        int r1 = vsf_uut_snprintf(b, sizeof(b), "%llb", (unsigned long long)(1ULL << 40));
        int r2 = vsf_uut_snprintf(b, sizeof(b), "%llb", ULLONG_MAX);
        if (r1 == 41 && r2 == 64) {
            g_pass_count += 2;
        } else {
            g_fail_count++;
            fprintf(stderr, "FAIL [bin64] r1=%d r2=%d\n", r1, r2);
        }
    }
}

static void run_random_diff_suite(uint32_t iters)
{
    static const char *const strs[] = { "", "a", "hi", "vsf", "0123456789", "hello_world" };
    for (uint32_t i = 0; i < iters; i++) {
        uint64_t r = rng_next();
        bool str_null = ((r & 0x1F) == 0);
        size_t size = (size_t)((r >> 5) % 40);
        unsigned kind = (unsigned)((r >> 12) % 9);
        int width = (int)((r >> 16) % 12);
        bool left = ((r >> 20) & 1) != 0;
        bool zero = ((r >> 21) & 1) != 0;
        bool plus = ((r >> 22) & 1) != 0;
        char fmt[64];

        if (kind == 0) {
            int32_t v = (int32_t)rng_next();
            snprintf(fmt, sizeof(fmt), "p:%s%s%s%dd:s",
                left ? "-" : "",
                plus ? "+" : "",
                (zero && !left) ? "0" : "",
                width);
            check_case("rand_d", str_null, size, fmt, v);
        } else if (kind == 1) {
            uint32_t v = (uint32_t)rng_next();
            snprintf(fmt, sizeof(fmt), "%s%s%du",
                left ? "-" : "",
                (zero && !left) ? "0" : "",
                width);
            check_case("rand_u", str_null, size, fmt, v);
        } else if (kind == 2) {
            uint32_t v = (uint32_t)rng_next();
            char spec = ((r >> 23) & 1) ? 'X' : 'x';
            snprintf(fmt, sizeof(fmt), "%s%s%d%c",
                left ? "-" : "",
                (zero && !left) ? "0" : "",
                width, spec);
            check_case("rand_x", str_null, size, fmt, v);
        } else if (kind == 3) {
            uint32_t v = (uint32_t)rng_next();
            snprintf(fmt, sizeof(fmt), "%s%s%do",
                left ? "-" : "",
                (zero && !left) ? "0" : "",
                width);
            check_case("rand_o", str_null, size, fmt, v);
        } else if (kind == 4) {
            int64_t v = (int64_t)rng_next();
            snprintf(fmt, sizeof(fmt), "%s%s%dlld",
                left ? "-" : "",
                (zero && !left) ? "0" : "",
                width);
            check_case("rand_lld", str_null, size, fmt, (long long)v);
        } else if (kind == 5) {
            uint64_t v = rng_next();
            snprintf(fmt, sizeof(fmt), "%s%s%dllx",
                left ? "-" : "",
                (zero && !left) ? "0" : "",
                width);
            check_case("rand_llx", str_null, size, fmt, (unsigned long long)v);
        } else if (kind == 6) {
            const char *s = strs[(r >> 24) % 6];
            if ((r >> 28) & 1) {
                int prec = (int)((r >> 29) % 8);
                snprintf(fmt, sizeof(fmt), "[%%%s%d.%ds]", left ? "-" : "", width, prec);
            } else {
                snprintf(fmt, sizeof(fmt), "[%%%s%ds]", left ? "-" : "", width);
            }
            check_case("rand_s", str_null, size, fmt, s);
        } else if (kind == 7) {
            int c = (int)(32 + ((r >> 24) % 95));
            check_case("rand_c", str_null, size, "c=%c!", c);
        } else {
            int32_t a = (int32_t)(rng_next() % 1000);
            const char *s = strs[(r >> 24) % 6];
            check_case("rand_mix", str_null, size, "%d:%s:%x%%z", a, s, (unsigned)a);
        }
    }
}

static void probe_divergence(const char *name, const char *fmt, ...)
{
    char ref_buf[64];
    char uut_buf[64];
    memset(ref_buf, 0, sizeof(ref_buf));
    memset(uut_buf, 0, sizeof(uut_buf));

    va_list ap1, ap2;
    va_start(ap1, fmt);
    va_copy(ap2, ap1);
    int ref_ret = vsnprintf(ref_buf, sizeof(ref_buf), fmt, ap1);
    int uut_ret = vsf_uut_vsnprintf(uut_buf, sizeof(uut_buf), fmt, ap2);
    va_end(ap2);
    va_end(ap1);

    printf("PROBE %-22s fmt=\"%-10s\" uut=(%d,\"%s\") glibc=(%d,\"%s\") match=%d\n",
        name, fmt, uut_ret, uut_buf, ref_ret, ref_buf,
        (ref_ret == uut_ret && strcmp(ref_buf, uut_buf) == 0) ? 1 : 0);
}

static void run_divergence_probes(void)
{
    probe_divergence("zero_pad_neg", "%05d", -5);
    probe_divergence("zero_pad_plus", "%+05d", 5);
    probe_divergence("int_width_prec", "%8.4d", 5);
    probe_divergence("int_prec0_zero", "%.0d", 0);
    probe_divergence("str_width_prec", "%8.3s", "hello");
    probe_divergence("str_null", "a%sb", (char *)NULL);
    probe_divergence("alt_hex_zero", "%#x", 0u);
    probe_divergence("alt_octal", "%#o", 8u);
    probe_divergence("alt_hex_width", "%#8x", 1u);
    probe_divergence("prec_octal_010", "%.010d", 1);
    probe_divergence("prec_octal_08", "%.08d", 1);
    probe_divergence("neg_star_width", "%*d", -5, 1);
    probe_divergence("char_width", "%5c", 'a');
    probe_divergence("space_flag", "% d", 5);
    probe_divergence("ptr_format", "%p", (void *)(uintptr_t)0x1234);
    probe_divergence("trailing_pct", "abc%");
}

static int run_trigger(const char *bug)
{
    if (strcmp(bug, "pct_end") == 0) {
        char *fmt = (char *)malloc(3);
        fmt[0] = '%';
        fmt[1] = '%';
        fmt[2] = '\0';
        char buf[32];
        int ret = vsf_uut_snprintf(buf, sizeof(buf), fmt);
        printf("TRIGGER pct_end ret=%d\n", ret);
        free(fmt);
        return 0;
    }
    if (strcmp(bug, "llong_min") == 0) {
        char buf[64];
        int ret = vsf_uut_snprintf(buf, sizeof(buf), "%lld", (long long)LLONG_MIN);
        printf("TRIGGER llong_min ret=%d buf=\"%s\"\n", ret, buf);
        return 0;
    }
    if (strcmp(bug, "pM_trunc") == 0) {
        uint8_t mac[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
        char *buf = (char *)malloc(5);
        int ret = vsf_uut_snprintf(buf, 5, "%pM", mac);
        printf("TRIGGER pM_trunc ret=%d\n", ret);
        free(buf);
        return 0;
    }
    if (strcmp(bug, "pM_null") == 0) {
        uint8_t mac[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
        int ret = vsf_uut_snprintf(NULL, 0, "%pM", mac);
        printf("TRIGGER pM_null ret=%d\n", ret);
        return 0;
    }
    if (strcmp(bug, "bin64") == 0) {
        char buf[128];
        int ret = vsf_uut_snprintf(buf, sizeof(buf), "%llb", (unsigned long long)(1ULL << 40));
        printf("TRIGGER bin64 ret=%d buf=\"%s\"\n", ret, buf);
        return 0;
    }
    fprintf(stderr, "unknown trigger: %s\n", bug);
    return 2;
}

int main(int argc, char **argv)
{
    if (argc >= 2 && strncmp(argv[1], "--trigger=", 10) == 0) {
        return run_trigger(argv[1] + 10);
    }

    run_directed_safe_suite();
    run_random_diff_suite(50000);
    printf("vsf_simple_sprintf_diff: pass=%u fail=%u\n", g_pass_count, g_fail_count);

    if (argc >= 2 && strcmp(argv[1], "--probe-bugs") == 0) {
        run_divergence_probes();
    }

    return g_fail_count == 0 ? 0 : 1;
}
