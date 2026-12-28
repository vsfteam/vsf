#ifndef __BTSTACK_UNIT_VSF_USR_CFG_H__
#define __BTSTACK_UNIT_VSF_USR_CFG_H__

#include <stdint.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void vsf_btstack_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                \
    do {                                                                \
        if (!(expr)) {                                                  \
            vsf_btstack_unit_assert_fail(#expr, __FILE__, __LINE__);    \
        }                                                               \
    } while (0)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HAL                             DISABLED
#define VSF_USE_OSA_SERVICE                     DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_BTSTACK                         ENABLED
#define VSF_USE_TEST                            ENABLED

#define VSF_TEST_CFG_USE_EDA                    DISABLED
#define VSF_TEST_CFG_PORT_STDIO                 ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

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

#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             DISABLED

#define VSF_BTSTACK_CFG_PRIORITY                vsf_prio_0
#define VSF_BTSTACK_CFG_THREAD_REG              DISABLED

#endif
