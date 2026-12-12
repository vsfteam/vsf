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

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_USART_CFG_MULTI_CLASS
#   define VSF_HW_USART_CFG_MULTI_CLASS         VSF_USART_CFG_MULTI_CLASS
#endif

#define VSF_USART_CFG_IMP_PREFIX                vsf_hw
#define VSF_USART_CFG_IMP_UPCASE_PREFIX         VSF_HW

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_HAL_USE_DMA == ENABLED
typedef struct vsf_hw_usart_dma_t {
    vsf_dma_t               *dma;
    int8_t                  channel;
    bool                    is_busy;
    uint32_t                total_count;
    uint32_t                transferred;
} vsf_hw_usart_dma_t;
#endif

typedef struct VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) {
#if VSF_HW_USART_CFG_MULTI_CLASS == ENABLED
    vsf_usart_t             vsf_usart;
#endif
    struct {
        usart_type              *reg;
        const vsf_hw_clk_t      *clk;
        vsf_hw_peripheral_en_t  en;
        vsf_hw_peripheral_rst_t rst;
        uint8_t                 irqn;
        bool                    sync_supported;
        uint8_t                 tx_dma_request;
        uint8_t                 rx_dma_request;
    } hw;
    struct {
        vsf_usart_isr_t         isr;
        vsf_usart_irq_mask_t    mask;
    } irq;
#if VSF_HAL_USE_DMA == ENABLED
    struct {
        vsf_hw_usart_dma_t      tx;
        vsf_hw_usart_dma_t      rx;
    } dma;
#endif
} VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

#if VSF_HAL_USE_DMA == ENABLED
static void __vsf_hw_usart_dma_release(vsf_hw_usart_dma_t *dma_ch)
{
    if ((dma_ch->dma != NULL) && (dma_ch->channel >= 0)) {
        vsf_dma_channel_cancel(dma_ch->dma, dma_ch->channel);
        vsf_dma_channel_release(dma_ch->dma, dma_ch->channel);
    }
    dma_ch->channel = -1;
    dma_ch->dma = NULL;
    dma_ch->is_busy = false;
}

static void __vsf_hw_usart_dma_isr_handler(
    void *target_ptr,
    vsf_dma_irq_mask_t irq_mask,
    bool is_tx
) {
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr =
        (VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *)target_ptr;

    if (irq_mask & VSF_DMA_IRQ_MASK_CPL) {
        vsf_hw_usart_dma_t *dma_ch = is_tx ? &usart_ptr->dma.tx : &usart_ptr->dma.rx;
        vsf_usart_irq_mask_t cpl_mask = is_tx ? VSF_USART_IRQ_MASK_TX_CPL : VSF_USART_IRQ_MASK_RX_CPL;
        if (is_tx) {
            usart_ptr->hw.reg->ctrl3_bit.dmaten = 0;
        } else {
            usart_ptr->hw.reg->ctrl3_bit.dmaren = 0;
        }
        dma_ch->transferred = dma_ch->total_count;
        __vsf_hw_usart_dma_release(dma_ch);

        if ((usart_ptr->irq.mask & cpl_mask) && (usart_ptr->irq.isr.handler_fn != NULL)) {
            usart_ptr->irq.isr.handler_fn(usart_ptr->irq.isr.target_ptr, (vsf_usart_t *)usart_ptr, cpl_mask);
        }
    }
}

static void __vsf_hw_usart_dma_tx_isr_handler(
    void *target_ptr,
    vsf_dma_t *dma_ptr,
    int8_t channel,
    vsf_dma_irq_mask_t irq_mask
) {
    VSF_UNUSED_PARAM(dma_ptr);
    VSF_UNUSED_PARAM(channel);
    __vsf_hw_usart_dma_isr_handler(target_ptr, irq_mask, true);
}

static void __vsf_hw_usart_dma_rx_isr_handler(
    void *target_ptr,
    vsf_dma_t *dma_ptr,
    int8_t channel,
    vsf_dma_irq_mask_t irq_mask
) {
    VSF_UNUSED_PARAM(dma_ptr);
    VSF_UNUSED_PARAM(channel);
    __vsf_hw_usart_dma_isr_handler(target_ptr, irq_mask, false);
}

static vsf_err_t __vsf_hw_usart_dma_request(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count,
    bool is_tx
) {
    vsf_hw_usart_dma_t *dma_ch = is_tx ? &usart_ptr->dma.tx : &usart_ptr->dma.rx;
    if (dma_ch->is_busy) {
        return VSF_ERR_BUSY;
    }

    uint8_t dma_req = is_tx ? usart_ptr->hw.tx_dma_request : usart_ptr->hw.rx_dma_request;
    vsf_dma_channel_hint_t hint = VSF_DMA_CHANNEL_HINT_INIT(-1, dma_req, usart_ptr->irq.isr.prio);
    vsf_dma_t *dma = vsf_hw_dma_channel_acquire_from_all(&hint);
    if (dma == NULL) {
        return VSF_ERR_NOT_AVAILABLE;
    }

    vsf_dma_channel_mode_t mode = is_tx
        ? (VSF_DMA_MEMORY_TO_PERIPHERAL | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_NO_CHANGE)
        : (VSF_DMA_PERIPHERAL_TO_MEMORY | VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_INCREMENT);
    mode |= VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1 | VSF_DMA_PRIORITY_HIGH;

    vsf_dma_isr_t dma_isr = {
        .handler_fn = is_tx ? __vsf_hw_usart_dma_tx_isr_handler : __vsf_hw_usart_dma_rx_isr_handler,
        .target_ptr = usart_ptr,
    };
    vsf_dma_channel_cfg_t dma_cfg = VSF_DMA_CHANNEL_CFG_INIT(
        mode,
        dma_isr,
        VSF_DMA_IRQ_MASK_CPL,
        is_tx ? 0 : dma_req,
        is_tx ? dma_req : 0,
        usart_ptr->irq.isr.prio
    );
    vsf_err_t err = vsf_dma_channel_config(dma, hint.channel, &dma_cfg);
    if (err != VSF_ERR_NONE) {
        vsf_dma_channel_release(dma, hint.channel);
        return err;
    }

    dma_ch->dma = dma;
    dma_ch->channel = hint.channel;
    dma_ch->total_count = count;
    dma_ch->transferred = 0;
    dma_ch->is_busy = true;

    usart_type *reg = usart_ptr->hw.reg;
    if (is_tx) {
        reg->sts = ~USART_TDC_FLAG;
    } else if (reg->sts_bit.roerr) {
        uint32_t drain_val = reg->dt;
        VSF_UNUSED_PARAM(drain_val);
    }

    vsf_dma_addr_t src_addr = is_tx ? (vsf_dma_addr_t)buffer_ptr : (vsf_dma_addr_t)&reg->dt;
    vsf_dma_addr_t dst_addr = is_tx ? (vsf_dma_addr_t)&reg->dt : (vsf_dma_addr_t)buffer_ptr;
    err = vsf_dma_channel_start(dma, hint.channel, src_addr, dst_addr, count);
    if (err != VSF_ERR_NONE) {
        __vsf_hw_usart_dma_release(dma_ch);
        return err;
    }
    if (is_tx) {
        reg->ctrl3_bit.dmaten = 1;
    } else {
        reg->ctrl3_bit.dmaren = 1;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_hw_usart_dma_cancel(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    bool is_tx
) {
    vsf_hw_usart_dma_t *dma_ch = is_tx ? &usart_ptr->dma.tx : &usart_ptr->dma.rx;
    if (is_tx) {
        usart_ptr->hw.reg->ctrl3_bit.dmaten = 0;
    } else {
        usart_ptr->hw.reg->ctrl3_bit.dmaren = 0;
    }
    if (dma_ch->channel >= 0) {
        dma_ch->transferred = vsf_dma_channel_get_transferred_count(dma_ch->dma, dma_ch->channel);
        __vsf_hw_usart_dma_release(dma_ch);
    }
    return VSF_ERR_NONE;
}

static int_fast32_t __vsf_hw_usart_dma_get_count(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    bool is_tx
) {
    const vsf_hw_usart_dma_t *dma_ch = is_tx ? &usart_ptr->dma.tx : &usart_ptr->dma.rx;
    if (dma_ch->is_busy && (dma_ch->channel >= 0)) {
        return (int_fast32_t)vsf_dma_channel_get_transferred_count(dma_ch->dma, dma_ch->channel);
    }
    return (int_fast32_t)dma_ch->transferred;
}
#endif

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_init)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    usart_type *reg = usart_ptr->hw.reg;

#if VSF_HAL_USE_DMA == ENABLED
    __vsf_hw_usart_dma_release(&usart_ptr->dma.tx);
    __vsf_hw_usart_dma_release(&usart_ptr->dma.rx);
    usart_ptr->dma.tx.transferred = 0;
    usart_ptr->dma.rx.transferred = 0;
#endif

    vsf_hw_peripheral_enable(usart_ptr->hw.en);

    uint32_t clk_hz = vsf_hw_clk_get_freq_hz(usart_ptr->hw.clk);
    if (!clk_hz) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_BUG;
    }
    if (!cfg_ptr->baudrate) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_INVALID_PARAMETER;
    }

    uint32_t div = (clk_hz + (cfg_ptr->baudrate >> 1)) / cfg_ptr->baudrate;
    if (div < 16 || div >= 0x10000) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_NOT_SUPPORT;
    }

    uint32_t enabled = reg->ctrl1_bit.uen;
    if (enabled) {
        reg->ctrl1_bit.uen = 0;
    }

    reg->ctrl1 = (reg->ctrl1 & ~__VSF_HW_USART_CTRL1_MASK) | (cfg_ptr->mode & __VSF_HW_USART_CTRL1_MASK);
    reg->ctrl2 = (reg->ctrl2 & ~(__VSF_HW_USART_CTRL2_MASK >> __VSF_HW_USART_CTRL2_SHIFT_BITS))
               | ((cfg_ptr->mode & __VSF_HW_USART_CTRL2_MASK) >> __VSF_HW_USART_CTRL2_SHIFT_BITS);
    reg->ctrl3 = (reg->ctrl3 & ~(__VSF_HW_USART_CTRL3_MASK << __VSF_HW_USART_CTRL3_SHIFT_BITS))
               | ((cfg_ptr->mode & __VSF_HW_USART_CTRL3_MASK) << __VSF_HW_USART_CTRL3_SHIFT_BITS);
    reg->baudr = div;

    if (enabled) {
        reg->ctrl1_bit.uen = 1;
    }

    vsf_usart_isr_t *isr_ptr = &cfg_ptr->isr;
    usart_ptr->irq.isr = *isr_ptr;
    if (isr_ptr->handler_fn != NULL) {
        NVIC_SetPriority(usart_ptr->hw.irqn, (uint32_t)isr_ptr->prio);
        NVIC_EnableIRQ(usart_ptr->hw.irqn);
    } else {
        NVIC_DisableIRQ(usart_ptr->hw.irqn);
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_fini)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
#if VSF_HAL_USE_DMA == ENABLED
    __vsf_hw_usart_dma_release(&usart_ptr->dma.tx);
    __vsf_hw_usart_dma_release(&usart_ptr->dma.rx);
#endif
    NVIC_DisableIRQ(usart_ptr->hw.irqn);
    vsf_hw_peripheral_rst_set(usart_ptr->hw.rst);
    vsf_hw_peripheral_rst_clear(usart_ptr->hw.rst);
}

fsm_rt_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_enable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->hw.reg->ctrl1_bit.uen = 1;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_disable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->hw.reg->ctrl1_bit.uen = 0;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_enable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT((irq_mask & ~VSF_USART_IRQ_ALL_BITS_MASK) == 0);

    usart_type *reg = usart_ptr->hw.reg;
    usart_ptr->irq.mask |= irq_mask;

    reg->ctrl1 = (reg->ctrl1 & ~__VSF_HW_USART_IRQ_MASK_CTRL1)
               | (usart_ptr->irq.mask & __VSF_HW_USART_IRQ_MASK_CTRL1);
    if (irq_mask & VSF_USART_IRQ_MASK_CTS) {
        reg->ctrl3_bit.ctscfien = 1;
    }
    if (irq_mask & (VSF_USART_IRQ_MASK_FRAME_ERR | VSF_USART_IRQ_MASK_NOISE_ERR | VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR)) {
        reg->ctrl3_bit.errien = 1;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_PARITY_ERR) {
        reg->ctrl1_bit.perrien = 1;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_BREAK_ERR) {
        reg->ctrl2_bit.bfien = 1;
    }
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_disable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT((irq_mask & ~VSF_USART_IRQ_ALL_BITS_MASK) == 0);

    usart_ptr->irq.mask &= ~irq_mask;

    usart_type *reg = usart_ptr->hw.reg;
    reg->ctrl1 = (reg->ctrl1 & ~__VSF_HW_USART_IRQ_MASK_CTRL1)
               | (usart_ptr->irq.mask & __VSF_HW_USART_IRQ_MASK_CTRL1);
    if (irq_mask & VSF_USART_IRQ_MASK_CTS) {
        reg->ctrl3_bit.ctscfien = 0;
    }
    if (!(usart_ptr->irq.mask & (VSF_USART_IRQ_MASK_FRAME_ERR | VSF_USART_IRQ_MASK_NOISE_ERR | VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR))) {
        reg->ctrl3_bit.errien = 0;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_PARITY_ERR) {
        reg->ctrl1_bit.perrien = 0;
    }
    if (irq_mask & VSF_USART_IRQ_MASK_BREAK_ERR) {
        reg->ctrl2_bit.bfien = 0;
    }
}

vsf_usart_status_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_status)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_type *reg = usart_ptr->hw.reg;
    uint32_t sts = reg->sts;
    bool tx_busy = !(sts & VSF_USART_IRQ_MASK_TX_IDLE);
    bool rx_busy = !!(sts & VSF_USART_IRQ_MASK_RX);
#if VSF_HAL_USE_DMA == ENABLED
    if (usart_ptr->dma.tx.is_busy) {
        tx_busy = true;
    }
    if (usart_ptr->dma.rx.is_busy) {
        rx_busy = true;
    }
#endif
    return (vsf_usart_status_t) {
        .is_busy                = tx_busy || rx_busy,
        .is_tx_busy             = tx_busy,
        .is_rx_busy             = rx_busy,
        .break_sent             = !reg->ctrl1_bit.sbf,
        .tx_fifo_level          = !(sts & VSF_USART_IRQ_MASK_TX),
        .rx_fifo_level          = !!(sts & VSF_USART_IRQ_MASK_RX),
    };
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_rxfifo_get_data_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return usart_ptr->hw.reg->sts_bit.rdbf ? 1 : 0;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_rxfifo_read)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);

    usart_type *reg = usart_ptr->hw.reg;
    uint8_t *buf = (uint8_t *)buffer_ptr;
    uint_fast32_t read_cnt = 0;
    while ((read_cnt < count) && reg->sts_bit.rdbf) {
        buf[read_cnt++] = (uint8_t)reg->dt;
    }
    return read_cnt;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_txfifo_get_free_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return usart_ptr->hw.reg->sts_bit.tdbe ? 1 : 0;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_txfifo_write)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);

    usart_type *reg = usart_ptr->hw.reg;
    const uint8_t *buf = (const uint8_t *)buffer_ptr;
    uint_fast32_t write_cnt = 0;
    while ((write_cnt < count) && reg->sts_bit.tdbe) {
        reg->dt = buf[write_cnt++];
    }
    return write_cnt;
}

static void VSF_MCONNECT(__, VSF_USART_CFG_IMP_PREFIX, _usart_irqhandler)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);

    vsf_usart_isr_t *isr_ptr = &usart_ptr->irq.isr;
    vsf_usart_irq_mask_t mask = usart_ptr->irq.mask;
    vsf_usart_irq_mask_t irq_mask = VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_clear)(
        usart_ptr,
        mask & ~((vsf_usart_irq_mask_t)(VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL))
    );
    if ((irq_mask != 0) && (isr_ptr->handler_fn != NULL)) {
        isr_ptr->handler_fn(isr_ptr->target_ptr, (vsf_usart_t *)usart_ptr, irq_mask);
    }
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_request_rx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);
    VSF_HAL_ASSERT(count > 0);

#if VSF_HAL_USE_DMA == ENABLED
    return __vsf_hw_usart_dma_request(usart_ptr, buffer_ptr, count, false);
#else
    return VSF_ERR_NOT_SUPPORT;
#endif
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_request_tx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);
    VSF_HAL_ASSERT(count > 0);

#if VSF_HAL_USE_DMA == ENABLED
    return __vsf_hw_usart_dma_request(usart_ptr, buffer_ptr, count, true);
#else
    return VSF_ERR_NOT_SUPPORT;
#endif
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_cancel_rx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
#if VSF_HAL_USE_DMA == ENABLED
    return __vsf_hw_usart_dma_cancel(usart_ptr, false);
#else
    return VSF_ERR_NOT_SUPPORT;
#endif
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_cancel_tx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
#if VSF_HAL_USE_DMA == ENABLED
    return __vsf_hw_usart_dma_cancel(usart_ptr, true);
#else
    return VSF_ERR_NOT_SUPPORT;
#endif
}

int_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_rx_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
#if VSF_HAL_USE_DMA == ENABLED
    return __vsf_hw_usart_dma_get_count(usart_ptr, false);
#else
    return 0;
#endif
}

int_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_tx_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
#if VSF_HAL_USE_DMA == ENABLED
    return __vsf_hw_usart_dma_get_count(usart_ptr, true);
#else
    return 0;
#endif
}

vsf_usart_capability_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_capability)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    uint32_t clk_hz = vsf_hw_clk_get_freq_hz(usart_ptr->hw.clk);
    return (vsf_usart_capability_t) {
        .irq_mask                    = VSF_USART_IRQ_MASK_TX_CPL
                                     | VSF_USART_IRQ_MASK_RX_CPL
                                     | VSF_USART_IRQ_MASK_TX
                                     | VSF_USART_IRQ_MASK_TX_IDLE
                                     | VSF_USART_IRQ_MASK_RX
                                     | VSF_USART_IRQ_MASK_RX_IDLE
                                     | VSF_USART_IRQ_MASK_CTS
                                     | VSF_USART_IRQ_MASK_FRAME_ERR
                                     | VSF_USART_IRQ_MASK_NOISE_ERR
                                     | VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR
                                     | VSF_USART_IRQ_MASK_PARITY_ERR
                                     | VSF_USART_IRQ_MASK_BREAK_ERR,
        .max_baudrate                = clk_hz >> 4,
        .min_baudrate                = (clk_hz + 0xFFFF) >> 16,
        .min_data_bits               = 7,
        .max_data_bits               = 8,
        .txfifo_depth                = 1,
        .rxfifo_depth                = 1,
        .support_rx_timeout          = 0,
        .support_send_break          = 1,
        .support_set_and_clear_break = 0,
        .support_sync_clock          = usart_ptr->hw.sync_supported ? 1 : 0,
        .support_tx_idle             = 1,
        .support_rx_idle             = 1,
    };
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_ctrl)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_UNUSED_PARAM(param);

    usart_type *reg = usart_ptr->hw.reg;
    switch (ctrl) {
    case VSF_USART_CTRL_SEND_BREAK:
        reg->ctrl1_bit.sbf = 1;
        break;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
    return VSF_ERR_NONE;
}

vsf_usart_irq_mask_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_clear)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);

    usart_type *reg = usart_ptr->hw.reg;
    uint32_t sts = reg->sts;
    vsf_usart_irq_mask_t irq_mask_out = (vsf_usart_irq_mask_t)(sts & irq_mask);

    // AT32F435 has NO USART_IFC register:
    // - TDC(6), BFF(8), CTSCF(9) are cleared by writing 0 to USART_STS
    // - IDLEF(4), ROERR(3), NERR(2), FERR(1), PERR(0) are cleared by STS read + DT read
    // Do not read DT while RDBF(5) holds unread user RX data unless RX is not active.
    uint32_t write0_mask = irq_mask_out & (VSF_USART_IRQ_MASK_TX_IDLE | VSF_USART_IRQ_MASK_BREAK_ERR | VSF_USART_IRQ_MASK_CTS);
    if (write0_mask != 0) {
        reg->sts = ~write0_mask;
    }
    if ((irq_mask_out & (VSF_USART_IRQ_MASK_RX_IDLE | VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR
                       | VSF_USART_IRQ_MASK_NOISE_ERR | VSF_USART_IRQ_MASK_FRAME_ERR
                       | VSF_USART_IRQ_MASK_PARITY_ERR))
        && !(sts & VSF_USART_IRQ_MASK_RX)) {
        uint32_t drain_val = reg->dt;
        VSF_UNUSED_PARAM(drain_val);
    }
    return irq_mask_out;
}

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_USART_CFG_MODE_CHECK_UNIQUE                 VSF_HAL_CHECK_MODE_LOOSE
#define VSF_USART_CFG_IRQ_MASK_CHECK_UNIQUE             VSF_HAL_CHECK_MODE_STRICT
#define VSF_USART_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_REQUEST           ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#if VSF_HAL_USE_DMA == ENABLED
#   define __VSF_HW_USART_DMA_CH_CFG_IMP                                        \
        .dma = {                                                                \
            .tx = { .channel = -1 },                                            \
            .rx = { .channel = -1 },                                            \
        },
#else
#   define __VSF_HW_USART_DMA_CH_CFG_IMP
#endif
#define VSF_USART_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t)                            \
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart, __IDX) = {                   \
        .hw = {                                                                 \
            .reg = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX, _USART, __IDX, \
                                _REG),                                          \
            .en = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX, _USART, __IDX,  \
                               _EN),                                            \
            .rst = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX, _USART, __IDX, \
                                _RST),                                          \
            .clk = &VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX, _USART,       \
                                 __IDX, _CLK),                                  \
            .irqn = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX, _USART,       \
                                 __IDX, _IRQN),                                 \
            .sync_supported = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,     \
                                           _USART, __IDX, _SYNC),               \
            .tx_dma_request = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,     \
                                           _USART, __IDX, _TX_DMA_REQUEST),     \
            .rx_dma_request = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,     \
                                           _USART, __IDX, _RX_DMA_REQUEST),     \
        },                                                                      \
        __VSF_HW_USART_DMA_CH_CFG_IMP                                           \
        __HAL_OP};                                                              \
    void VSF_MCONNECT(VSF_HW_INTERRUPT,                                         \
                      VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX, _USART,     \
                                   __IDX, _IRQN))(void) {                       \
        uintptr_t irq_state = vsf_hal_irq_enter();                              \
        VSF_MCONNECT(__, VSF_USART_CFG_IMP_PREFIX, _usart_irqhandler)(          \
            &VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart, __IDX));            \
        vsf_hal_irq_leave(irq_state);                                           \
    }
#include "hal/driver/common/usart/usart_template.inc"

#endif /* VSF_HAL_USE_USART */
