#ifndef VSF_USBD_UAC_DIFF_CFG_H
#define VSF_USBD_UAC_DIFF_CFG_H

#include <stdint.h>

extern void usbd_uac_diff_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            usbd_uac_diff_assert_fail(#expr, __FILE__, __LINE__);               \
        }                                                                       \
    } while (0)

#define VSF_USB_ASSERT(expr)                    VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_AUDIO                           ENABLED

#define VSF_USE_USB_DEVICE                      ENABLED
#define VSF_USBD_USE_UAC                        ENABLED
#define VSF_USBD_CFG_RAW_MODE                   DISABLED
#define VSF_USBD_CFG_USE_EDA                    DISABLED
#define VSF_USBD_CFG_STREAM_EN                  DISABLED
#define VSF_USBD_CFG_AUTOSETUP                  DISABLED
#define VSF_HAL_USE_USBD                        ENABLED

#define VSF_USBD_UAC_CFG_UAC1_EN                ENABLED
#define VSF_USBD_UAC_CFG_UAC2_EN                ENABLED
#define VSF_USBD_UAC_CFG_TRACE_EN               DISABLED
#define VSF_USBD_UAC_WORKAROUND_CONTROL_OVERFLOW ENABLED

#endif
