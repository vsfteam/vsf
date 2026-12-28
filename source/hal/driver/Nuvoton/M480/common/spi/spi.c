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

#if VSF_HAL_USE_SPI == ENABLED

#include "hal/vsf_hal.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_SPI_CFG_MULTI_CLASS
#   define VSF_HW_SPI_CFG_MULTI_CLASS           VSF_SPI_CFG_MULTI_CLASS
#endif

#define VSF_SPI_CFG_IMP_PREFIX                  vsf_hw
#define VSF_SPI_CFG_IMP_UPCASE_PREFIX           VSF_HW

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_hw_spi_dma_t {
    uint8_t     channel;
    uint8_t     per_index;
    void        *buffer;
} vsf_hw_spi_dma_t;

typedef struct VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_const_t) {
    SPI_T               *reg;
    __IO uint32_t       *clk_reg;
    __IO uint32_t       *rst_reg;
    uint32_t            clk_msk;
    uint32_t            rst_msk;
    uint32_t            clksel_msk;
    uint32_t            clksel_val;
    uint32_t            pclk_hz;
    IRQn_Type           irqn;
    uint8_t             tx_dma_ch;
    uint8_t             rx_dma_ch;
    uint8_t             tx_dma_req;
    uint8_t             rx_dma_req;
} VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_const_t);

typedef struct VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) {
#if VSF_HW_SPI_CFG_MULTI_CLASS == ENABLED
    vsf_spi_t           vsf_spi;
#endif
    const VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_const_t) *const_param;
    vsf_spi_cfg_t       cfg;
    vsf_spi_irq_mask_t  irq_mask;
    uint32_t            req_cnt;
    uint32_t            cur_cnt;
    uint32_t            chunk_cnt;
    uint32_t            tx_sent_cnt;
    uint32_t            rx_recv_cnt;
    uint32_t            dummy_tx;
    uint32_t            dummy_rx;
    bool                is_transferring;
    vsf_hw_spi_dma_t    tx_dma;
    vsf_hw_spi_dma_t    rx_dma;
} VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

#if VSF_HAL_USE_DMA == ENABLED
static vsf_err_t __vsf_hw_spi_dma_request(vsf_hw_spi_t *spi_ptr);
#endif

/*============================ IMPLEMENTATION ================================*/

static uint8_t __vsf_hw_spi_get_data_width_bits(SPI_T *reg)
{
    uint8_t dwidth = (uint8_t)((reg->CTL & SPI_CTL_DWIDTH_Msk) >> SPI_CTL_DWIDTH_Pos);
    return (0u == dwidth) ? 32u : dwidth;
}

static uint8_t __vsf_hw_spi_get_data_width_bytes(SPI_T *reg)
{
    uint8_t bits = __vsf_hw_spi_get_data_width_bits(reg);
    if (bits <= 8u) {
        return 1u;
    } else if (bits <= 16u) {
        return 2u;
    }
    return 4u;
}

static bool __vsf_hw_spi_encode_ctl(vsf_spi_mode_t mode, uint32_t *ctl_out, uint32_t *ssctl_out)
{
    uint32_t ctl = 0x3ul << SPI_CTL_SUSPITV_Pos;
    uint32_t ssctl = 0u;

    if ((mode & VSF_SPI_DIR_MODE_MASK) == VSF_SPI_SLAVE) {
        ctl |= SPI_CTL_SLAVE_Msk;
    }

    if ((mode & VSF_SPI_BIT_ORDER_MASK) == VSF_SPI_LSB_FIRST) {
        ctl |= SPI_CTL_LSB_Msk;
    }

    switch (mode & VSF_SPI_MODE_MASK) {
    case VSF_SPI_MODE_0:    ctl |= SPI_CTL_TXNEG_Msk; break;
    case VSF_SPI_MODE_1:    ctl |= SPI_CTL_RXNEG_Msk; break;
    case VSF_SPI_MODE_2:    ctl |= SPI_CTL_CLKPOL_Msk | SPI_CTL_RXNEG_Msk; break;
    case VSF_SPI_MODE_3:    ctl |= SPI_CTL_CLKPOL_Msk | SPI_CTL_TXNEG_Msk; break;
    default:                return false;
    }

    switch (mode & VSF_SPI_DATASIZE_MASK) {
    case VSF_SPI_DATASIZE_8:    ctl |= 8ul << SPI_CTL_DWIDTH_Pos; break;
    case VSF_SPI_DATASIZE_16:   ctl |= 16ul << SPI_CTL_DWIDTH_Pos; break;
    case VSF_SPI_DATASIZE_32:   ctl |= 0ul << SPI_CTL_DWIDTH_Pos; break;
    default:                    return false;
    }

    if ((mode & VSF_SPI_CS_MODE_MASK) == VSF_SPI_CS_HARDWARE_MODE) {
        ssctl |= SPI_SSCTL_AUTOSS_Msk;
    }

    *ctl_out = ctl;
    *ssctl_out = ssctl;
    return true;
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_init)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if ((NULL == spi_ptr) || (NULL == cfg_ptr) || (0u == cfg_ptr->clock_hz)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    uint32_t ctl_val = 0u, ssctl_val = 0u;
    if (!__vsf_hw_spi_encode_ctl(cfg_ptr->mode, &ctl_val, &ssctl_val)) {
        return VSF_ERR_NOT_SUPPORT;
    }

    const VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_const_t) *c = spi_ptr->const_param;
    SPI_T *reg = c->reg;

    if (cfg_ptr->clock_hz > c->pclk_hz) {
        return VSF_ERR_NOT_SUPPORT;
    }

    bool state = m480_reg_unlock();
    CLK->CLKSEL2 = (CLK->CLKSEL2 & ~c->clksel_msk) | c->clksel_val;
    *c->clk_reg |= c->clk_msk;
    *c->rst_reg |= c->rst_msk;
    *c->rst_reg &= ~c->rst_msk;
    m480_reg_lock(state);

    uint32_t clkdiv = (c->pclk_hz + cfg_ptr->clock_hz / 2u) / cfg_ptr->clock_hz;
    if (clkdiv > 0u) {
        clkdiv -= 1u;
    }
    clkdiv = vsf_min(0x1FFu, clkdiv);

    reg->CTL = ctl_val;
    reg->SSCTL = ssctl_val;
    reg->CLKDIV = clkdiv;
    reg->FIFOCTL |= SPI_FIFOCTL_RXFBCLR_Msk | SPI_FIFOCTL_TXFBCLR_Msk;

    spi_ptr->cfg = *cfg_ptr;
    spi_ptr->irq_mask = 0;
    spi_ptr->is_transferring = false;
    spi_ptr->tx_sent_cnt = 0;
    spi_ptr->rx_recv_cnt = 0;
    spi_ptr->tx_dma.channel = c->tx_dma_ch;
    spi_ptr->tx_dma.per_index = c->tx_dma_req;
    spi_ptr->rx_dma.channel = c->rx_dma_ch;
    spi_ptr->rx_dma.per_index = c->rx_dma_req;

    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(c->irqn, (uint32_t)cfg_ptr->isr.prio);
        NVIC_EnableIRQ(c->irqn);
    } else {
        NVIC_DisableIRQ(c->irqn);
    }

#if VSF_HAL_USE_DMA == ENABLED
    if (!(CLK->AHBCLK & CLK_AHBCLK_PDMACKEN_Msk)) {
        vsf_dma_cfg_t dma_cfg = {
            .prio = vsf_arch_prio_1,
        };
        vsf_hw_dma_init(&vsf_hw_dma0, &dma_cfg);
    }
#endif

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_fini)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if (NULL == spi_ptr) {
        return;
    }

    const VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_const_t) *c = spi_ptr->const_param;
    NVIC_DisableIRQ(c->irqn);
    c->reg->CTL &= ~SPI_CTL_SPIEN_Msk;

    bool state = m480_reg_unlock();
    *c->clk_reg &= ~c->clk_msk;
    m480_reg_lock(state);
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_get_configuration)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if ((NULL == spi_ptr) || (NULL == cfg_ptr)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    *cfg_ptr = spi_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_enable)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    spi_ptr->const_param->reg->CTL |= SPI_CTL_SPIEN_Msk;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_disable)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    spi_ptr->const_param->reg->CTL &= ~SPI_CTL_SPIEN_Msk;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_enable)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT((irq_mask & ~VSF_SPI_IRQ_ALL_BITS_MASK) == 0);

    SPI_T *reg = spi_ptr->const_param->reg;
    spi_ptr->irq_mask |= irq_mask;

    if (irq_mask & VSF_SPI_IRQ_MASK_RX) {
        reg->FIFOCTL |= SPI_FIFOCTL_RXTHIEN_Msk;
    }
    if (irq_mask & VSF_SPI_IRQ_MASK_TX) {
        reg->FIFOCTL |= SPI_FIFOCTL_TXTHIEN_Msk;
    }
    if (irq_mask & VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR) {
        reg->FIFOCTL |= SPI_FIFOCTL_RXOVIEN_Msk;
    }
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_disable)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT((irq_mask & ~VSF_SPI_IRQ_ALL_BITS_MASK) == 0);

    SPI_T *reg = spi_ptr->const_param->reg;
    spi_ptr->irq_mask &= ~irq_mask;

    if (irq_mask & VSF_SPI_IRQ_MASK_RX) {
        reg->FIFOCTL &= ~SPI_FIFOCTL_RXTHIEN_Msk;
    }
    if (irq_mask & VSF_SPI_IRQ_MASK_TX) {
        reg->FIFOCTL &= ~SPI_FIFOCTL_TXTHIEN_Msk;
    }
    if (irq_mask & VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR) {
        reg->FIFOCTL &= ~SPI_FIFOCTL_RXOVIEN_Msk;
    }
}

vsf_spi_irq_mask_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_clear)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    SPI_T *reg = spi_ptr->const_param->reg;
    uint32_t sts = reg->STATUS;
    vsf_spi_irq_mask_t pending = 0;

    if (sts & SPI_STATUS_RXTHIF_Msk) {
        pending |= VSF_SPI_IRQ_MASK_RX;
    }
    if (sts & SPI_STATUS_TXTHIF_Msk) {
        pending |= VSF_SPI_IRQ_MASK_TX;
    }
    if (sts & SPI_STATUS_RXOVIF_Msk) {
        pending |= VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR;
        if (irq_mask & VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR) {
            reg->STATUS = SPI_STATUS_RXOVIF_Msk;
        }
    }
    return pending & irq_mask;
}

vsf_spi_status_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_status)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    return (vsf_spi_status_t){
        .is_busy = spi_ptr->is_transferring || ((spi_ptr->const_param->reg->STATUS & SPI_STATUS_BUSY_Msk) != 0u),
    };
}

vsf_spi_capability_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_capability)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    uint32_t pclk = spi_ptr->const_param->pclk_hz;
    return (vsf_spi_capability_t){
        .irq_mask               = (vsf_spi_irq_mask_t)VSF_SPI_IRQ_ALL_BITS_MASK,
        .support_hardware_cs    = 1,
        .support_software_cs    = 1,
        .cs_count               = 1,
        .max_clock_hz           = pclk,
        .min_clock_hz           = pclk / 512u,
    };
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_cs_active)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    uint_fast8_t index
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(0u == index);
    if ((NULL == spi_ptr) || (index != 0u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    SPI_T *reg = spi_ptr->const_param->reg;
    if ((reg->SSCTL & SPI_SSCTL_AUTOSS_Msk) == 0u) {
        reg->SSCTL |= SPI_SSCTL_SS_Msk;
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_cs_inactive)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    uint_fast8_t index
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(0u == index);
    if ((NULL == spi_ptr) || (index != 0u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    SPI_T *reg = spi_ptr->const_param->reg;
    if ((reg->SSCTL & SPI_SSCTL_AUTOSS_Msk) == 0u) {
        reg->SSCTL &= ~SPI_SSCTL_SS_Msk;
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_fifo_transfer)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    void *out_buffer_ptr,
    uint_fast32_t *out_offset_ptr,
    void *in_buffer_ptr,
    uint_fast32_t *in_offset_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if ((NULL == spi_ptr) || (0u == count)) {
        return;
    }

    SPI_T *reg = spi_ptr->const_param->reg;
    uint8_t width_bytes = __vsf_hw_spi_get_data_width_bytes(reg);

    uint_fast32_t local_out = 0u;
    uint_fast32_t local_in = 0u;
    uint_fast32_t *out_off = (out_offset_ptr != NULL) ? out_offset_ptr : &local_out;
    uint_fast32_t *in_off = (in_offset_ptr != NULL) ? in_offset_ptr : &local_in;

    while ((*out_off < count) || (*in_off < count)) {
        uint32_t status = reg->STATUS;
        bool rx_ready = !(status & SPI_STATUS_RXEMPTY_Msk);
        bool tx_ready = !(status & SPI_STATUS_TXFULL_Msk);

        if (!rx_ready && !((*out_off < count) && tx_ready)) {
            break;
        }

        if ((*out_off < count) && tx_ready) {
            uint32_t val = 0u;
            if (out_buffer_ptr != NULL) {
                memcpy(&val, (const uint8_t *)out_buffer_ptr + (*out_off * width_bytes), width_bytes);
            }
            reg->TX = val;
            (*out_off)++;
        }

        if ((*in_off < count) && !(reg->STATUS & SPI_STATUS_RXEMPTY_Msk)) {
            uint32_t val = reg->RX;
            if (in_buffer_ptr != NULL) {
                memcpy((uint8_t *)in_buffer_ptr + (*in_off * width_bytes), &val, width_bytes);
            }
            (*in_off)++;
        }
    }
}

#if VSF_HAL_USE_DMA == ENABLED
static void __m484_spi_tx_dma_done_handler(void *target_ptr, vsf_dma_t *dma_ptr, int8_t channel, vsf_dma_irq_mask_t irq_mask)
{
    vsf_hw_spi_t *spi_ptr = (vsf_hw_spi_t *)target_ptr;
    spi_ptr->tx_sent_cnt += spi_ptr->chunk_cnt;

    if ((spi_ptr->cfg.isr.handler_fn != NULL) && (spi_ptr->irq_mask & VSF_SPI_IRQ_MASK_TX_CPL)) {
        spi_ptr->cfg.isr.handler_fn(spi_ptr->cfg.isr.target_ptr, (vsf_spi_t *)spi_ptr, VSF_SPI_IRQ_MASK_TX_CPL);
    }
}

static void __m484_spi_rx_dma_done_handler(void *target_ptr, vsf_dma_t *dma_ptr, int8_t channel, vsf_dma_irq_mask_t irq_mask)
{
    vsf_hw_spi_t *spi_ptr = (vsf_hw_spi_t *)target_ptr;

    spi_ptr->cur_cnt += spi_ptr->chunk_cnt;
    spi_ptr->rx_recv_cnt = spi_ptr->cur_cnt;
    if (spi_ptr->cur_cnt < spi_ptr->req_cnt) {
        __vsf_hw_spi_dma_request(spi_ptr);
        return;
    }

    spi_ptr->is_transferring = false;
    spi_ptr->const_param->reg->PDMACTL &= ~(SPI_PDMACTL_RXPDMAEN_Msk | SPI_PDMACTL_TXPDMAEN_Msk);

    if ((spi_ptr->cfg.isr.handler_fn != NULL) && (spi_ptr->irq_mask & VSF_SPI_IRQ_MASK_CPL)) {
        spi_ptr->cfg.isr.handler_fn(spi_ptr->cfg.isr.target_ptr, (vsf_spi_t *)spi_ptr, (vsf_spi_irq_mask_t)VSF_SPI_IRQ_MASK_CPL);
    }
}

static vsf_err_t __vsf_hw_spi_dma_request(vsf_hw_spi_t *spi_ptr)
{
    SPI_T *reg = spi_ptr->const_param->reg;
    uint8_t width_bytes = __vsf_hw_spi_get_data_width_bytes(reg);

    vsf_dma_channel_mode_t width_mode;
    if (1u == width_bytes) {
        width_mode = VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1;
    } else if (2u == width_bytes) {
        width_mode = VSF_DMA_SRC_WIDTH_BYTES_2 | VSF_DMA_DST_WIDTH_BYTES_2;
    } else {
        width_mode = VSF_DMA_SRC_WIDTH_BYTES_4 | VSF_DMA_DST_WIDTH_BYTES_4;
    }

    uint32_t remain = spi_ptr->req_cnt - spi_ptr->cur_cnt;
    uint32_t current_size = vsf_min(remain, M484_DMA_REQUEST_MAX_SIZE);
    spi_ptr->chunk_cnt = current_size;

    vsf_hw_spi_dma_t *tx_dma = &spi_ptr->tx_dma;
    vsf_hw_spi_dma_t *rx_dma = &spi_ptr->rx_dma;

    void *rx_dst = rx_dma->buffer;
    vsf_dma_channel_mode_t rx_inc = VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_NO_CHANGE;
    if (rx_dst != (void *)&spi_ptr->dummy_rx) {
        rx_dst = (uint8_t *)rx_dst + spi_ptr->cur_cnt * width_bytes;
        rx_inc = VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_INCREMENT;
    }

    void *tx_src = tx_dma->buffer;
    vsf_dma_channel_mode_t tx_inc = VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_NO_CHANGE;
    if (tx_src != (void *)&spi_ptr->dummy_tx) {
        tx_src = (uint8_t *)tx_src + spi_ptr->cur_cnt * width_bytes;
        tx_inc = VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_NO_CHANGE;
    } else {
        spi_ptr->dummy_tx = 0u;
    }

    vsf_dma_channel_cfg_t rx_cfg = {
        .mode = VSF_DMA_PERIPHERAL_TO_MEMORY | rx_inc | width_mode,
        .isr = {
            .handler_fn = __m484_spi_rx_dma_done_handler,
            .target_ptr = spi_ptr,
        },
        .irq_mask = VSF_DMA_IRQ_MASK_CPL,
        .src_request_idx = rx_dma->per_index,
        .prio = vsf_arch_prio_1,
    };
    vsf_dma_channel_cfg_t tx_cfg = {
        .mode = VSF_DMA_MEMORY_TO_PERIPHERAL | tx_inc | width_mode,
        .isr = {
            .handler_fn = __m484_spi_tx_dma_done_handler,
            .target_ptr = spi_ptr,
        },
        .irq_mask = VSF_DMA_IRQ_MASK_CPL,
        .dst_request_idx = tx_dma->per_index,
        .prio = vsf_arch_prio_1,
    };

    reg->PDMACTL &= ~(SPI_PDMACTL_RXPDMAEN_Msk | SPI_PDMACTL_TXPDMAEN_Msk);
    vsf_hw_dma_channel_config(&vsf_hw_dma0, rx_dma->channel, &rx_cfg);
    vsf_hw_dma_channel_config(&vsf_hw_dma0, tx_dma->channel, &tx_cfg);
    vsf_hw_dma_channel_start(&vsf_hw_dma0, rx_dma->channel, (vsf_dma_addr_t)&reg->RX, (vsf_dma_addr_t)rx_dst, current_size);
    vsf_hw_dma_channel_start(&vsf_hw_dma0, tx_dma->channel, (vsf_dma_addr_t)tx_src, (vsf_dma_addr_t)&reg->TX, current_size);
    reg->PDMACTL |= (SPI_PDMACTL_RXPDMAEN_Msk | SPI_PDMACTL_TXPDMAEN_Msk);

    return VSF_ERR_NONE;
}
#endif

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_request_transfer)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    void *out_buffer_ptr,
    void *in_buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(count > 0u);
    if ((NULL == spi_ptr) || (0u == count)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

#if VSF_HAL_USE_DMA == ENABLED
    if (spi_ptr->is_transferring) {
        return VSF_ERR_BUSY;
    }
    spi_ptr->is_transferring = true;
    spi_ptr->cur_cnt = 0;
    spi_ptr->req_cnt = count;
    spi_ptr->tx_sent_cnt = 0;
    spi_ptr->rx_recv_cnt = 0;
    spi_ptr->tx_dma.buffer = (out_buffer_ptr == NULL) ? (void *)&spi_ptr->dummy_tx : out_buffer_ptr;
    spi_ptr->rx_dma.buffer = (in_buffer_ptr == NULL) ? (void *)&spi_ptr->dummy_rx : in_buffer_ptr;

    return __vsf_hw_spi_dma_request(spi_ptr);
#else
    return VSF_ERR_NOT_SUPPORT;
#endif
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_cancel_transfer)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if (NULL == spi_ptr) {
        return VSF_ERR_INVALID_PARAMETER;
    }

#if VSF_HAL_USE_DMA == ENABLED
    spi_ptr->const_param->reg->PDMACTL &= ~(SPI_PDMACTL_RXPDMAEN_Msk | SPI_PDMACTL_TXPDMAEN_Msk);
    vsf_hw_dma_channel_cancel(&vsf_hw_dma0, spi_ptr->rx_dma.channel);
    vsf_hw_dma_channel_cancel(&vsf_hw_dma0, spi_ptr->tx_dma.channel);
    spi_ptr->is_transferring = false;
    return VSF_ERR_NONE;
#else
    return VSF_ERR_NOT_SUPPORT;
#endif
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_get_transferred_count)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    uint_fast32_t *sent_count,
    uint_fast32_t *received_count
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if (NULL == spi_ptr) {
        return;
    }

#if VSF_HAL_USE_DMA == ENABLED
    if (sent_count != NULL) {
        uint32_t tx_done = spi_ptr->tx_sent_cnt;
        if (spi_ptr->is_transferring && (tx_done == spi_ptr->cur_cnt)) {
            tx_done += vsf_hw_dma_channel_get_transferred_count(&vsf_hw_dma0, spi_ptr->tx_dma.channel);
        }
        *sent_count = tx_done;
    }
    if (received_count != NULL) {
        uint32_t rx_done = spi_ptr->rx_recv_cnt;
        if (spi_ptr->is_transferring && (rx_done == spi_ptr->cur_cnt)) {
            rx_done += vsf_hw_dma_channel_get_transferred_count(&vsf_hw_dma0, spi_ptr->rx_dma.channel);
        }
        *received_count = rx_done;
    }
#else
    if (sent_count != NULL) {
        *sent_count = 0;
    }
    if (received_count != NULL) {
        *received_count = 0;
    }
#endif
}

static void __vsf_hw_spi_irqhandler(vsf_hw_spi_t *spi_ptr)
{
    vsf_spi_irq_mask_t irq_mask = VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_clear)(
        spi_ptr, spi_ptr->irq_mask);
    if ((irq_mask != 0) && (spi_ptr->cfg.isr.handler_fn != NULL)) {
        spi_ptr->cfg.isr.handler_fn(spi_ptr->cfg.isr.target_ptr, (vsf_spi_t *)spi_ptr, irq_mask);
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_SPI_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_GET_CONFIGURATION   ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_IRQ_CLEAR           ENABLED

#define VSF_SPI_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    static const vsf_hw_spi_const_t vsf_hw_spi ## __IDX ## _const = {           \
        .reg        = VSF_HW_SPI ## __IDX ## _REG,                              \
        .clk_reg    = VSF_HW_SPI ## __IDX ## _CLK_REG,                          \
        .rst_reg    = VSF_HW_SPI ## __IDX ## _RST_REG,                          \
        .clk_msk    = VSF_HW_SPI ## __IDX ## _CLK_MSK,                          \
        .rst_msk    = VSF_HW_SPI ## __IDX ## _RST_MSK,                          \
        .clksel_msk = VSF_HW_SPI ## __IDX ## _CLKSEL_MSK,                       \
        .clksel_val = VSF_HW_SPI ## __IDX ## _CLKSEL_VAL,                       \
        .pclk_hz    = VSF_HW_SPI ## __IDX ## _PCLK_HZ,                          \
        .irqn       = VSF_HW_SPI ## __IDX ## _IRQN,                             \
        .tx_dma_ch  = VSF_HW_SPI ## __IDX ## _DMA_TX_CHANNEL,                   \
        .rx_dma_ch  = VSF_HW_SPI ## __IDX ## _DMA_RX_CHANNEL,                   \
        .tx_dma_req = VSF_HW_SPI ## __IDX ## _TX_DMA_REQ,                       \
        .rx_dma_req = VSF_HW_SPI ## __IDX ## _RX_DMA_REQ,                       \
    };                                                                          \
    vsf_hw_spi_t vsf_hw_spi ## __IDX = {                                        \
        .const_param = &vsf_hw_spi ## __IDX ## _const,                          \
        __HAL_OP                                                                \
    };                                                                          \
    void SPI ## __IDX ## _IRQHandler(void)                                      \
    {                                                                           \
        uintptr_t ctx = vsf_hal_irq_enter();                                    \
        __vsf_hw_spi_irqhandler(&vsf_hw_spi ## __IDX);                          \
        vsf_hal_irq_leave(ctx);                                                 \
    }

#include "hal/driver/common/spi/spi_template.inc"

#endif /* VSF_HAL_USE_SPI == ENABLED */
/* EOF */
