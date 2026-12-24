#ifndef __VSF_ACSL_USR_CFG_H__
#define __VSF_ACSL_USR_CFG_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*@ requires \false;
    assigns \nothing;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                      do { if (!(__EXPR)) { vsf_test_assert_fail(#__EXPR, __FILE__, __LINE__); } } while (0)
#define VSF_SERVICE_ASSERT(__EXPR)              VSF_ASSERT(__EXPR)

#define VSF_DRIVER_HEADER                       <stddef.h>
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE

#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_SWI_NUM                        0
#define __OOC_DEBUG__                           1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_FIFO                            DISABLED

#define VSF_USE_POOL                            ENABLED
#define VSF_POOL_CFG_FEED_ON_HEAP               DISABLED
#define VSF_POOL_CFG_STATISTIC_MODE             DISABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT        ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT     ENABLED
#define VSF_POOL_LOCK()                         0u
#define VSF_POOL_UNLOCK()                       ((void)orig)

#define VSF_USE_PBUF                            ENABLED
#define VSF_PBUF_CFG_INDIRECT_RW_SUPPORT        DISABLED
#define VSF_PBUF_CFG_SUPPORT_REF_COUNTING       DISABLED

#define VSF_USE_STREAM                          ENABLED
#define VSF_STREAM_CFG_SUPPORT_OPEN_CLOSE       ENABLED
#define VSF_STREAM_CFG_SUPPORT_RESOURCE_LIMITATION DISABLED
#define VSF_STREAM_CFG_GENERAL_PBUF_POOL        DISABLED
#define VSF_PBUF_QUEUE_CFG_ATOM_ACCESS(...)     __VA_ARGS__
#define __vsf_interrupt_safe(...)               __VA_ARGS__

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#endif
