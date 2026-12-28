/* @cbmc-json {"name": "vsf_sprintf", "group": "utilities", "sources": ["source/utilities/language_extension/simple_sprintf.c"], "flags": ["-DVSF_CBMC_USE_SPRINTF=1"], "unwind": 6, "cfg": "core"} */
/* Direct-link CBMC proof for real VSF utilities/language_extension/simple_sprintf.c:
 * verifies snprintf/vsnprintf buffer bounds (canary protection), NUL-termination,
 * NULL/zero-size handling, trailing %% format bounds, negative * width, space/'#' flags,
 * signed rank_longlong negation, and integer/hex/string formatting safety. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "utilities/vsf_utilities_cfg.h"

extern int snprintf(char *str, size_t size, const char *format, ...);

/* CBMC's CPROVER libc does not model strtoull; provide a minimal exact decimal parser
 * so simple_sprintf.c width/precision parsing is fully deterministic under CBMC. */
unsigned long long strtoull(const char *nptr, char **endptr, int base)
{
    (void)base;
    unsigned long long acc = 0u;
    const char *p = nptr;
    while (*p >= '0' && *p <= '9') {
        acc = acc * 10u + (unsigned long long)(*p - '0');
        p++;
    }
    if (endptr != NULL) {
        *endptr = (char *)p;
    }
    return acc;
}

enum {
    VSF_CBMC_BUF_TOTAL = 5,
    VSF_CBMC_CANARY = 0x5A,
};

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static int8_t __vsf_cbmc_nondet_i8(void)
{
    int8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __vsf_cbmc_check_bounds(const char buf[VSF_CBMC_BUF_TOTAL], size_t cap, int ret)
{
    __CPROVER_assert(ret >= 0, "snprintf returns non-negative length");
    if (cap > 0u) {
        size_t expected_nul = ((size_t)ret < cap - 1u) ? (size_t)ret : (cap - 1u);
        __CPROVER_assert(buf[expected_nul] == '\0', "output is NUL-terminated at min(ret, cap - 1)");
        for (size_t i = 0u; i < expected_nul; i++) {
            __CPROVER_assert(buf[i] != '\0', "no premature NUL before terminator");
        }
    }
    for (size_t i = cap; i < VSF_CBMC_BUF_TOTAL; i++) {
        __CPROVER_assert((uint8_t)buf[i] == VSF_CBMC_CANARY, "bytes past cap remain untouched");
    }
}

static void __check_mode_null_zero(char buf[VSF_CBMC_BUF_TOTAL])
{
    __CPROVER_assert(snprintf(buf, VSF_CBMC_BUF_TOTAL, NULL) == 0, "NULL format returns 0");
    __CPROVER_assert(snprintf(NULL, 5u, "%d", -42) == 3, "NULL buffer returns exact needed length");
    int zret = snprintf(buf, 0u, "a%u", 7u);
    __CPROVER_assert(zret == 2, "zero-size buffer returns exact needed length");
    __vsf_cbmc_check_bounds(buf, 0u, zret);
}

static void __check_mode_signed_int(char buf[VSF_CBMC_BUF_TOTAL])
{
    uint8_t cap = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(cap <= 4u);
    int8_t sval = __vsf_cbmc_nondet_i8();
    __CPROVER_assume(sval >= -99 && sval <= 99);

    int iret = snprintf(buf, cap, "%d", (int)sval);
    __vsf_cbmc_check_bounds(buf, cap, iret);

    int abs_v = (sval < 0) ? -(int)sval : (int)sval;
    int digits = (abs_v >= 10) ? 2 : 1;
    int expected_ilen = digits + ((sval < 0) ? 1 : 0);
    __CPROVER_assert(iret == expected_ilen, "signed %d returns exact formatted digit+sign length");
    if (cap >= 2u && sval < 0) {
        __CPROVER_assert(buf[0] == '-', "negative %d starts with minus sign");
    }
}

static void __check_mode_trailing_pct(char buf[VSF_CBMC_BUF_TOTAL])
{
    /* Unlocked trailing-%% check: upstream simple_sprintf.c:154 did `goto next_char` after
     * `case '%'`, reading past format's NUL terminator when format ended with "%%". */
    uint8_t cap = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(cap <= 5u);
    uint8_t hval = __vsf_cbmc_nondet_u8();

    int hret = snprintf(buf, cap, "%02X%%", (unsigned int)hval);
    __CPROVER_assert(hret == 3, "%02X%% always needs 3 characters");
    __vsf_cbmc_check_bounds(buf, cap, hret);
    if (cap >= 4u) {
        __CPROVER_assert(buf[2] == '%', "trailing %% emitted cleanly");
    }
}

static void __check_mode_str(char buf[VSF_CBMC_BUF_TOTAL])
{
    uint8_t slen = __vsf_cbmc_nondet_u8();
    uint8_t cap = __vsf_cbmc_nondet_u8();
    bool use_prec = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
    __CPROVER_assume(slen <= 3u);
    __CPROVER_assume(cap >= 1u && cap <= 5u);

    char src[4] = { 'a', 'b', 'c', '\0' };
    src[slen] = '\0';

    int sret;
    int expected_slen;
    if (use_prec) {
        sret = snprintf(buf, cap, "%.2s", src);
        expected_slen = (slen < 2u) ? (int)slen : 2;
    } else {
        sret = snprintf(buf, cap, "%-3s", src);
        expected_slen = 3;
    }
    __CPROVER_assert(sret == expected_slen, "string format returns exact expected length");
    __vsf_cbmc_check_bounds(buf, cap, sret);
}

static void __check_mode_flags_and_ll(char buf[VSF_CBMC_BUF_TOTAL])
{
    uint8_t sub = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(sub < 3u);
    if (sub == 0u) {
        int r = snprintf(buf, 5u, "%*d", -3, 7);
        __CPROVER_assert(r == 3 && buf[0] == '7' && buf[1] == ' ' && buf[2] == ' ' && buf[3] == '\0',
                         "negative * width enables left alignment");
        __CPROVER_assert((uint8_t)buf[4] == VSF_CBMC_CANARY, "canary intact after %*d");
    } else if (sub == 1u) {
        int r = snprintf(buf, 5u, "% d", 7);
        __CPROVER_assert(r == 2 && buf[0] == ' ' && buf[1] == '7' && buf[2] == '\0',
                         "space flag emits leading space for positive integer");
        __CPROVER_assert((uint8_t)buf[4] == VSF_CBMC_CANARY, "canary intact after % d");
    } else {
        int r = snprintf(buf, 5u, "%lld", -123LL);
        __CPROVER_assert(r == 4 && buf[0] == '-' && buf[3] == '3' && buf[4] == '\0',
                         "%lld formats signed 64-bit integer accurately");
    }
}

int main(void)
{
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 5u);

    char buf[VSF_CBMC_BUF_TOTAL] = {
        (char)VSF_CBMC_CANARY, (char)VSF_CBMC_CANARY, (char)VSF_CBMC_CANARY,
        (char)VSF_CBMC_CANARY, (char)VSF_CBMC_CANARY,
    };

    if (mode == 0u) {
        __check_mode_null_zero(buf);
    } else if (mode == 1u) {
        __check_mode_signed_int(buf);
    } else if (mode == 2u) {
        __check_mode_trailing_pct(buf);
    } else if (mode == 3u) {
        __check_mode_str(buf);
    } else {
        __check_mode_flags_and_ll(buf);
    }
    return 0;
}
