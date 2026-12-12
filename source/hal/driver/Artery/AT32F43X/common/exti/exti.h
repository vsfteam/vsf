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

#ifndef __HAL_DRIVER_ARTERY_AT32F43X_EXTI_H__
#define __HAL_DRIVER_ARTERY_AT32F43X_EXTI_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_EXTI == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_EXTI_CFG_REIMPLEMENT_TYPE_MODE          ENABLED

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_EXTI_CFG_REIMPLEMENT_TYPE_MODE == ENABLED
typedef enum vsf_exti_mode_t {
    VSF_EXTI_MODE_NONE                              = 0,
    VSF_EXTI_MODE_RISING                            = 1 << 0,
    VSF_EXTI_MODE_FALLING                           = 1 << 1,
    VSF_EXTI_MODE_RISING_FALLING                    = VSF_EXTI_MODE_RISING | VSF_EXTI_MODE_FALLING,
} vsf_exti_mode_t;
#endif

/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_hw_exti_set_pin_source(uint8_t port_idx, uint8_t pin);

#ifdef __cplusplus
}
#endif

#endif      // VSF_HAL_USE_EXTI
#endif      // __HAL_DRIVER_ARTERY_AT32F43X_EXTI_H__
/* EOF */
