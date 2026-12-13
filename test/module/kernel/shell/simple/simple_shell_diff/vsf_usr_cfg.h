#ifndef VSF_SIMPLE_SHELL_DIFF_CFG_H
#define VSF_SIMPLE_SHELL_DIFF_CFG_H

#include <stdint.h>

extern void simple_shell_diff_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            simple_shell_diff_assert_fail(#expr, __FILE__, __LINE__);           \
        }                                                                       \
    } while (0)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED

#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1

#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#endif
