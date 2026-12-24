/* @acsl-json {"unit": "service_dynarr_dynstack", "description": "Service dynarr OOM rollback length preservation and dynstack pop_ext div0/short-stack guards WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1", "-DVSF_ACSL_COUNT_ASSERTS=1", "-DVSF_USE_HEAP=ENABLED", "-DVSF_USE_DYNARR=ENABLED", "-DVSF_USE_DYNSTACK=ENABLED", "-DVSF_ARCH_HEAP_HAS_STATISTICS=DISABLED"], "wp_args": ["-acsl-import", "test/spec/acsl/service/dynarr/dynarr_dynstack_contracts.acsl,test/spec/acsl/service/dynarr/dynarr_dynstack_loops.acsl", "-wp-rte", "-wp-split", "-wp-model", "Typed+cast"], "functions": ["vsf_dynarr_get_size", "vsf_dynarr_set_size", "vsf_dynstack_pop_ext"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "dynarr_early_publish_length", "file": "source/service/dynarr/vsf_dynarr.c", "old": "    } else /* if (buf_num_diff < 0) *\u002f {\n        buf_idx = (int_fast16_t)buf_num - 1;\n    }\n", "new": "    } else /* if (buf_num_diff < 0) *\u002f {\n        buf_idx = (int_fast16_t)buf_num - 1;\n    }\n    dynarr->length = buf_num_orig * item_num_per_buf;\n"}, {"name": "dynstack_pop_ext_omit_guards", "file": "source/service/dynstack/vsf_dynstack.c", "old": "        if (0 == item_size) {\n            return VSF_ERR_FAIL;\n        }\n        item_num = (num - 1) / item_size + 1;\n        if (stack->sp < item_num) {\n            return VSF_ERR_FAIL;\n        }\n", "new": ""}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_DYNARR_CLASS_IMPLEMENT
#define __VSF_DYNSTACK_CLASS_IMPLEMENT
#include "service/dynarr/vsf_dynarr.h"
#include "service/dynstack/vsf_dynstack.h"

/* Eliminate PLOOC strict-mode dummy for-loop wrapper (`for (...; NULL != _; _ = NULL)`)
 * so WP does not havoc local state at every `class_internal(...)` header. */
#undef __with_class
#define __with_class(__type, __src, ...)                                        \
    {                                                                           \
        class(__type) *_ = (class(__type) *)(__src);                            \
        PLOOC_UNUSED_PARAM(_);                                                  \
        __VA_ARGS__;                                                            \
    }

bool acsl_heap_oom;
uint32_t acsl_dynstack_word;

typedef struct acsl_dynarr_table_mem_t {
    vsf_slist_node_t table_node;
    void *buffer[2];
} acsl_dynarr_table_mem_t;

acsl_dynarr_table_mem_t acsl_dynarr_tbl_mem;

#include "service/dynarr/vsf_dynarr.c"
#include "service/dynstack/vsf_dynstack.c"
