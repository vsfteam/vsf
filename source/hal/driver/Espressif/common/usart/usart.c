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

#if VSF_HAL_USE_USART == ENABLED

#include "hal/vsf_hal.h"

#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_intr_alloc.h"
#include "hal/uart_hal.h"
#if defined(__has_include) && __has_include("hal/uart_periph.h")
#   include "hal/uart_periph.h"
#else
#   include "soc/uart_periph.h"
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_HW_USART_CFG_MULTI_CLASS
#   define VSF_HW_USART_CFG_MULTI_CLASS         VSF_USART_CFG_MULTI_CLASS
#endif

#ifndef VSF_HW_USART_RX_FULL_THR_MAX
#   define VSF_HW_USART_RX_FULL_THR_MAX         64U
#endif
#ifndef VSF_HW_USART_TX_EMPTY_THR
#   define VSF_HW_USART_TX_EMPTY_THR            16U
#endif
#ifndef VSF_HW_USART_RX_TOUT_DEFAULT
#   define VSF_HW_USART_RX_TOUT_DEFAULT         10U
#endif

#define VSF_HW_USART_ERR_INTR_MASK              \
    (UART_INTR_RXFIFO_OVF | UART_INTR_FRAM_ERR | UART_INTR_PARITY_ERR | UART_INTR_BRK_DET)

#define VSF_USART_CFG_IMP_PREFIX                vsf_hw
#define VSF_USART_CFG_IMP_UPCASE_PREFIX         VSF_HW

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) {
#if VSF_HW_USART_CFG_MULTI_CLASS == ENABLED
    vsf_usart_t             vsf_usart;
#endif
    uart_port_t             port;
    vsf_hw_usart_pins_t     pins;
    vsf_usart_cfg_t         cfg;
    vsf_usart_irq_mask_t    irq_mask;
    uart_hal_context_t      hal;
    intr_handle_t           intr_handle;
    struct {
        volatile bool           is_installed;
        volatile bool           is_enabled;
    } state;
    struct {
        uint8_t                 *buf;
        uint32_t                total;
        volatile uint32_t       done;
        volatile bool           active;
    } rx;
    struct {
        const uint8_t           *buf;
        uint32_t                total;
        volatile uint32_t       done;
        volatile bool           active;
    } tx;
} VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_usart_notify(vsf_hw_usart_t *usart_ptr, vsf_usart_irq_mask_t events)
{
    vsf_usart_irq_mask_t active = events & usart_ptr->irq_mask;
    if ((active != 0) && (usart_ptr->cfg.isr.handler_fn != NULL)) {
        usart_ptr->cfg.isr.handler_fn(usart_ptr->cfg.isr.target_ptr,
                                      (vsf_usart_t *)usart_ptr, active);
    }
}

static uint32_t __vsf_hw_usart_rx_thr(uint32_t rem)
{
    if (rem == 0U) {
        return 1U;
    }
    return (rem > VSF_HW_USART_RX_FULL_THR_MAX) ? VSF_HW_USART_RX_FULL_THR_MAX : rem;
}

static void __vsf_hw_usart_sync_rx_intr(vsf_hw_usart_t *usart_ptr)
{
    if (!usart_ptr->state.is_installed) {
        return;
    }

    uint32_t err_mask = 0U;
    if (usart_ptr->irq_mask & VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR) {
        err_mask |= UART_INTR_RXFIFO_OVF;
    }
    if (usart_ptr->irq_mask & VSF_USART_IRQ_MASK_FRAME_ERR) {
        err_mask |= UART_INTR_FRAM_ERR;
    }
    if (usart_ptr->irq_mask & VSF_USART_IRQ_MASK_PARITY_ERR) {
        err_mask |= UART_INTR_PARITY_ERR;
    }
    if (usart_ptr->irq_mask & VSF_USART_IRQ_MASK_BREAK_ERR) {
        err_mask |= UART_INTR_BRK_DET;
    }

    uart_hal_disable_intr_mask(&usart_ptr->hal, VSF_HW_USART_ERR_INTR_MASK);
    if (usart_ptr->state.is_enabled && (err_mask != 0U)) {
        uart_hal_ena_intr_mask(&usart_ptr->hal, err_mask);
    }

    bool need_rx = usart_ptr->state.is_enabled &&
                   (usart_ptr->rx.active ||
                    ((usart_ptr->irq_mask & (VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_RX_TIMEOUT)) != 0));
    if (need_rx) {
        uint32_t thr = usart_ptr->rx.active
                           ? __vsf_hw_usart_rx_thr(usart_ptr->rx.total - usart_ptr->rx.done)
                           : 1U;
        uart_hal_set_rxfifo_full_thr(&usart_ptr->hal, thr);
        uart_hal_ena_intr_mask(&usart_ptr->hal, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
    } else {
        uart_hal_disable_intr_mask(&usart_ptr->hal, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
    }
}

static void __vsf_hw_usart_drain_rx(vsf_hw_usart_t *usart_ptr, bool timeout_flag)
{
    if (!usart_ptr->state.is_enabled) {
        return;
    }

    if (usart_ptr->rx.active) {
        uint32_t avail = uart_hal_get_rxfifo_len(&usart_ptr->hal);
        uint32_t rem = usart_ptr->rx.total - usart_ptr->rx.done;
        uint32_t to_read = (avail < rem) ? avail : rem;
        if (to_read > 0U) {
            int rd_len = (int)to_read;
            uart_hal_read_rxfifo(&usart_ptr->hal, usart_ptr->rx.buf + usart_ptr->rx.done, &rd_len);
            if (rd_len > 0) {
                usart_ptr->rx.done += (uint32_t)rd_len;
            }
        }
        if (usart_ptr->rx.done >= usart_ptr->rx.total) {
            usart_ptr->rx.active = false;
            __vsf_hw_usart_sync_rx_intr(usart_ptr);
            __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_RX_CPL);
        } else {
            uart_hal_set_rxfifo_full_thr(&usart_ptr->hal,
                                         __vsf_hw_usart_rx_thr(usart_ptr->rx.total - usart_ptr->rx.done));
            if (timeout_flag) {
                __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_RX_TIMEOUT);
            }
        }
    } else {
        uint32_t avail = uart_hal_get_rxfifo_len(&usart_ptr->hal);
        if (avail > 0U) {
            vsf_usart_irq_mask_t evt = VSF_USART_IRQ_MASK_RX;
            if (timeout_flag) {
                evt |= VSF_USART_IRQ_MASK_RX_TIMEOUT;
            }
            __vsf_hw_usart_notify(usart_ptr, evt);
            if (!usart_ptr->rx.active && (uart_hal_get_rxfifo_len(&usart_ptr->hal) > 0U)) {
                /* Prevent level-triggered RX interrupt storm if handler deferred reading. */
                uart_hal_disable_intr_mask(&usart_ptr->hal, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
            }
        }
    }
}

static void __vsf_hw_usart_feed_tx(vsf_hw_usart_t *usart_ptr, bool tx_done_flag)
{
    if (!usart_ptr->state.is_enabled || !usart_ptr->tx.active) {
        uart_hal_disable_intr_mask(&usart_ptr->hal, UART_INTR_TXFIFO_EMPTY | UART_INTR_TX_DONE);
        return;
    }

    uint32_t rem = usart_ptr->tx.total - usart_ptr->tx.done;
    if (rem > 0U) {
        uint32_t written = 0U;
        uart_hal_write_txfifo(&usart_ptr->hal, usart_ptr->tx.buf + usart_ptr->tx.done, rem, &written);
        usart_ptr->tx.done += written;
    }

    if (usart_ptr->tx.done >= usart_ptr->tx.total) {
        uart_hal_disable_intr_mask(&usart_ptr->hal, UART_INTR_TXFIFO_EMPTY);
        if (tx_done_flag || uart_hal_is_tx_idle(&usart_ptr->hal)) {
            uart_hal_disable_intr_mask(&usart_ptr->hal, UART_INTR_TX_DONE);
            usart_ptr->tx.active = false;
            __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_TX_CPL);
        } else {
            uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_INTR_TX_DONE);
            uart_hal_ena_intr_mask(&usart_ptr->hal, UART_INTR_TX_DONE);
        }
    } else {
        uart_hal_ena_intr_mask(&usart_ptr->hal, UART_INTR_TXFIFO_EMPTY);
    }
}

static void __vsf_hw_usart_isr(void *arg)
{
    vsf_hw_usart_t *usart_ptr = (vsf_hw_usart_t *)arg;
    uint32_t st = uart_hal_get_intsts_mask(&usart_ptr->hal);
    if (st == 0U) {
        return;
    }

    uintptr_t irq_state = vsf_hal_irq_enter();

    if (st & UART_INTR_RXFIFO_OVF) {
        uart_hal_rxfifo_rst(&usart_ptr->hal);
        uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_INTR_RXFIFO_OVF);
        __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR);
    }
    if (st & UART_INTR_FRAM_ERR) {
        uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_INTR_FRAM_ERR);
        __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_FRAME_ERR);
    }
    if (st & UART_INTR_PARITY_ERR) {
        uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_INTR_PARITY_ERR);
        __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_PARITY_ERR);
    }
    if (st & UART_INTR_BRK_DET) {
        uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_INTR_BRK_DET);
        __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_BREAK_ERR);
    }

    if (st & (UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT)) {
        bool tout = ((st & UART_INTR_RXFIFO_TOUT) != 0U);
        __vsf_hw_usart_drain_rx(usart_ptr, tout);
        uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
    }

    if (st & (UART_INTR_TXFIFO_EMPTY | UART_INTR_TX_DONE)) {
        bool tx_done = ((st & UART_INTR_TX_DONE) != 0U);
        uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_INTR_TXFIFO_EMPTY | UART_INTR_TX_DONE);
        __vsf_hw_usart_feed_tx(usart_ptr, tx_done);
    }

    uint32_t unhandled = st & ~(UART_INTR_RXFIFO_OVF | UART_INTR_FRAM_ERR | UART_INTR_PARITY_ERR |
                                UART_INTR_BRK_DET | UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT |
                                UART_INTR_TXFIFO_EMPTY | UART_INTR_TX_DONE);
    if (unhandled != 0U) {
        uart_hal_clr_intsts_mask(&usart_ptr->hal, unhandled);
    }

    vsf_hal_irq_leave(irq_state);
}

static uart_hw_flowcontrol_t __vsf_hw_usart_flow_ctrl(vsf_usart_mode_t mode, const vsf_hw_usart_pins_t *pins)
{
    uint32_t hw = mode & VSF_USART_HWCONTROL_MASK;
    if ((hw == VSF_USART_RTS_CTS_HWCONTROL) && (pins->rts_pin >= 0) && (pins->cts_pin >= 0)) {
        return UART_HW_FLOWCTRL_CTS_RTS;
    } else if ((hw == VSF_USART_RTS_HWCONTROL) && (pins->rts_pin >= 0)) {
        return UART_HW_FLOWCTRL_RTS;
    } else if ((hw == VSF_USART_CTS_HWCONTROL) && (pins->cts_pin >= 0)) {
        return UART_HW_FLOWCTRL_CTS;
    }
    return UART_HW_FLOWCTRL_DISABLE;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_init)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if ((cfg_ptr->baudrate == 0) || (cfg_ptr->baudrate > SOC_UART_BITRATE_MAX)) {
        return VSF_ERR_NOT_SUPPORT;
    }

    uart_word_length_t word_len = UART_DATA_8_BITS;
    switch (cfg_ptr->mode & VSF_USART_BIT_LENGTH_MASK) {
    case VSF_USART_5_BIT_LENGTH:    word_len = UART_DATA_5_BITS; break;
    case VSF_USART_6_BIT_LENGTH:    word_len = UART_DATA_6_BITS; break;
    case VSF_USART_7_BIT_LENGTH:    word_len = UART_DATA_7_BITS; break;
    case VSF_USART_8_BIT_LENGTH:
    default:                        word_len = UART_DATA_8_BITS; break;
    }

    uart_parity_t parity = UART_PARITY_DISABLE;
    switch (cfg_ptr->mode & VSF_USART_PARITY_MASK) {
    case VSF_USART_EVEN_PARITY:     parity = UART_PARITY_EVEN;    break;
    case VSF_USART_ODD_PARITY:      parity = UART_PARITY_ODD;     break;
    case VSF_USART_NO_PARITY:
    default:                        parity = UART_PARITY_DISABLE; break;
    }

    uart_stop_bits_t stop_bits = UART_STOP_BITS_1;
    switch (cfg_ptr->mode & VSF_USART_STOPBIT_MASK) {
    case VSF_USART_1_5_STOPBIT:     stop_bits = UART_STOP_BITS_1_5; break;
    case VSF_USART_2_STOPBIT:       stop_bits = UART_STOP_BITS_2;   break;
    case VSF_USART_1_STOPBIT:
    default:                        stop_bits = UART_STOP_BITS_1;   break;
    }

    uart_hw_flowcontrol_t flow = __vsf_hw_usart_flow_ctrl(cfg_ptr->mode, &usart_ptr->pins);

    uart_config_t uart_cfg = {
        .baud_rate              = (int)cfg_ptr->baudrate,
        .data_bits              = word_len,
        .parity                 = parity,
        .stop_bits              = stop_bits,
        .flow_ctrl              = flow,
        .rx_flow_ctrl_thresh    = 64,
        .source_clk             = UART_SCLK_DEFAULT,
    };

    if (uart_param_config(usart_ptr->port, &uart_cfg) != ESP_OK) {
        return VSF_ERR_FAIL;
    }
    if (uart_set_pin(usart_ptr->port,
                     usart_ptr->pins.tx_pin,
                     usart_ptr->pins.rx_pin,
                     (flow & UART_HW_FLOWCTRL_RTS) ? usart_ptr->pins.rts_pin : UART_PIN_NO_CHANGE,
                     (flow & UART_HW_FLOWCTRL_CTS) ? usart_ptr->pins.cts_pin : UART_PIN_NO_CHANGE) != ESP_OK) {
        return VSF_ERR_FAIL;
    }

    usart_ptr->hal.dev = UART_LL_GET_HW(usart_ptr->port);
    uart_hal_disable_intr_mask(&usart_ptr->hal, UART_LL_INTR_MASK);
    uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_LL_INTR_MASK);
    uart_hal_rxfifo_rst(&usart_ptr->hal);
    uart_hal_txfifo_rst(&usart_ptr->hal);
    uart_hal_set_txfifo_empty_thr(&usart_ptr->hal, VSF_HW_USART_TX_EMPTY_THR);
    uart_hal_set_rxfifo_full_thr(&usart_ptr->hal, 1U);

    uint8_t rx_tout = ((cfg_ptr->rx_timeout > 0U) && (cfg_ptr->rx_timeout <= 126U))
                          ? (uint8_t)cfg_ptr->rx_timeout
                          : (uint8_t)VSF_HW_USART_RX_TOUT_DEFAULT;
    (void)uart_set_rx_timeout(usart_ptr->port, rx_tout);

    if (usart_ptr->intr_handle == NULL) {
        esp_err_t err = esp_intr_alloc_intrstatus(
            uart_periph_signal[usart_ptr->port].irq,
            ESP_INTR_FLAG_LOWMED,
            (uint32_t)uart_hal_get_intr_status_reg(&usart_ptr->hal),
            UART_LL_INTR_MASK,
            __vsf_hw_usart_isr,
            usart_ptr,
            &usart_ptr->intr_handle
        );
        if (err != ESP_OK) {
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }
    }

    usart_ptr->cfg = *cfg_ptr;
    usart_ptr->rx.active = false;
    usart_ptr->tx.active = false;
    usart_ptr->rx.done = 0;
    usart_ptr->tx.done = 0;
    usart_ptr->state.is_installed = true;

    __vsf_hw_usart_sync_rx_intr(usart_ptr);
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_fini)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);

    usart_ptr->state.is_enabled = false;
    usart_ptr->rx.active = false;
    usart_ptr->tx.active = false;
    usart_ptr->irq_mask = 0;

    if (usart_ptr->state.is_installed) {
        uart_hal_disable_intr_mask(&usart_ptr->hal, UART_LL_INTR_MASK);
        uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_LL_INTR_MASK);
        if (usart_ptr->intr_handle != NULL) {
            (void)esp_intr_free(usart_ptr->intr_handle);
            usart_ptr->intr_handle = NULL;
        }
        usart_ptr->state.is_installed = false;
    }
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_configuration)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = usart_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_enable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->state.is_enabled = true;
    __vsf_hw_usart_sync_rx_intr(usart_ptr);
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_disable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->state.is_enabled = false;
    if (usart_ptr->state.is_installed) {
        uart_hal_disable_intr_mask(&usart_ptr->hal, UART_LL_INTR_MASK);
    }
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_enable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->irq_mask |= irq_mask;
    __vsf_hw_usart_sync_rx_intr(usart_ptr);
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_disable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->irq_mask &= ~irq_mask;
    __vsf_hw_usart_sync_rx_intr(usart_ptr);
}

vsf_usart_irq_mask_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_clear)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_UNUSED_PARAM(irq_mask);
    return 0;
}

vsf_usart_status_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_status)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    uint32_t rx_len = 0U;
    if (usart_ptr->state.is_installed) {
        rx_len = uart_hal_get_rxfifo_len(&usart_ptr->hal);
    }
    return (vsf_usart_status_t) {
        .is_tx_busy     = usart_ptr->tx.active ? 1U : 0U,
        .is_rx_busy     = usart_ptr->rx.active ? 1U : 0U,
        .is_busy        = (usart_ptr->tx.active || usart_ptr->rx.active) ? 1U : 0U,
        .rx_fifo_level  = (rx_len > 255U) ? 255U : rx_len,
    };
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_rxfifo_get_data_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed) {
        return 0U;
    }
    return (uint_fast32_t)uart_hal_get_rxfifo_len(&usart_ptr->hal);
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_rxfifo_read)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed || (buffer_ptr == NULL) || (count == 0U)) {
        return 0U;
    }
    uint32_t avail = uart_hal_get_rxfifo_len(&usart_ptr->hal);
    uint32_t to_read = (avail < (uint32_t)count) ? avail : (uint32_t)count;
    if (to_read == 0U) {
        return 0U;
    }
    int rd_len = (int)to_read;
    uart_hal_read_rxfifo(&usart_ptr->hal, (uint8_t *)buffer_ptr, &rd_len);
    if (usart_ptr->state.is_enabled &&
        ((usart_ptr->irq_mask & (VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_RX_TIMEOUT)) != 0) &&
        !usart_ptr->rx.active &&
        (uart_hal_get_rxfifo_len(&usart_ptr->hal) == 0U)) {
        uart_hal_clr_intsts_mask(&usart_ptr->hal, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
        uart_hal_ena_intr_mask(&usart_ptr->hal, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
    }
    return (rd_len > 0) ? (uint_fast32_t)rd_len : 0U;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_txfifo_get_free_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed) {
        return 0U;
    }
    return (uint_fast32_t)uart_hal_get_txfifo_len(&usart_ptr->hal);
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_txfifo_write)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed || !usart_ptr->state.is_enabled || (buffer_ptr == NULL) || (count == 0U)) {
        return 0U;
    }
    uint32_t written = 0U;
    uart_hal_write_txfifo(&usart_ptr->hal, (const uint8_t *)buffer_ptr, (uint32_t)count, &written);
    return (uint_fast32_t)written;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_request_rx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed || (buffer_ptr == NULL) || (count == 0U)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (usart_ptr->rx.active) {
        return VSF_ERR_BUSY;
    }

    uart_hal_disable_intr_mask(&usart_ptr->hal, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
    usart_ptr->rx.buf = (uint8_t *)buffer_ptr;
    usart_ptr->rx.total = (uint32_t)count;
    usart_ptr->rx.done = 0U;
    usart_ptr->rx.active = true;

    __vsf_hw_usart_drain_rx(usart_ptr, false);
    if (usart_ptr->rx.active) {
        __vsf_hw_usart_sync_rx_intr(usart_ptr);
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_request_tx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed || (buffer_ptr == NULL) || (count == 0U)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (usart_ptr->tx.active) {
        return VSF_ERR_BUSY;
    }

    uart_hal_disable_intr_mask(&usart_ptr->hal, UART_INTR_TXFIFO_EMPTY | UART_INTR_TX_DONE);
    usart_ptr->tx.buf = (const uint8_t *)buffer_ptr;
    usart_ptr->tx.total = (uint32_t)count;
    usart_ptr->tx.done = 0U;
    usart_ptr->tx.active = true;

    __vsf_hw_usart_feed_tx(usart_ptr, false);
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_cancel_rx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->rx.active = false;
    __vsf_hw_usart_sync_rx_intr(usart_ptr);
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_cancel_tx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->tx.active = false;
    if (usart_ptr->state.is_installed) {
        uart_hal_disable_intr_mask(&usart_ptr->hal, UART_INTR_TXFIFO_EMPTY | UART_INTR_TX_DONE);
    }
    return VSF_ERR_NONE;
}

int_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_rx_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return (int_fast32_t)usart_ptr->rx.done;
}

int_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_tx_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return (int_fast32_t)usart_ptr->tx.done;
}

vsf_usart_capability_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_capability)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return (vsf_usart_capability_t) {
        .irq_mask                    = VSF_USART_IRQ_ALL_BITS_MASK,
        .max_baudrate                = SOC_UART_BITRATE_MAX,
        .min_baudrate                = 300,
        .min_data_bits               = 5,
        .max_data_bits               = 8,
        .txfifo_depth                = SOC_UART_FIFO_LEN,
        .rxfifo_depth                = SOC_UART_FIFO_LEN,
        .support_rx_timeout          = 1,
        .support_send_break          = 1,
        .support_set_and_clear_break = 1,
        .support_sync_clock          = 0,
    };
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_ctrl)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);

    switch (ctrl) {
    case VSF_USART_CTRL_SEND_BREAK:
        if (!usart_ptr->state.is_installed) {
            return VSF_ERR_FAIL;
        }
        uart_hal_tx_break(&usart_ptr->hal, 14U);
        return VSF_ERR_NONE;
    case VSF_USART_CTRL_SET_BREAK:
        if (!usart_ptr->state.is_installed) {
            return VSF_ERR_FAIL;
        }
        return (uart_set_line_inverse(usart_ptr->port, UART_SIGNAL_TXD_INV) == ESP_OK)
                   ? VSF_ERR_NONE : VSF_ERR_FAIL;
    case VSF_USART_CTRL_CLEAR_BREAK:
        if (!usart_ptr->state.is_installed) {
            return VSF_ERR_FAIL;
        }
        return (uart_set_line_inverse(usart_ptr->port, UART_SIGNAL_INV_DISABLE) == ESP_OK)
                   ? VSF_ERR_NONE : VSF_ERR_FAIL;
    case VSF_HW_USART_CTRL_SET_PINS: {
        if (param == NULL) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        usart_ptr->pins = *(const vsf_hw_usart_pins_t *)param;
        if (usart_ptr->state.is_installed) {
            uart_hw_flowcontrol_t flow = __vsf_hw_usart_flow_ctrl(usart_ptr->cfg.mode, &usart_ptr->pins);
            if (uart_set_pin(usart_ptr->port,
                             usart_ptr->pins.tx_pin,
                             usart_ptr->pins.rx_pin,
                             (flow & UART_HW_FLOWCTRL_RTS) ? usart_ptr->pins.rts_pin : UART_PIN_NO_CHANGE,
                             (flow & UART_HW_FLOWCTRL_CTS) ? usart_ptr->pins.cts_pin : UART_PIN_NO_CHANGE) != ESP_OK) {
                return VSF_ERR_FAIL;
            }
        }
        return VSF_ERR_NONE;
    }
    case VSF_HW_USART_CTRL_SET_LOOPBACK: {
        bool enable = (param != NULL) && (*(const bool *)param);
        if (!usart_ptr->state.is_installed) {
            return VSF_ERR_NOT_READY;
        }
        esp_err_t err = uart_set_loop_back(usart_ptr->port, enable);
        if (err == ESP_OK) {
            uart_hal_rxfifo_rst(&usart_ptr->hal);
            uart_hal_txfifo_rst(&usart_ptr->hal);
            return VSF_ERR_NONE;
        }
        return VSF_ERR_FAIL;
    }
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_USART_CFG_IRQ_MASK_CHECK_UNIQUE             VSF_HAL_CHECK_MODE_STRICT
#define VSF_USART_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_REQUEST           ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED

#define VSF_USART_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t)                            \
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart, __IDX) = {                   \
        .port = (uart_port_t)__IDX,                                             \
        .pins =                                                                 \
            {                                                                   \
                .tx_pin = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,         \
                                       _USART, __IDX, _TX_PIN),                 \
                .rx_pin = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,         \
                                       _USART, __IDX, _RX_PIN),                 \
                .rts_pin = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,        \
                                        _USART, __IDX, _RTS_PIN),               \
                .cts_pin = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,        \
                                        _USART, __IDX, _CTS_PIN),               \
            },                                                                  \
        __HAL_OP};

#include "hal/driver/common/usart/usart_template.inc"

#endif      // VSF_HAL_USE_USART
