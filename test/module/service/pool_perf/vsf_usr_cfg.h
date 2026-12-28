/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#ifndef __VSF_USR_CFG_POOL_PERF_H__
#define __VSF_USR_CFG_POOL_PERF_H__

/*============================ INCLUDES ======================================*/

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

/*============================ MACROS ========================================*/

#ifndef VSF_ASSERT
#   define VSF_ASSERT(__EXPR)                   assert(__EXPR)
#endif
#ifndef VSF_SERVICE_ASSERT
#   define VSF_SERVICE_ASSERT(__EXPR)           assert(__EXPR)
#endif
#ifndef VSF_DRIVER_HEADER
#   define VSF_DRIVER_HEADER                    "vsf_usr_cfg.h"
#endif

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HAL                             DISABLED
#define VSF_USE_OSA_SERVICE                     DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED
#define VSF_USE_DYNARR                          DISABLED
#define VSF_USE_DYNSTACK                        DISABLED

#define VSF_USE_HEAP                            ENABLED
#define VSF_USE_ARCH_HEAP                       DISABLED
#define VSF_USE_POOL                            ENABLED
#define VSF_POOL_CFG_STATISTIC_MODE             ENABLED
#define VSF_POOL_CFG_FEED_ON_HEAP               ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT        ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT     ENABLED
#define __VSF_I_KNOW_POOL_CFG_FEED_ON_HEAP_WILL_INCREASE_INTERRUPT_LATENCY__

#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_LIMIT_NO_SET_STACK

#define VSF_USE_TEST                            ENABLED
#define VSF_TEST_CFG_PORT_STDIO                 ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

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

#endif /* __VSF_USR_CFG_POOL_PERF_H__ */
