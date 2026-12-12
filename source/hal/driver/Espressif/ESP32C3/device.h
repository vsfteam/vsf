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

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

/*============================ MACROS ========================================*/

#if defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__)
#include "../common/device.h"
#else
#ifndef __HAL_DEVICE_ESPRESSIF_ESP32C3_H__
#define __HAL_DEVICE_ESPRESSIF_ESP32C3_H__

#define VSF_HW_GPIO_PIN_COUNT          22
#define VSF_HW_GPIO_FLASH_PIN_MASK     (0x7FULL << 11)
#define VSF_HW_GPIO_STRAPPING_PIN_MASK ((1ULL << 2) | (1ULL << 8) | (1ULL << 9))

#define VSF_HW_USART_MASK              (1UL << 1)
#define VSF_HW_USART1_TX_PIN           4
#define VSF_HW_USART1_RX_PIN           5

#define VSF_HW_SPI_MASK                (1UL << 2)
#define VSF_HW_SPI2_SCK_PIN            6
#define VSF_HW_SPI2_MISO_PIN           3
#define VSF_HW_SPI2_MOSI_PIN           7
#define VSF_HW_SPI2_CS_PIN             10

#define VSF_HW_I2C_COUNT               1
#define VSF_HW_I2C0_SDA_PIN            18
#define VSF_HW_I2C0_SCL_PIN            19

#define VSF_HW_TIMER_COUNT             2
#define VSF_HW_PWM0_GPIO_PIN           1

#include "../common/device.h"

#endif  // __HAL_DEVICE_ESPRESSIF_ESP32C3_H__
#endif  // __VSF_HEADER_ONLY_SHOW_ARCH_INFO__
/* EOF */
