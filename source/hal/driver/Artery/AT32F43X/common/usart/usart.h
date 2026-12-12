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

#ifndef __HAL_DRIVER_ARTERY_AT32F43X_USART_H__
#define __HAL_DRIVER_ARTERY_AT32F43X_USART_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_USART == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_USART_CFG_REIMPLEMENT_TYPE_MODE         ENABLED
#define VSF_USART_CFG_REIMPLEMENT_TYPE_IRQ_MASK     ENABLED
#define VSF_USART_CFG_REIMPLEMENT_TYPE_CTRL         ENABLED

/*============================ TYPES =========================================*/

#if VSF_USART_CFG_REIMPLEMENT_TYPE_MODE == ENABLED
typedef enum vsf_usart_mode_t {
    // 1: SLBEN(3) in USART_CTRL3, shift right by 2
    VSF_USART_HALF_DUPLEX_ENABLE                = (1 << 3) >> 2,
    VSF_USART_HALF_DUPLEX_DISABLE               = (0 << 3) >> 2,
#define VSF_USART_HALF_DUPLEX_ENABLE            VSF_USART_HALF_DUPLEX_ENABLE

    // 2..3: REN(2)/TEN(3) in USART_CTRL1
    VSF_USART_TX_ENABLE                         = (1 << 3),
    VSF_USART_TX_DISABLE                        = (0 << 3),
    VSF_USART_RX_ENABLE                         = (1 << 2),
    VSF_USART_RX_DISABLE                        = (0 << 2),
#define VSF_USART_TX_DISABLE                    VSF_USART_TX_DISABLE
#define VSF_USART_RX_DISABLE                    VSF_USART_RX_DISABLE

    // 6..7: RTSEN(8)/CTSEN(9) in USART_CTRL3, shift right by 2
    VSF_USART_NO_HWCONTROL                      = (0) >> 2,
    VSF_USART_RTS_HWCONTROL                     = (1 << 8) >> 2,
    VSF_USART_CTS_HWCONTROL                     = (1 << 9) >> 2,
    VSF_USART_RTS_CTS_HWCONTROL                 = VSF_USART_RTS_HWCONTROL
                                                | VSF_USART_CTS_HWCONTROL,
#define VSF_USART_RTS_HWCONTROL                 VSF_USART_RTS_HWCONTROL
#define VSF_USART_CTS_HWCONTROL                 VSF_USART_CTS_HWCONTROL
#define VSF_USART_RTS_CTS_HWCONTROL             VSF_USART_RTS_CTS_HWCONTROL

    // 9..10: PSEL(9)/PEN(10) in USART_CTRL1
    VSF_USART_NO_PARITY                         = (0 << 10),
    VSF_USART_ODD_PARITY                        = (1 << 10) | (1 << 9),
    VSF_USART_EVEN_PARITY                       = (1 << 10) | (0 << 9),

    // 12|28: DBN_L(12)/DBN_H(28) in USART_CTRL1
    VSF_USART_7_BIT_LENGTH                      = (0 << 12) | (1 << 28),
    VSF_USART_8_BIT_LENGTH                      = (0 << 12) | (0 << 28),
#define VSF_USART_7_BIT_LENGTH                  VSF_USART_7_BIT_LENGTH

    // 17..18: STOPBN(12..13) in USART_CTRL2, shift left by 5
    VSF_USART_0_5_STOPBIT                       = (1 << 12) << 5,
    VSF_USART_1_STOPBIT                         = (0 << 12) << 5,
    VSF_USART_1_5_STOPBIT                       = (3 << 12) << 5,
    VSF_USART_2_STOPBIT                         = (2 << 12) << 5,
#define VSF_USART_0_5_STOPBIT                   VSF_USART_0_5_STOPBIT
#define VSF_USART_1_5_STOPBIT                   VSF_USART_1_5_STOPBIT
#define VSF_USART_2_STOPBIT                     VSF_USART_2_STOPBIT

    // 16: CLKEN(11) in USART_CTRL2, shift left by 5
    VSF_USART_SYNC_CLOCK_ENABLE                 = (1 << 11) << 5,
    VSF_USART_SYNC_CLOCK_DISABLE                = (0 << 11) << 5,
    // 14..15: CLKPHA(9)/CLKPOL(10) in USART_CTRL2, shift left by 5
    VSF_USART_SYNC_CLOCK_POLARITY_LOW           = (0 << 10) << 5,
    VSF_USART_SYNC_CLOCK_POLARITY_HIGH          = (1 << 10) << 5,
    VSF_USART_SYNC_CLOCK_PHASE_1_EDGE           = (0 << 9) << 5,
    VSF_USART_SYNC_CLOCK_PHASE_2_EDGE           = (1 << 9) << 5,
    // 13: LBCP(8) in USART_CTRL2, shift left by 5
    VSF_USART_SYNC_CLOCK_LAST_BIT_ENABLE        = (1 << 8) << 5,
    VSF_USART_SYNC_CLOCK_LAST_BIT_DISABLE       = (0 << 8) << 5,
#define VSF_USART_SYNC_CLOCK_ENABLE             VSF_USART_SYNC_CLOCK_ENABLE
#define VSF_USART_SYNC_CLOCK_DISABLE            VSF_USART_SYNC_CLOCK_DISABLE
#define VSF_USART_SYNC_CLOCK_POLARITY_LOW       VSF_USART_SYNC_CLOCK_POLARITY_LOW
#define VSF_USART_SYNC_CLOCK_POLARITY_HIGH      VSF_USART_SYNC_CLOCK_POLARITY_HIGH
#define VSF_USART_SYNC_CLOCK_PHASE_1_EDGE       VSF_USART_SYNC_CLOCK_PHASE_1_EDGE
#define VSF_USART_SYNC_CLOCK_PHASE_2_EDGE       VSF_USART_SYNC_CLOCK_PHASE_2_EDGE
#define VSF_USART_SYNC_CLOCK_LAST_BIT_ENABLE    VSF_USART_SYNC_CLOCK_LAST_BIT_ENABLE
#define VSF_USART_SYNC_CLOCK_LAST_BIT_DISABLE   VSF_USART_SYNC_CLOCK_LAST_BIT_DISABLE
#define VSF_USART_SYNC_CLOCK_LAST_BIT_MASK      (VSF_USART_SYNC_CLOCK_LAST_BIT_ENABLE | VSF_USART_SYNC_CLOCK_LAST_BIT_DISABLE)

    // 20: TRPSWAP(15) in USART_CTRL2, shift left by 5
    VSF_USART_SWAP                              = (1 << 15) << 5,
#define VSF_USART_SWAP                          VSF_USART_SWAP

    __VSF_HW_USART_CTRL1_MASK                   = VSF_USART_8_BIT_LENGTH
                                                | VSF_USART_7_BIT_LENGTH
                                                | VSF_USART_NO_PARITY
                                                | VSF_USART_ODD_PARITY
                                                | VSF_USART_EVEN_PARITY
                                                | VSF_USART_TX_ENABLE
                                                | VSF_USART_RX_ENABLE,

    __VSF_HW_USART_CTRL2_MASK                   = VSF_USART_SYNC_CLOCK_ENABLE
                                                | VSF_USART_SYNC_CLOCK_DISABLE
                                                | VSF_USART_SYNC_CLOCK_POLARITY_LOW
                                                | VSF_USART_SYNC_CLOCK_POLARITY_HIGH
                                                | VSF_USART_SYNC_CLOCK_PHASE_1_EDGE
                                                | VSF_USART_SYNC_CLOCK_PHASE_2_EDGE
                                                | VSF_USART_SYNC_CLOCK_LAST_BIT_ENABLE
                                                | VSF_USART_SYNC_CLOCK_LAST_BIT_DISABLE
                                                | VSF_USART_0_5_STOPBIT
                                                | VSF_USART_1_STOPBIT
                                                | VSF_USART_1_5_STOPBIT
                                                | VSF_USART_2_STOPBIT
                                                | VSF_USART_SWAP,
    __VSF_HW_USART_CTRL2_SHIFT_BITS             = 5,

    __VSF_HW_USART_CTRL3_MASK                   = VSF_USART_RTS_CTS_HWCONTROL
                                                | VSF_USART_HALF_DUPLEX_ENABLE,
    __VSF_HW_USART_CTRL3_SHIFT_BITS             = 2,

    // not supported, allocate unused bits: 23..27 | 29..31
    VSF_USART_5_BIT_LENGTH                      = (1 << 23),
    VSF_USART_6_BIT_LENGTH                      = (2 << 23),
    VSF_USART_9_BIT_LENGTH                      = (3 << 23),
    VSF_USART_10_BIT_LENGTH                     = (4 << 23),
    VSF_USART_TX_FIFO_THRESHOLD_EMPTY           = (0 << 26),
#define VSF_USART_TX_FIFO_THRESHOLD_EMPTY       VSF_USART_TX_FIFO_THRESHOLD_EMPTY
    VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY      = (1 << 26),
    VSF_USART_TX_FIFO_THRESHOLD_NOT_FULL        = (2 << 26),
#define VSF_USART_TX_FIFO_THRESHOLD_NOT_FULL    VSF_USART_TX_FIFO_THRESHOLD_NOT_FULL
    VSF_USART_RX_FIFO_THRESHOLD_NOT_EMPTY       = (0 << 29),
#define VSF_USART_RX_FIFO_THRESHOLD_NOT_EMPTY   VSF_USART_RX_FIFO_THRESHOLD_NOT_EMPTY
    VSF_USART_RX_FIFO_THRESHOLD_HALF_FULL       = (1 << 29),
    VSF_USART_RX_FIFO_THRESHOLD_FULL            = (2 << 29),
#define VSF_USART_RX_FIFO_THRESHOLD_FULL        VSF_USART_RX_FIFO_THRESHOLD_FULL
    VSF_USART_FORCE_0_PARITY                    = (0 << 31),
    VSF_USART_FORCE_1_PARITY                    = (1 << 31),

    __VSF_HW_USART_NOT_SUPPORT_MASK             = VSF_USART_5_BIT_LENGTH
                                                | VSF_USART_6_BIT_LENGTH
                                                | VSF_USART_9_BIT_LENGTH
                                                | VSF_USART_10_BIT_LENGTH
                                                | VSF_USART_FORCE_0_PARITY
                                                | VSF_USART_FORCE_1_PARITY,
} vsf_usart_mode_t;
#endif

#if VSF_USART_CFG_REIMPLEMENT_TYPE_IRQ_MASK == ENABLED
typedef enum vsf_usart_irq_mask_t {
    // DMA completion (virtual bits)
    VSF_USART_IRQ_MASK_TX_CPL           = (1 << 12),
    VSF_USART_IRQ_MASK_RX_CPL           = (1 << 13),

    // usart fifo / status interrupts matching USART_STS & USART_CTRL1[7:4]
    // 7: TDBE(7) in USART_STS | TDBEIEN(7) in USART_CTRL1
    VSF_USART_IRQ_MASK_TX               = (1 << 7),
    // 6: TDC(6) in USART_STS | TDCIEN(6) in USART_CTRL1
    VSF_USART_IRQ_MASK_TX_IDLE          = (1 << 6),
#define VSF_USART_IRQ_MASK_TX_IDLE      VSF_USART_IRQ_MASK_TX_IDLE
    // 5: RDBF(5) in USART_STS | RDBFIEN(5) in USART_CTRL1
    VSF_USART_IRQ_MASK_RX               = (1 << 5),
    // 4: IDLEF(4) in USART_STS | IDLEIEN(4) in USART_CTRL1
    VSF_USART_IRQ_MASK_RX_IDLE          = (1 << 4),
#define VSF_USART_IRQ_MASK_RX_IDLE      VSF_USART_IRQ_MASK_RX_IDLE

    // 11: not supported in AT32F435 hardware, keep placeholder bit
    VSF_USART_IRQ_MASK_RX_TIMEOUT       = (1 << 11),

    // 9: CTSCF(9) in USART_STS | CTSCFIEN(10) in USART_CTRL3
    VSF_USART_IRQ_MASK_CTS              = (1 << 9),

    // Error interrupts
    // 1: FERR(1) in USART_STS | ERRIEN(0) in USART_CTRL3
    VSF_USART_IRQ_MASK_FRAME_ERR        = (1 << 1),
    // 2: NERR(2) in USART_STS | ERRIEN(0) in USART_CTRL3
    VSF_USART_IRQ_MASK_NOISE_ERR        = (1 << 2),
    // 3: ROERR(3) in USART_STS | ERRIEN(0) in USART_CTRL3
    VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR  = (1 << 3),
    // 0: PERR(0) in USART_STS | PERRIEN(8) in USART_CTRL1
    VSF_USART_IRQ_MASK_PARITY_ERR       = (1 << 0),
    // 8: BFF(8) in USART_STS | BFIEN(6) in USART_CTRL2
    VSF_USART_IRQ_MASK_BREAK_ERR        = (1 << 8),

    __VSF_HW_USART_IRQ_MASK_CTRL1       = VSF_USART_IRQ_MASK_TX
                                        | VSF_USART_IRQ_MASK_TX_IDLE
                                        | VSF_USART_IRQ_MASK_RX
                                        | VSF_USART_IRQ_MASK_RX_IDLE,
} vsf_usart_irq_mask_t;
#endif

#if VSF_USART_CFG_REIMPLEMENT_TYPE_CTRL == ENABLED
typedef enum vsf_usart_ctrl_t {
    // 0: SBF in USART_CTRL1
    VSF_USART_CTRL_SEND_BREAK           = (1 << 0),
#define VSF_USART_CTRL_SEND_BREAK       VSF_USART_CTRL_SEND_BREAK

    __VSF_HW_USART_SUPPORT_CMD_MASK     = VSF_USART_CTRL_SEND_BREAK,

    // not supported
    VSF_USART_CTRL_SET_BREAK            = (1 << 8),
    VSF_USART_CTRL_CLEAR_BREAK          = (1 << 9),
} vsf_usart_ctrl_t;
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif      // VSF_HAL_USE_USART
#endif      // __HAL_DRIVER_ARTERY_AT32F43X_USART_H__
/* EOF */
