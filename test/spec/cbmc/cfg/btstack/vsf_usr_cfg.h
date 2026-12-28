#ifndef __VSF_CBMC_BTSTACK_VSF_USR_CFG_H__
#define __VSF_CBMC_BTSTACK_VSF_USR_CFG_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

extern void __vsf_cbmc_btstack_assert_fail(const char *expr);
#define VSF_ASSERT(__EXPR)                                              \
    do {                                                                \
        if (!(__EXPR)) {                                                \
            __vsf_cbmc_btstack_assert_fail(#__EXPR);                    \
        }                                                               \
    } while (0)

#define VSF_DRIVER_HEADER                       <stddef.h>
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HAL                             DISABLED
#define VSF_USE_OSA_SERVICE                     DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_BTSTACK                         ENABLED

#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      DISABLED

#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             DISABLED
#define VSF_ARCH_PRI_NUM                        1
#define __OOC_DEBUG__                           1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define VSF_BTSTACK_CFG_PRIORITY                vsf_prio_0
#define VSF_BTSTACK_CFG_THREAD_REG              DISABLED

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#endif
