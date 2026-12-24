#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void vsf_usbip_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            vsf_usbip_unit_assert_fail(#__EXPR, __FILE__, __LINE__);            \
        }                                                                       \
    } while (0)

#define VSF_USB_ASSERT(__EXPR)                  VSF_ASSERT(__EXPR)
#define VSF_KERNEL_ASSERT(__EXPR)               VSF_ASSERT(__EXPR)

/* Kernel (minimal EDA types for standalone usbip_dcd unit tests) */
#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED
#define VSF_OS_CFG_PRIORITY_NUM                 1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         0
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

extern void *vsf_heap_malloc(uint_fast32_t size);
extern void vsf_heap_free(void *buffer);

/* USB Device & USB/IP DCD */
#define VSF_USE_USB                             ENABLED
#define VSF_USE_USB_DEVICE                      ENABLED
#define VSF_USBD_CFG_USE_EDA                    ENABLED
#define VSF_USBD_CFG_EDA_PRIORITY               vsf_prio_0
#define VSF_USBD_USE_DCD_USBIP                  ENABLED
#define VSF_USBIP_DCD_CFG_BACKEND               VSF_USBIP_DCD_CFG_BACKEND_POSIX
#define VSF_USBIP_DCD_CFG_PATH                  "/vsf/usbd/0"
#define VSF_USBIP_SERVER_CFG_DEBUG              DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_URB          DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC      DISABLED

/* HAL */
#define VSF_HAL_USE_USBD                        ENABLED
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
