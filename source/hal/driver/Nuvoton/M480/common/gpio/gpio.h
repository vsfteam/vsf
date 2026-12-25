/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#ifndef __HAL_DRIVER_NUVOTON_M480_GPIO_H__
#define __HAL_DRIVER_NUVOTON_M480_GPIO_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"
#include "../../__device.h"

#if VSF_HAL_USE_GPIO == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_GPIO_CFG_REIMPLEMENT_TYPE_MODE          ENABLED

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_GPIO_CFG_REIMPLEMENT_TYPE_MODE == ENABLED
typedef enum vsf_gpio_mode_t {
    // GPIO_MODE: bit0..bit1 (00=input, 01=push-pull, 10=open-drain, 11=quasi-bidir)
    VSF_GPIO_INPUT                      = 0x00ul << 0,
    VSF_GPIO_OUTPUT_PUSH_PULL           = 0x01ul << 0,
    VSF_GPIO_OUTPUT_OPEN_DRAIN          = 0x02ul << 0,
    VSF_GPIO_BIDIRECTION                = 0x03ul << 0,
#define VSF_GPIO_BIDIRECTION            VSF_GPIO_BIDIRECTION

    // GPIO_PUSEL: bit4..bit5 (00=none, 01=pull-up, 10=pull-down)
    VSF_GPIO_NO_PULL_UP_DOWN            = 0x00ul << 4,
    VSF_GPIO_PULL_UP                    = 0x01ul << 4,
    VSF_GPIO_PULL_DOWN                  = 0x02ul << 4,

    // GPIO_DINOFF: bit8 (disable digital input path for analog)
    VSF_GPIO_ANALOG                     = (0x00ul << 0) | (1ul << 8),
    VSF_GPIO_DISABLE_INPUT              = 1ul << 8,
#define VSF_GPIO_DISABLE_INPUT          VSF_GPIO_DISABLE_INPUT

    // Alternate function & EXTI virtual bits
    VSF_GPIO_AF                         = 1ul << 9,
#define VSF_GPIO_AF                     VSF_GPIO_AF
    VSF_GPIO_AF_OUTPUT_PUSH_PULL        = VSF_GPIO_AF | VSF_GPIO_OUTPUT_PUSH_PULL,
    VSF_GPIO_AF_OUTPUT_OPEN_DRAIN       = VSF_GPIO_AF | VSF_GPIO_OUTPUT_OPEN_DRAIN,
    VSF_GPIO_AF_INPUT                   = VSF_GPIO_AF | VSF_GPIO_INPUT,
#define VSF_GPIO_AF_OUTPUT_PUSH_PULL    VSF_GPIO_AF_OUTPUT_PUSH_PULL
#define VSF_GPIO_AF_OUTPUT_OPEN_DRAIN   VSF_GPIO_AF_OUTPUT_OPEN_DRAIN
#define VSF_GPIO_AF_INPUT               VSF_GPIO_AF_INPUT

    VSF_GPIO_EXTI                       = 1ul << 10,
    VSF_GPIO_EXTI_MODE_NONE             = 0ul << 12,
    VSF_GPIO_EXTI_MODE_LOW_LEVEL        = 1ul << 12,
    VSF_GPIO_EXTI_MODE_HIGH_LEVEL       = 2ul << 12,
    VSF_GPIO_EXTI_MODE_RISING           = 3ul << 12,
    VSF_GPIO_EXTI_MODE_FALLING          = 4ul << 12,
    VSF_GPIO_EXTI_MODE_RISING_FALLING   = 5ul << 12,
} vsf_gpio_mode_t;
#endif

/*============================ INCLUDES ======================================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif /* VSF_HAL_USE_GPIO == ENABLED */
#endif /* __HAL_DRIVER_NUVOTON_M480_GPIO_H__ */
/* EOF */
