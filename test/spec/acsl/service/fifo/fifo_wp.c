/* @acsl-json {"unit": "service_fifo", "description": "Service fixed-item FIFO init, zero-copy push/pop, and count WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/fifo/fifo_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_fifo_init", "vsf_fifo_push", "vsf_fifo_pop", "vsf_fifo_get_head", "vsf_fifo_get_tail", "__vsf_fifo_get_head", "__vsf_fifo_get_tail", "vsf_fifo_get_number", "vsf_acsl_fifo_aligned8_head_ptr", "vsf_acsl_fifo_aligned8_tail_ptr"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "fifo_push_no_wrap", "file": "source/service/fifo/vsf_fifo.c", "old": "        if (++fifo->head >= fifo->depth) {\n            fifo->head = 0;\n        }", "new": "        ++fifo->head;"}, {"name": "fifo_init_omit_depth_assert", "file": "source/service/fifo/vsf_fifo.c", "old": "    VSF_SERVICE_ASSERT((fifo_depth > 0) &&\n                       ((vsf_fifo_fast_index_t)(vsf_fifo_index_t)fifo_depth == fifo_depth));", "new": "    (void)0;"}, {"name": "fifo_h_drop_mem_offset", "file": "source/service/fifo/vsf_fifo.h", "old": "    uintptr_t slot = vsf_fifo_get_head(fifo, item_size);\n    if ((slot != (uintptr_t)NULL) && ((uintptr_t)nodes != ((uintptr_t)fifo + sizeof(vsf_fifo_t)))) {\n        slot = (uintptr_t)((uint8_t *)nodes + (slot - ((uintptr_t)fifo + sizeof(vsf_fifo_t))));\n    }", "new": "    uintptr_t slot = vsf_fifo_get_head(fifo, item_size);\n    (void)nodes;"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define VSF_ACSL_COUNT_ASSERTS 1
#define vsf_fifo_fast_index_t uint_fast16_t
#include "service/fifo/vsf_fifo.c"

typedef struct vsf_acsl_fifo_aligned8_item_t {
    uint64_t key;
    uint32_t seq;
} vsf_acsl_fifo_aligned8_item_t;

dcl_vsf_fifo(vsf_acsl_aligned8)
def_vsf_fifo(vsf_acsl_aligned8, vsf_acsl_fifo_aligned8_item_t, 4)

_Static_assert(sizeof(vsf_acsl_fifo_aligned8_item_t) == 16,
               "aligned8 item must exceed 4B");
_Static_assert(__alignof__(vsf_acsl_fifo_aligned8_item_t) >= 8,
               "aligned8 item alignment must introduce padding after vsf_fifo_base_t");
_Static_assert(__builtin_offsetof(vsf_fifo(vsf_acsl_aligned8), __mem) > sizeof(vsf_fifo_t),
               "__mem offset must differ from fifo + sizeof(vsf_fifo_t)");

static vsf_fifo(vsf_acsl_aligned8) s_acsl_aligned8_fifo;

/*@ requires vsf_acsl_assert_count <= 240;
    assigns s_acsl_aligned8_fifo, vsf_acsl_assert_count;
    ensures s_acsl_aligned8_fifo.depth == 4 && s_acsl_aligned8_fifo.number == 0;
    ensures vsf_acsl_assert_count == \old(vsf_acsl_assert_count);
*/
uintptr_t vsf_acsl_fifo_aligned8_head_ptr(void)
{
    VSF_FIFO_INIT(&s_acsl_aligned8_fifo);
    return VSF_FIFO_GET_HEAD(&s_acsl_aligned8_fifo);
}

/*@ requires vsf_acsl_assert_count <= 240;
    assigns s_acsl_aligned8_fifo, vsf_acsl_assert_count;
    ensures s_acsl_aligned8_fifo.depth == 4 && s_acsl_aligned8_fifo.number == 1;
    ensures vsf_acsl_assert_count == \old(vsf_acsl_assert_count);
*/
uintptr_t vsf_acsl_fifo_aligned8_tail_ptr(void)
{
    VSF_FIFO_INIT(&s_acsl_aligned8_fifo);
    vsf_fifo_push((vsf_fifo_t *)&s_acsl_aligned8_fifo, (uintptr_t)NULL, sizeof(s_acsl_aligned8_fifo.__mem[0]));
    return VSF_FIFO_GET_TAIL(&s_acsl_aligned8_fifo);
}
