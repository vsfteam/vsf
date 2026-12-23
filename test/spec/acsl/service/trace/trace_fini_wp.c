/* @acsl-json {"unit": "service_trace_fini", "description": "Service trace output lock-protected null check and trace_fini clear-before-disconnect WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1", "-DVSF_USE_TRACE=ENABLED", "-DVSF_USE_SIMPLE_STREAM=ENABLED", "-DVSF_USE_SIMPLE_SPRINTF=DISABLED", "-DVSF_TRACE_CFG_BUFSIZE=64", "-DVSF_TRACE_CFG_COLOR_EN=DISABLED", "-DVSF_TRACE_CFG_PROTECT_LEVEL=test_custom"], "wp_args": ["-acsl-import", "test/spec/acsl/service/trace/trace_fini_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_trace_output", "vsf_trace_fini"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "trace_null_check_outside_protect", "file": "source/service/trace/vsf_trace.c", "old": "    vsf_protect_t origlevel = vsf_trace_protect();\n        if (__vsf_trace.stream != NULL) {\n            ret = vsf_stream_write(__vsf_trace.stream, (uint8_t *)buff, size);\n        }\n    vsf_trace_unprotect(origlevel);", "new": "    if (__vsf_trace.stream != NULL) {\n        vsf_protect_t origlevel = vsf_trace_protect();\n            ret = vsf_stream_write(__vsf_trace.stream, (uint8_t *)buff, size);\n        vsf_trace_unprotect(origlevel);\n    }"}, {"name": "trace_fini_disconnect_before_clear", "file": "source/service/trace/vsf_trace.c", "old": "    vsf_protect_t origlevel = vsf_trace_protect();\n        vsf_stream_t *stream = __vsf_trace.stream;\n        __vsf_trace.stream = NULL;\n    vsf_trace_unprotect(origlevel);\n    if (stream != NULL) {\n        vsf_stream_disconnect_tx(stream);\n    }", "new": "    if (__vsf_trace.stream) {\n        vsf_stream_disconnect_tx(__vsf_trace.stream);\n    }\n    __vsf_trace.stream = NULL;"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

extern uint32_t vsf_protect_test_custom(void);
extern void vsf_unprotect_test_custom(uint32_t orig);

int acsl_protect_depth = 0;

#include "service/trace/vsf_trace.c"
