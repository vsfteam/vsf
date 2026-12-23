#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#define VSF_ASSERT(__EXPR)                              do { if (!(__EXPR)) { vsf_test_assert_fail(#__EXPR, __FILE__, __LINE__); } } while (0)
#define VSF_HAL_ASSERT(__EXPR)                          VSF_ASSERT(__EXPR)

#define VSF_HAL_USE_I2C                                 ENABLED
#define VSF_HAL_USE_MULTIPLEX_I2C                       ENABLED
#define VSF_HAL_USE_MERGER_REQUEST_I2C                  ENABLED
#define VSF_HAL_USE_GPIO_I2C                            DISABLED
#define VSF_HAL_USE_USART                               ENABLED
#define VSF_HAL_USE_SPI                                 ENABLED
#define VSF_HAL_USE_FIFO2REQ_SPI                        ENABLED
#define VSF_HAL_USE_MULTIPLEX_CS_SPI                    ENABLED
#define VSF_HAL_USE_GPIO                                ENABLED
#define VSF_HAL_USE_EXTI                                DISABLED
#define VSF_HAL_USE_PM                                  DISABLED
#define VSF_HAL_USE_I2S                                 ENABLED
#define VSF_HAL_USE_TIMER                               ENABLED
#define VSF_HAL_USE_ADC                                 ENABLED
#define VSF_HAL_USE_DAC                                 ENABLED
#define VSF_HAL_USE_DMA                                 DISABLED
#define VSF_HAL_USE_ETH                                 ENABLED
#define VSF_HAL_USE_WDT                                 ENABLED
#ifndef VSF_HAL_USE_RTC
#define VSF_HAL_USE_RTC                                 DISABLED
#endif
#define VSF_HAL_USE_USBD                                DISABLED
#define VSF_HAL_USE_USBH                                DISABLED
#define VSF_HAL_USE_FLASH                               ENABLED
#define VSF_HAL_USE_PWM                                 ENABLED
#define VSF_HAL_USE_SDIO                                ENABLED
#define VSF_HAL_USE_FB                                  DISABLED
#define VSF_HAL_USE_RNG                                 ENABLED
#define VSF_HAL_USE_MULTIPLEX_RNG                       ENABLED

#define VSF_I2C_CFG_MULTI_CLASS                         ENABLED
#define VSF_USART_CFG_MULTI_CLASS                       ENABLED
#define VSF_SPI_CFG_MULTI_CLASS                         ENABLED
#define VSF_GPIO_CFG_MULTI_CLASS                        ENABLED
#define VSF_ADC_CFG_MULTI_CLASS                         ENABLED
#define VSF_DAC_CFG_MULTI_CLASS                         ENABLED
#define VSF_I2S_CFG_MULTI_CLASS                         ENABLED
#define VSF_FLASH_CFG_MULTI_CLASS                       ENABLED
#define VSF_SDIO_CFG_MULTI_CLASS                        ENABLED
#define VSF_ETH_CFG_MULTI_CLASS                         ENABLED
#define VSF_PWM_CFG_MULTI_CLASS                         ENABLED
#define VSF_TIMER_CFG_MULTI_CLASS                       ENABLED
#define VSF_WDT_CFG_MULTI_CLASS                         ENABLED
#define VSF_RNG_CFG_MULTI_CLASS                         ENABLED

#endif
