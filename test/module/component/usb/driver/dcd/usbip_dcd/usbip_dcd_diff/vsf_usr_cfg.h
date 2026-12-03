#ifndef VSF_USBIP_DCD_DIFF_CFG_H
#define VSF_USBIP_DCD_DIFF_CFG_H

#include <stdbool.h>
#include <stdint.h>

extern void usbip_dcd_diff_assert_fail(const char *expr, const char *file, int line);
extern void * usbip_dcd_diff_malloc(uint_fast32_t size);
extern void usbip_dcd_diff_free(void *buffer);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            usbip_dcd_diff_assert_fail(#expr, __FILE__, __LINE__);              \
        }                                                                       \
    } while (0)

#define VSF_USB_ASSERT(expr)                    VSF_ASSERT(expr)
#define VSF_LINUX_ASSERT(expr)                  VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#define VSF_HAL_USE_USBD                        ENABLED
#define VSF_USE_USB_DEVICE                      ENABLED
#define VSF_USBD_USE_DCD_USBIP                  ENABLED
#define VSF_USBD_CFG_USE_EDA                    DISABLED
#define VSF_USBD_CFG_EDA_PRIORITY               vsf_prio_0
#define VSF_USBIP_DCD_CFG_BACKEND               1
#define VSF_USBIP_SERVER_CFG_REP_BUFFER_SIZE    256
#define VSF_USBIP_SERVER_CFG_DEBUG              DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_URB          DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC      DISABLED

#define vsf_heap_malloc                         usbip_dcd_diff_malloc
#define vsf_heap_free                           usbip_dcd_diff_free

#endif
