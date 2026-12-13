#ifndef VSF_USBH_LIBUSB_DIFF_CFG_H
#define VSF_USBH_LIBUSB_DIFF_CFG_H

#include <stdint.h>

extern void usbh_libusb_diff_assert_fail(const char *expr, const char *file, int line);
extern void * usbh_libusb_diff_malloc(uint_fast32_t size);
extern void usbh_libusb_diff_free(void *buffer);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            usbh_libusb_diff_assert_fail(#expr, __FILE__, __LINE__);            \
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

#define VSF_USE_USB_HOST                        ENABLED
#define VSF_USBH_USE_LIBUSB                     ENABLED
#define VSF_USBH_USE_HCD_LIBUSB                 ENABLED
#define VSF_USBH_USE_HUB                        DISABLED
#define VSF_USBH_CFG_ISO_EN                     DISABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB            DISABLED

#define VSF_LIBUSB_CFG_INCLUDE                  "mock_libusb.h"
#define VSF_LIBUSB_HCD_CFG_DEV_NUM              1
#define VSF_LIBUSB_HCD_DEV0_VID                 0x1234
#define VSF_LIBUSB_HCD_DEV0_PID                 0x5678
#define VSF_LIBUSB_HCD_CFG_TRACE_URB_EN         DISABLED
#define VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN         DISABLED

#define vsf_usbh_malloc                         usbh_libusb_diff_malloc
#define vsf_usbh_free                           usbh_libusb_diff_free

#endif
