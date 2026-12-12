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

#ifndef __HAL_DRIVER_ESPRESSIF_ESP32_I2C_H__
#define __HAL_DRIVER_ESPRESSIF_ESP32_I2C_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_I2C == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_I2C_CFG_REIMPLEMENT_TYPE_CTRL           ENABLED

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_I2C_CFG_REIMPLEMENT_TYPE_CTRL == ENABLED
typedef enum vsf_i2c_ctrl_t {
    __VSF_I2C_CTRL_DUMMY = 0,
    VSF_HW_I2C_CTRL_SET_PINS = (0x1ul << 10),
#define VSF_HW_I2C_CTRL_SET_PINS                VSF_HW_I2C_CTRL_SET_PINS
} vsf_i2c_ctrl_t;
#endif

typedef struct vsf_hw_i2c_pins_t {
    int8_t sda_pin;
    int8_t scl_pin;
} vsf_hw_i2c_pins_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif      // VSF_HAL_USE_I2C
#endif      // __HAL_DRIVER_ESPRESSIF_ESP32_I2C_H__
/* EOF */
