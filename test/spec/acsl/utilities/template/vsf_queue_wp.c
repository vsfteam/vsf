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
