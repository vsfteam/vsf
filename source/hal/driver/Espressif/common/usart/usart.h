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

#ifndef __HAL_DRIVER_ESPRESSIF_ESP32_USART_H__
#define __HAL_DRIVER_ESPRESSIF_ESP32_USART_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_USART == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_USART_CFG_REIMPLEMENT_TYPE_MODE             ENABLED
#define VSF_USART_CFG_REIMPLEMENT_TYPE_CTRL             ENABLED
#define VSF_USART_CFG_REIMPLEMENT_MODE_TO_DATA_BITS     ENABLED

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_USART_CFG_REIMPLEMENT_TYPE_MODE == ENABLED
typedef enum vsf_usart_mode_t {
    // bits 0..1: parity
    VSF_USART_NO_PARITY                     = (0x0ul << 0),
    VSF_USART_EVEN_PARITY                   = (0x1ul << 0),
    VSF_USART_ODD_PARITY                    = (0x2ul << 0),

    // bits 2..3: stop bits
    VSF_USART_1_STOPBIT                     = (0x0ul << 2),
    VSF_USART_1_5_STOPBIT                   = (0x1ul << 2),
#define VSF_USART_1_5_STOPBIT               VSF_USART_1_5_STOPBIT
    VSF_USART_2_STOPBIT                     = (0x2ul << 2),
#define VSF_USART_2_STOPBIT                 VSF_USART_2_STOPBIT

    // bits 4..5: data length
    VSF_USART_8_BIT_LENGTH                  = (0x0ul << 4),
    VSF_USART_5_BIT_LENGTH                  = (0x1ul << 4),
#define VSF_USART_5_BIT_LENGTH              VSF_USART_5_BIT_LENGTH
    VSF_USART_6_BIT_LENGTH                  = (0x2ul << 4),
#define VSF_USART_6_BIT_LENGTH              VSF_USART_6_BIT_LENGTH
    VSF_USART_7_BIT_LENGTH                  = (0x3ul << 4),
#define VSF_USART_7_BIT_LENGTH              VSF_USART_7_BIT_LENGTH

    // bits 6..7: hardware flow control (strictly non-overlapping with TX/RX bits)
    VSF_USART_NO_HWCONTROL                  = (0x0ul << 6),
    VSF_USART_RTS_HWCONTROL                 = (0x1ul << 6),
#define VSF_USART_RTS_HWCONTROL             VSF_USART_RTS_HWCONTROL
    VSF_USART_CTS_HWCONTROL                 = (0x2ul << 6),
#define VSF_USART_CTS_HWCONTROL             VSF_USART_CTS_HWCONTROL
    VSF_USART_RTS_CTS_HWCONTROL             = (0x3ul << 6),
#define VSF_USART_RTS_CTS_HWCONTROL         VSF_USART_RTS_CTS_HWCONTROL

    // bit 8..9: TX/RX enable (default enabled = 0)
    VSF_USART_TX_ENABLE                     = (0x0ul << 8),
    VSF_USART_TX_DISABLE                    = (0x1ul << 8),
#define VSF_USART_TX_DISABLE                VSF_USART_TX_DISABLE
    VSF_USART_RX_ENABLE                     = (0x0ul << 9),
    VSF_USART_RX_DISABLE                    = (0x1ul << 9),
#define VSF_USART_RX_DISABLE                VSF_USART_RX_DISABLE

    // unsupported-as-no-op defaults kept for template mask completeness
    VSF_USART_SYNC_CLOCK_ENABLE             = (0x1ul << 10),
    VSF_USART_SYNC_CLOCK_DISABLE            = (0x0ul << 10),
    VSF_USART_HALF_DUPLEX_DISABLE           = (0x0ul << 11),
    VSF_USART_HALF_DUPLEX_ENABLE            = (0x1ul << 11),
    VSF_USART_TX_FIFO_THRESHOLD_EMPTY       = (0x0ul << 12),
    VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY  = (0x1ul << 12),
    VSF_USART_TX_FIFO_THRESHOLD_NOT_FULL    = (0x2ul << 12),
    VSF_USART_RX_FIFO_THRESHOLD_NOT_EMPTY   = (0x0ul << 14),
    VSF_USART_RX_FIFO_THRESHOLD_HALF_FULL   = (0x1ul << 14),
    VSF_USART_RX_FIFO_THRESHOLD_FULL        = (0x2ul << 14),
} vsf_usart_mode_t;

#define VSF_USART_PARITY_MASK               (VSF_USART_NO_PARITY | VSF_USART_EVEN_PARITY | VSF_USART_ODD_PARITY)
#define VSF_USART_STOPBIT_MASK              (VSF_USART_1_STOPBIT | VSF_USART_1_5_STOPBIT | VSF_USART_2_STOPBIT)
#define VSF_USART_BIT_LENGTH_MASK           (VSF_USART_5_BIT_LENGTH | VSF_USART_6_BIT_LENGTH | VSF_USART_7_BIT_LENGTH | VSF_USART_8_BIT_LENGTH)
#endif

#if VSF_USART_CFG_REIMPLEMENT_TYPE_CTRL == ENABLED
typedef enum vsf_usart_ctrl_t {
    VSF_USART_CTRL_SEND_BREAK               = (0x01ul << 0),
#define VSF_USART_CTRL_SEND_BREAK           VSF_USART_CTRL_SEND_BREAK
    VSF_USART_CTRL_SET_BREAK                = (0x01ul << 1),
#define VSF_USART_CTRL_SET_BREAK            VSF_USART_CTRL_SET_BREAK
    VSF_USART_CTRL_CLEAR_BREAK              = (0x01ul << 2),
#define VSF_USART_CTRL_CLEAR_BREAK          VSF_USART_CTRL_CLEAR_BREAK
    VSF_HW_USART_CTRL_SET_PINS              = (0x01ul << 10),
#define VSF_HW_USART_CTRL_SET_PINS          VSF_HW_USART_CTRL_SET_PINS
    VSF_HW_USART_CTRL_SET_LOOPBACK          = (0x01ul << 11),
#define VSF_HW_USART_CTRL_SET_LOOPBACK      VSF_HW_USART_CTRL_SET_LOOPBACK
} vsf_usart_ctrl_t;
#endif

typedef struct vsf_hw_usart_pins_t {
    int8_t tx_pin;
    int8_t rx_pin;
    int8_t rts_pin;
    int8_t cts_pin;
} vsf_hw_usart_pins_t;

static inline uint8_t vsf_usart_mode_to_data_bits(vsf_usart_mode_t mode)
{
    switch (mode & VSF_USART_BIT_LENGTH_MASK) {
    case VSF_USART_5_BIT_LENGTH:
        return 5;
    case VSF_USART_6_BIT_LENGTH:
        return 6;
    case VSF_USART_7_BIT_LENGTH:
        return 7;
    case VSF_USART_8_BIT_LENGTH:
        return 8;
    default:
        return 0;
    }
}

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif      // VSF_HAL_USE_USART
#endif      // __HAL_DRIVER_ESPRESSIF_ESP32_USART_H__
/* EOF */
