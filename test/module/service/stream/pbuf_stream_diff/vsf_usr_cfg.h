#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(expr)                        assert(expr)
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_POOL                            ENABLED
#define VSF_POOL_CFG_FEED_ON_HEAP               DISABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT        ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT     ENABLED
#define VSF_USE_PBUF                            ENABLED
#define VSF_PBUF_CFG_SUPPORT_REF_COUNTING       DISABLED
#define VSF_PBUF_CFG_INDIRECT_RW_SUPPORT        DISABLED
#define VSF_USE_STREAM                          ENABLED
#define VSF_STREAM_CFG_SUPPORT_OPEN_CLOSE       ENABLED
#define VSF_STREAM_CFG_GENERAL_PBUF_POOL        DISABLED
#define VSF_STREAM_CFG_SUPPORT_RESOURCE_LIMITATION ENABLED
#define VSF_PBUF_QUEUE_CFG_ATOM_ACCESS(...)     __VA_ARGS__
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM                        0

#endif
