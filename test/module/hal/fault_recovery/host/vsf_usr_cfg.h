#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

extern void vsf_hal_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                                                   \
    do {                                                                     \
        if (!(__EXPR)) {                                                     \
            vsf_hal_unit_assert_fail(#__EXPR, __FILE__, __LINE__);           \
        }                                                                    \
    } while (0)

#define VSF_HAL_ASSERT(__EXPR)              VSF_ASSERT(__EXPR)

#define VSF_USE_KERNEL                      DISABLED
#define VSF_USE_HEAP                        DISABLED
#define VSF_USE_TRACE                       DISABLED
#define VSF_USE_SIMPLE_STREAM               DISABLED
#define VSF_USE_OSA_SERVICE                 DISABLED
#define VSF_USE_TEST                        ENABLED
#define VSF_TEST_CFG_USE_EDA                DISABLED
#define VSF_TEST_CFG_EMIT_MARKERS           DISABLED

#define VSF_HAL_USE_ADC                     DISABLED
#define VSF_HAL_USE_DAC                     DISABLED
#define VSF_HAL_USE_DMA                     DISABLED
#define VSF_HAL_USE_ETH                     DISABLED
#define VSF_HAL_USE_EXTI                    DISABLED
#define VSF_HAL_USE_FLASH                   DISABLED
#define VSF_HAL_USE_GPIO                    ENABLED
#define VSF_HAL_USE_I2C                     ENABLED
#define VSF_HAL_USE_I2S                     DISABLED
#define VSF_HAL_USE_PM                      DISABLED
#define VSF_HAL_USE_PWM                     DISABLED
#define VSF_HAL_USE_RNG                     DISABLED
#define VSF_HAL_USE_RTC                     DISABLED
#define VSF_HAL_USE_SDIO                    DISABLED
#define VSF_HAL_USE_SPI                     ENABLED
#define VSF_HAL_USE_TIMER                   DISABLED
#define VSF_HAL_USE_USART                   ENABLED
#define VSF_HAL_USE_WDT                     DISABLED
#define VSF_HAL_USE_USBD                    DISABLED
#define VSF_HAL_USE_USBH                    DISABLED
#define VSF_HAL_USE_FB                      DISABLED

#define VSF_GPIO_CFG_MULTI_CLASS            ENABLED
#define VSF_I2C_CFG_MULTI_CLASS             ENABLED
#define VSF_SPI_CFG_MULTI_CLASS             ENABLED
#define VSF_USART_CFG_MULTI_CLASS           ENABLED

#endif
