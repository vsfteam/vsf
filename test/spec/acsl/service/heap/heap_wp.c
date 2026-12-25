/* @acsl-json {"unit": "service_heap", "description": "Service heap freelist indexing, overflow guard, and smaller-bucket fallback WP/RTE + revert mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_HEAP=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/heap/heap_contracts.acsl,test/spec/acsl/service/heap/heap_calls.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_heap_get_freelist", "__vsf_heap_malloc_aligned"], "provers": "qed,alt-ergo,z3", "timeout": 20, "mutants": [{"name": "revert_overflow_check", "file": "source/service/heap/vsf_heap.c", "old": "    uint_fast32_t max_alloc = ~(uint_fast32_t)0 - sizeof(vsf_heap_mcb_t) - VSF_HEAP_CFG_MCB_ALIGN - 3;\n    if ((size > max_alloc) || (alignment > (max_alloc - size))) {\n        vsf_trace_error(\"fail to allocate %u bytes with %u alignment\" VSF_TRACE_CFG_LINEEND,\n                        (unsigned)size, (unsigned)alignment);\n        return NULL;\n    }", "new": ""}, {"name": "revert_fit_fallback", "file": "source/service/heap/vsf_heap.c", "old": "    for (freelist = freelist_fit; freelist < freelist_fast; freelist++) {\n        if (!vsf_dlist_is_empty(freelist)) {\n            buffer = __vsf_heap_freelist_malloc(heap, freelist, size, alignment);\n            if (buffer != NULL) {\n                __vsf_heap_unprotect(state);\n                return buffer;\n            }\n        }\n    }", "new": "    for (freelist = freelist_fit; freelist < freelist_fit; freelist++) {\n        if (!vsf_dlist_is_empty(freelist)) {\n            buffer = __vsf_heap_freelist_malloc(heap, freelist, size, alignment);\n            if (buffer != NULL) {\n                __vsf_heap_unprotect(state);\n                return buffer;\n            }\n        }\n    }"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_HEAP_CLASS_IMPLEMENT

#include "service/heap/vsf_heap.h"

/*@
  assigns \nothing;
  ensures value == 0 ==> \result == -1;
  ensures value > 0 ==> 0 <= \result <= 31;
  ensures value < 32 ==> \result < 5;
  ensures value < 64 ==> \result < 6;
  ensures 65 <= value < 128 ==> \result == 6;
  ensures 128 <= value < 0x80000000u ==> 7 <= \result <= 30;
  ensures value >= 128 ==> \result >= 7;
*/
extern int_fast8_t vsf_msb32(uint_fast32_t value);

/*@
  requires \valid(this_ptr);
  requires \valid(node);
  requires \separated(this_ptr, node);
  assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
*/
extern void __vsf_dlist_add_to_head_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@
  requires \valid(this_ptr);
  requires \valid(node);
  requires \separated(this_ptr, node);
  assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
*/
extern void __vsf_dlist_add_to_tail_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@
  requires \valid(this_ptr);
  requires \valid(node);
  requires \separated(this_ptr, node);
  assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@
  requires \valid_read(this_ptr);
  requires \valid_read(node);
  assigns \nothing;
*/
extern bool __vsf_dlist_is_in_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

unsigned int vsf_acsl_freelist_calls;
vsf_dlist_t *vsf_acsl_min_freelist;
void *vsf_acsl_alloc_ret;
unsigned int vsf_acsl_free_calls;
unsigned int vsf_acsl_truncate_coalesced;

/*@ lemma acsl_mask_le:
      \forall uint_fast32_t x;
        ((x & 0xFFFFFFFFFFFFFFFCu) <= x) &&
        ((x & 0xFFFFFFFFFFFFFFF8u) <= x) &&
        (x <= 1024u ==> x <= (((uint_fast32_t)(x + 3u)) & 0xFFFFFFFFFFFFFFFCu));
*/
/*@ lemma acsl_lsl_ge_128:
      \forall integer m; 7 <= m <= 30 ==>
        ((uint_fast32_t)1 << m) >= 64u && (((uint_fast32_t)1 << m) << 1) >= 128u;
*/

#include "service/heap/vsf_heap.c"
