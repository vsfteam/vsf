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

#ifndef __HAL_DRIVER_ARTERY_AT32F43X_I2C_H__
#define __HAL_DRIVER_ARTERY_AT32F43X_I2C_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_I2C == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_I2C_CFG_REIMPLEMENT_TYPE_IRQ_MASK           ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_TYPE_CMD                ENABLED

/*============================ TYPES =========================================*/

#if VSF_I2C_CFG_REIMPLEMENT_TYPE_CMD == ENABLED
typedef enum vsf_i2c_cmd_t {
    // 10: I2C_CTRL2.DIR(10)
    VSF_I2C_CMD_WRITE                                   = (0 << 10),
    VSF_I2C_CMD_READ                                    = (1 << 10),

    // 13: I2C_CTRL2.GENSTART(13)
    VSF_I2C_CMD_START                                   = (1 << 13),
    VSF_I2C_CMD_NO_START                                = (0 << 13),
    VSF_I2C_CMD_RESTART                                 = (1 << 13),
    VSF_I2C_CMD_NO_RESTART                              = (0 << 13),

    // 14: I2C_CTRL2.GENSTOP(14)
    VSF_I2C_CMD_STOP                                    = (1 << 14),
    VSF_I2C_CMD_NO_STOP                                 = (0 << 14),

    // 11: I2C_CTRL2.ADDR10(11)
    VSF_I2C_CMD_7_BITS                                  = (0 << 11),
    VSF_I2C_CMD_10_BITS                                 = (1 << 11),

    __VSF_HW_I2C_CMD_MASK                               = VSF_I2C_CMD_READ
                                                        | VSF_I2C_CMD_WRITE
                                                        | VSF_I2C_CMD_START
                                                        | VSF_I2C_CMD_RESTART
                                                        | VSF_I2C_CMD_STOP
                                                        | VSF_I2C_CMD_7_BITS
                                                        | VSF_I2C_CMD_10_BITS,
} vsf_i2c_cmd_t;
#endif

#if VSF_I2C_CFG_REIMPLEMENT_TYPE_IRQ_MASK == ENABLED
typedef enum vsf_i2c_irq_mask_t {
    // 1: I2C_STS.TDIS(1) | I2C_CTRL1.TDIEN(1)
    VSF_I2C_IRQ_MASK_MASTER_TX                          = (1 << 1),
    // 2: I2C_STS.RDBF(2) | I2C_CTRL1.RDIEN(2)
    VSF_I2C_IRQ_MASK_MASTER_RX                          = (1 << 2),
    // 24: virtual
    VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE           = (1 << 24),
    // 9: I2C_STS.ARLOST(9)
    VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST            = (1 << 9),
    // 25: virtual, I2C_STS.ACKFAIL(4) while addressing
    VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK                = (1 << 25),
    // 26: virtual, I2C_STS.ACKFAIL(4) while transmitting data
    VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT              = (1 << 26),

    // virtual unsupported master start/stop detect placeholders
    VSF_I2C_IRQ_MASK_MASTER_START_OR_RESTART_DETECT     = (1 << 29),
    VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT                 = (1 << 30),

    // 27: virtual
    VSF_I2C_IRQ_MASK_SLAVE_START_OR_RESTART_DETECT      = (1 << 27),
    // 5: I2C_STS.STOPF(5) | I2C_CTRL1.STOPIEN(5)
    VSF_I2C_IRQ_MASK_SLAVE_STOP_DETECT                  = (1 << 5),
    // 3: I2C_STS.ADDRF(3) | I2C_CTRL1.ADDRIEN(3)
    VSF_I2C_IRQ_MASK_SLAVE_ADDRESS_ACK                  = (1 << 3),
    VSF_I2C_IRQ_MASK_SLAVE_TX                           = VSF_I2C_IRQ_MASK_MASTER_TX,
    VSF_I2C_IRQ_MASK_SLAVE_RX                           = VSF_I2C_IRQ_MASK_MASTER_RX,
    // 28: virtual
    VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE            = (1 << 28),

    __VSF_HW_I2C_VIRTUAL_MASK                           = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE
                                                        | VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK
                                                        | VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT
                                                        | VSF_I2C_IRQ_MASK_MASTER_START_OR_RESTART_DETECT
                                                        | VSF_I2C_IRQ_MASK_SLAVE_START_OR_RESTART_DETECT
                                                        | VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE
                                                        | VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST
                                                        | VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT,

    __VSF_HW_I2C_CTRL1_IRQ_MASK                         = (1 << 1)      // TDIEN
                                                        | (1 << 2)      // RDIEN
                                                        | (1 << 3)      // ADDRIEN
                                                        | (1 << 4)      // ACKFAILIEN
                                                        | (1 << 5)      // STOPIEN
                                                        | (1 << 6)      // TDCIEN
                                                        | (1 << 7),     // ERRIEN
} vsf_i2c_irq_mask_t;
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif      // VSF_HAL_USE_I2C
#endif      // __HAL_DRIVER_ARTERY_AT32F43X_I2C_H__
/* EOF */
