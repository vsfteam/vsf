/* @cbmc-json {"sources": ["source/service/pool/vsf_pool.c"], "flags": ["-DVSF_POOL_CFG_SUPPORT_USER_OBJECT=ENABLED"], "unwind": 9, "cfg": "core", "mutants": [{"name": "revert_target_ptr_init", "file": "source/service/pool/vsf_pool.c", "find": "#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED\n    if (cfg_ptr != NULL) {\n        vsf_this.target_ptr = cfg_ptr->target_ptr;\n    }\n#endif", "replace": ""}, {"name": "revert_item_init_before_push", "file": "source/service/pool/vsf_pool.c", "find": "    do {\n    #if VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT == ENABLED\n    #   if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED\n        if (item_init_fn != NULL) {\n            (*item_init_fn)(vsf_this.target_ptr, (uintptr_t)node_ptr, item_size);\n        }\n    #   else\n        if (item_init_fn != NULL) {\n            (*item_init_fn)((uintptr_t)NULL, (uintptr_t)node_ptr, item_size);\n        }\n    #   endif\n    #endif\n        __vsf_pool_add_item((vsf_pool_t *)this_ptr, (uintptr_t)node_ptr);", "replace": "    do {\n        __vsf_pool_add_item((vsf_pool_t *)this_ptr, (uintptr_t)node_ptr);\n    #if VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT == ENABLED\n    #   if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED\n        if (item_init_fn != NULL) {\n            (*item_init_fn)(vsf_this.target_ptr, (uintptr_t)node_ptr, item_size);\n        }\n    #   else\n        if (item_init_fn != NULL) {\n            (*item_init_fn)((uintptr_t)NULL, (uintptr_t)node_ptr, item_size);\n        }\n    #   endif\n    #endif"}, {"name": "revert_u16_cap_guard", "file": "source/service/pool/vsf_pool.c", "find": "    item_cnt = buffer_size / item_size;\n    orig = VSF_POOL_LOCK();\n        can_add =   (item_cnt <= UINT16_MAX)\n                &&  (((uint32_t)vsf_this.free_cnt + (uint32_t)vsf_this.used_cnt) <= (UINT16_MAX - item_cnt));\n    VSF_POOL_UNLOCK();\n    if (!can_add) {\n        return false;\n    }", "replace": ""}, {"name": "u16_free_only_cap_guard", "file": "source/service/pool/vsf_pool.c", "find": "                &&  (((uint32_t)vsf_this.free_cnt + (uint32_t)vsf_this.used_cnt) <= (UINT16_MAX - item_cnt));", "replace": "                &&  ((uint32_t)vsf_this.free_cnt <= (UINT16_MAX - item_cnt));"}]} */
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
static uintptr_t __expected_cb_target = 0u;

static void __on_pool_item_init(uintptr_t target, uintptr_t item, uint_fast32_t item_size)
{
    __CPROVER_assert(target == __expected_cb_target, "item_init receives pool target_ptr");
    __CPROVER_assert(item != 0u, "item_init receives non-null item");
    __CPROVER_assert(item_size == VSF_CBMC_ITEM_SIZE, "item_init receives exact item_size");
    /* Write across item bytes including node.next; must run before linking on free_list. */
    uint8_t *bytes = (uint8_t *)item;
    for (uint32_t i = 0u; i < sizeof(void *); i++) {
        bytes[i] = 0xA5u;
    }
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
    vsf_pool_t pool_cfg;
    _Alignas(8) uint8_t arena[VSF_CBMC_POOL_ITEMS * VSF_CBMC_ITEM_SIZE + 7u] = { 0 };
    uintptr_t arena_lo = (uintptr_t)arena;
    uintptr_t arena_hi = arena_lo + sizeof(arena);

    vsf_pool_init(&pool, VSF_CBMC_ITEM_SIZE, 8u, NULL);
    __CPROVER_assert(vsf_pool_get_count(&pool) == 0u, "fresh pool has 0 free items");
    __CPROVER_assert(vsf_pool_alloc(&pool) == 0u, "alloc on empty pool returns 0");
#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
    __CPROVER_assert(vsf_pool_get_tag(&pool) == 0u, "null cfg_ptr initializes target_ptr to 0");

    vsf_pool_cfg_t cfg = {
        .pool_name_str = NULL,
        .target_ptr = (uintptr_t)0x1234u,
        .region_ptr = NULL,
        .item_init_fn = NULL,
    };
    vsf_pool_init(&pool_cfg, VSF_CBMC_ITEM_SIZE, 8u, &cfg);
    __CPROVER_assert(vsf_pool_get_tag(&pool_cfg) == (uintptr_t)0x1234u,
                     "vsf_pool_init preserves cfg_ptr->target_ptr");
    __expected_cb_target = (uintptr_t)0x1234u;
    __init_cb_count = 0u;
    bool cfg_ok = vsf_pool_add_buffer_ex(&pool_cfg, arena_lo, VSF_CBMC_ITEM_SIZE,
                                         VSF_CBMC_ITEM_SIZE, __on_pool_item_init);
    __CPROVER_assert(cfg_ok && (__init_cb_count == 1u), "cfg pool item_init uses target_ptr");
    uintptr_t cfg_item = vsf_pool_alloc(&pool_cfg);
    __CPROVER_assert(cfg_item == arena_lo, "cfg pool free_list link survives item_init");
    __expected_cb_target = 0u;
#endif

    /* Reject undersized item_size, undersized buffer_size, and u16 item_cnt overflow. */
    bool bad_item = vsf_pool_add_buffer(&pool, arena_lo, sizeof(arena), sizeof(void *) - 1u);
    __CPROVER_assert(!bad_item, "add_buffer rejects item_size < sizeof(node)");
    bool bad_buf = vsf_pool_add_buffer(&pool, arena_lo, VSF_CBMC_ITEM_SIZE - 1u, VSF_CBMC_ITEM_SIZE);
    __CPROVER_assert(!bad_buf, "add_buffer rejects buffer_size < item_size");
    bool bad_u16_cnt = vsf_pool_add_buffer(
        &pool, arena_lo, ((uint32_t)UINT16_MAX + 1u) * VSF_CBMC_ITEM_SIZE, VSF_CBMC_ITEM_SIZE);
    __CPROVER_assert(!bad_u16_cnt, "add_buffer rejects item_cnt > UINT16_MAX");

    /* Add buffer with trailing 7 unused bytes: must carve exactly VSF_CBMC_POOL_ITEMS items. */
    __init_cb_count = 0u;
    bool ok = vsf_pool_add_buffer_ex(&pool, arena_lo, sizeof(arena), VSF_CBMC_ITEM_SIZE, __on_pool_item_init);
    __CPROVER_assert(ok, "add_buffer_ex succeeds");
    __CPROVER_assert(__init_cb_count == VSF_CBMC_POOL_ITEMS, "item_init called once per carved block");
    __CPROVER_assert(vsf_pool_get_count(&pool) == VSF_CBMC_POOL_ITEMS, "free_cnt equals carved block count");

    /* Near-UINT16_MAX rejection with free_cnt > 0. */
    bool bad_sum_free = vsf_pool_add_buffer(
        &pool, arena_lo, ((uint32_t)UINT16_MAX - 2u) * VSF_CBMC_ITEM_SIZE, VSF_CBMC_ITEM_SIZE);
    __CPROVER_assert(!bad_sum_free, "add_buffer rejects free_cnt + item_cnt > UINT16_MAX");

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

    /* Drain remaining free items so free_cnt == 0 and used_cnt > 0; must still include used_cnt in u16 cap check. */
    while (vsf_pool_alloc(&pool) != 0u) {
    }
    bool bad_sum_used = vsf_pool_add_buffer(
        &pool, arena_lo, ((uint32_t)UINT16_MAX - 2u) * VSF_CBMC_ITEM_SIZE, VSF_CBMC_ITEM_SIZE);
    __CPROVER_assert(!bad_sum_used, "add_buffer rejects free_cnt + used_cnt + item_cnt > UINT16_MAX");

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
