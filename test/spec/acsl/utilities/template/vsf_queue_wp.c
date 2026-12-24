/* @acsl-json {"unit": "utilities_queue", "description": "Ring buffer index arithmetic, wrap-around, and peek WP/RTE + wrap mutants", "mode": "wp", "cpp_args": ["-Isource/utilities/template"], "wp_args": ["-ulevel", "1", "-instantiate", "-instantiate-fct", "__vsf_rng_buf_init_ex", "-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/utilities/template/vsf_queue_proof.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["__vsf_rng_buf_init_ex", "__vsf_rng_buf_send_one", "__vsf_rng_buf_get_one", "__vsf_rng_buf_item_count", "__vsf_rng_buf_send_multiple", "__vsf_rng_buf_get_multiple", "__vsf_rng_buf_peek_one", "__vsf_rng_buf_reset_peek", "__vsf_rng_buf_get_all_peeked", "__vsf_rng_buf_item_count_peekable", "__vsf_rng_buf_peek_multiple"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "rng_buf_wrong_tail_wrap", "file": "source/utilities/template/vsf_queue.c", "old": "        if (vsf_this.tail >= vsf_this.buffer_item_cnt) {\n            vsf_this.tail = 0;\n        }\n    } while(0);", "new": "        if (vsf_this.tail > vsf_this.buffer_item_cnt) {\n            vsf_this.tail = 0;\n        }\n    } while(0);"}, {"name": "rng_buf_peek_omit_length_sub", "file": "source/utilities/template/vsf_queue.c", "old": "    vsf_this.head = vsf_this.peek;\n    vsf_this.length -= vsf_this.peek_cnt;", "new": "    vsf_this.head = vsf_this.peek;"}]} */
#define __OOC_CPP__
#define __VSF_QUEUE_CLASS_IMPLEMENT
#include "utilities/vsf_utilities_cfg.h"
#include "utilities/compiler/compiler.h"
#include "utilities/template/vsf_queue.h"

typedef vsf_rng_buf_t __vsf_rng_buf_t;

#undef class_internal
#define class_internal(__src, __des, __type)                                    \
    class(__type) *(__des) = (class(__type) *)(__src)

#include "utilities/template/vsf_queue.c"
