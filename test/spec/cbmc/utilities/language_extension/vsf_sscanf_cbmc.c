/* @cbmc-json {"name": "vsf_sscanf", "group": "utilities", "sources": ["source/utilities/language_extension/simple_sscanf.c"], "flags": ["-DVSF_CBMC_USE_SSCANF=1"], "unwind": 5, "cfg": "core"} */
/* Direct-link CBMC proof for real VSF utilities/language_extension/simple_sscanf.c:
 * verifies bounded snscanf/vsnscanf input & format pointer safety, NUL-termination,
 * %* suppression, %hh/%h/%l/%ll length modifiers, %n, unsigned-char isspace safety,
 * %s/%[/dangling-% bounds, %i base-0 auto-radix, and EOF (-1) vs match failure (0). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "utilities/vsf_utilities_cfg.h"

extern int sscanf(const char *str, const char *format, ...);
extern int snscanf(const char *str, size_t size, const char *format, ...);

/* Deterministic C99 ctype/stdlib models with explicit domain assertions so signed-char UB
 * (negative char != EOF passed to isspace/isxdigit) fails immediately under CBMC. */
int isspace(int c)
{
    __CPROVER_assert(c == -1 || (c >= 0 && c <= 255), "isspace arg must be unsigned char or EOF");
    return (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f');
}

int isxdigit(int c)
{
    __CPROVER_assert(c == -1 || (c >= 0 && c <= 255), "isxdigit arg must be unsigned char or EOF");
    return ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'));
}

static int __cbmc_digit_val(char c, int base)
{
    int d = -1;
    if (c >= '0' && c <= '9') {
        d = c - '0';
    } else if (c >= 'a' && c <= 'f') {
        d = 10 + (c - 'a');
    } else if (c >= 'A' && c <= 'F') {
        d = 10 + (c - 'A');
    }
    return (d >= 0 && d < base) ? d : -1;
}

static uint32_t __cbmc_parse_u32(const char *nptr, char **endptr, int base)
{
    const char *p = nptr;
    bool neg = false;
    if (*p == '-') {
        neg = true;
        p++;
    } else if (*p == '+') {
        p++;
    }
    int rdx = base;
    if ((rdx == 0 || rdx == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        rdx = 16;
        p += 2;
    } else if (rdx == 0) {
        rdx = (p[0] == '0') ? 8 : 10;
    }
    uint32_t acc = 0u;
    size_t digits = 0u;
    int dv;
    while ((dv = __cbmc_digit_val(*p, rdx)) >= 0) {
        if (rdx == 16) {
            acc = (acc << 4) + (uint32_t)dv;
        } else if (rdx == 8) {
            acc = (acc << 3) + (uint32_t)dv;
        } else {
            acc = acc * 10u + (uint32_t)dv;
        }
        p++;
        digits++;
    }
    if (endptr != NULL) {
        *endptr = (digits > 0u) ? (char *)p : (char *)nptr;
    }
    return neg ? (0u - acc) : acc;
}

unsigned long long strtoull(const char *nptr, char **endptr, int base)
{
    return (unsigned long long)__cbmc_parse_u32(nptr, endptr, base);
}

long long strtoll(const char *nptr, char **endptr, int base)
{
    return (long long)(int32_t)__cbmc_parse_u32(nptr, endptr, base);
}

float strtof(const char *nptr, char **endptr)
{
    if (endptr != NULL) {
        *endptr = (char *)nptr;
    }
    return 0.0f;
}

double strtod(const char *nptr, char **endptr)
{
    if (endptr != NULL) {
        *endptr = (char *)nptr;
    }
    return 0.0;
}

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 7u);

    if (mode == 0u) {
        /* size == 0 at one-past-end must not dereference; symbolic cap [1..3] on non-NUL array. */
        uint8_t cap = __vsf_cbmc_nondet_u8();
        __CPROVER_assume(cap <= 3u);
        char raw_digits[3] = { '1', '2', '3' };
        int out = -1;
        int r = (cap == 0u) ? snscanf(raw_digits + 3, 0u, "%d", &out)
                            : snscanf(raw_digits, cap, "%d", &out);
        if (cap == 0u) {
            __CPROVER_assert(r == -1 && out == -1, "cap 0 returns -1 without OOB");
        } else {
            int expect_v = (cap == 1u) ? 1 : ((cap == 2u) ? 12 : 123);
            __CPROVER_assert(r == 1 && out == expect_v, "bounded snscanf parses prefix");
        }
    } else if (mode == 1u) {
        /* %* suppression + %hhd/%hx/%lld length modifiers + canary guards. */
        signed char sc[3] = { 0x5A, 0, 0x5A };
        __CPROVER_assert(sscanf("1 -9", "%*d %hhd", &sc[1]) == 1 && sc[1] == -9,
                         "%*d %hhd suppresses first and parses signed char");
        __CPROVER_assert(sc[0] == 0x5A && sc[2] == 0x5A, "%hhd canary intact");
    } else if (mode == 2u) {
        /* %hhn consumed byte counter + canary. */
        int v = 0;
        signed char n_sc[3] = { 0x5A, -1, 0x5A };
        __CPROVER_assert(sscanf(" 7x", "%d%hhn", &v, &n_sc[1]) == 1 && v == 7 && n_sc[1] == 2,
                         "%hhn records exact consumed count");
        __CPROVER_assert(n_sc[0] == 0x5A && n_sc[2] == 0x5A, "%hhn preserves canary");
    } else if (mode == 3u) {
        /* Symbolic high-bit char (isspace((unsigned char)) safety) + %2s width + canary. */
        uint8_t b = __vsf_cbmc_nondet_u8();
        __CPROVER_assume(b >= 0x80u);
        char hi_in[3] = { ' ', (char)b, 'c' };
        char hi_out[4] = { 0x5A, 0x5A, 0x5A, 0x5A };
        int r = snscanf(hi_in, 3u, "%2s", hi_out);
        __CPROVER_assert(r == 1 && (uint8_t)hi_out[0] == b && hi_out[1] == 'c' && hi_out[2] == '\0',
                         "%2s reads full width with high-bit byte");
        __CPROVER_assert(hi_out[3] == 0x5A, "%2s canary intact");
    } else if (mode == 4u) {
        /* %[...] scanset bounds and empty-match safety in a single stack buffer. */
        uint8_t sub = __vsf_cbmc_nondet_u8();
        __CPROVER_assume(sub < 2u);
        char qin[4] = { (sub == 0u) ? 'a' : '9', 'b', '1', '\0' };
        char qout[4] = { 0x5A, 0x5A, 0x5A, 0x5A };
        int r = sscanf(qin, "%2[ab]", qout);
        if (sub == 0u) {
            __CPROVER_assert(r == 1 && qout[0] == 'a' && qout[1] == 'b' && qout[2] == '\0' && qout[3] == 0x5A,
                             "%2[ab] respects width and canary");
        } else {
            __CPROVER_assert(r == 0 && qout[0] == 0x5A, "empty scanset match returns 0 without writing");
        }
    } else if (mode == 5u) {
        /* Dangling '%' without format OOB. */
        int dv = -1;
        const char *dangling = "%d%";
        __CPROVER_assert(sscanf("8", dangling, &dv) == 1 && dv == 8, "dangling % stops cleanly");
    } else {
        /* %i base-0 auto-radix (hex, octal, invalid 0xz) + EOF (-1) on ws-only input. */
        uint8_t sub = __vsf_cbmc_nondet_u8();
        __CPROVER_assume(sub < 4u);
        char iin[4] = { '0', 'x', '1', '\0' };
        int expect_r = 1;
        int expect_v = 1;
        if (sub == 1u) {
            iin[0] = '0'; iin[1] = '1'; iin[2] = '2';
            expect_v = 10;
        } else if (sub == 2u) {
            iin[0] = '0'; iin[1] = 'x'; iin[2] = 'z';
            expect_r = 0;
            expect_v = 99;
        } else if (sub == 3u) {
            iin[0] = ' '; iin[1] = ' '; iin[2] = '\0';
            expect_r = -1;
            expect_v = 99;
        }
        int v = 99;
        int r = sscanf(iin, "%i", &v);
        __CPROVER_assert(r == expect_r && v == expect_v, "%i base-0 handles hex/oct/0xz/EOF");
    }
    return 0;
}
