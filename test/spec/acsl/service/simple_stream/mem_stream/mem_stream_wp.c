/* @acsl-json {"units": [{"unit": "service_mem_stream", "description": "Service memory stream bounds, wrap, alignment, and reset WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/simple_stream/mem_stream/mem_stream_axioms.acsl,test/spec/acsl/service/simple_stream/mem_stream/mem_stream_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_mem_stream_init", "__vsf_mem_stream_get_buff_length", "__vsf_mem_stream_get_data_length", "__vsf_mem_stream_get_avail_length", "__vsf_mem_stream_get_wbuf", "__vsf_mem_stream_get_rbuf", "__vsf_mem_stream_write", "__vsf_mem_stream_read"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "mem_stream_omit_empty_reset", "file": "source/service/simple_stream/mem_stream/vsf_mem_stream.c", "old": "        } else {\n            mem_stream->rpos = mem_stream->wpos = 0;\n        }", "new": "        } else {\n            mem_stream->rpos = (mem_stream->rpos + rsize) % mem_stream->use_as__vsf_mem_t.size;\n        }"}]}, {"unit": "service_mem_stream_race", "description": "Service memory stream concurrent preemption-window read/get_wbuf WP/RTE + dual race mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1", "-DVSF_ACSL_MEM_STREAM_RACE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/simple_stream/mem_stream/mem_stream_axioms.acsl,test/spec/acsl/service/simple_stream/mem_stream/mem_stream_race_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_mem_stream_get_wbuf", "__vsf_mem_stream_read"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "mem_stream_omit_empty_reset", "file": "source/service/simple_stream/mem_stream/vsf_mem_stream.c", "old": "        } else {\n            mem_stream->rpos = mem_stream->wpos = 0;\n        }", "new": "        } else {\n            mem_stream->rpos = (mem_stream->rpos + rsize) % mem_stream->use_as__vsf_mem_t.size;\n        }"}, {"name": "mem_stream_read_stale_snapshot_reset", "file": "source/service/simple_stream/mem_stream/vsf_mem_stream.c", "old": "        if ((mem_stream->data_size > 0) || mem_stream->is_writing) {", "new": "        if ((size < data_len) || mem_stream->is_writing) {"}, {"name": "mem_stream_get_wbuf_nonatomic_is_writing", "file": "source/service/simple_stream/mem_stream/vsf_mem_stream.c", "old": "    uint_fast32_t avail_len, wlen;\n    uint8_t *p;\n\n    vsf_protect_t orig = __vsf_mem_stream_protect();\n        avail_len = (mem_stream->wpos & mem_stream->align) ? 0 :\n            mem_stream->use_as__vsf_mem_t.size - mem_stream->data_size;\n        wlen = mem_stream->use_as__vsf_mem_t.size - mem_stream->wpos;\n        p = (avail_len > 0) ? mem_stream->use_as__vsf_mem_t.buffer + mem_stream->wpos : NULL;\n        if (ptr != NULL) {\n            mem_stream->is_writing = true;\n        }\n    __vsf_mem_stream_unprotect(orig);\n\n    if (ptr != NULL) {\n        *ptr = p;\n    }", "new": "    uint_fast32_t avail_len = __vsf_mem_stream_get_avail_length(stream);\n    uint_fast32_t wlen = mem_stream->use_as__vsf_mem_t.size - mem_stream->wpos;\n    uint8_t *p = (avail_len > 0) ?\n            mem_stream->use_as__vsf_mem_t.buffer + mem_stream->wpos : NULL;\n\n    if (ptr != NULL) {\n        *ptr = p;\n        mem_stream->is_writing = true;\n    }"}]}]} */
#ifdef VSF_ACSL_MEM_STREAM_RACE

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_MEM_STREAM_CLASS_IMPLEMENT
#include "service/simple_stream/vsf_simple_stream.h"
#include "kernel/vsf_kernel.h"

extern const int vsf_acsl_role;

/*@ assigns \nothing;
*/
extern vsf_protect_t __vsf_acsl_protect_seq(void);

/*@ assigns \nothing;
*/
extern void __vsf_acsl_unprotect_seq(vsf_protect_t orig);

/*@ requires \valid(ms);
    requires 0 < ms->use_as__vsf_mem_t.size <= 0x7FFFFFFF;
    requires ms->data_size <= ms->use_as__vsf_mem_t.size;
    requires ms->rpos < ms->use_as__vsf_mem_t.size;
    requires ms->wpos < ms->use_as__vsf_mem_t.size;
    assigns ms->data_size, ms->wpos;
    ensures \old(ms->data_size) <= ms->data_size <= ms->use_as__vsf_mem_t.size;
    ensures ms->wpos < ms->use_as__vsf_mem_t.size;
*/
extern vsf_protect_t __vsf_acsl_protect_reader(vsf_mem_stream_t *ms);

/*@ requires \valid(ms);
    requires 0 < ms->use_as__vsf_mem_t.size <= 0x7FFFFFFF;
    requires ms->data_size <= ms->use_as__vsf_mem_t.size;
    requires ms->rpos < ms->use_as__vsf_mem_t.size;
    requires ms->wpos < ms->use_as__vsf_mem_t.size;
    assigns ms->data_size, ms->rpos, ms->wpos;
    ensures 0 <= ms->data_size <= \old(ms->data_size);
    ensures ms->rpos < ms->use_as__vsf_mem_t.size;
    ensures ms->wpos < ms->use_as__vsf_mem_t.size;
    ensures (ms->data_size == 0 && !ms->is_writing) ==> (ms->rpos == 0 && ms->wpos == 0);
    ensures (ms->data_size > 0 || ms->is_writing) ==> ms->wpos == \old(ms->wpos);
*/
extern vsf_protect_t __vsf_acsl_protect_wbuf(vsf_mem_stream_t *ms);

/*@ requires \valid(ms);
    requires 0 < ms->use_as__vsf_mem_t.size <= 0x7FFFFFFF;
    requires ms->data_size <= ms->use_as__vsf_mem_t.size;
    requires ms->rpos < ms->use_as__vsf_mem_t.size;
    requires ms->wpos < ms->use_as__vsf_mem_t.size;
    assigns ms->data_size, ms->rpos, ms->wpos;
    ensures 0 <= ms->data_size <= \old(ms->data_size);
    ensures ms->rpos < ms->use_as__vsf_mem_t.size;
    ensures ms->wpos < ms->use_as__vsf_mem_t.size;
    ensures (ms->data_size == 0 && !ms->is_writing) ==> (ms->rpos == 0 && ms->wpos == 0);
    ensures (ms->data_size > 0 || ms->is_writing) ==> ms->wpos == \old(ms->wpos);
*/
extern void __vsf_acsl_unprotect_wbuf(vsf_mem_stream_t *ms, vsf_protect_t orig);

#undef vsf_protect_none
#undef vsf_unprotect_none
#define vsf_protect_none() \
    ((vsf_acsl_role == 1) ? __vsf_acsl_protect_reader(mem_stream) : \
     ((vsf_acsl_role == 3) ? __vsf_acsl_protect_wbuf(mem_stream) : \
      __vsf_acsl_protect_seq()))
#define vsf_unprotect_none(__state) \
    do { \
        if (vsf_acsl_role == 3) { \
            __vsf_acsl_unprotect_wbuf(mem_stream, (__state)); \
        } else { \
            __vsf_acsl_unprotect_seq(__state); \
        } \
    } while (0)

#endif

#include "service/simple_stream/mem_stream/vsf_mem_stream.c"
