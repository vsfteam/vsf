#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define VSF_ASSERT(__EXPR)                      assert(__EXPR)
#define VSF_DRIVER_HEADER                       "vsf_usr_cfg.h"

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_USE_POOL                            ENABLED
#define VSF_POOL_CFG_STATISTIC_MODE             ENABLED
#define VSF_POOL_CFG_FEED_ON_HEAP               ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT        ENABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED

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
#define VSF_HAL_USE_USBD                        DISABLED
#define VSF_HAL_USE_USBH                        DISABLED
#define VSF_HAL_USE_FLASH                       DISABLED
#define VSF_HAL_USE_PWM                         DISABLED
#define VSF_HAL_USE_SDIO                        DISABLED
#define VSF_HAL_USE_FB                          DISABLED
#define VSF_HAL_USE_RNG                         DISABLED

#endif
