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

#ifndef __HAL_UNIT_CFG_H__
#define __HAL_UNIT_CFG_H__

/*============================ INCLUDES ======================================*/

#include <stdbool.h>
#include <stdint.h>

/*============================ MACROS ========================================*/

#define VSF_USE_KERNEL                      DISABLED
#define VSF_USE_HEAP                        DISABLED
#define VSF_USE_TRACE                       DISABLED
#define VSF_USE_SIMPLE_STREAM               DISABLED
#define VSF_USE_TEST                        ENABLED
#define VSF_TEST_CFG_USE_EDA                DISABLED

#define VSF_HAL_USE_ADC                     ENABLED
#define VSF_HAL_USE_DAC                     ENABLED
#define VSF_HAL_USE_DMA                     ENABLED
#define VSF_HAL_USE_ETH                     ENABLED
#define VSF_HAL_USE_EXTI                    ENABLED
#define VSF_HAL_USE_FLASH                   ENABLED
#define VSF_HAL_USE_GPIO                    ENABLED
#define VSF_HAL_USE_I2C                     ENABLED
#define VSF_HAL_USE_I2S                     ENABLED
#define VSF_HAL_USE_PM                      ENABLED
#define VSF_HAL_USE_PWM                     ENABLED
#define VSF_HAL_USE_RNG                     ENABLED
#define VSF_HAL_USE_RTC                     ENABLED
#define VSF_HAL_USE_SDIO                    ENABLED
#define VSF_HAL_USE_SPI                     ENABLED
#define VSF_HAL_USE_TIMER                   ENABLED
#define VSF_HAL_USE_USART                   ENABLED
#define VSF_HAL_USE_WDT                     ENABLED
#define VSF_HAL_USE_USBD                    DISABLED
#define VSF_HAL_USE_USBH                    DISABLED
#define VSF_HAL_USE_FB                      DISABLED

#define VSF_ADC_CFG_MULTI_CLASS             ENABLED
#define VSF_DAC_CFG_MULTI_CLASS             ENABLED
#define VSF_DMA_CFG_MULTI_CLASS             ENABLED
#define VSF_ETH_CFG_MULTI_CLASS             ENABLED
#define VSF_EXTI_CFG_MULTI_CLASS            ENABLED
#define VSF_FLASH_CFG_MULTI_CLASS           ENABLED
#define VSF_GPIO_CFG_MULTI_CLASS            ENABLED
#define VSF_I2C_CFG_MULTI_CLASS             ENABLED
#define VSF_I2S_CFG_MULTI_CLASS             ENABLED
#define VSF_PWM_CFG_MULTI_CLASS             ENABLED
#define VSF_RNG_CFG_MULTI_CLASS             ENABLED
#define VSF_RTC_CFG_MULTI_CLASS             ENABLED
#define VSF_SDIO_CFG_MULTI_CLASS            ENABLED
#define VSF_SPI_CFG_MULTI_CLASS             ENABLED
#define VSF_TIMER_CFG_MULTI_CLASS           ENABLED
#define VSF_USART_CFG_MULTI_CLASS           ENABLED
#define VSF_WDT_CFG_MULTI_CLASS             ENABLED

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_ASSERT(__EXPR)                                                   \
    do {                                                                     \
        if (!(__EXPR)) {                                                     \
            vsf_hal_unit_assert_fail(#__EXPR, __FILE__, __LINE__);           \
        }                                                                    \
    } while (0)

#define VSF_HAL_ASSERT(__EXPR)              VSF_ASSERT(__EXPR)

/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_hal_unit_assert_fail(const char *expr, const char *file, int line);

#endif /* __HAL_UNIT_CFG_H__ */
