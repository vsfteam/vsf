/* @cbmc-json {"sources": ["source/service/dynarr/vsf_dynarr.c", "source/service/dynstack/vsf_dynstack.c"], "flags": ["-std=gnu11"], "unwind": 7, "cfg_dir": "test/spec/cbmc/service/dynarr", "lower_plooc": true} */
/* Direct-link CBMC proof for VSF service/dynarr/vsf_dynarr.c and
 * service/dynstack/vsf_dynstack.c:
 * 1) OOM rollback in vsf_dynarr_set_size preserves dynarr->length, existing
 *    elements, and table links with 0 leaked allocations.
 * 2) Shrink signed diff (including shrink to 0 and multi-table shrink) has 0
 *    unsigned underflow and frees all truncated buffers/tables.
 * 3) vsf_dynstack_pop_ext guards item_size < 4 (0 div-by-zero) and preserves
 *    sp and output buffer when stack->sp < item_num.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_DYNSTACK_CLASS_INHERIT__
#include "service/dynstack/vsf_dynstack.h"

enum {
    CBMC_MAX_SLOTS = 6,
    CBMC_SLOT_BYTES = 16,
};

typedef union cbmc_slot_t {
    uint32_t align_word;
    uint8_t bytes[CBMC_SLOT_BYTES];
} cbmc_slot_t;

static cbmc_slot_t s_slot0;
static cbmc_slot_t s_slot1;
static cbmc_slot_t s_slot2;
static cbmc_slot_t s_slot3;
static cbmc_slot_t s_slot4;
static cbmc_slot_t s_slot5;
static bool s_used[CBMC_MAX_SLOTS];
static uint8_t s_bump;
static uint32_t s_live_allocs;
static int32_t s_fail_after;
static bool s_expect_assert;
static bool s_assert_hit;

void vsf_cbmc_dynarr_assert(bool cond, const char *expr)
{
    (void)expr;
    if (!cond) {
        if (s_expect_assert) {
            s_assert_hit = true;
        } else {
            __CPROVER_assert(cond, "unexpected VSF_ASSERT failure");
        }
    }
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static cbmc_slot_t *__slot_ptr(uint8_t idx)
{
    switch (idx) {
    case 0u: return &s_slot0;
    case 1u: return &s_slot1;
    case 2u: return &s_slot2;
    case 3u: return &s_slot3;
    case 4u: return &s_slot4;
    case 5u: return &s_slot5;
    default: return NULL;
    }
}

static int32_t __slot_idx(void *p)
{
    if (p == &s_slot0) return 0;
    if (p == &s_slot1) return 1;
    if (p == &s_slot2) return 2;
    if (p == &s_slot3) return 3;
    if (p == &s_slot4) return 4;
    if (p == &s_slot5) return 5;
    return -1;
}

static void __reset_pool(void)
{
    s_used[0] = false;
    s_used[1] = false;
    s_used[2] = false;
    s_used[3] = false;
    s_used[4] = false;
    s_used[5] = false;
    s_bump = 0u;
    s_live_allocs = 0u;
    s_fail_after = -1;
    s_expect_assert = false;
    s_assert_hit = false;
}

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    __CPROVER_assert(size <= CBMC_SLOT_BYTES, "alloc fits slot");
    if (s_fail_after >= 0) {
        if (s_fail_after == 0) {
            return NULL;
        }
        s_fail_after--;
    }
    if (s_bump >= CBMC_MAX_SLOTS) {
        return NULL;
    }
    uint8_t idx = s_bump++;
    s_used[idx] = true;
    s_live_allocs++;
    cbmc_slot_t *p = __slot_ptr(idx);
    *p = (cbmc_slot_t){ 0 };
    return p;
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer == NULL) {
        return;
    }
    int32_t idx = __slot_idx(buffer);
    __CPROVER_assert(idx >= 0 && s_used[idx], "free valid non-freed slot");
    s_used[idx] = false;
    s_live_allocs--;
}

static void __check_oom_rollback(void)
{
    __reset_pool();

    vsf_dynarr_t arr = {
        .item_size = sizeof(uint32_t),
        .item_num_per_buf_bitlen = 1u,
        .buf_num_per_table_bitlen = 1u,
    };
    __CPROVER_assert(vsf_dynarr_init(&arr) == VSF_ERR_NONE, "dynarr init succeeds");

    uint8_t init_len = (__nondet_u8() & 1u) ? 2u : 0u;
    if (init_len > 0u) {
        __CPROVER_assert(vsf_dynarr_set_size(&arr, init_len) == VSF_ERR_NONE, "seed grow succeeds");
        *(uint32_t *)vsf_dynarr_get(&arr, 0u) = 0x11110001u;
        *(uint32_t *)vsf_dynarr_get(&arr, 1u) = 0x11110002u;
    }
    uint32_t allocs_before = s_live_allocs;

    uint8_t fail_at = __nondet_u8();
    if (init_len == 0u) {
        __CPROVER_assume(fail_at <= 4u);
    } else {
        __CPROVER_assume(fail_at <= 2u);
    }
    s_fail_after = (int32_t)fail_at;
    s_expect_assert = true;
    s_assert_hit = false;

    vsf_err_t err = vsf_dynarr_set_size(&arr, 6u);
    s_expect_assert = false;

    __CPROVER_assert(err == VSF_ERR_NOT_ENOUGH_RESOURCES, "OOM returns NOT_ENOUGH_RESOURCES");
    __CPROVER_assert(s_assert_hit, "OOM rollback reaches VSF_SERVICE_ASSERT(false)");
    __CPROVER_assert(s_live_allocs == allocs_before, "OOM rollback leaks 0 allocations");
    __CPROVER_assert(vsf_dynarr_get_size(&arr) == init_len, "OOM rollback preserves length");
    if (init_len > 0u) {
        __CPROVER_assert(*(uint32_t *)vsf_dynarr_get(&arr, 0u) == 0x11110001u &&
                         *(uint32_t *)vsf_dynarr_get(&arr, 1u) == 0x11110002u,
                         "OOM rollback preserves existing elements");
        __CPROVER_assert(vsf_dynarr_get(&arr, 2u) == NULL, "out-of-range index remains NULL");
    }

    s_fail_after = -1;
    vsf_dynarr_fini(&arr);
    __CPROVER_assert(s_live_allocs == 0u, "fini frees all remaining allocations");
}

static void __check_shrink_signed_diff(void)
{
    __reset_pool();

    vsf_dynarr_t arr = {
        .item_size = sizeof(uint32_t),
        .item_num_per_buf_bitlen = 1u,
        .buf_num_per_table_bitlen = 1u,
    };
    vsf_dynarr_init(&arr);

    __CPROVER_assert(vsf_dynarr_set_size(&arr, 6u) == VSF_ERR_NONE, "grow to 6 succeeds");
    for (uint32_t i = 0u; i < 6u; i++) {
        uint32_t *p = (uint32_t *)vsf_dynarr_get(&arr, i);
        __CPROVER_assert(p != NULL, "slot valid before shrink");
        *p = 0xA5000000u + i;
    }

    uint8_t new_len = __nondet_u8();
    __CPROVER_assume(new_len <= 6u);
    __CPROVER_assert(vsf_dynarr_set_size(&arr, new_len) == VSF_ERR_NONE, "shrink succeeds");
    __CPROVER_assert(vsf_dynarr_get_size(&arr) == new_len, "shrink updates length");

    for (uint32_t i = 0u; i < new_len; i++) {
        uint32_t *p = (uint32_t *)vsf_dynarr_get(&arr, i);
        __CPROVER_assert(p != NULL && *p == 0xA5000000u + i, "surviving items preserved");
    }
    __CPROVER_assert(vsf_dynarr_get(&arr, new_len) == NULL, "truncated index returns NULL");
    if (new_len == 0u) {
        __CPROVER_assert(s_live_allocs == 0u, "shrink to 0 frees all buffers and tables");
    }

    vsf_dynarr_fini(&arr);
    __CPROVER_assert(s_live_allocs == 0u, "fini after shrink leaks 0 allocations");
}

static void __check_pop_ext_guards(void)
{
    __reset_pool();

    uint8_t bad_item_sz = __nondet_u8();
    __CPROVER_assume(bad_item_sz < 4u);
    uint8_t bad_len = __nondet_u8();
    __CPROVER_assume(bad_len >= 1u && bad_len <= 8u);

    vsf_dynstack_t bad_stack = {
        .item_size = bad_item_sz,
        .sp = 2u,
    };
    uint32_t out[4] = { 0x55555555u, 0x66666666u, 0x77777777u, 0x88888888u };
    __CPROVER_assert(vsf_dynstack_pop_ext(&bad_stack, out, bad_len) == VSF_ERR_FAIL,
                     "pop_ext rejects item_size < 4 without div-by-zero");
    __CPROVER_assert(bad_stack.sp == 2u, "item_size < 4 guard preserves sp");

    vsf_dynstack_t stack = {
        .item_size = 4u,
        .item_num_per_buf_bitlen = 2u,
        .buf_num_per_table_bitlen = 1u,
    };
    vsf_dynstack_init(&stack);

    uint32_t w = 0xDEADBEEFu;
    __CPROVER_assert(vsf_dynstack_push(&stack, &w, 1u) == VSF_ERR_NONE, "push 1 word");
    __CPROVER_assert(stack.sp == 1u, "sp is 1 after push");

    uint8_t pop_bytes = __nondet_u8();
    __CPROVER_assume(pop_bytes <= 12u);
    vsf_err_t err = vsf_dynstack_pop_ext(&stack, out, pop_bytes);
    if (pop_bytes > 4u) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "short stack pop_ext fails");
        __CPROVER_assert(stack.sp == 1u, "short stack pop_ext preserves sp");
        __CPROVER_assert(out[0] == 0x55555555u && out[1] == 0x66666666u,
                         "short stack pop_ext leaves output untouched");
    } else if (pop_bytes > 0u) {
        __CPROVER_assert(err == VSF_ERR_NONE && stack.sp == 0u && out[0] == 0xDEADBEEFu,
                         "valid pop_ext pops pushed word");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE && stack.sp == 1u,
                         "zero-length pop_ext preserves sp");
    }

    vsf_dynstack_fini(&stack);
    __CPROVER_assert(s_live_allocs == 0u, "dynstack fini leaks 0 allocations");
}

int main(void)
{
    __check_oom_rollback();
    __check_shrink_signed_diff();
    __check_pop_ext_guards();
    return 0;
}
