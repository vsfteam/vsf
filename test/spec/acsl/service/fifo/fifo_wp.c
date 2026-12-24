/* @acsl-json {"unit": "service_fifo", "description": "Service fixed-item FIFO init, zero-copy push/pop, and count WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/fifo/fifo_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_fifo_init", "vsf_fifo_push", "vsf_fifo_pop", "vsf_fifo_get_number"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "fifo_push_no_wrap", "file": "source/service/fifo/vsf_fifo.c", "old": "        if (++fifo->head >= fifo->depth) {\n            fifo->head = 0;\n        }", "new": "        ++fifo->head;"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#include "service/fifo/vsf_fifo.c"
