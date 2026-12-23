#ifndef __VSF_LIBUSB_HCD_UNIT_CFG_H__
#define __VSF_LIBUSB_HCD_UNIT_CFG_H__

#include <stdint.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void usb_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                \
    do {                                                                \
        if (!(expr)) {                                                  \
            usb_unit_assert_fail(#expr, __FILE__, __LINE__);            \
        }                                                               \
    } while (0)

#define VSF_USB_ASSERT(expr)                VSF_ASSERT(expr)
#define VSF_KERNEL_ASSERT(expr)             VSF_ASSERT(expr)
#define VSF_HAL_ASSERT(expr)                VSF_ASSERT(expr)
#define VSF_LINUX_ASSERT(expr)              VSF_ASSERT(expr)

#define VSF_USE_KERNEL                      ENABLED
#define VSF_USE_HEAP                        ENABLED
#define VSF_HEAP_SIZE                       (64 * 1024)
#define VSF_USE_TRACE                       DISABLED
#define VSF_USE_USB_HOST                    ENABLED
#define VSF_USBH_USE_HCD_LIBUSB             ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB        DISABLED
#define VSF_USBH_USE_HUB                    DISABLED
#define VSF_LIBUSB_CFG_INSTALL_DRIVER       DISABLED
#define VSF_LIBUSB_CFG_INCLUDE              "mock_libusb.h"
#define VSF_LIBUSB_HCD_CFG_REMOVE_ON_ERROR  ENABLED
#define VSF_LIBUSB_HCD_CFG_DEV_NUM          1
#define VSF_LIBUSB_HCD_DEV0_VID             0x1234
#define VSF_LIBUSB_HCD_DEV0_PID             0x5678

#define VSF_KERNEL_CFG_SUPPORT_THREAD       DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER    ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE    ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC         ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE        DISABLED
#define VSF_DEV_SWI_NUM                     1
#define VSF_OS_CFG_PRIORITY_NUM             1

#endif
