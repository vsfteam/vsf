#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

#define VSF_USE_KERNEL                      DISABLED
#define VSF_USE_HEAP                        DISABLED
#define VSF_USE_TRACE                       DISABLED
#define VSF_USE_SIMPLE_STREAM               DISABLED
#define VSF_USE_TEST                        DISABLED

#define VSF_HAL_USE_ADC                     DISABLED
#define VSF_HAL_USE_DAC                     DISABLED
#define VSF_HAL_USE_DMA                     DISABLED
#define VSF_HAL_USE_ETH                     DISABLED
#define VSF_HAL_USE_EXTI                    DISABLED
#define VSF_HAL_USE_FLASH                   DISABLED
#define VSF_HAL_USE_GPIO                    DISABLED
#define VSF_HAL_USE_I2C                     DISABLED
#define VSF_HAL_USE_I2S                     DISABLED
#define VSF_HAL_USE_IO                      DISABLED
#define VSF_HAL_USE_PM                      DISABLED
#define VSF_HAL_USE_PWM                     DISABLED
#define VSF_HAL_USE_RNG                     DISABLED
#define VSF_HAL_USE_RTC                     ENABLED
#define VSF_HAL_USE_SDIO                    DISABLED
#define VSF_HAL_USE_SPI                     DISABLED
#define VSF_HAL_USE_TIMER                   DISABLED
#define VSF_HAL_USE_USART                   DISABLED
#define VSF_HAL_USE_WDT                     DISABLED
#define VSF_HAL_USE_USBD                    DISABLED
#define VSF_HAL_USE_USBH                    DISABLED
#define VSF_HAL_USE_FB                      DISABLED

#define VSF_RTC_CFG_MULTI_CLASS             ENABLED
#define VSF_HW_RTC_CFG_MULTI_CLASS          ENABLED

#define __RP2040__
#define VSF_VENDOR_DRIVER_HEADER            "rp2040_mock_vendor.h"

#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            vsf_vendor_test_assert_fail(#__EXPR, __FILE__, __LINE__);           \
        }                                                                       \
    } while (0)

#define VSF_HAL_ASSERT(__EXPR)              VSF_ASSERT(__EXPR)

extern void vsf_vendor_test_assert_fail(const char *expr, const char *file, int line);

#endif /* __VSF_USR_CFG_H__ */
