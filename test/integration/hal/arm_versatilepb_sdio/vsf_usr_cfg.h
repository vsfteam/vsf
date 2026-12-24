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

#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

/*============================ INCLUDES ======================================*/

#include <stdbool.h>
#include <stdint.h>

/*============================ MACROS ========================================*/

extern void vsf_test_assert_failed(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            vsf_test_assert_failed(#__EXPR, __FILE__, __LINE__);                \
        }                                                                       \
    } while (0)
#define VSF_HAL_ASSERT(__EXPR)                          VSF_ASSERT(__EXPR)

#define VSF_USE_KERNEL                                  DISABLED
#define VSF_ARCH_MMU                                    DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_SIMPLE_STREAM                           DISABLED
#define VSF_USE_STREAM                                  DISABLED
#define VSF_USE_TRACE                                   DISABLED

// Enable the VersatilePB HAL drivers under test
#define VSF_HAL_USE_SDIO                                ENABLED
#define VSF_SDIO_CFG_MULTI_CLASS                        ENABLED
#define VSF_HAL_USE_USART                               ENABLED
#define VSF_USART_CFG_MULTI_CLASS                       ENABLED
#define VSF_HAL_USE_TIMER                               ENABLED
#define VSF_TIMER_CFG_MULTI_CLASS                       ENABLED

// Disable unimplemented HAL peripherals
#define VSF_HAL_USE_ADC                                 DISABLED
#define VSF_HAL_USE_DAC                                 DISABLED
#define VSF_HAL_USE_DMA                                 DISABLED
#define VSF_HAL_USE_ETH                                 DISABLED
#define VSF_HAL_USE_EXTI                                DISABLED
#define VSF_HAL_USE_FB                                  DISABLED
#define VSF_HAL_USE_FLASH                               DISABLED
#define VSF_HAL_USE_GPIO                                DISABLED
#define VSF_HAL_USE_I2C                                 DISABLED
#define VSF_HAL_USE_I2S                                 DISABLED
#define VSF_HAL_USE_PM                                  DISABLED
#define VSF_HAL_USE_PWM                                 DISABLED
#define VSF_HAL_USE_RNG                                 DISABLED
#define VSF_HAL_USE_RTC                                 DISABLED
#define VSF_HAL_USE_SPI                                 DISABLED
#define VSF_HAL_USE_USBD                                DISABLED
#define VSF_HAL_USE_USBH                                DISABLED
#define VSF_HAL_USE_WDT                                 DISABLED

#endif      // __VSF_USR_CFG_H__
/* EOF */
