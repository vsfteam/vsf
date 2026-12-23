#ifndef __VSF_ACSL_USR_CFG_H__
#define __VSF_ACSL_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

#ifndef VSF_DRIVER_HEADER
#define VSF_DRIVER_HEADER                              "common_reg_driver.h"
#endif

#ifdef VSF_ACSL_COUNT_ASSERTS
/*@ ghost extern unsigned char vsf_acsl_assert_count; */
/*@ requires vsf_acsl_assert_count < 255;
    assigns vsf_acsl_assert_count;
    ensures vsf_acsl_assert_count == \old(vsf_acsl_assert_count) + 1;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#else
/*@ requires \false;
    assigns \nothing;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#endif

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
#define VSF_HAL_USE_DMA                                 ENABLED
#define VSF_HAL_USE_ETH                                 ENABLED
#define VSF_HAL_USE_WDT                                 ENABLED
#define VSF_HAL_USE_RTC                                 ENABLED
#define VSF_HAL_USE_USBD                                DISABLED
#define VSF_HAL_USE_USBH                                DISABLED
#define VSF_HAL_USE_FLASH                               ENABLED
#define VSF_HAL_USE_PWM                                 ENABLED
#define VSF_HAL_USE_SDIO                                ENABLED
#define VSF_HAL_USE_FB                                  DISABLED
#define VSF_HAL_USE_RNG                                 ENABLED
#define VSF_HAL_USE_MULTIPLEX_RNG                       ENABLED

#ifndef VSF_I2C_CFG_MULTI_CLASS
#   define VSF_I2C_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_USART_CFG_MULTI_CLASS
#   define VSF_USART_CFG_MULTI_CLASS                    ENABLED
#endif
#ifndef VSF_SPI_CFG_MULTI_CLASS
#   define VSF_SPI_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_GPIO_CFG_MULTI_CLASS
#   define VSF_GPIO_CFG_MULTI_CLASS                     ENABLED
#endif
#ifndef VSF_ADC_CFG_MULTI_CLASS
#   define VSF_ADC_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_DAC_CFG_MULTI_CLASS
#   define VSF_DAC_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_I2S_CFG_MULTI_CLASS
#   define VSF_I2S_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_DMA_CFG_MULTI_CLASS
#   define VSF_DMA_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_FLASH_CFG_MULTI_CLASS
#   define VSF_FLASH_CFG_MULTI_CLASS                    ENABLED
#endif
#ifndef VSF_SDIO_CFG_MULTI_CLASS
#   define VSF_SDIO_CFG_MULTI_CLASS                     ENABLED
#endif
#ifndef VSF_ETH_CFG_MULTI_CLASS
#   define VSF_ETH_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_PWM_CFG_MULTI_CLASS
#   define VSF_PWM_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_TIMER_CFG_MULTI_CLASS
#   define VSF_TIMER_CFG_MULTI_CLASS                    ENABLED
#endif
#ifndef VSF_WDT_CFG_MULTI_CLASS
#   define VSF_WDT_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_RNG_CFG_MULTI_CLASS
#   define VSF_RNG_CFG_MULTI_CLASS                      ENABLED
#endif

#endif
