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
