/* @cbmc cfg=core unwind=9 sources=source/service/pool/vsf_pool.c */
/* Direct-link CBMC proof for real VSF service/pool/vsf_pool.c. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "service/pool/vsf_pool.h"

enum {
    VSF_CBMC_POOL_ITEMS = 4,
    VSF_CBMC_ITEM_SIZE = 16,
    VSF_CBMC_STEPS = 7,
};

static uint32_t __init_cb_count = 0u;

static void __on_pool_item_init(void *target, uintptr_t item, uint_fast32_t item_size)
{
    (void)target;
    __CPROVER_assert(item != 0u, "item_init receives non-null item");
    __CPROVER_assert(item_size == VSF_CBMC_ITEM_SIZE, "item_init receives exact item_size");
    __init_cb_count++;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    vsf_pool_t pool;
    _Alignas(8) uint8_t arena[VSF_CBMC_POOL_ITEMS * VSF_CBMC_ITEM_SIZE + 7u] = { 0 };
    uintptr_t arena_lo = (uintptr_t)arena;
    uintptr_t arena_hi = arena_lo + sizeof(arena);

    vsf_pool_init(&pool, VSF_CBMC_ITEM_SIZE, 8u, NULL);
    __CPROVER_assert(vsf_pool_get_count(&pool) == 0u, "fresh pool has 0 free items");
    __CPROVER_assert(vsf_pool_alloc(&pool) == 0u, "alloc on empty pool returns 0");

    /* Reject undersized item_size and undersized buffer_size. */
    bool bad_item = vsf_pool_add_buffer(&pool, arena_lo, sizeof(arena), sizeof(void *) - 1u);
    __CPROVER_assert(!bad_item, "add_buffer rejects item_size < sizeof(node)");
    bool bad_buf = vsf_pool_add_buffer(&pool, arena_lo, VSF_CBMC_ITEM_SIZE - 1u, VSF_CBMC_ITEM_SIZE);
    __CPROVER_assert(!bad_buf, "add_buffer rejects buffer_size < item_size");

    /* Add buffer with trailing 7 unused bytes: must carve exactly VSF_CBMC_POOL_ITEMS items. */
    __init_cb_count = 0u;
    bool ok = vsf_pool_add_buffer_ex(&pool, arena_lo, sizeof(arena), VSF_CBMC_ITEM_SIZE, __on_pool_item_init);
    __CPROVER_assert(ok, "add_buffer_ex succeeds");
    __CPROVER_assert(__init_cb_count == VSF_CBMC_POOL_ITEMS, "item_init called once per carved block");
    __CPROVER_assert(vsf_pool_get_count(&pool) == VSF_CBMC_POOL_ITEMS, "free_cnt equals carved block count");

    uintptr_t held[VSF_CBMC_POOL_ITEMS] = { 0 };
    uint8_t held_cnt = 0u;
    bool hit_exhaust = false;
    bool hit_refill = false;
    bool hit_mid_free = false;

    for (unsigned step = 0u; step < VSF_CBMC_STEPS; step++) {
        uint8_t op = __nondet_u8();
        __CPROVER_assume(op < 2u);

        if (op == 0u) {
            uintptr_t p = vsf_pool_alloc(&pool);
            if (held_cnt == VSF_CBMC_POOL_ITEMS) {
                __CPROVER_assert(p == 0u, "alloc returns 0 when pool exhausted");
                hit_exhaust = true;
            } else {
                __CPROVER_assert(p >= arena_lo && p + VSF_CBMC_ITEM_SIZE <= arena_hi,
                                 "allocated block lies strictly inside arena");
                __CPROVER_assert(((p - arena_lo) % VSF_CBMC_ITEM_SIZE) == 0u,
                                 "allocated block is item-aligned within arena");
                for (uint8_t i = 0u; i < held_cnt; i++) {
                    __CPROVER_assert(held[i] != p, "allocated block does not alias any held block");
                }
                held[held_cnt++] = p;
            }
        } else {
            if (held_cnt > 0u) {
                uint8_t pick = __nondet_u8();
                __CPROVER_assume(pick < held_cnt);
                if (pick > 0u && pick + 1u < held_cnt) {
                    hit_mid_free = true;
                }
                uintptr_t p = held[pick];
                held[pick] = held[--held_cnt];
                vsf_pool_free(&pool, p);
                if (held_cnt == 0u) {
                    hit_refill = true;
                }
            }
        }

        __CPROVER_assert(vsf_pool_get_count(&pool) == (uint_fast16_t)(VSF_CBMC_POOL_ITEMS - held_cnt),
                         "free_cnt + held_cnt == total items");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(bad_item == false);
    __CPROVER_cover(bad_buf == false);
    __CPROVER_cover(hit_exhaust);
    __CPROVER_cover(hit_refill);
    __CPROVER_cover(hit_mid_free);
    __CPROVER_cover(held_cnt == 2u);
#endif
    return 0;
}
