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

/*============================ MACROS ========================================*/

#ifndef VSF_HW_USART_CFG_MULTI_CLASS
#   define VSF_HW_USART_CFG_MULTI_CLASS         VSF_USART_CFG_MULTI_CLASS
#endif

#define VSF_USART_CFG_IMP_PREFIX                vsf_hw
#define VSF_USART_CFG_IMP_UPCASE_PREFIX         VSF_HW

#define VSF_HW_USART_FIFO_DEPTH                 16u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_const_t) {
    UART_T              *usart;
    __IO uint32_t       *clksel_reg;
    __IO uint32_t       *clkdiv_reg;
    IRQn_Type           irqn;
    uint32_t            module;
    uint32_t            clock_source;
    uint32_t            uartx_rst;
    uint32_t            clksel_msk;
    uint8_t             clksel_pos;
    uint32_t            clkdiv_msk;
    uint8_t             clkdiv_pos;
} VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_const_t);

typedef struct VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) {
#if VSF_HW_USART_CFG_MULTI_CLASS == ENABLED
    vsf_usart_t         vsf_usart;
#endif
    const VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_const_t) *usart_const;
    vsf_usart_cfg_t     cfg;
    vsf_usart_irq_mask_t irq_mask;
    bool                is_enabled;
} VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static uint32_t __vsf_hw_usart_get_pll_freq_hz(void)
{
    uint32_t pll_reg = CLK->PLLCTL;
    if (pll_reg & (CLK_PLLCTL_PD_Msk | CLK_PLLCTL_OE_Msk)) {
        return 0u;
    }

    uint32_t fin = (pll_reg & CLK_PLLCTL_PLLSRC_Msk) ? __HIRC : M480_HXT_FREQ_HZ;
    if (pll_reg & CLK_PLLCTL_BP_Msk) {
        return fin;
    }

    static const uint8_t no_tbl[4] = { 1u, 2u, 2u, 4u };
    uint32_t no = no_tbl[(pll_reg & CLK_PLLCTL_OUTDIV_Msk) >> CLK_PLLCTL_OUTDIV_Pos];
    uint32_t nf = ((pll_reg & CLK_PLLCTL_FBDIV_Msk) >> CLK_PLLCTL_FBDIV_Pos) + 2u;
    uint32_t nr = ((pll_reg & CLK_PLLCTL_INDIV_Msk) >> CLK_PLLCTL_INDIV_Pos) + 1u;
    return (((fin >> 2) * nf) / (nr * no) << 2) * 2u;
}

static uint32_t __vsf_hw_usart_get_src_clk_hz(
    const VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_const_t) *c
) {
    uint32_t sel = (*c->clksel_reg & c->clksel_msk) >> c->clksel_pos;
    uint32_t div = (*c->clkdiv_reg & c->clkdiv_msk) >> c->clkdiv_pos;
    uint32_t src_hz = 0u;

    switch (sel) {
    case 0u:
        src_hz = M480_HXT_FREQ_HZ;
        break;
    case 1u:
        src_hz = __vsf_hw_usart_get_pll_freq_hz();
        break;
    case 2u:
        src_hz = M480_LXT_FREQ_HZ;
        break;
    case 3u:
        src_hz = __HIRC;
        break;
    default:
        break;
    }
    return src_hz / (div + 1u);
}

static bool __vsf_hw_usart_encode_line(vsf_usart_mode_t mode, uint32_t *line_out)
{
    uint32_t line = 0u;

    switch (mode & VSF_USART_BIT_LENGTH_MASK) {
    case VSF_USART_5_BIT_LENGTH:    line |= 0x0ul << UART_LINE_WLS_Pos; break;
    case VSF_USART_6_BIT_LENGTH:    line |= 0x1ul << UART_LINE_WLS_Pos; break;
    case VSF_USART_7_BIT_LENGTH:    line |= 0x2ul << UART_LINE_WLS_Pos; break;
    case VSF_USART_8_BIT_LENGTH:    line |= 0x3ul << UART_LINE_WLS_Pos; break;
    default:                        return false;
    }

    switch (mode & VSF_USART_STOPBIT_MASK) {
    case VSF_USART_1_STOPBIT:       break;
    case VSF_USART_1_5_STOPBIT:
    case VSF_USART_2_STOPBIT:       line |= UART_LINE_NSB_Msk; break;
    default:                        return false;
    }

    switch (mode & VSF_USART_PARITY_MASK) {
    case VSF_USART_NO_PARITY:       break;
    case VSF_USART_ODD_PARITY:      line |= UART_LINE_PBE_Msk; break;
    case VSF_USART_EVEN_PARITY:     line |= UART_LINE_PBE_Msk | UART_LINE_EPE_Msk; break;
    case VSF_USART_FORCE_1_PARITY:  line |= UART_LINE_PBE_Msk | UART_LINE_SPE_Msk; break;
    case VSF_USART_FORCE_0_PARITY:  line |= UART_LINE_PBE_Msk | UART_LINE_EPE_Msk | UART_LINE_SPE_Msk; break;
    default:                        return false;
    }

    *line_out = line;
    return true;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_init)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if ((NULL == usart_ptr) || (NULL == cfg_ptr) || (0u == cfg_ptr->baudrate)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    uint32_t line_val = 0u;
    if (!__vsf_hw_usart_encode_line(cfg_ptr->mode, &line_val)) {
        return VSF_ERR_NOT_SUPPORT;
    }

    const VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_const_t) *c = usart_ptr->usart_const;
    UART_T *reg = c->usart;

    bool rlock = m480_reg_unlock();
    if (((c->module >> 10) & 0xFFul) != 0u) {
        volatile uint32_t *div_reg = c->clkdiv_reg;
        *div_reg = (*div_reg & ~c->clkdiv_msk);
    }
    if (((c->module >> 25) & 0x7ul) != 0u) {
        volatile uint32_t *sel_reg = c->clksel_reg;
        *sel_reg = (*sel_reg & ~c->clksel_msk) | c->clock_source;
    }
    uint32_t clken_bit = 1ul << (c->module & 0x1Ful);
    volatile uint32_t *clken_reg = &CLK->AHBCLK + ((c->module >> 30) & 0x3ul);
    *clken_reg |= clken_bit;

    uint32_t rst_bit = 1ul << (c->uartx_rst & 0x00FFFFFFul);
    volatile uint32_t *rst_reg = (volatile uint32_t *)((uintptr_t)&SYS->IPRST0 + (c->uartx_rst >> 24));
    *rst_reg |= rst_bit;
    *rst_reg &= ~rst_bit;
    m480_reg_lock(rlock);

    uint32_t src_clk = __vsf_hw_usart_get_src_clk_hz(c);
    if (0u == src_clk) {
        return VSF_ERR_FAIL;
    }

    uint32_t baud_div = ((src_clk + cfg_ptr->baudrate / 2u) / cfg_ptr->baudrate);
    if (baud_div < 2u) {
        return VSF_ERR_NOT_SUPPORT;
    }
    baud_div -= 2u;

    reg->FUNCSEL = 0x0ul << UART_FUNCSEL_FUNCSEL_Pos;
    reg->LINE = line_val;
    reg->FIFO = (reg->FIFO & ~(UART_FIFO_RFITL_Msk | UART_FIFO_RTSTRGLV_Msk | UART_FIFO_RXOFF_Msk))
              | UART_FIFO_RXRST_Msk | UART_FIFO_TXRST_Msk;

    if (baud_div > 0xFFFFul) {
        uint32_t div16 = ((src_clk + cfg_ptr->baudrate * 8u) / (cfg_ptr->baudrate * 16u));
        if (div16 < 2u) {
            return VSF_ERR_NOT_SUPPORT;
        }
        reg->BAUD = (div16 - 2u) & UART_BAUD_BRD_Msk;
    } else {
        reg->BAUD = UART_BAUD_BAUDM1_Msk | UART_BAUD_BAUDM0_Msk | baud_div;
    }

    if (cfg_ptr->rx_timeout != 0u) {
        reg->TOUT = (reg->TOUT & ~UART_TOUT_TOIC_Msk) | ((cfg_ptr->rx_timeout & 0xFFul) << UART_TOUT_TOIC_Pos);
        reg->INTEN |= UART_INTEN_TOCNTEN_Msk;
    } else {
        reg->INTEN &= ~UART_INTEN_TOCNTEN_Msk;
    }

    if ((cfg_ptr->mode & VSF_USART_HWCONTROL_MASK) == VSF_USART_RTS_HWCONTROL) {
        reg->INTEN |= UART_INTEN_ATORTSEN_Msk;
    } else if ((cfg_ptr->mode & VSF_USART_HWCONTROL_MASK) == VSF_USART_CTS_HWCONTROL) {
        reg->INTEN |= UART_INTEN_ATOCTSEN_Msk;
    } else if ((cfg_ptr->mode & VSF_USART_HWCONTROL_MASK) == VSF_USART_RTS_CTS_HWCONTROL) {
        reg->INTEN |= UART_INTEN_ATORTSEN_Msk | UART_INTEN_ATOCTSEN_Msk;
    }

    usart_ptr->cfg = *cfg_ptr;
    usart_ptr->irq_mask = 0;

    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(c->irqn, (uint32_t)cfg_ptr->isr.prio);
        NVIC_EnableIRQ(c->irqn);
    } else {
        NVIC_DisableIRQ(c->irqn);
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_fini)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (NULL == usart_ptr) {
        return;
    }

    const VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_const_t) *c = usart_ptr->usart_const;
    NVIC_DisableIRQ(c->irqn);
    c->usart->INTEN = 0u;
    usart_ptr->is_enabled = false;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_configuration)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if ((NULL == usart_ptr) || (NULL == cfg_ptr)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    *cfg_ptr = usart_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_enable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->is_enabled = true;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_disable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->is_enabled = false;
    return fsm_rt_cpl;
}

vsf_usart_status_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_status)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    UART_T *reg = usart_ptr->usart_const->usart;
    uint32_t fifosts = reg->FIFOSTS;
    bool tx_busy = !(fifosts & UART_FIFOSTS_TXEMPTYF_Msk);
    bool rx_busy = !(fifosts & UART_FIFOSTS_RXIDLE_Msk);
    return (vsf_usart_status_t){
        .is_busy        = tx_busy || rx_busy,
        .is_tx_busy     = tx_busy,
        .is_rx_busy     = rx_busy,
    };
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_rxfifo_get_data_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    uint32_t fifosts = usart_ptr->usart_const->usart->FIFOSTS;
    if (fifosts & UART_FIFOSTS_RXFULL_Msk) {
        return VSF_HW_USART_FIFO_DEPTH;
    }
    return (fifosts & UART_FIFOSTS_RXPTR_Msk) >> UART_FIFOSTS_RXPTR_Pos;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_rxfifo_read)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);
    if ((NULL == usart_ptr) || (NULL == buffer_ptr) || !usart_ptr->is_enabled) {
        return 0;
    }

    UART_T *reg = usart_ptr->usart_const->usart;
    uint8_t *dst = (uint8_t *)buffer_ptr;
    uint_fast32_t ret_count = 0u;
    while ((ret_count < count) && !(reg->FIFOSTS & UART_FIFOSTS_RXEMPTY_Msk)) {
        dst[ret_count++] = (uint8_t)reg->DAT;
    }
    return ret_count;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_txfifo_get_free_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    uint32_t fifosts = usart_ptr->usart_const->usart->FIFOSTS;
    if (fifosts & UART_FIFOSTS_TXFULL_Msk) {
        return 0u;
    }
    uint32_t used = (fifosts & UART_FIFOSTS_TXPTR_Msk) >> UART_FIFOSTS_TXPTR_Pos;
    return VSF_HW_USART_FIFO_DEPTH - used;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_txfifo_write)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);
    if ((NULL == usart_ptr) || (NULL == buffer_ptr) || !usart_ptr->is_enabled) {
        return 0;
    }

    UART_T *reg = usart_ptr->usart_const->usart;
    const uint8_t *src = (const uint8_t *)buffer_ptr;
    uint_fast32_t ret_count = 0u;
    while ((ret_count < count) && !(reg->FIFOSTS & UART_FIFOSTS_TXFULL_Msk)) {
        reg->DAT = src[ret_count++];
    }
    return ret_count;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_enable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT((irq_mask & ~VSF_USART_IRQ_ALL_BITS_MASK) == 0);

    UART_T *reg = usart_ptr->usart_const->usart;
    usart_ptr->irq_mask |= irq_mask;

    if (irq_mask & VSF_USART_IRQ_MASK_RX) {
        reg->INTEN |= UART_INTEN_RDAIEN_Msk;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_TX) {
        reg->INTEN |= UART_INTEN_THREIEN_Msk;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_RX_TIMEOUT) {
        reg->INTEN |= UART_INTEN_RXTOIEN_Msk | UART_INTEN_TOCNTEN_Msk;
    }
    if (irq_mask & (VSF_USART_IRQ_MASK_FRAME_ERR | VSF_USART_IRQ_MASK_BREAK_ERR | VSF_USART_IRQ_MASK_PARITY_ERR)) {
        reg->INTEN |= UART_INTEN_RLSIEN_Msk;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR) {
        reg->INTEN |= UART_INTEN_BUFERRIEN_Msk;
    }
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_disable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT((irq_mask & ~VSF_USART_IRQ_ALL_BITS_MASK) == 0);

    UART_T *reg = usart_ptr->usart_const->usart;
    usart_ptr->irq_mask &= ~irq_mask;

    if (irq_mask & VSF_USART_IRQ_MASK_RX) {
        reg->INTEN &= ~UART_INTEN_RDAIEN_Msk;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_TX) {
        reg->INTEN &= ~UART_INTEN_THREIEN_Msk;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_RX_TIMEOUT) {
        reg->INTEN &= ~UART_INTEN_RXTOIEN_Msk;
    }
    if (!(usart_ptr->irq_mask & (VSF_USART_IRQ_MASK_FRAME_ERR | VSF_USART_IRQ_MASK_BREAK_ERR | VSF_USART_IRQ_MASK_PARITY_ERR))) {
        reg->INTEN &= ~UART_INTEN_RLSIEN_Msk;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR) {
        reg->INTEN &= ~UART_INTEN_BUFERRIEN_Msk;
    }
}

vsf_usart_irq_mask_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_clear)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    UART_T *reg = usart_ptr->usart_const->usart;
    uint32_t intsts = reg->INTSTS;
    uint32_t fifosts = reg->FIFOSTS;
    vsf_usart_irq_mask_t pending = 0;

    if (intsts & UART_INTSTS_RDAIF_Msk) {
        pending |= VSF_USART_IRQ_MASK_RX;
    }
    if (intsts & UART_INTSTS_THREIF_Msk) {
        pending |= VSF_USART_IRQ_MASK_TX;
    }
    if (intsts & UART_INTSTS_RXTOIF_Msk) {
        pending |= VSF_USART_IRQ_MASK_RX_TIMEOUT;
    }
    if (fifosts & UART_FIFOSTS_FEF_Msk) {
        pending |= VSF_USART_IRQ_MASK_FRAME_ERR;
    }
    if (fifosts & UART_FIFOSTS_BIF_Msk) {
        pending |= VSF_USART_IRQ_MASK_BREAK_ERR;
    }
    if (fifosts & UART_FIFOSTS_PEF_Msk) {
        pending |= VSF_USART_IRQ_MASK_PARITY_ERR;
    }
    if (fifosts & UART_FIFOSTS_RXOVIF_Msk) {
        pending |= VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR;
    }

    vsf_usart_irq_mask_t to_clear = pending & irq_mask;
    uint32_t fifo_clr = 0;
    if (to_clear & VSF_USART_IRQ_MASK_FRAME_ERR) {
        fifo_clr |= UART_FIFOSTS_FEF_Msk;
    }
    if (to_clear & VSF_USART_IRQ_MASK_BREAK_ERR) {
        fifo_clr |= UART_FIFOSTS_BIF_Msk;
    }
    if (to_clear & VSF_USART_IRQ_MASK_PARITY_ERR) {
        fifo_clr |= UART_FIFOSTS_PEF_Msk;
    }
    if (to_clear & VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR) {
        fifo_clr |= UART_FIFOSTS_RXOVIF_Msk;
    }
    if (fifo_clr != 0u) {
        reg->FIFOSTS = fifo_clr;
    }

    return to_clear;
}

vsf_usart_capability_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_capability)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    uint32_t src_clk = __vsf_hw_usart_get_src_clk_hz(usart_ptr->usart_const);
    return (vsf_usart_capability_t){
        .irq_mask                    = VSF_USART_IRQ_MASK_RX
                                     | VSF_USART_IRQ_MASK_TX
                                     | VSF_USART_IRQ_MASK_RX_TIMEOUT
                                     | VSF_USART_IRQ_MASK_FRAME_ERR
                                     | VSF_USART_IRQ_MASK_BREAK_ERR
                                     | VSF_USART_IRQ_MASK_PARITY_ERR
                                     | VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR,
        .max_baudrate                = src_clk / 16u,
        .min_baudrate                = src_clk / 65536u,
        .min_data_bits               = 5,
        .max_data_bits               = 8,
        .txfifo_depth                = VSF_HW_USART_FIFO_DEPTH,
        .rxfifo_depth                = VSF_HW_USART_FIFO_DEPTH,
        .support_rx_timeout          = 1,
        .support_send_break          = 0,
        .support_set_and_clear_break = 1,
#ifdef VSF_USART_IRQ_MASK_TX_IDLE
        .support_tx_idle             = 1,
#endif
#ifdef VSF_USART_IRQ_MASK_RX_IDLE
        .support_rx_idle             = 1,
#endif
    };
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_ctrl)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    UART_T *reg = usart_ptr->usart_const->usart;

    switch (ctrl) {
    case VSF_USART_CTRL_SET_BREAK:
        reg->LINE |= UART_LINE_BCB_Msk;
        return VSF_ERR_NONE;
    case VSF_USART_CTRL_CLEAR_BREAK:
        reg->LINE &= ~UART_LINE_BCB_Msk;
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_request_rx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_request_tx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_cancel_rx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_cancel_tx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return VSF_ERR_NOT_SUPPORT;
}

int_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_rx_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return 0;
}

int_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_tx_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return 0;
}

static void __vsf_hw_usart_irqhandler(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    vsf_usart_irq_mask_t irq_mask = VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_clear)(
        usart_ptr, usart_ptr->irq_mask);
    if ((irq_mask != 0) && (usart_ptr->cfg.isr.handler_fn != NULL)) {
        usart_ptr->cfg.isr.handler_fn(usart_ptr->cfg.isr.target_ptr, (vsf_usart_t *)usart_ptr, irq_mask);
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_USART_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_REQUEST           ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED

#define VSF_USART_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    static const vsf_hw_usart_const_t vsf_hw_usart##__IDX##_const = {           \
        .usart = (UART##__IDX),                                                 \
        .clksel_reg = VSF_HW_USART##__IDX##_CLKSEL_REG,                         \
        .clkdiv_reg = VSF_HW_USART##__IDX##_CLKDIV_REG,                         \
        .irqn = (UART##__IDX##_IRQn),                                           \
        .module = (VSF_HW_USART##__IDX##_MODULE),                               \
        .uartx_rst = VSF_HW_USART##__IDX##_RST,                                 \
        .clock_source = VSF_MCONNECT(VSF_HW_USART, __IDX, SEL_,                 \
                                     VSF_CFG_USART_CLOCK_SOURCE),               \
        .clksel_msk = VSF_HW_USART##__IDX##_CLKSEL_MSK,                         \
        .clksel_pos = VSF_HW_USART##__IDX##_CLKSEL_POS,                         \
        .clkdiv_msk = VSF_HW_USART##__IDX##_CLKDIV_MSK,                         \
        .clkdiv_pos = VSF_HW_USART##__IDX##_CLKDIV_POS,                         \
    };                                                                          \
    vsf_hw_usart_t vsf_hw_usart##__IDX = {                                      \
        .usart_const = &vsf_hw_usart##__IDX##_const, __HAL_OP};                 \
    void UART##__IDX##_IRQHandler(void) {                                       \
        uintptr_t ctx = vsf_hal_irq_enter();                                    \
        __vsf_hw_usart_irqhandler(&vsf_hw_usart##__IDX);                        \
        vsf_hal_irq_leave(ctx);                                                 \
    }

#include "hal/driver/common/usart/usart_template.inc"

#endif /* VSF_HAL_USE_USART == ENABLED */
/* EOF */
