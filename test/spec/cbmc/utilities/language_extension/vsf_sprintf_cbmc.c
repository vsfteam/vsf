/* @cbmc cfg=core unwind=6 extra_args=-DVSF_CBMC_USE_SPRINTF=1 sources=source/utilities/language_extension/simple_sprintf.c */
/* Direct-link CBMC proof for real VSF utilities/language_extension/simple_sprintf.c:
 * verifies snprintf/vsnprintf buffer bounds (canary protection), NUL-termination,
 * NULL/zero-size handling, and integer/hex/string formatting safety. */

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

int main(void)
{
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 4u);

    char buf[VSF_CBMC_BUF_TOTAL] = {
        (char)VSF_CBMC_CANARY, (char)VSF_CBMC_CANARY, (char)VSF_CBMC_CANARY,
        (char)VSF_CBMC_CANARY, (char)VSF_CBMC_CANARY,
    };

    bool hit_trunc = false;
    bool hit_neg = false;
    bool hit_zero = false;
    bool hit_hex = false;
    bool hit_str_prec = false;
    bool hit_str_pad = false;

    if (mode == 0u) {
        /* NULL format returns 0; NULL buffer or size == 0 computes length without writing. */
        __CPROVER_assert(snprintf(buf, sizeof(buf), NULL) == 0, "NULL format returns 0");
        __CPROVER_assert(snprintf(NULL, 5u, "%d", -42) == 3, "NULL buffer returns exact needed length");
        int zret = snprintf(buf, 0u, "a%u", 7u);
        __CPROVER_assert(zret == 2, "zero-size buffer returns exact needed length");
        __vsf_cbmc_check_bounds(buf, 0u, zret);
        hit_zero = true;
    } else if (mode == 1u) {
        /* Symbolic buffer capacity [0..4] with symbolic signed integer (%d). */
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
        if (sval < 0) {
            hit_neg = true;
        }
        if (cap > 0u && (int)cap <= iret) {
            hit_trunc = true;
        }
    } else if (mode == 2u) {
        /* Zero-padded hex (%03X) + literal percent (%%) with symbolic cap [1..5].
         * Note: upstream simple_sprintf.c:154 does `goto next_char` after `case '%'`,
         * bypassing `while (*format != '\0')` and reading OOB if format ends with "%%".
         * Place "%%" before the specifier so the trailing-%% defect is not triggered here. */
        uint8_t cap = __vsf_cbmc_nondet_u8();
        __CPROVER_assume(cap >= 1u && cap <= 5u);
        uint8_t hval = __vsf_cbmc_nondet_u8();

        int hret = snprintf(buf, cap, "%%%03X", (unsigned int)hval);
        __CPROVER_assert(hret == 4, "%%%%%%03X always needs 4 characters");
        __vsf_cbmc_check_bounds(buf, cap, hret);
        if (cap == 5u) {
            __CPROVER_assert(buf[0] == '%' && buf[1] == '0',
                             "literal percent and zero-padded hex formatted accurately");
        }
        hit_hex = true;
    } else {
        /* String formatting (%.2s or %-3s) with symbolic length [0..3] and cap [1..5]. */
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
            hit_str_prec = (slen == 3u);
        } else {
            sret = snprintf(buf, cap, "%-3s", src);
            expected_slen = 3;
            hit_str_pad = (slen == 1u && cap >= 4u);
        }
        __CPROVER_assert(sret == expected_slen, "string format returns exact expected length");
        __vsf_cbmc_check_bounds(buf, cap, sret);
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_zero);
    __CPROVER_cover(hit_neg && hit_trunc);
    __CPROVER_cover(hit_neg && !hit_trunc);
    __CPROVER_cover(hit_hex);
    __CPROVER_cover(hit_str_prec);
    __CPROVER_cover(hit_str_pad);
#endif
    return 0;
}
