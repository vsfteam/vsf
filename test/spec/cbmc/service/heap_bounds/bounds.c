/* Direct-link CBMC proof for VSF service/heap/vsf_heap.c bugfixes:
 * 1) vsf_heap_get_freelist(0 / >= 0x80000000u) has 0 negative/overflow shift
 *    UB and clamps >= 0x80000000u (under is_alloc) to top freelist instead of
 *    wrapping to bucket 0.
 * 2) vsf_heap_calloc rejects multiplicative overflow n * size > UINT_FAST32_MAX
 *    without allocating a wrapped small buffer.
 * 3) vsf_heap_strdup under VSF_HEAP_CFG_TRACE_LEAKAGE == ENABLED returns NULL
 *    on OOM without dereferencing a NULL MCB pointer.
 */

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_HEAP_CLASS_INHERIT__
#include "service/heap/vsf_heap.h"

extern vsf_dlist_t * vsf_heap_get_freelist(vsf_heap_t *heap, uint_fast32_t size, bool is_alloc);

static vsf_protect_t __heap_protect_enter(void)
{
    return 0u;
}

static void __heap_protect_leave(vsf_protect_t orig)
{
    (void)orig;
}

const vsf_protect_region_t vsf_protect_region_none = {
    .enter = __heap_protect_enter,
    .leave = __heap_protect_leave,
};

int_fast8_t vsf_msb32(uint_fast32_t a)
{
    uint32_t v = (uint32_t)a;
    if (0u == v) {
        return -1;
    }
    int_fast8_t r = 0;
    if (v >= 0x10000u) {
        v >>= 16u;
        r += 16;
    }
    if (v >= 0x100u) {
        v >>= 8u;
        r += 8;
    }
    if (v >= 0x10u) {
        v >>= 4u;
        r += 4;
    }
    if (v >= 0x4u) {
        v >>= 2u;
        r += 2;
    }
    if (v >= 0x2u) {
        r += 1;
    }
    return r;
}

static uint32_t __nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static bool __nondet_bool(void)
{
    return (__nondet_u8() & 1u) != 0u;
}

static uint8_t s_slot[64] __attribute__((aligned(16)));
static bool s_force_oom;
static uint32_t s_arch_alloc_calls;

void *vsf_arch_heap_malloc(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    s_arch_alloc_calls++;
    if (s_force_oom || size > 32u) {
        return NULL;
    }
    return s_slot + 32u;
}

void vsf_arch_heap_free(void *buffer)
{
    (void)buffer;
}

void *vsf_arch_heap_realloc(void *buffer, uint_fast32_t size)
{
    (void)buffer;
    (void)size;
    return NULL;
}

uint_fast32_t vsf_arch_heap_size(void *buffer)
{
    (void)buffer;
    return 32u;
}

static void __check_freelist_bounds(void)
{
    enum { kListNum = 8 };
    vsf_dlist_t freelists[kListNum] = { 0 };
    vsf_heap_t heap = {
        .freelist     = freelists,
        .freelist_num = kListNum,
    };

    uint32_t sz = __nondet_u32();
    bool is_alloc = __nondet_bool();
    vsf_dlist_t *fl = vsf_heap_get_freelist(&heap, sz, is_alloc);
    __CPROVER_assert(fl >= &freelists[0] && fl < &freelists[kListNum],
                     "freelist stays within table bounds");

    if (sz == 0u) {
        __CPROVER_assert(fl == &freelists[0], "size 0 maps to freelist 0 without shift UB");
    }
    if (sz >= 0x80000001u || (!is_alloc && sz >= 0x80000000u) || (is_alloc && sz > (16u << (kListNum - 1)))) {
        __CPROVER_assert(fl == &freelists[kListNum - 1],
                         "oversize request clamps to top freelist instead of wrapping");
    }

    __CPROVER_assert(vsf_heap_get_freelist(&heap, 0u, true) == &freelists[0],
                     "explicit size 0 alloc maps to freelist 0");
    __CPROVER_assert(vsf_heap_get_freelist(&heap, 0x80000001u, true) == &freelists[kListNum - 1],
                     "explicit 0x80000001u alloc clamps to top freelist");
}

static void __check_calloc_overflow(void)
{
    s_force_oom = false;
    s_arch_alloc_calls = 0u;

    uint32_t sz2 = __nondet_u32();
    __CPROVER_assume(sz2 > (UINT_FAST32_MAX / 2u));
    __CPROVER_assert(vsf_heap_calloc(2u, sz2) == NULL, "calloc(2, sz) rejects overflow");
    __CPROVER_assert(s_arch_alloc_calls == 0u, "calloc(2, sz) overflow skips malloc");

    uint32_t sz16 = __nondet_u32();
    __CPROVER_assume(sz16 > (UINT_FAST32_MAX / 0x10001u));
    __CPROVER_assert(vsf_heap_calloc(0x10001u, sz16) == NULL, "calloc(0x10001, sz) rejects overflow");
    __CPROVER_assert(s_arch_alloc_calls == 0u, "calloc(0x10001, sz) overflow skips malloc");

    void *zero_n = vsf_heap_calloc(0u, 8u);
    __CPROVER_assert(zero_n == (s_slot + 32u) && s_arch_alloc_calls == 1u,
                     "calloc(0, 8) avoids division by zero");
    vsf_heap_free(zero_n);

    uint8_t *buf = (uint8_t *)vsf_heap_calloc(2u, 4u);
    __CPROVER_assert(buf != NULL && s_arch_alloc_calls == 2u, "small calloc succeeds");
    for (uint32_t i = 0u; i < 8u; i++) {
        __CPROVER_assert(buf[i] == 0u, "calloc zero-initializes buffer");
    }
    vsf_heap_free(buf);
}

static void __check_strdup_oom_trace(void)
{
    s_force_oom = true;
    char *oom = vsf_heap_strdup("oom");
    __CPROVER_assert(oom == NULL, "strdup OOM returns NULL safely without NULL MCB deref");

    s_force_oom = false;
    char *ok = vsf_heap_strdup("hi");
    __CPROVER_assert(ok == (char *)(s_slot + 32u), "small strdup succeeds");
    __CPROVER_assert(ok[0] == 'h' && ok[1] == 'i' && ok[2] == '\0', "strdup copies NUL-terminated string");
    vsf_heap_free(ok);
}

int main(void)
{
    uint8_t sel = __nondet_u8();
    if (sel == 0u) {
        __check_freelist_bounds();
    } else if (sel == 1u) {
        __check_calloc_overflow();
    } else {
        __check_strdup_oom_trace();
    }
    return 0;
}
