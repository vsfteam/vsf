#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define VSF_ASSERT(__EXPR)                      assert(__EXPR)
#define VSF_SERVICE_ASSERT(__EXPR)              VSF_ASSERT(__EXPR)
#define VSF_DRIVER_HEADER                       "vsf_usr_cfg.h"
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_SWI_NUM                        0

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_DYNARR                          DISABLED
#define VSF_USE_POOL                            ENABLED
#define VSF_POOL_CFG_STATISTIC_MODE             DISABLED
#define VSF_POOL_CFG_FEED_ON_HEAP               DISABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT        ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT     ENABLED
#define VSF_POOL_LOCK()                         0u
#define VSF_POOL_UNLOCK()                       ((void)orig)
#define VSF_USE_PBUF                            ENABLED
#define VSF_PBUF_CFG_INDIRECT_RW_SUPPORT        DISABLED
#define VSF_PBUF_CFG_SUPPORT_REF_COUNTING       DISABLED
#define VSF_USE_STREAM                          ENABLED
#define VSF_STREAM_CFG_GENERAL_PBUF_POOL        DISABLED
#define VSF_STREAM_CFG_SUPPORT_OPEN_CLOSE       ENABLED
#define VSF_STREAM_CFG_SUPPORT_RESOURCE_LIMITATION DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED

#endif
