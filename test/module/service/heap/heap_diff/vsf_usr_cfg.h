#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(expr) assert(expr)
#define VSF_USE_HEAP ENABLED
#define VSF_USE_ARCH_HEAP DISABLED
#define VSF_HEAP_SIZE 0
#define VSF_HEAP_CFG_MCB_ALIGN_BIT 4
#define VSF_HEAP_CFG_MCB_MAGIC_EN ENABLED
#define VSF_HEAP_CFG_STATISTICS ENABLED
#ifdef VSF_HEAP_DIFF_TRACE_LEAKAGE
#   define VSF_HEAP_CFG_TRACE_LEAKAGE ENABLED
#   define vsf_arch_get_lr() ((uintptr_t)__builtin_return_address(0))
#endif
#ifndef VSF_HEAP_CFG_PROTECT_LEVEL
#   define VSF_HEAP_CFG_PROTECT_LEVEL interrupt
#endif
#define VSF_SYSTIMER_CFG_IMPL_MODE VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM 0

#endif
