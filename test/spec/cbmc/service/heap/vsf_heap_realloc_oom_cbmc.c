/* @cbmc-json {"name": "vsf_heap_realloc_oom", "group": "service", "sources": ["source/service/heap/vsf_heap.c", "source/utilities/template/vsf_list.c"], "flags": ["-std=gnu11"], "unwind": 3, "cfg_dir": "test/spec/cbmc/service/heap/heap_ops_cfg", "lower_plooc": true, "mutants": [{"name": "revert_realloc_oom_free", "file": "source/service/heap/vsf_heap.c", "find": "            void *new_buffer = __vsf_heap_malloc_aligned(heap, size, alignment);\n            if (new_buffer != NULL) {\n                memcpy(new_buffer, buffer, vsf_min(memory_size, size));\n                __vsf_heap_mcb_free(heap, mcb);\n            }\n            return new_buffer;", "replace": "            void *new_buffer = __vsf_heap_malloc_aligned(heap, size, alignment);\n            if (new_buffer != NULL) {\n                memcpy(new_buffer, buffer, vsf_min(memory_size, size));\n            }\n            __vsf_heap_mcb_free(heap, mcb);\n            return new_buffer;"}]} */
/* Direct-link CBMC proof: realloc OOM rollback preserves original block & payload. */

#include "vsf_heap_cbmc_common.h"

int main(void)
{
    _Alignas(64) static uint8_t arena[96] = { 0 };
    vsf_dlist_t lists[2] = { 0 };
    vsf_heap_t heap = {
        .freelist = lists,
        .freelist_num = 2,
        .get_freelist = vsf_heap_get_freelist,
    };
    __vsf_heap_init(&heap);
    __vsf_heap_add_buffer(&heap, arena, sizeof(arena));

    uint8_t *a = (uint8_t *)__vsf_heap_malloc_aligned(&heap, 64u, 16u);
    __CPROVER_assert(a != NULL, "initial block fills 80B usable arena");

    uint8_t pat_a = __nondet_u8();
    a[0] = pat_a;

    vsf_heap_statistics_t before = { 0 };
    __vsf_heap_statistics(&heap, &before);

    void *oom = __vsf_heap_realloc_aligned(&heap, a, 200u, 16u);
    __CPROVER_assert(oom == NULL, "impossible realloc returns NULL");

    vsf_heap_statistics_t after = { 0 };
    __vsf_heap_statistics(&heap, &after);
    __CPROVER_assert(after.used_size == before.used_size, "OOM realloc preserves used_size");
    __CPROVER_assert(!__vsf_heap_is_free(&heap, a), "OOM realloc keeps original block allocated");
    __CPROVER_assert(a[0] == pat_a, "OOM realloc preserves payload");
    return 0;
}
