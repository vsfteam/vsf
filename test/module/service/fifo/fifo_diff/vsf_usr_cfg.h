#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(expr) assert(expr)
#define VSF_USE_FIFO ENABLED
#define VSF_FIFO_CFG_PROTECT_LEVEL interrupt
#define VSF_SYSTIMER_CFG_IMPL_MODE VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM 0

#endif
