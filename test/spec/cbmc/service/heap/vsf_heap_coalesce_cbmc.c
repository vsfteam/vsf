/* @cbmc-json {"name": "vsf_heap_coalesce", "group": "service", "sources": ["source/service/heap/vsf_heap.c", "source/utilities/template/vsf_list.c"], "flags": ["-std=gnu11"], "unwind": 3, "cfg_dir": "test/spec/cbmc/service/heap/heap_ops_cfg", "lower_plooc": true, "mutants": [{"name": "revert_truncate_coalesce", "file": "source/service/heap/vsf_heap.c", "find": "        vsf_heap_mcb_t *mcb_after = __vsf_heap_mcb_get_next(mcb_next);\n        if (!__vsf_heap_mcb_is_allocated(heap, mcb_after)) {\n            __vsf_heap_mcb_remove_from_freelist(heap, mcb_after);\n            mcb_next->linear.next += mcb_after->linear.next;\n#if VSF_HEAP_CFG_MCB_MAGIC_EN == ENABLED\n            mcb_after->magic = 0;\n#endif\n            mcb_after = __vsf_heap_mcb_get_next(mcb_next);\n        }\n        mcb_after->linear.prev = mcb_next->linear.next;", "replace": "        margin_size = mcb_next->linear.next;\n        mcb = __vsf_heap_mcb_get_next(mcb_next);\n        mcb->linear.prev = margin_size;"}]} */
/* Direct-link CBMC proof: truncate coalesces freed tail with adjacent free block. */

#include "vsf_heap_cbmc_common.h"

int main(void)
{
    _Alignas(64) static uint8_t arena[128] = { 0 };
    vsf_dlist_t lists[2] = { 0 };
    vsf_heap_t heap = {
        .freelist = lists,
        .freelist_num = 2,
        .get_freelist = vsf_heap_get_freelist,
    };
    __vsf_heap_init(&heap);
    __vsf_heap_add_buffer(&heap, arena, sizeof(arena));

    /* 112B usable -> allocate 48B (64B MCB), leaving an adjacent 48B free block. */
    uint8_t *a = (uint8_t *)__vsf_heap_malloc_aligned(&heap, 48u, 16u);
    __CPROVER_assert(a != NULL, "initial block succeeds");

    uint8_t pat_a = __nondet_u8();
    a[0] = pat_a;

    /* Shrink a (48 -> 16): tail (32B > 16B) coalesces with adjacent 48B block into 80B. */
    uint8_t *a_shrunk = (uint8_t *)__vsf_heap_realloc_aligned(&heap, a, 16u, 16u);
    __CPROVER_assert(a_shrunk == a && a_shrunk[0] == pat_a, "shrink keeps block & payload");

    vsf_heap_statistics_t st = { 0 };
    __vsf_heap_statistics(&heap, &st);
    __CPROVER_assert(st.largest_free_block == 80u, "truncate coalesces tail with next free block");
    return 0;
}
