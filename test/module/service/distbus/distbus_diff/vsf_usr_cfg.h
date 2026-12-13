#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(expr)                        assert(expr)
#define VSF_USE_DISTBUS                         ENABLED
#define VSF_DISTBUS_CFG_DEBUG                   DISABLED
#define VSF_DISTBUS_CFG_DEBUG_MSG               DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM                        0

#endif
