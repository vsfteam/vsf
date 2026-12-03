#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

extern void usbh_diff_assert_fail(const char *expr, const char *file, int line);
extern void *usbh_diff_malloc(uint_fast32_t size);
extern void *usbh_diff_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment);
extern void usbh_diff_free(void *buffer);

#define VSF_ASSERT(__EXPR)                      do { if (!(__EXPR)) { usbh_diff_assert_fail(#__EXPR, __FILE__, __LINE__); } } while (0)
#define VSF_USB_ASSERT(__EXPR)                  VSF_ASSERT(__EXPR)
#define VSF_HAL_ASSERT(__EXPR)                  VSF_ASSERT(__EXPR)

#define VSF_ARCH_PRI_NUM                        1
#define VSF_USR_SWI_NUM                         1
#define VSF_OS_CFG_PRIORITY_NUM                 1
#define VSF_USE_KERNEL                          ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             DISABLED

#define VSF_USE_TRACE                           DISABLED

#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_STREAM                          DISABLED
#define VSF_USE_USB_DEVICE                      DISABLED
#define VSF_USE_USB_HOST                        ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB            DISABLED
#define VSF_USBH_USE_HUB                        DISABLED
#define VSF_USBH_CFG_ISO_EN                     DISABLED
#define VSF_USBH_CFG_MAX_DEVICE                 4

#define vsf_usbh_malloc                         usbh_diff_malloc
#define vsf_usbh_malloc_aligned                 usbh_diff_malloc_aligned
#define vsf_usbh_free                           usbh_diff_free

#define VSF_HAL_USE_I2C                         DISABLED
#define VSF_HAL_USE_USART                       DISABLED
#define VSF_HAL_USE_SPI                         DISABLED
#define VSF_HAL_USE_GPIO                        DISABLED
#define VSF_HAL_USE_EXTI                        DISABLED
#define VSF_HAL_USE_PM                          DISABLED
#define VSF_HAL_USE_I2S                         DISABLED
#define VSF_HAL_USE_TIMER                       DISABLED
#define VSF_HAL_USE_ADC                         DISABLED
#define VSF_HAL_USE_DAC                         DISABLED
#define VSF_HAL_USE_DMA                         DISABLED
#define VSF_HAL_USE_ETH                         DISABLED
#define VSF_HAL_USE_WDT                         DISABLED
#define VSF_HAL_USE_RTC                         DISABLED
#define VSF_HAL_USE_USBD                        DISABLED
#define VSF_HAL_USE_USBH                        DISABLED
#define VSF_HAL_USE_FLASH                       DISABLED
#define VSF_HAL_USE_PWM                         DISABLED
#define VSF_HAL_USE_SDIO                        DISABLED
#define VSF_HAL_USE_FB                          DISABLED
#define VSF_HAL_USE_RNG                         DISABLED

#endif
