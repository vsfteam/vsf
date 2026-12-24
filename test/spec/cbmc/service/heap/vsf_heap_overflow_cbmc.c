/* @cbmc-json {"name": "vsf_heap_overflow", "group": "service", "sources": ["source/service/heap/vsf_heap.c", "source/utilities/template/vsf_list.c"], "flags": ["-std=gnu11"], "unwind": 3, "cfg_dir": "test/spec/cbmc/service/heap/heap_ops_cfg", "lower_plooc": true, "mutants": [{"name": "revert_overflow_check", "file": "source/service/heap/vsf_heap.c", "find": "    uint_fast32_t max_alloc = ~(uint_fast32_t)0 - sizeof(vsf_heap_mcb_t) - VSF_HEAP_CFG_MCB_ALIGN - 3;\n    if ((size > max_alloc) || (alignment > (max_alloc - size))) {\n        vsf_trace_error(\"fail to allocate %u bytes with %u alignment\" VSF_TRACE_CFG_LINEEND,\n                        (unsigned)size, (unsigned)alignment);\n        return NULL;\n    }", "replace": ""}]} */
/* Direct-link CBMC proof: integer-overflow & alignment-wrap allocation rejection. */

#include "vsf_heap_cbmc_common.h"

int main(void)
{
    _Alignas(64) static uint8_t arena[64] = { 0 };
    vsf_dlist_t lists[2] = { 0 };
    vsf_heap_t heap = {
        .freelist = lists,
        .freelist_num = 2,
        .get_freelist = vsf_heap_get_freelist,
    };
    __vsf_heap_init(&heap);
    __vsf_heap_add_buffer(&heap, arena, sizeof(arena));

    uint_fast32_t max_u = ~(uint_fast32_t)0;
    /* Without overflow check, max_u + 3 wraps size to 0 and returns non-NULL. */
    __CPROVER_assert(__vsf_heap_malloc_aligned(&heap, max_u, 16u) == NULL,
                     "SIZE_MAX malloc_aligned must return NULL");
    return 0;
}
