/* @acsl-json {"unit": "service_pbuf", "description": "Service pbuf short inline init, rw offset/length bounds, and refcount guard WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1", "-DVSF_ACSL_COUNT_ASSERTS=1", "-Isource/service/pbuf"], "wp_args": ["-ulevel", "1", "-acsl-import", "test/spec/acsl/service/pbuf/vsf_pbuf_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_pbuf_init", "vsf_pbuf_buffer_get", "vsf_pbuf_buffer_write", "vsf_pbuf_buffer_read", "vsf_pbuf_ref_increase"], "provers": "qed,alt-ergo,z3", "timeout": 5, "mutants": [{"name": "pbuf_short_inline_ret_nonnull", "file": "source/service/pbuf/vsf_pbuf.c", "old": "        if (    (pcfg->u24_block_size < sizeof(this)) \n            &&  (NULL == pcfg->buffer_ptr)) {\n            pbuf = NULL;\n            break;\n        }", "new": "        if (    (pcfg->u24_block_size < sizeof(this)) \n            &&  (NULL == pcfg->buffer_ptr)) {\n            break;\n        }"}, {"name": "pbuf_write_skip_offset_guard", "file": "source/service/pbuf/vsf_pbuf.c", "old": "        if (    (s32_size <= 0)\n            ||  this.is_no_write\n            ||  (offsite >= this.u24_block_size)) {\n            break;\n        }", "new": "        if (    (s32_size <= 0)\n            ||  this.is_no_write) {\n            break;\n        }"}, {"name": "pbuf_read_skip_offset_guard", "file": "source/service/pbuf/vsf_pbuf.c", "old": "        if (    (s32_size <= 0)\n            ||  this.is_no_read\n            ||  (u32_offset >= this.u24_block_size)) {\n            break;\n        }", "new": "        if (    (s32_size <= 0)\n            ||  this.is_no_read) {\n            break;\n        }"}, {"name": "pbuf_ref_wrong_cap_32", "file": "source/service/pbuf/vsf_pbuf.c", "old": "    VSF_SERVICE_ASSERT(this.tFeature.u5REFCount < 31u);", "new": "    VSF_SERVICE_ASSERT(this.tFeature.u5REFCount < 32u);"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_PBUF_CLASS_IMPLEMENT
#include "service/pbuf/vsf_pbuf.h"

/* Eliminate PLOOC strict-mode dummy for-loop wrapper (`for (...; NULL != _; _ = NULL)`)
 * so WP does not havoc local state at every `class_internal(...)` header. */
#undef __with_class
#define __with_class(__type, __src, ...)                                        \
    {                                                                           \
        class(__type) *_ = (class(__type) *)(__src);                            \
        PLOOC_UNUSED_PARAM(_);                                                  \
        __VA_ARGS__;                                                            \
    }

#include "service/pbuf/vsf_pbuf.c"
