/* @acsl-json {"units": [{"unit": "service_pool", "description": "Service memory pool init, count, tag, and region WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/pool/pool_contracts.acsl", "-instantiate", "-instantiate-fct", "vsf_pool_init", "-wp-rte", "-wp-model", "Bytes"], "functions": ["vsf_pool_init", "vsf_pool_get_count", "vsf_pool_get_tag", "vsf_pool_set_tag", "vsf_pool_get_region"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "pool_init_omit_target_ptr", "file": "source/service/pool/vsf_pool.c", "old": "#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED\n    if (NULL != cfg_ptr) {\n        vsf_this.target_ptr = cfg_ptr->target_ptr;\n    }\n#endif", "new": ""}]}, {"unit": "service_pool_ops", "description": "Service memory pool alloc/free count and free_list WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/pool/pool_ops_contracts.acsl", "-wp-rte", "-wp-split", "-wp-model", "Typed+cast"], "functions": ["__vsf_pool_add_item", "vsf_pool_alloc", "vsf_pool_free"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "pool_alloc_skip_used_cnt_without_stat", "file": "source/service/pool/vsf_pool.c", "old": "            vsf_this.free_cnt--;\n            vsf_this.used_cnt++;", "new": "            vsf_this.free_cnt--;"}]}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_POOL_CLASS_IMPLEMENT
#include "service/pool/vsf_pool.h"

/* Eliminate PLOOC strict-mode dummy for-loop wrapper (`for (...; NULL != _; _ = NULL)`)
 * so WP does not havoc local state at every `class_internal(...)` header. */
#undef __with_class
#define __with_class(__type, __src, ...)                                        \
    {                                                                           \
        class(__type) *_ = (class(__type) *)(__src);                            \
        PLOOC_UNUSED_PARAM(_);                                                  \
        __VA_ARGS__;                                                            \
    }

#include "service/pool/vsf_pool.c"
