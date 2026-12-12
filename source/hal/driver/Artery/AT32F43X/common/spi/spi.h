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

#ifndef __HAL_DRIVER_ARTERY_AT32F43X_SPI_H__
#define __HAL_DRIVER_ARTERY_AT32F43X_SPI_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_SPI == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_SPI_CFG_REIMPLEMENT_TYPE_MODE     ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_TYPE_IRQ_MASK ENABLED

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_SPI_CFG_REIMPLEMENT_TYPE_MODE == ENABLED
typedef enum vsf_spi_mode_t {
    // 2: SPI_CTRL1.MSTEN(2)
    VSF_SPI_MASTER = 1 << 2,
    VSF_SPI_SLAVE = 0 << 2,

    // 7: SPI_CTRL1.LTF(7)
    VSF_SPI_MSB_FIRST = 0 << 7,
    VSF_SPI_LSB_FIRST = 1 << 7,

    // 0..1: SPI_CTRL1.CLKPHA(0) | CLKPOL(1)
    VSF_SPI_MODE_0 = 0x00ul,
    VSF_SPI_MODE_1 = 0x01ul,
    VSF_SPI_MODE_2 = 0x02ul,
    VSF_SPI_MODE_3 = 0x03ul,

    // 9: SPI_CTRL1.SWCSEN(9)
    VSF_SPI_CS_SOFTWARE_MODE = 1 << 9,
    // 18: SPI_CTRL2.HWCSOE(2) << 16
    VSF_SPI_CS_HARDWARE_MODE = 1 << 18,

    // 20: SPI_CTRL2.TIEN(4) << 16
    VSF_SPI_MOTOROLA_MODE = (0 << 20),
    VSF_SPI_TI_MODE = (1 << 20),
#define VSF_SPI_MOTOROLA_MODE    VSF_SPI_MOTOROLA_MODE
#define VSF_SPI_TI_MODE          VSF_SPI_TI_MODE
#define VSF_SPI_MOTOROLA_TI_MASK (VSF_SPI_MOTOROLA_MODE | VSF_SPI_TI_MODE)

    // 11: SPI_CTRL1.FBN(11)
    VSF_SPI_DATASIZE_8 = 0 << 11,
    VSF_SPI_DATASIZE_16 = 1 << 11,
#define VSF_SPI_DATASIZE_16 VSF_SPI_DATASIZE_16
    // 27: not supported by hardware
    VSF_SPI_DATASIZE_32 = 1 << 27,

    VSF_SPI_DATALINE_2_LINE_FULL_DUPLEX = 0,
    // 10: SPI_CTRL1.ORA(10)
    VSF_SPI_DATALINE_2_LINE_RX_ONLY = 1 << 10,
    // 15: SPI_CTRL1.SLBEN(15)
    VSF_SPI_DATALINE_1_LINE_HALF_DUPLEX = 1 << 15,
#define VSF_SPI_DATALINE_2_LINE_FULL_DUPLEX VSF_SPI_DATALINE_2_LINE_FULL_DUPLEX
#define VSF_SPI_DATALINE_2_LINE_RX_ONLY     VSF_SPI_DATALINE_2_LINE_RX_ONLY
#define VSF_SPI_DATALINE_1_LINE_HALF_DUPLEX VSF_SPI_DATALINE_1_LINE_HALF_DUPLEX

    // 13: SPI_CTRL1.CCEN(13)
    VSF_SPI_CRC_DISABLED = 0 << 13,
    VSF_SPI_CRC_ENABLED = 1 << 13,

    // 1: SPI_CTRL1.CLKPOL(1)
    VSF_SPI_CPOL_LOW = 0 << 1,
#define VSF_SPI_CPOL_LOW VSF_SPI_CPOL_LOW
    VSF_SPI_CPOL_HIGH = 1 << 1,
#define VSF_SPI_CPOL_HIGH VSF_SPI_CPOL_HIGH
    // 0: SPI_CTRL1.CLKPHA(0)
    VSF_SPI_CPHA_LOW = 0 << 0,
#define VSF_SPI_CPHA_LOW VSF_SPI_CPHA_LOW
    VSF_SPI_CPHA_HIGH = 1 << 0,
#define VSF_SPI_CPHA_HIGH VSF_SPI_CPHA_HIGH

    __VSF_HW_SPI_CTRL1_MASK = VSF_SPI_MASTER | VSF_SPI_SLAVE | VSF_SPI_MSB_FIRST | VSF_SPI_LSB_FIRST |
        VSF_SPI_CPOL_LOW | VSF_SPI_CPOL_HIGH | VSF_SPI_CPHA_LOW | VSF_SPI_CPHA_HIGH | VSF_SPI_CS_SOFTWARE_MODE |
        VSF_SPI_DATASIZE_8 | VSF_SPI_DATASIZE_16 | VSF_SPI_DATALINE_2_LINE_FULL_DUPLEX |
        VSF_SPI_DATALINE_2_LINE_RX_ONLY | VSF_SPI_DATALINE_1_LINE_HALF_DUPLEX | VSF_SPI_CRC_DISABLED |
        VSF_SPI_CRC_ENABLED,
    __VSF_HW_SPI_CTRL2_MASK = VSF_SPI_CS_HARDWARE_MODE | VSF_SPI_TI_MODE | VSF_SPI_MOTOROLA_MODE,
} vsf_spi_mode_t;
#endif

#if VSF_SPI_CFG_REIMPLEMENT_TYPE_IRQ_MASK == ENABLED
typedef enum vsf_spi_irq_mask_t {
    // 1: SPI_STS.TDBE(1)
    VSF_SPI_IRQ_MASK_TX = 1 << 1,
    // 0: SPI_STS.RDBF(0)
    VSF_SPI_IRQ_MASK_RX = 1 << 0,
    // 9: virtual, DMA TX complete
    VSF_SPI_IRQ_MASK_TX_CPL = 1 << 9,
    // 10: virtual, DMA RX complete
    VSF_SPI_IRQ_MASK_RX_CPL = 1 << 10,
    // 6: SPI_STS.ROERR(6)
    VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR = 1 << 6,
    // 4: SPI_STS.CCERR(4)
    VSF_SPI_IRQ_MASK_CRC_ERR = 1 << 4,
} vsf_spi_irq_mask_t;
#endif

/*============================ INCLUDES ======================================*/

#ifdef __cplusplus
}
#endif

#endif  // VSF_HAL_USE_SPI
#endif  // __HAL_DRIVER_ARTERY_AT32F43X_SPI_H__
/* EOF */
