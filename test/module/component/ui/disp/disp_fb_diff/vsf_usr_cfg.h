#ifndef VSF_DISP_FB_DIFF_CFG_H
#define VSF_DISP_FB_DIFF_CFG_H

#include <stdint.h>

extern void disp_fb_diff_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            disp_fb_diff_assert_fail(#expr, __FILE__, __LINE__);                \
        }                                                                       \
    } while (0)

#define VSF_UI_ASSERT(expr)                     VSF_ASSERT(expr)
#define VSF_DISP_ASSERT(expr)                   VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_FIFO_STREAM                     ENABLED
#define VSF_USE_UI                              ENABLED
#define VSF_DISP_USE_FB                         ENABLED
#define VSF_DISP_USE_MUX                        DISABLED
#define VSF_USE_FBCON                           ENABLED
#define VSF_HAL_USE_FB                          DISABLED

#endif
