#ifndef __VSF_MUSB_FDRC_UNIT_CFG_H__
#define __VSF_MUSB_FDRC_UNIT_CFG_H__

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
#define VSF_USBD_USE_DCD_MUSB_FDRC          ENABLED
#define VSF_USE_USB_HOST                    ENABLED
#define VSF_USBH_USE_HCD_MUSB_FDRC          ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB        DISABLED
#define VSF_USBH_USE_HUB                    DISABLED

#define VSF_MUSB_FDRC_REG_WIDTH             8
#define VSF_MUSB_FDRC_DYNAMIC_FIFO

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
