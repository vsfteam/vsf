/* @cbmc-json {"name": "vsf_heap_fallback", "group": "service", "sources": ["source/service/heap/vsf_heap.c", "source/utilities/template/vsf_list.c"], "flags": ["-std=gnu11"], "unwind": 3, "cfg_dir": "test/spec/cbmc/service/heap/heap_ops_cfg", "lower_plooc": true, "mutants": [{"name": "revert_fit_fallback", "file": "source/service/heap/vsf_heap.c", "find": "    for (freelist = freelist_fit; freelist < freelist_fast; freelist++) {\n        if (!vsf_dlist_is_empty(freelist)) {\n            buffer = __vsf_heap_freelist_malloc(heap, freelist, size, alignment);\n            if (buffer != NULL) {\n                __vsf_heap_unprotect(state);\n                return buffer;\n            }\n        }\n    }", "replace": ""}]} */
/* Direct-link CBMC proof: smaller-bucket first-fit fallback avoids false OOM. */

#include "vsf_heap_cbmc_common.h"

int main(void)
{
    _Alignas(64) static uint8_t arena[112] = { 0 };
    vsf_dlist_t lists[3] = { 0 };
    vsf_heap_t heap = {
        .freelist = lists,
        .freelist_num = 3,
        .get_freelist = vsf_heap_get_freelist,
    };
    __vsf_heap_init(&heap);
    /* Block at +48 has 48B total (lists[1]), buffer at +64 (32B aligned), 32B usable. */
    __vsf_heap_add_buffer(&heap, arena + 48, 64u);

    /* Fast bucket (lists[2], 64..127) is empty; must fall back to lists[1] (32..63). */
    void *fallback = __vsf_heap_malloc_aligned(&heap, 16u, 32u);
    __CPROVER_assert(fallback != NULL, "smaller-bucket fallback succeeds");
    __CPROVER_assert(((uintptr_t)fallback & 31u) == 0u, "fallback pointer aligned to 32");
    return 0;
}
