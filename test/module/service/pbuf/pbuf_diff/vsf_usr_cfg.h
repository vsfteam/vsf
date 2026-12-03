#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(expr)                    assert(expr)
#define VSF_USE_PBUF                        ENABLED
#define VSF_PBUF_CFG_INDIRECT_RW_SUPPORT    ENABLED
#define VSF_PBUF_CFG_SUPPORT_REF_COUNTING   DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE          VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM                    0

#endif
