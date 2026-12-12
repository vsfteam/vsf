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

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

/*============================ MACROS ========================================*/

#if defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__)
#include "../common/device.h"
#else
#ifndef __HAL_DEVICE_ESPRESSIF_ESP32_H__
#define __HAL_DEVICE_ESPRESSIF_ESP32_H__

#define VSF_HW_GPIO_PIN_COUNT           40
#define VSF_HW_GPIO_FLASH_PIN_MASK      (0x3FULL << 6)
#define VSF_HW_GPIO_INPUT_ONLY_PIN_MASK (0x3FULL << 34)
#define VSF_HW_GPIO_STRAPPING_PIN_MASK  ((1ULL << 0) | (1ULL << 2) | (1ULL << 5) | (1ULL << 12) | (1ULL << 15))
#define VSF_HW_GPIO_MISSING_PIN_MASK    ((1ULL << 24) | (1ULL << 28) | (1ULL << 29) | (1ULL << 30) | (1ULL << 31))

#define VSF_HW_USART1_TX_PIN            17
#define VSF_HW_USART1_RX_PIN            16
#define VSF_HW_USART2_TX_PIN            25
#define VSF_HW_USART2_RX_PIN            26

#define VSF_HW_SPI2_SCK_PIN             14
#define VSF_HW_SPI2_MISO_PIN            12
#define VSF_HW_SPI2_MOSI_PIN            13
#define VSF_HW_SPI2_CS_PIN              15
#define VSF_HW_SPI3_SCK_PIN             18
#define VSF_HW_SPI3_MISO_PIN            19
#define VSF_HW_SPI3_MOSI_PIN            23
#define VSF_HW_SPI3_CS_PIN              27

#define VSF_HW_I2C0_SDA_PIN             21
#define VSF_HW_I2C0_SCL_PIN             22
#define VSF_HW_I2C1_SDA_PIN             33
#define VSF_HW_I2C1_SCL_PIN             32

#include "../common/device.h"

#endif  // __HAL_DEVICE_ESPRESSIF_ESP32_H__
#endif  // __VSF_HEADER_ONLY_SHOW_ARCH_INFO__
/* EOF */
