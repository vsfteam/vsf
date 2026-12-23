/* @acsl-json {"unit": "service_stream_writer", "description": "Service stream writer write_byte boolean return WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1", "-DVSF_USE_STREAM=ENABLED", "-DVSF_USE_PBUF=ENABLED", "-DVSF_PBUF_CFG_INDIRECT_RW_SUPPORT=DISABLED", "-DVSF_PBUF_CFG_SUPPORT_REF_COUNTING=DISABLED", "-DVSF_STREAM_CFG_GENERAL_PBUF_POOL=DISABLED", "-DVSF_STREAM_CFG_SUPPORT_OPEN_CLOSE=ENABLED", "-DVSF_STREAM_CFG_SUPPORT_RESOURCE_LIMITATION=DISABLED", "-DVSF_USE_SIMPLE_SPRINTF=DISABLED", "-Isource/service", "-Isource/service/stream"], "wp_args": ["-ulevel", "1", "-acsl-import", "test/spec/acsl/service/stream/stream_writer_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_stream_writer_send_current_pbuf", "vsf_stream_writer_write", "vsf_stream_writer_write_byte"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "stream_writer_write_byte_neg1_true", "file": "source/service/stream/vsf_stream_writer.c", "old": "    return vsf_stream_writer_write(obj_ptr, (uint8_t *)&chByte, 1) == 1;", "new": "    return vsf_stream_writer_write(obj_ptr, (uint8_t *)&chByte, 1);"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_STREAM_WRITER_CLASS_IMPLEMENT
#include "service/stream/vsf_stream_writer.h"

/* Eliminate PLOOC strict-mode dummy for-loop wrapper (`for (...; NULL != _; _ = NULL)`)
 * so WP does not havoc local state at every `class_internal(...)` header. */
#undef __with_class
#define __with_class(__type, __src, ...)                                        \
    {                                                                           \
        class(__type) *_ = (class(__type) *)(__src);                            \
        PLOOC_UNUSED_PARAM(_);                                                  \
        __VA_ARGS__;                                                            \
    }

bool acsl_pbuf_avail;
bool acsl_pbuf_no_write;
vsf_pbuf_t acsl_pbuf;

#include "service/stream/vsf_stream_writer.c"
