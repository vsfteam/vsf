#ifndef __VSF_USBIP_DCD_LWIP_UNIT_CFG_H__
#define __VSF_USBIP_DCD_LWIP_UNIT_CFG_H__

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

#define VSF_USE_KERNEL                      ENABLED
#define VSF_USE_HEAP                        ENABLED
#define VSF_HEAP_SIZE                       (64 * 1024)
#define VSF_USE_TRACE                       DISABLED
#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_USE_DCD_USBIP              ENABLED
#define VSF_USBIP_DCD_CFG_BACKEND           VSF_USBIP_DCD_CFG_BACKEND_LWIP
#define VSF_USBIP_DCD_CFG_STATISTICS        DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG          DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_URB      DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC  DISABLED

#define VSF_KERNEL_CFG_SUPPORT_THREAD       ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER    ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE    ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC         DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE        DISABLED
#define VSF_DEV_SWI_NUM                     1
#define VSF_OS_CFG_PRIORITY_NUM             1
#define VSF_USBD_CFG_HW_PRIORITY            vsf_arch_prio_0
#define VSF_USBD_CFG_EDA_PRIORITY           vsf_prio_0

#endif
