#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define VSF_DRIVER_HEADER               <stddef.h>
#define VSF_ARCH_HEADER                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE      VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_PRI_NUM                1
#define VSF_ARCH_SWI_NUM                0

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

extern bool vsf_test_on_assert_fail(const char *file, uint32_t line, const char *expr);
static inline void __vsf_pbuf_unit_assert_fail(const char *file, uint32_t line, const char *expr)
{
    if (!vsf_test_on_assert_fail(file, line, expr)) {
        assert(false);
    }
}
#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            __vsf_pbuf_unit_assert_fail(__FILE__, (uint32_t)__LINE__, #__EXPR); \
        }                                                                       \
    } while (0)

#define VSF_USE_KERNEL                  DISABLED
#define VSF_USE_HAL                     DISABLED
#define VSF_USE_TRACE                   DISABLED
#define VSF_USE_SIMPLE_STREAM           DISABLED
#define VSF_USE_HEAP                    DISABLED
#define VSF_USE_POOL                    ENABLED
#define VSF_USE_PBUF                    ENABLED

#define VSF_PBUF_CFG_INDIRECT_RW_SUPPORT    ENABLED
#define VSF_PBUF_CFG_SUPPORT_REF_COUNTING   ENABLED
#define VSF_POOL_CFG_FEED_ON_HEAP           DISABLED
#define VSF_POOL_CFG_STATISTIC_MODE         ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT    ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT ENABLED
#define VSF_POOL_LOCK()                     0u
#define VSF_POOL_UNLOCK()                   ((void)orig)

#define VSF_USE_TEST                    ENABLED
#define VSF_TEST_CFG_PORT_STDIO         ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS       DISABLED

#endif
