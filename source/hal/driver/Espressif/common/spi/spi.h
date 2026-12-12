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

#ifndef __HAL_DRIVER_ESPRESSIF_ESP32_SPI_H__
#define __HAL_DRIVER_ESPRESSIF_ESP32_SPI_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_SPI == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_SPI_CFG_REIMPLEMENT_TYPE_CTRL ENABLED

/**
 * ESP32 SPI Slave DMA hardware constraints:
 * - RX DMA buffer MUST be 4-byte aligned and located in DMA-capable internal DRAM.
 * - Transfer byte length MUST be a multiple of 4 bytes (otherwise DMA overwrites
 *   up to the end of the 32-bit word containing the last byte).
 */
#define VSF_HW_SPI_SLAVE_DMA_BUFFER_ALIGN 4U
#define VSF_HW_SPI_SLAVE_DMA_LENGTH_ALIGN 4U

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_SPI_CFG_REIMPLEMENT_TYPE_CTRL == ENABLED
typedef enum vsf_spi_ctrl_t {
    __VSF_SPI_CTRL_DUMMY = 0,
    VSF_HW_SPI_CTRL_SET_PINS = (0x1ul << 10),
#define VSF_HW_SPI_CTRL_SET_PINS VSF_HW_SPI_CTRL_SET_PINS
    VSF_HW_SPI_CTRL_GET_SLAVE_ARMED = (0x1ul << 11),
#define VSF_HW_SPI_CTRL_GET_SLAVE_ARMED VSF_HW_SPI_CTRL_GET_SLAVE_ARMED
} vsf_spi_ctrl_t;
#endif

typedef struct vsf_hw_spi_pins_t {
    int8_t sck_pin;
    int8_t miso_pin;
    int8_t mosi_pin;
    int8_t cs_pin;
} vsf_hw_spi_pins_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif  // VSF_HAL_USE_SPI
#endif  // __HAL_DRIVER_ESPRESSIF_ESP32_SPI_H__
/* EOF */
