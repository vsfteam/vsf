#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void vsf_libusb_hcd_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            vsf_libusb_hcd_unit_assert_fail(#__EXPR, __FILE__, __LINE__);       \
        }                                                                       \
    } while (0)

#define VSF_USB_ASSERT(__EXPR)                  VSF_ASSERT(__EXPR)
#define VSF_KERNEL_ASSERT(__EXPR)               VSF_ASSERT(__EXPR)
#define VSF_LINUX_ASSERT(__EXPR)                VSF_ASSERT(__EXPR)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_HEAP_SIZE                           (64 * 1024)
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED
#define VSF_USE_TEST                            ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_LIMIT_NO_SET_STACK
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED
#define VSF_OS_CFG_PRIORITY_NUM                 1

#define VSF_USE_USB_HOST                        ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB            DISABLED
#define VSF_USBH_USE_HUB                        DISABLED
#define VSF_USBH_USE_HCD_LIBUSB                 ENABLED
#define VSF_LIBUSB_HCD_CFG_DEV_NUM              1
#define VSF_LIBUSB_HCD_DEV0_VID                 0x1234
#define VSF_LIBUSB_HCD_DEV0_PID                 0x5678
#define VSF_LIBUSB_CFG_INSTALL_DRIVER           DISABLED
#define VSF_LIBUSB_CFG_INCLUDE                  "mock_libusb.h"

#define VSF_HAL_USE_USBD                        DISABLED
#define VSF_HAL_USE_USBH                        DISABLED
#define VSF_HAL_USE_GPIO                        DISABLED
#define VSF_HAL_USE_EXTI                        DISABLED
#define VSF_HAL_USE_PM                          DISABLED
#define VSF_HAL_USE_USART                       DISABLED
#define VSF_HAL_USE_SPI                         DISABLED
#define VSF_HAL_USE_I2C                         DISABLED
#define VSF_HAL_USE_I2S                         DISABLED
#define VSF_HAL_USE_TIMER                       DISABLED
#define VSF_HAL_USE_ADC                         DISABLED
#define VSF_HAL_USE_DAC                         DISABLED
#define VSF_HAL_USE_DMA                         DISABLED
#define VSF_HAL_USE_ETH                         DISABLED
#define VSF_HAL_USE_WDT                         DISABLED
#define VSF_HAL_USE_RTC                         DISABLED
#define VSF_HAL_USE_FLASH                       DISABLED
#define VSF_HAL_USE_PWM                         DISABLED
#define VSF_HAL_USE_SDIO                        DISABLED
#define VSF_HAL_USE_FB                          DISABLED
#define VSF_HAL_USE_RNG                         DISABLED

#endif
