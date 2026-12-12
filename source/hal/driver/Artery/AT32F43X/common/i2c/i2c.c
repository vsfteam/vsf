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

#if VSF_HAL_USE_I2C == ENABLED

#include "hal/vsf_hal.h"

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_I2C_CFG_MULTI_CLASS
#   define VSF_HW_I2C_CFG_MULTI_CLASS           VSF_I2C_CFG_MULTI_CLASS
#endif

#define VSF_I2C_CFG_IMP_PREFIX                  vsf_hw
#define VSF_I2C_CFG_IMP_UPCASE_PREFIX           VSF_HW

#define __VSF_HW_I2C_CLR_VALID_MASK             0x3F38UL
#define __VSF_HW_I2C_CMD_FIFO_ACTIVE            (1U << 0)
#define __VSF_HW_I2C_FIFO_ERR_MASK              (I2C_ACKFAIL_FLAG | I2C_ARLOST_FLAG | I2C_BUSERR_FLAG)
#define __VSF_HW_I2C_FIFO_CLR_MASK              (I2C_ACKFAIL_FLAG | I2C_STOPF_FLAG | I2C_BUSERR_FLAG | I2C_ARLOST_FLAG | I2C_OUF_FLAG | I2C_ADDRF_FLAG)
#define __VSF_HW_I2C_FIFO_MAX_CHUNK             255U
#define __VSF_HW_I2C_FIFO_STOP_WAIT_SPINS       50000U
#define __VSF_HW_I2C_CTRL2_SADDR_MASK           0x3FFUL
#define __VSF_HW_I2C_CTRL2_DIR_READ             (1UL << 10)
#define __VSF_HW_I2C_CTRL2_ADDR10               (1UL << 11)
#define __VSF_HW_I2C_CTRL2_GENSTART             (1UL << 13)
#define __VSF_HW_I2C_CTRL2_GENSTOP              (1UL << 14)
#define __VSF_HW_I2C_CTRL2_CNT_SHIFT            16U
#define __VSF_HW_I2C_CTRL2_RLDEN                (1UL << 24)
#define __VSF_HW_I2C_CTRL2_ASTOPEN              (1UL << 25)

/*============================ TYPES =========================================*/

#if VSF_HAL_USE_DMA == ENABLED
typedef struct vsf_hw_i2c_dma_t {
    vsf_dma_t               *dma;
    int8_t                  channel;
    uint32_t                chunk_count;
} vsf_hw_i2c_dma_t;
#endif

typedef struct vsf_hw_i2c_slave_dir_t {
    uint8_t                 *buffer;
    uint16_t                count;
    uint16_t                transferred;
    bool                    armed;
} vsf_hw_i2c_slave_dir_t;

typedef struct VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) {
#if VSF_HW_I2C_CFG_MULTI_CLASS == ENABLED
    vsf_i2c_t               vsf_i2c;
#endif
    struct {
        i2c_type                *reg;
        const vsf_hw_clk_t      *clk;
        vsf_hw_peripheral_en_t  en;
        vsf_hw_peripheral_rst_t rst;
        uint8_t                 event_irqn;
        uint8_t                 error_irqn;
        uint8_t                 tx_dma_request;
        uint8_t                 rx_dma_request;
    } hw;
    struct {
        vsf_i2c_isr_t           isr;
        vsf_i2c_irq_mask_t      mask;
        uint8_t                 virtual_mask;
    } irq;
    struct {
        uint8_t                 *cur_buffer;
        vsf_i2c_cmd_t           cmd;
        vsf_i2c_cmd_t           cur_cmd;
        uint16_t                count;
        uint16_t                cur_count;
        bool                    addr_phase_active;
    } master;
    struct {
        vsf_hw_i2c_slave_dir_t  tx;
        vsf_hw_i2c_slave_dir_t  rx;
        bool                    active;
        bool                    last_dir_tx;
    } slave;
#if VSF_HAL_USE_DMA == ENABLED
    struct {
        vsf_hw_i2c_dma_t        tx;
        vsf_hw_i2c_dma_t        rx;
    } dma;
#endif
} VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

/*
 * AT32F43X I2C DMA + Interrupt Hybrid Architecture:
 *
 * (a) Protocol and control events remain interrupt-driven:
 *     - Slave address match & direction switch (ADDRF / SDIR), Repeated-START
 *       handover, NACK (ACKFAIL), STOP detection (STOPF), arbitration loss
 *       (ARLOST), and >255-byte CTRL2 reload (RLDEN / TCRLD) are handled by
 *       the I2C event/error ISRs.
 *
 * (b) Byte pumping (TXDT / RXDT) uses DMA when VSF_HAL_USE_DMA == ENABLED:
 *     - When an ISR callback is configured and a free DMA channel is acquired
 *       via vsf_hw_dma_channel_acquire_from_all(), TXDT/RXDT transfers use
 *       I2C_CTRL1.DMATEN / DMAREN with TDIEN / RDIEN kept disabled.
 *     - When DMA is disabled, polling mode is used (isr.handler_fn == NULL), or
 *       all DMA channels are exhausted, the driver falls back cleanly to
 *       interrupt-driven TXDT/RXDT byte pumping (TDIEN / RDIEN).
 *     - For Master transfers with GENSTART and (NO_STOP or >255 B RLDEN),
 *       TDCIEN is deferred until the first DMA chunk completes (just like ISR
 *       byte 0) so a stale TDC cannot spin the ISR while GENSTART is active.
 *
 * (c) Deterministic DMA cancel and cleanup:
 *     - Active TX/RX DMA channels and DMATEN/DMAREN bits are cancelled and
 *       released on ACKFAIL, ARLOST, STOPF, disable, fini, init re-entry,
 *       Slave Repeated-START direction switch (ADDRF), and master_request
 *       replacement/cancellation.
 */

static void __vsf_hw_i2c_flush_tx(i2c_type *reg)
{
    if (reg->sts_bit.tdbe == 0u) {
        reg->sts = 1u;
    }
}

#if VSF_HAL_USE_DMA == ENABLED
static void __vsf_hw_i2c_dma_release(vsf_hw_i2c_dma_t *dma_ch)
{
    if ((dma_ch->dma != NULL) && (dma_ch->channel >= 0)) {
        vsf_dma_channel_cancel(dma_ch->dma, dma_ch->channel);
        vsf_dma_channel_release(dma_ch->dma, dma_ch->channel);
    }
    dma_ch->channel = -1;
    dma_ch->dma = NULL;
    dma_ch->chunk_count = 0;
}

static uint16_t __vsf_hw_i2c_dma_cancel_channel(vsf_hw_i2c_t *i2c_ptr, bool is_tx, bool wait_rx_drain)
{
    i2c_type *reg = i2c_ptr->hw.reg;
    vsf_hw_i2c_dma_t *dma_ch = is_tx ? &i2c_ptr->dma.tx : &i2c_ptr->dma.rx;

    if (is_tx) {
        reg->ctrl1_bit.dmaten = 0;
    } else {
        if (wait_rx_drain && (dma_ch->channel >= 0) && (dma_ch->dma != NULL)) {
            /*
             * On STOPF / Repeated-START ADDRF, the last received byte may
             * still be in flight between RXDT and RAM via DMA. Wait briefly
             * for RDBF or DMA completion before reading transferred count.
             */
            for (uint32_t spin = 0; spin < 1000u; spin++) {
                uint32_t done = vsf_dma_channel_get_transferred_count(dma_ch->dma, dma_ch->channel);
                if (done >= dma_ch->chunk_count) {
                    break;
                }
                if (!reg->sts_bit.rdbf && !vsf_dma_channel_status(dma_ch->dma, dma_ch->channel).is_busy) {
                    break;
                }
            }
        }
        reg->ctrl1_bit.dmaren = 0;
    }

    if ((dma_ch->dma == NULL) || (dma_ch->channel < 0)) {
        return 0;
    }

    uint32_t transferred = vsf_dma_channel_get_transferred_count(dma_ch->dma, dma_ch->channel);
    __vsf_hw_i2c_dma_release(dma_ch);
    return (uint16_t)transferred;
}

static void __vsf_hw_i2c_dma_cancel_all(vsf_hw_i2c_t *i2c_ptr)
{
    (void)__vsf_hw_i2c_dma_cancel_channel(i2c_ptr, true, false);
    (void)__vsf_hw_i2c_dma_cancel_channel(i2c_ptr, false, false);
}

static void __vsf_hw_i2c_dma_isr_handler(
    void *target_ptr,
    vsf_dma_t *dma_ptr,
    int8_t channel,
    vsf_dma_irq_mask_t irq_mask,
    bool is_tx
) {
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr =
        (VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *)target_ptr;
    i2c_type *reg = i2c_ptr->hw.reg;
    vsf_hw_i2c_dma_t *dma_ch = is_tx ? &i2c_ptr->dma.tx : &i2c_ptr->dma.rx;
    vsf_protect_t orig = vsf_protect_int();

    if ((dma_ch->dma != dma_ptr) || (dma_ch->channel != channel)) {
        vsf_unprotect_int(orig);
        return;
    }

    if (is_tx) {
        reg->ctrl1_bit.dmaten = 0;
    } else {
        reg->ctrl1_bit.dmaren = 0;
    }

    if (irq_mask & (VSF_DMA_IRQ_MASK_CPL | VSF_DMA_IRQ_MASK_ERROR)) {
        bool is_cpl = (irq_mask & VSF_DMA_IRQ_MASK_CPL) != 0;
        uint32_t done = is_cpl
            ? dma_ch->chunk_count
            : vsf_dma_channel_get_transferred_count(dma_ptr, channel);
        __vsf_hw_i2c_dma_release(dma_ch);

        if (i2c_ptr->master.cmd != 0) {
            if (is_cpl) {
                i2c_ptr->master.addr_phase_active = false;
            }
            uint16_t adv = (uint16_t)vsf_min(done, (uint32_t)i2c_ptr->master.cur_count);
            i2c_ptr->master.cur_buffer += adv;
            i2c_ptr->master.cur_count -= adv;
            if (is_cpl) {
                if (!(i2c_ptr->master.cmd & VSF_I2C_CMD_STOP) || reg->ctrl2_bit.rlden) {
                    reg->ctrl1_bit.tdcien = 1;
                }
            } else if (i2c_ptr->master.cur_count > 0) {
                if (is_tx) {
                    reg->ctrl1_bit.tdien = 1;
                } else {
                    reg->ctrl1_bit.rdien = 1;
                }
            }
        } else if (i2c_ptr->slave.active) {
            vsf_hw_i2c_slave_dir_t *sdir = is_tx ? &i2c_ptr->slave.tx : &i2c_ptr->slave.rx;
            sdir->transferred = (uint16_t)vsf_min(
                (uint32_t)sdir->transferred + done,
                (uint32_t)sdir->count
            );
            if (is_tx && i2c_ptr->slave.last_dir_tx) {
                reg->ctrl1_bit.tdien = 1;
            } else if (!is_tx && !i2c_ptr->slave.last_dir_tx) {
                reg->ctrl1_bit.rdien = 1;
            }
        }
    }

    vsf_unprotect_int(orig);
}

static void __vsf_hw_i2c_dma_tx_isr_handler(
    void *target_ptr,
    vsf_dma_t *dma_ptr,
    int8_t channel,
    vsf_dma_irq_mask_t irq_mask
) {
    __vsf_hw_i2c_dma_isr_handler(target_ptr, dma_ptr, channel, irq_mask, true);
}

static void __vsf_hw_i2c_dma_rx_isr_handler(
    void *target_ptr,
    vsf_dma_t *dma_ptr,
    int8_t channel,
    vsf_dma_irq_mask_t irq_mask
) {
    __vsf_hw_i2c_dma_isr_handler(target_ptr, dma_ptr, channel, irq_mask, false);
}

static vsf_err_t __vsf_hw_i2c_dma_start(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    bool is_tx,
    void *buffer,
    uint32_t count
) {
    if ((buffer == NULL) || (count == 0) || (i2c_ptr->irq.isr.handler_fn == NULL)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    vsf_hw_i2c_dma_t *dma_ch = is_tx ? &i2c_ptr->dma.tx : &i2c_ptr->dma.rx;
    if (dma_ch->channel >= 0) {
        __vsf_hw_i2c_dma_release(dma_ch);
    }

    uint8_t dma_req = is_tx ? i2c_ptr->hw.tx_dma_request : i2c_ptr->hw.rx_dma_request;
    vsf_dma_channel_hint_t hint = VSF_DMA_CHANNEL_HINT_INIT(-1, dma_req, i2c_ptr->irq.isr.prio);
    vsf_dma_t *dma = vsf_hw_dma_channel_acquire_from_all(&hint);
    if (dma == NULL) {
        return VSF_ERR_NOT_AVAILABLE;
    }

    vsf_dma_channel_mode_t mode = is_tx
        ? (VSF_DMA_MEMORY_TO_PERIPHERAL | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_NO_CHANGE)
        : (VSF_DMA_PERIPHERAL_TO_MEMORY | VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_INCREMENT);
    mode |= VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1 | VSF_DMA_PRIORITY_HIGH;

    vsf_dma_isr_t dma_isr = {
        .handler_fn = is_tx ? __vsf_hw_i2c_dma_tx_isr_handler : __vsf_hw_i2c_dma_rx_isr_handler,
        .target_ptr = i2c_ptr,
    };
    vsf_dma_channel_cfg_t dma_cfg = VSF_DMA_CHANNEL_CFG_INIT(
        mode,
        dma_isr,
        VSF_DMA_IRQ_MASK_CPL | VSF_DMA_IRQ_MASK_ERROR,
        is_tx ? 0 : dma_req,
        is_tx ? dma_req : 0,
        i2c_ptr->irq.isr.prio
    );
    vsf_err_t err = vsf_dma_channel_config(dma, hint.channel, &dma_cfg);
    if (err != VSF_ERR_NONE) {
        vsf_dma_channel_release(dma, hint.channel);
        return err;
    }

    dma_ch->dma = dma;
    dma_ch->channel = hint.channel;
    dma_ch->chunk_count = count;

    i2c_type *reg = i2c_ptr->hw.reg;
    vsf_dma_addr_t src_addr = is_tx ? (vsf_dma_addr_t)buffer : (vsf_dma_addr_t)&reg->rxdt;
    vsf_dma_addr_t dst_addr = is_tx ? (vsf_dma_addr_t)&reg->txdt : (vsf_dma_addr_t)buffer;
    err = vsf_dma_channel_start(dma, hint.channel, src_addr, dst_addr, count);
    if (err != VSF_ERR_NONE) {
        __vsf_hw_i2c_dma_release(dma_ch);
        return err;
    }
    return VSF_ERR_NONE;
}
#endif

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_init)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    i2c_type *reg = i2c_ptr->hw.reg;
    vsf_i2c_mode_t mode = cfg_ptr->mode;
    bool is_slave = ((mode & VSF_I2C_MODE_MASK) == VSF_I2C_MODE_SLAVE);

#if VSF_HAL_USE_DMA == ENABLED
    __vsf_hw_i2c_dma_cancel_all(i2c_ptr);
#endif

    i2c_ptr->master.cur_buffer = NULL;
    i2c_ptr->master.cmd = 0;
    i2c_ptr->master.cur_cmd = 0;
    i2c_ptr->master.count = 0;
    i2c_ptr->master.cur_count = 0;
    i2c_ptr->master.addr_phase_active = false;
    i2c_ptr->slave.tx.buffer = NULL;
    i2c_ptr->slave.tx.count = 0;
    i2c_ptr->slave.tx.transferred = 0;
    i2c_ptr->slave.tx.armed = false;
    i2c_ptr->slave.rx.buffer = NULL;
    i2c_ptr->slave.rx.count = 0;
    i2c_ptr->slave.rx.transferred = 0;
    i2c_ptr->slave.rx.armed = false;
    i2c_ptr->slave.active = false;
    i2c_ptr->slave.last_dir_tx = false;
    i2c_ptr->irq.virtual_mask = 0;

    vsf_hw_peripheral_enable(i2c_ptr->hw.en);

    uint32_t target_hz = cfg_ptr->clock_hz;
    if (target_hz == 0) {
        if (!is_slave) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        target_hz = 100000;
    }

    uint32_t clk_hz = vsf_hw_clk_get_freq_hz(i2c_ptr->hw.clk);
    uint32_t cycles_per_clk = (clk_hz + (target_hz >> 1)) / target_hz;
    const uint32_t dflt = 0x0FUL;
    const uint32_t filter_cycles = 2UL * (dflt + 3UL);
    if (cycles_per_clk <= filter_cycles + 2UL) {
        return VSF_ERR_NOT_SUPPORT;
    }
    cycles_per_clk -= filter_cycles;

    uint32_t low_cycles, high_cycles;
    if ((mode & VSF_I2C_SPEED_MASK) == VSF_I2C_SPEED_STANDARD_MODE) {
        low_cycles = cycles_per_clk / 2UL;
        high_cycles = cycles_per_clk - low_cycles;
    } else if ((mode & VSF_I2C_SPEED_MASK) == VSF_I2C_SPEED_FAST_MODE) {
        low_cycles = (cycles_per_clk * 16UL + 12UL) / 25UL;
        high_cycles = cycles_per_clk - low_cycles;
    } else {
        return VSF_ERR_NOT_SUPPORT;
    }

    uint32_t max_cycles = vsf_max(low_cycles, high_cycles);
    uint32_t div = (max_cycles + 255UL) >> 8;
    if (div == 0) {
        div = 1;
    }
    if (div > 0x100UL) {
        return VSF_ERR_NOT_SUPPORT;
    }

    low_cycles = vsf_max(1UL, (low_cycles + (div >> 1)) / div);
    high_cycles = vsf_max(1UL, (high_cycles + (div >> 1)) / div);
    div--;

    uint32_t scld = (low_cycles + 1UL) / 2UL;
    scld = vsf_min(scld, 16UL) - 1UL;

    uint32_t enabled = reg->ctrl1_bit.i2cen;
    if (enabled) {
        reg->ctrl1_bit.i2cen = 0;
    }

    reg->ctrl1 = (dflt << 8);
    reg->oaddr1 = 0;
    reg->oaddr2 = 0;
    reg->clkctrl = ((div & 0x0FUL) << 28)
                 | ((div & 0xF0UL) << 20)
                 | (scld << 20)
                 | (0UL << 16)
                 | (((high_cycles - 1UL) & 0xFFUL) << 8)
                 | ((low_cycles - 1UL) & 0xFFUL);

    if (is_slave) {
        bool is_10bit = ((mode & VSF_I2C_ADDR_MASK) == VSF_I2C_ADDR_10_BITS);
        uint32_t oaddr = is_10bit
                       ? ((uint32_t)cfg_ptr->slave_addr & 0x3FFUL)
                       : (((uint32_t)cfg_ptr->slave_addr & 0x7FUL) << 1);
        reg->oaddr1 = oaddr | (is_10bit ? (1UL << 10) : 0UL) | (1UL << 15);
    }

    if (enabled) {
        reg->ctrl1_bit.i2cen = 1;
    }

    vsf_i2c_isr_t *isr_ptr = &cfg_ptr->isr;
    i2c_ptr->irq.isr = *isr_ptr;
    if (isr_ptr->handler_fn != NULL) {
        NVIC_SetPriority(i2c_ptr->hw.event_irqn, (uint32_t)isr_ptr->prio);
        NVIC_EnableIRQ(i2c_ptr->hw.event_irqn);
        NVIC_SetPriority(i2c_ptr->hw.error_irqn, (uint32_t)isr_ptr->prio);
        NVIC_EnableIRQ(i2c_ptr->hw.error_irqn);
    } else {
        NVIC_DisableIRQ(i2c_ptr->hw.event_irqn);
        NVIC_DisableIRQ(i2c_ptr->hw.error_irqn);
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_fini)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
#if VSF_HAL_USE_DMA == ENABLED
    __vsf_hw_i2c_dma_cancel_all(i2c_ptr);
#endif
    i2c_ptr->hw.reg->ctrl1_bit.i2cen = 0;
    NVIC_DisableIRQ(i2c_ptr->hw.event_irqn);
    NVIC_DisableIRQ(i2c_ptr->hw.error_irqn);
}

fsm_rt_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_enable)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    i2c_ptr->hw.reg->ctrl1_bit.i2cen = 1;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_disable)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    i2c_type *reg = i2c_ptr->hw.reg;
    reg->ctrl1_bit.tdien = 0;
    reg->ctrl1_bit.rdien = 0;
    reg->ctrl1_bit.tdcien = 0;
#if VSF_HAL_USE_DMA == ENABLED
    __vsf_hw_i2c_dma_cancel_all(i2c_ptr);
#endif
    reg->ctrl1_bit.i2cen = 0;
    i2c_ptr->master.cmd = 0;
    i2c_ptr->slave.active = false;
    i2c_ptr->slave.tx.armed = false;
    i2c_ptr->slave.rx.armed = false;
    return fsm_rt_cpl;
}

static void VSF_MCONNECT(__, VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_update)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    vsf_i2c_irq_mask_t irq_mask = i2c_ptr->irq.mask;
    uint32_t ctrl1_irq = 0;

    if (irq_mask & VSF_I2C_IRQ_MASK_MASTER_TX) {
        ctrl1_irq |= (1UL << 1);    // TDIEN
    }
    if (irq_mask & VSF_I2C_IRQ_MASK_MASTER_RX) {
        ctrl1_irq |= (1UL << 2);    // RDIEN
    }
    if (irq_mask & (VSF_I2C_IRQ_MASK_SLAVE_ADDRESS_ACK | VSF_I2C_IRQ_MASK_SLAVE_START_OR_RESTART_DETECT)) {
        ctrl1_irq |= (1UL << 3);    // ADDRIEN
    }
    if (irq_mask & (VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK | VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT)) {
        ctrl1_irq |= (1UL << 4);    // ACKFAILIEN
    }
    if (irq_mask & (VSF_I2C_IRQ_MASK_SLAVE_STOP_DETECT | VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE
                  | VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
        ctrl1_irq |= (1UL << 5);    // STOPIEN
    }
    if (irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
        ctrl1_irq |= (1UL << 6);    // TDCIEN
    }
    if (irq_mask & VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST) {
        ctrl1_irq |= (1UL << 7);    // ERRIEN
    }

    i2c_ptr->hw.reg->ctrl1 = (i2c_ptr->hw.reg->ctrl1 & ~__VSF_HW_I2C_CTRL1_IRQ_MASK) | ctrl1_irq;
}

void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_enable)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT((irq_mask & ~VSF_I2C_IRQ_ALL_BITS_MASK) == 0);

    i2c_ptr->irq.mask |= irq_mask;
    VSF_MCONNECT(__, VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_update)(i2c_ptr);
}

void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_disable)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT((irq_mask & ~VSF_I2C_IRQ_ALL_BITS_MASK) == 0);

    i2c_ptr->irq.mask &= ~irq_mask;
    VSF_MCONNECT(__, VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_update)(i2c_ptr);
}

vsf_i2c_status_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_status)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    return (vsf_i2c_status_t) {
        .is_busy = !!i2c_ptr->hw.reg->sts_bit.busyf,
    };
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_master_request)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    uint16_t address,
    vsf_i2c_cmd_t cmd,
    uint_fast16_t count,
    uint8_t *buffer_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);

    i2c_type *reg = i2c_ptr->hw.reg;
    bool has_start = !!(cmd & (VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART));
    vsf_protect_t orig = vsf_protect_int();
    reg->ctrl1_bit.tdien = 0;
    reg->ctrl1_bit.rdien = 0;
    reg->ctrl1_bit.tdcien = 0;
    reg->ctrl1_bit.stopien = 0;
#if VSF_HAL_USE_DMA == ENABLED
    __vsf_hw_i2c_dma_cancel_all(i2c_ptr);
#endif

    i2c_ptr->master.cmd = cmd | (1U << 31); // non-zero sentinel even when cmd bits are 0
    i2c_ptr->master.count = i2c_ptr->master.cur_count = (uint16_t)count;
    i2c_ptr->master.cur_buffer = buffer_ptr;
    i2c_ptr->master.addr_phase_active = has_start;

    bool is_read = (cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ;
    bool need_stop = !!(cmd & VSF_I2C_CMD_STOP);
    bool set_stop_now = need_stop && !has_start && (count == 0);

    i2c_ptr->master.cur_cmd = cmd & ~VSF_I2C_CMD_BITS_MASK;
    if (need_stop) {
        i2c_ptr->master.cur_cmd &= ~VSF_I2C_CMD_STOP;
    }
    if (count == 0) {
        i2c_ptr->master.cur_cmd &= ~VSF_I2C_CMD_RW_MASK;
    }
    bool rlden = (count > 255);
    uint16_t chunk = rlden ? 255 : (uint16_t)count;

    bool use_dma = false;
#if VSF_HAL_USE_DMA == ENABLED
    if ((count > 0) && (buffer_ptr != NULL) && (i2c_ptr->irq.isr.handler_fn != NULL)) {
        use_dma = (__vsf_hw_i2c_dma_start(i2c_ptr, !is_read, buffer_ptr, chunk) == VSF_ERR_NONE);
    }
#else
    VSF_UNUSED_PARAM(chunk);
#endif

    uint32_t saddr = ((cmd & VSF_I2C_CMD_BITS_MASK) == VSF_I2C_CMD_10_BITS)
                   ? (address & 0x3FFUL)
                   : ((address << 1) & 0x3FFUL);
    reg->ctrl2 = saddr
               | (is_read ? (1UL << 10) : 0UL)
               | (((cmd & VSF_I2C_CMD_BITS_MASK) == VSF_I2C_CMD_10_BITS) ? (1UL << 11) : 0UL)
               | (has_start ? (1UL << 13) : 0UL)
               | (set_stop_now ? (1UL << 14) : 0UL)
               | ((!set_stop_now && need_stop) ? (1UL << 25) : 0UL)
               | ((uint32_t)chunk << 16)
               | (rlden ? (1UL << 24) : 0UL);

    reg->ctrl1_bit.stopien = need_stop ? 1 : 0;
    if (i2c_ptr->irq.isr.handler_fn != NULL) {
        if (count > 0) {
            if (use_dma) {
                if (is_read) {
                    reg->ctrl1_bit.dmaren = 1;
                } else {
                    reg->ctrl1_bit.dmaten = 1;
                }
            } else if (is_read) {
                reg->ctrl1_bit.rdien = 1;
            } else {
                reg->ctrl1_bit.tdien = 1;
            }
            /* Defer tdcien until first byte/chunk when GENSTART is issued so stale Stage-1 TDC cannot spin ISR. */
            if (!has_start && (!need_stop || rlden)) {
                reg->ctrl1_bit.tdcien = 1;
            }
        }
        reg->ctrl1_bit.ackfailien = 1;
        reg->ctrl1_bit.errien = 1;
    }
    vsf_unprotect_int(orig);

    return VSF_ERR_NONE;
}

static uint32_t __vsf_hw_i2c_ctrl2_base(uint16_t address, vsf_i2c_cmd_t cmd)
{
    bool is_read = ((cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ);
    bool is_10bit = ((cmd & VSF_I2C_CMD_BITS_MASK) == VSF_I2C_CMD_10_BITS);
    uint32_t saddr = is_10bit
                   ? ((uint32_t)address & __VSF_HW_I2C_CTRL2_SADDR_MASK)
                   : (((uint32_t)address << 1U) & __VSF_HW_I2C_CTRL2_SADDR_MASK);
    return saddr
         | (is_read ? __VSF_HW_I2C_CTRL2_DIR_READ : 0UL)
         | (is_10bit ? __VSF_HW_I2C_CTRL2_ADDR10 : 0UL);
}

static void __vsf_hw_i2c_fifo_cleanup_error(i2c_type *reg, uint32_t sts)
{
    if ((sts & I2C_ACKFAIL_FLAG) != 0UL) {
        for (uint32_t spin = 0U;
             (spin < __VSF_HW_I2C_FIFO_STOP_WAIT_SPINS) && reg->sts_bit.busyf && !reg->sts_bit.stopf;
             spin++) {
        }
    }
    __vsf_hw_i2c_flush_tx(reg);
    reg->clr = __VSF_HW_I2C_FIFO_CLR_MASK;
    if (!reg->sts_bit.busyf) {
        reg->ctrl2 = 0UL;
    }
}

fsm_rt_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_master_fifo_transfer)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    uint16_t address,
    vsf_i2c_cmd_t cmd,
    uint_fast16_t count,
    uint8_t *buffer_ptr,
    vsf_i2c_cmd_t *cur_cmd_ptr,
    uint_fast16_t *offset_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT(NULL != cur_cmd_ptr);
    VSF_HAL_ASSERT(NULL != offset_ptr);
    if ((count > 0U) && (NULL == buffer_ptr)) {
        return fsm_rt_err;
    }

    i2c_type *reg = i2c_ptr->hw.reg;
    if (!reg->ctrl1_bit.i2cen) {
        return fsm_rt_err;
    }

    if ((*offset_ptr == count) && (*cur_cmd_ptr == cmd)) {
        return fsm_rt_cpl;
    }

    bool is_read = ((cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ);
    bool has_start = ((cmd & (VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART)) != 0);
    bool need_stop = ((cmd & VSF_I2C_CMD_STOP) != 0);
    uint32_t ctrl2_base = __vsf_hw_i2c_ctrl2_base(address, cmd);

    if (((*cur_cmd_ptr & (vsf_i2c_cmd_t)__VSF_HW_I2C_CMD_FIFO_ACTIVE) == 0) && (*offset_ptr == 0U)) {
        if (i2c_ptr->master.cmd != 0) {
            return fsm_rt_err;
        }

        vsf_protect_t orig = vsf_protect_int();
        reg->ctrl1_bit.tdien = 0;
        reg->ctrl1_bit.rdien = 0;
        reg->ctrl1_bit.tdcien = 0;
        reg->ctrl1_bit.stopien = 0;
        reg->ctrl1_bit.ackfailien = 0;
        reg->ctrl1_bit.errien = 0;
#if VSF_HAL_USE_DMA == ENABLED
        __vsf_hw_i2c_dma_cancel_all(i2c_ptr);
#endif
        vsf_unprotect_int(orig);

        reg->clr = __VSF_HW_I2C_FIFO_CLR_MASK;
        __vsf_hw_i2c_flush_tx(reg);
        if (has_start) {
            while (reg->sts_bit.rdbf) {
                uint8_t drain_val = (uint8_t)reg->rxdt;
                VSF_UNUSED_PARAM(drain_val);
            }
        }

        bool set_stop_now = (need_stop && !has_start && (count == 0U));
        bool rlden = (count > __VSF_HW_I2C_FIFO_MAX_CHUNK);
        uint16_t chunk = rlden ? (uint16_t)__VSF_HW_I2C_FIFO_MAX_CHUNK : (uint16_t)count;

        i2c_ptr->master.count = (uint16_t)count;
        i2c_ptr->master.cur_count = (uint16_t)count;

        reg->ctrl2 = ctrl2_base
                   | (has_start ? __VSF_HW_I2C_CTRL2_GENSTART : 0UL)
                   | (set_stop_now ? __VSF_HW_I2C_CTRL2_GENSTOP : 0UL)
                   | ((!set_stop_now && need_stop && !rlden) ? __VSF_HW_I2C_CTRL2_ASTOPEN : 0UL)
                   | ((uint32_t)chunk << __VSF_HW_I2C_CTRL2_CNT_SHIFT)
                   | (rlden ? __VSF_HW_I2C_CTRL2_RLDEN : 0UL);

        *cur_cmd_ptr = cmd | (vsf_i2c_cmd_t)__VSF_HW_I2C_CMD_FIFO_ACTIVE;
    }

    uint32_t sts = reg->sts;
    if ((sts & __VSF_HW_I2C_FIFO_ERR_MASK) != 0UL) {
        __vsf_hw_i2c_fifo_cleanup_error(reg, sts);
        i2c_ptr->master.cur_count = (uint16_t)(count - *offset_ptr);
        *cur_cmd_ptr = 0;
        return fsm_rt_err;
    }

    if (is_read) {
        while ((*offset_ptr < count) && reg->sts_bit.rdbf) {
            buffer_ptr[*offset_ptr] = (uint8_t)reg->rxdt;
            (*offset_ptr)++;
        }
    } else {
        while ((*offset_ptr < count) && reg->sts_bit.tdis) {
            reg->txdt = buffer_ptr[*offset_ptr];
            (*offset_ptr)++;
        }
    }

    if ((*offset_ptr < count) && !reg->ctrl2_bit.genstart && reg->sts_bit.tcrld) {
        uint_fast16_t remaining = count - *offset_ptr;
        bool next_rlden = (remaining > __VSF_HW_I2C_FIFO_MAX_CHUNK);
        uint16_t next_chunk = next_rlden ? (uint16_t)__VSF_HW_I2C_FIFO_MAX_CHUNK : (uint16_t)remaining;
        reg->ctrl2 = ctrl2_base
                   | ((need_stop && !next_rlden) ? __VSF_HW_I2C_CTRL2_ASTOPEN : 0UL)
                   | ((uint32_t)next_chunk << __VSF_HW_I2C_CTRL2_CNT_SHIFT)
                   | (next_rlden ? __VSF_HW_I2C_CTRL2_RLDEN : 0UL);
        if (!is_read) {
            while ((*offset_ptr < count) && reg->sts_bit.tdis) {
                reg->txdt = buffer_ptr[*offset_ptr];
                (*offset_ptr)++;
            }
        }
    }

    i2c_ptr->master.cur_count = (uint16_t)(count - *offset_ptr);

    sts = reg->sts;
    if ((sts & __VSF_HW_I2C_FIFO_ERR_MASK) != 0UL) {
        __vsf_hw_i2c_fifo_cleanup_error(reg, sts);
        *cur_cmd_ptr = 0;
        return fsm_rt_err;
    }

    if (need_stop) {
        if (!reg->ctrl2_bit.genstart && ((sts & I2C_STOPF_FLAG) != 0UL) && !reg->sts_bit.busyf) {
            if (is_read) {
                while ((*offset_ptr < count) && reg->sts_bit.rdbf) {
                    buffer_ptr[*offset_ptr] = (uint8_t)reg->rxdt;
                    (*offset_ptr)++;
                }
                i2c_ptr->master.cur_count = (uint16_t)(count - *offset_ptr);
            }
            reg->clr = I2C_STOPF_FLAG;
            if (*offset_ptr < count) {
                __vsf_hw_i2c_flush_tx(reg);
                *cur_cmd_ptr = 0;
                return fsm_rt_err;
            }
            *cur_cmd_ptr = cmd;
            return fsm_rt_cpl;
        }
    } else if (!reg->ctrl2_bit.genstart && ((sts & I2C_TDC_FLAG) != 0UL) && (*offset_ptr >= count)) {
        *cur_cmd_ptr = cmd;
        return fsm_rt_cpl;
    }

    return fsm_rt_on_going;
}

uint_fast16_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_master_get_transferred_count)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    uint_fast16_t done = i2c_ptr->master.count - i2c_ptr->master.cur_count;
#if VSF_HAL_USE_DMA == ENABLED
    if (i2c_ptr->master.cmd != 0) {
        if ((i2c_ptr->dma.tx.channel >= 0) && (i2c_ptr->dma.tx.dma != NULL)) {
            done += (uint_fast16_t)vsf_dma_channel_get_transferred_count(i2c_ptr->dma.tx.dma, i2c_ptr->dma.tx.channel);
        } else if ((i2c_ptr->dma.rx.channel >= 0) && (i2c_ptr->dma.rx.dma != NULL)) {
            done += (uint_fast16_t)vsf_dma_channel_get_transferred_count(i2c_ptr->dma.rx.dma, i2c_ptr->dma.rx.channel);
        }
    }
#endif
    return vsf_min(done, (uint_fast16_t)i2c_ptr->master.count);
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_slave_request)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    bool transmit_or_receive,
    uint_fast16_t count,
    uint8_t *buffer_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);
    VSF_HAL_ASSERT(0 != count);

    i2c_type *reg = i2c_ptr->hw.reg;
    vsf_protect_t orig = vsf_protect_int();
    if (transmit_or_receive) {
        __vsf_hw_i2c_flush_tx(reg);
        i2c_ptr->slave.tx.count = (uint16_t)count;
        i2c_ptr->slave.tx.buffer = buffer_ptr;
        i2c_ptr->slave.tx.transferred = 0;
        i2c_ptr->slave.tx.armed = true;
        if (!i2c_ptr->slave.rx.armed) {
            i2c_ptr->slave.last_dir_tx = true;
        }
        if (i2c_ptr->irq.isr.handler_fn == NULL) {
            reg->ctrl1_bit.tdien = 1;
        } else if (reg->sts_bit.busyf && !reg->sts_bit.addrf && i2c_ptr->slave.last_dir_tx) {
#if VSF_HAL_USE_DMA == ENABLED
            if (__vsf_hw_i2c_dma_start(i2c_ptr, true, buffer_ptr, count) == VSF_ERR_NONE) {
                reg->ctrl1_bit.tdien = 0;
                reg->ctrl1_bit.dmaten = 1;
            } else {
                reg->ctrl1_bit.tdien = 1;
            }
#else
            reg->ctrl1_bit.tdien = 1;
#endif
        }
    } else {
        i2c_ptr->slave.rx.count = (uint16_t)count;
        i2c_ptr->slave.rx.buffer = buffer_ptr;
        i2c_ptr->slave.rx.transferred = 0;
        i2c_ptr->slave.rx.armed = true;
        if (!i2c_ptr->slave.tx.armed) {
            i2c_ptr->slave.last_dir_tx = false;
        }
        if (i2c_ptr->irq.isr.handler_fn == NULL) {
            reg->ctrl1_bit.rdien = 1;
        } else if (reg->sts_bit.busyf && !reg->sts_bit.addrf && !i2c_ptr->slave.last_dir_tx) {
#if VSF_HAL_USE_DMA == ENABLED
            if (__vsf_hw_i2c_dma_start(i2c_ptr, false, buffer_ptr, count) == VSF_ERR_NONE) {
                reg->ctrl1_bit.rdien = 0;
                reg->ctrl1_bit.dmaren = 1;
            } else {
                reg->ctrl1_bit.rdien = 1;
            }
#else
            reg->ctrl1_bit.rdien = 1;
#endif
        }
    }
    i2c_ptr->slave.active = true;

    reg->ctrl1_bit.addrien = 1;
    reg->ctrl1_bit.stopien = 1;
    reg->ctrl1_bit.ackfailien = 1;
    reg->ctrl1_bit.errien = 1;
    vsf_unprotect_int(orig);
    return VSF_ERR_NONE;
}

uint_fast16_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_slave_fifo_transfer)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    bool transmit_or_receive,
    uint_fast16_t count,
    uint8_t *buffer_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);
    VSF_HAL_ASSERT(0 != count);

    i2c_type *reg = i2c_ptr->hw.reg;
    uint_fast16_t done = 0;
    if (transmit_or_receive) {
        while ((done < count) && reg->sts_bit.tdis) {
            reg->txdt = buffer_ptr[done++];
        }
    } else {
        while ((done < count) && reg->sts_bit.rdbf) {
            buffer_ptr[done++] = (uint8_t)reg->rxdt;
        }
    }
    return done;
}

uint_fast16_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_slave_get_transferred_count)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    if (i2c_ptr->slave.last_dir_tx) {
        uint_fast16_t done = i2c_ptr->slave.tx.transferred;
#if VSF_HAL_USE_DMA == ENABLED
        if (i2c_ptr->slave.active && (i2c_ptr->dma.tx.channel >= 0) && (i2c_ptr->dma.tx.dma != NULL)) {
            done += (uint_fast16_t)vsf_dma_channel_get_transferred_count(i2c_ptr->dma.tx.dma, i2c_ptr->dma.tx.channel);
        }
#endif
        return vsf_min(done, (uint_fast16_t)i2c_ptr->slave.tx.count);
    }
    uint_fast16_t done = i2c_ptr->slave.rx.transferred;
#if VSF_HAL_USE_DMA == ENABLED
    if (i2c_ptr->slave.active && (i2c_ptr->dma.rx.channel >= 0) && (i2c_ptr->dma.rx.dma != NULL)) {
        done += (uint_fast16_t)vsf_dma_channel_get_transferred_count(i2c_ptr->dma.rx.dma, i2c_ptr->dma.rx.channel);
    }
#endif
    return vsf_min(done, (uint_fast16_t)i2c_ptr->slave.rx.count);
}

static void VSF_MCONNECT(__, VSF_I2C_CFG_IMP_PREFIX, _i2c_irqhandler)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);

    vsf_i2c_isr_t *isr_ptr = &i2c_ptr->irq.isr;
    vsf_i2c_irq_mask_t irq_mask = VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_clear)(
        i2c_ptr, VSF_I2C_IRQ_ALL_BITS_MASK
    );
    irq_mask &= i2c_ptr->irq.mask;
    if ((irq_mask != 0) && (isr_ptr->handler_fn != NULL)) {
        isr_ptr->handler_fn(isr_ptr->target_ptr, (vsf_i2c_t *)i2c_ptr, irq_mask);
    }
}

vsf_i2c_capability_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_capability)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    return (vsf_i2c_capability_t) {
        .irq_mask                   = VSF_I2C_IRQ_MASK_MASTER_TX
                                    | VSF_I2C_IRQ_MASK_MASTER_RX
                                    | VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE
                                    | VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST
                                    | VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK
                                    | VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT
                                    | VSF_I2C_IRQ_MASK_SLAVE_START_OR_RESTART_DETECT
                                    | VSF_I2C_IRQ_MASK_SLAVE_STOP_DETECT
                                    | VSF_I2C_IRQ_MASK_SLAVE_ADDRESS_ACK
                                    | VSF_I2C_IRQ_MASK_SLAVE_TX
                                    | VSF_I2C_IRQ_MASK_SLAVE_RX
                                    | VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE,
        .support_restart            = 1,
        .support_no_start           = 1,
        .support_no_stop            = 1,
        .max_transfer_size          = 0xFFFF,
        .min_transfer_size          = 0,
    };
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_ctrl)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_i2c_irq_mask_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_clear)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);

    i2c_type *reg = i2c_ptr->hw.reg;
    uint32_t sts = reg->sts;
    uint32_t virtual_irq_mask = ((uint32_t)i2c_ptr->irq.virtual_mask) << 24;

    if (i2c_ptr->master.cmd != 0) {
        if (sts & (1UL << 9)) { // ARLOST
#if VSF_HAL_USE_DMA == ENABLED
            uint16_t dma_tx_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, true, false);
            uint16_t dma_rx_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, false, false);
            uint16_t dma_done = (uint16_t)(dma_tx_done + dma_rx_done);
            uint16_t adv = vsf_min(dma_done, i2c_ptr->master.cur_count);
            i2c_ptr->master.cur_buffer += adv;
            i2c_ptr->master.cur_count -= adv;
#endif
            reg->clr = (1UL << 9);
            virtual_irq_mask |= VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST;
            reg->ctrl1_bit.tdien = 0;
            reg->ctrl1_bit.rdien = 0;
            reg->ctrl1_bit.tdcien = 0;
            i2c_ptr->master.cmd = 0;
        }
        if (sts & (1UL << 4)) { // ACKFAIL
#if VSF_HAL_USE_DMA == ENABLED
            uint16_t dma_tx_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, true, false);
            uint16_t dma_rx_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, false, false);
            uint16_t dma_done = (uint16_t)(dma_tx_done + dma_rx_done);
            if (dma_done > 0) {
                uint16_t adv = vsf_min(dma_done, i2c_ptr->master.cur_count);
                i2c_ptr->master.cur_buffer += adv;
                i2c_ptr->master.cur_count -= adv;
                i2c_ptr->master.addr_phase_active = false;
            }
#endif
            reg->clr = (1UL << 4);
            if (i2c_ptr->master.addr_phase_active) {
                virtual_irq_mask |= VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
            } else {
                virtual_irq_mask |= VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
            }
            reg->ctrl1_bit.tdien = 0;
            reg->ctrl1_bit.rdien = 0;
            reg->ctrl1_bit.tdcien = 0;
            if (sts & (1UL << 5)) {
                reg->clr = (1UL << 5);
            }
            i2c_ptr->master.cmd = 0;
        } else {
            if (!reg->ctrl1_bit.dmaten && (sts & (1UL << 1)) && (i2c_ptr->master.cur_count > 0)) { // TDIS
                i2c_ptr->master.addr_phase_active = false;
                reg->txdt = *i2c_ptr->master.cur_buffer++;
                i2c_ptr->master.cur_count--;
                if (!(i2c_ptr->master.cmd & VSF_I2C_CMD_STOP) || reg->ctrl2_bit.rlden) {
                    reg->ctrl1_bit.tdcien = 1;
                }
            }
            if (!reg->ctrl1_bit.dmaren && (sts & (1UL << 2)) && (i2c_ptr->master.cur_count > 0)) { // RDBF
                i2c_ptr->master.addr_phase_active = false;
                *i2c_ptr->master.cur_buffer++ = (uint8_t)reg->rxdt;
                i2c_ptr->master.cur_count--;
                if (!(i2c_ptr->master.cmd & VSF_I2C_CMD_STOP) || reg->ctrl2_bit.rlden) {
                    reg->ctrl1_bit.tdcien = 1;
                }
            }
            if ((sts & ((1UL << 6) | (1UL << 7))) && !reg->ctrl2_bit.genstart) { // TDC / TCRLD
                i2c_ptr->master.addr_phase_active = false;
#if VSF_HAL_USE_DMA == ENABLED
                if (i2c_ptr->dma.tx.channel >= 0) {
                    uint16_t dma_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, true, false);
                    uint16_t adv = vsf_min(dma_done, i2c_ptr->master.cur_count);
                    i2c_ptr->master.cur_buffer += adv;
                    i2c_ptr->master.cur_count -= adv;
                }
                if (i2c_ptr->dma.rx.channel >= 0) {
                    uint16_t dma_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, false, true);
                    uint16_t adv = vsf_min(dma_done, i2c_ptr->master.cur_count);
                    i2c_ptr->master.cur_buffer += adv;
                    i2c_ptr->master.cur_count -= adv;
                    while ((reg->sts & (1UL << 2)) && (i2c_ptr->master.cur_count > 0)) {
                        *i2c_ptr->master.cur_buffer++ = (uint8_t)reg->rxdt;
                        i2c_ptr->master.cur_count--;
                    }
                }
#endif
                if (i2c_ptr->master.cur_count > 0) {
                    uint16_t next_chunk;
                    if (i2c_ptr->master.cur_count > 255) {
                        reg->ctrl2_bit.cnt = 255;
                        next_chunk = 255;
                    } else {
                        reg->ctrl2_bit.rlden = 0;
                        reg->ctrl2_bit.cnt = i2c_ptr->master.cur_count;
                        next_chunk = i2c_ptr->master.cur_count;
                    }
#if VSF_HAL_USE_DMA == ENABLED
                    bool is_read = ((i2c_ptr->master.cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ);
                    if (__vsf_hw_i2c_dma_start(i2c_ptr, !is_read, i2c_ptr->master.cur_buffer, next_chunk) ==
                        VSF_ERR_NONE) {
                        if (is_read) {
                            reg->ctrl1_bit.rdien = 0;
                            reg->ctrl1_bit.dmaren = 1;
                        } else {
                            reg->ctrl1_bit.tdien = 0;
                            reg->ctrl1_bit.dmaten = 1;
                        }
                        if ((i2c_ptr->master.cmd & VSF_I2C_CMD_STOP) && !reg->ctrl2_bit.rlden) {
                            reg->ctrl1_bit.tdcien = 0;
                        }
                    } else if (is_read) {
                        reg->ctrl1_bit.rdien = 1;
                    } else {
                        reg->ctrl1_bit.tdien = 1;
                    }
#else
                    VSF_UNUSED_PARAM(next_chunk);
#endif
                } else {
                    reg->ctrl1_bit.tdien = 0;
                    reg->ctrl1_bit.rdien = 0;
                    if (!(i2c_ptr->master.cmd & VSF_I2C_CMD_STOP)) {
                        reg->ctrl1_bit.tdcien = 0;
                        virtual_irq_mask |= VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
                        i2c_ptr->master.cmd = 0;
                    }
                }
            }
            if (sts & (1UL << 5)) { // STOPF
#if VSF_HAL_USE_DMA == ENABLED
                if (i2c_ptr->dma.rx.channel >= 0) {
                    uint16_t dma_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, false, true);
                    uint16_t adv = vsf_min(dma_done, i2c_ptr->master.cur_count);
                    i2c_ptr->master.cur_buffer += adv;
                    i2c_ptr->master.cur_count -= adv;
                }
                if (i2c_ptr->dma.tx.channel >= 0) {
                    uint16_t dma_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, true, false);
                    uint16_t adv = vsf_min(dma_done, i2c_ptr->master.cur_count);
                    i2c_ptr->master.cur_buffer += adv;
                    i2c_ptr->master.cur_count -= adv;
                }
#endif
                while ((reg->sts & (1UL << 2)) && (i2c_ptr->master.cur_count > 0)) {
                    *i2c_ptr->master.cur_buffer++ = (uint8_t)reg->rxdt;
                    i2c_ptr->master.cur_count--;
                }
                reg->clr = (1UL << 5);
                reg->ctrl1_bit.tdien = 0;
                reg->ctrl1_bit.rdien = 0;
                reg->ctrl1_bit.tdcien = 0;
                virtual_irq_mask |= VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
                i2c_ptr->master.cmd = 0;
            }
        }
    } else if (i2c_ptr->slave.active) {
#if VSF_HAL_USE_DMA == ENABLED
        /*
         * Before handling ADDRF (Repeated-START switch) or STOPF, finish any
         * in-flight RX DMA byte so the final RDBF byte is never dropped or
         * double-read via the stale sts snapshot.
         */
        if ((sts & ((1UL << 3) | (1UL << 5))) && (i2c_ptr->dma.rx.channel >= 0)) {
            uint16_t dma_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, false, true);
            i2c_ptr->slave.rx.transferred = (uint16_t)vsf_min(
                (uint32_t)i2c_ptr->slave.rx.transferred + dma_done,
                (uint32_t)i2c_ptr->slave.rx.count
            );
        }
#endif
        if (!reg->ctrl1_bit.dmaren && (reg->sts & (1UL << 2))) {  // 1. RDBF first so Sr handover never drops last RX byte
            if (i2c_ptr->slave.rx.armed && (i2c_ptr->slave.rx.transferred < i2c_ptr->slave.rx.count)) {
                i2c_ptr->slave.rx.buffer[i2c_ptr->slave.rx.transferred++] = (uint8_t)reg->rxdt;
            } else {
                uint8_t drain_val = (uint8_t)reg->rxdt;
                VSF_UNUSED_PARAM(drain_val);
            }
        }
        if (sts & (1UL << 3)) {  // 2. ADDRF: check SDIR and switch TX/RX direction
#if VSF_HAL_USE_DMA == ENABLED
            if (i2c_ptr->dma.tx.channel >= 0) {
                uint16_t dma_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, true, false);
                i2c_ptr->slave.tx.transferred = (uint16_t)vsf_min(
                    (uint32_t)i2c_ptr->slave.tx.transferred + dma_done,
                    (uint32_t)i2c_ptr->slave.tx.count
                );
            }
#endif
            bool dir_tx = !!(sts & (1UL << 16));
            virtual_irq_mask |= VSF_I2C_IRQ_MASK_SLAVE_START_OR_RESTART_DETECT;
            i2c_ptr->slave.last_dir_tx = dir_tx;
            if (dir_tx) {
                __vsf_hw_i2c_flush_tx(reg);
                i2c_ptr->slave.tx.transferred = 0;
                reg->ctrl1_bit.rdien = 0;
#if VSF_HAL_USE_DMA == ENABLED
                if (i2c_ptr->slave.tx.armed &&
                    (__vsf_hw_i2c_dma_start(i2c_ptr, true, i2c_ptr->slave.tx.buffer, i2c_ptr->slave.tx.count) ==
                     VSF_ERR_NONE)) {
                    reg->ctrl1_bit.tdien = 0;
                    reg->ctrl1_bit.dmaten = 1;
                } else {
                    reg->ctrl1_bit.tdien = 1;
                }
#else
                reg->ctrl1_bit.tdien = 1;
#endif
            } else {
                i2c_ptr->slave.rx.transferred = 0;
                reg->ctrl1_bit.tdien = 0;
#if VSF_HAL_USE_DMA == ENABLED
                if (i2c_ptr->slave.rx.armed &&
                    (__vsf_hw_i2c_dma_start(i2c_ptr, false, i2c_ptr->slave.rx.buffer, i2c_ptr->slave.rx.count) ==
                     VSF_ERR_NONE)) {
                    reg->ctrl1_bit.rdien = 0;
                    reg->ctrl1_bit.dmaren = 1;
                } else {
                    reg->ctrl1_bit.rdien = 1;
                }
#else
                reg->ctrl1_bit.rdien = 1;
#endif
            }
            reg->clr = (1UL << 3);
        }
        if (!reg->ctrl1_bit.dmaten && (reg->sts & (1UL << 1)) && i2c_ptr->slave.last_dir_tx) {  // 3. TDIS
            if (i2c_ptr->slave.tx.armed && (i2c_ptr->slave.tx.transferred < i2c_ptr->slave.tx.count)) {
                reg->txdt = i2c_ptr->slave.tx.buffer[i2c_ptr->slave.tx.transferred++];
            } else {
                reg->txdt = 0xFF;
            }
        }
        if (sts & (1UL << 4)) {  // 4. ACKFAIL
            reg->clr = (1UL << 4);
        }
        if (sts & (1UL << 5)) {  // 5. STOPF
#if VSF_HAL_USE_DMA == ENABLED
            if (i2c_ptr->dma.tx.channel >= 0) {
                uint16_t dma_done = __vsf_hw_i2c_dma_cancel_channel(i2c_ptr, true, false);
                i2c_ptr->slave.tx.transferred = (uint16_t)vsf_min(
                    (uint32_t)i2c_ptr->slave.tx.transferred + dma_done,
                    (uint32_t)i2c_ptr->slave.tx.count
                );
            }
#endif
            if (reg->sts & (1UL << 2)) {
                if (i2c_ptr->slave.rx.armed && (i2c_ptr->slave.rx.transferred < i2c_ptr->slave.rx.count)) {
                    i2c_ptr->slave.rx.buffer[i2c_ptr->slave.rx.transferred++] = (uint8_t)reg->rxdt;
                } else {
                    uint8_t drain_val = (uint8_t)reg->rxdt;
                    VSF_UNUSED_PARAM(drain_val);
                }
            }
            reg->clr = (1UL << 5);
            reg->ctrl1_bit.tdien = 0;
            reg->ctrl1_bit.rdien = 0;
            __vsf_hw_i2c_flush_tx(reg);
            i2c_ptr->slave.tx.armed = false;
            i2c_ptr->slave.rx.armed = false;
            i2c_ptr->slave.active = false;
            virtual_irq_mask |= VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE;
        }
    } else {
        uint32_t clr_mask = sts & __VSF_HW_I2C_CLR_VALID_MASK & irq_mask;
        if (clr_mask != 0) {
            reg->clr = clr_mask;
        }
    }

    uint32_t combined = (sts | virtual_irq_mask) & (uint32_t)irq_mask;
    i2c_ptr->irq.virtual_mask = (uint8_t)((virtual_irq_mask & ~((uint32_t)irq_mask)) >> 24);
    return (vsf_i2c_irq_mask_t)combined;
}

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_I2C_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_CTRL                ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_IRQ_CLEAR           ENABLED

#if VSF_HAL_USE_DMA == ENABLED
#   define __VSF_HW_I2C_DMA_HW_CFG_IMP(__IDX)                                   \
            .tx_dma_request = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C, \
                                           __IDX, _TX_DMA_REQUEST),             \
            .rx_dma_request = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C, \
                                           __IDX, _RX_DMA_REQUEST),
#   define __VSF_HW_I2C_DMA_CH_CFG_IMP                                          \
        .dma = {                                                                \
            .tx = { .channel = -1 },                                            \
            .rx = { .channel = -1 },                                            \
        },
#else
#   define __VSF_HW_I2C_DMA_HW_CFG_IMP(__IDX)
#   define __VSF_HW_I2C_DMA_CH_CFG_IMP
#endif

#define VSF_I2C_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t)                                \
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c, __IDX) = {                       \
        .hw = {                                                                 \
            .reg = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C, __IDX,     \
                                _REG),                                          \
            .clk = &VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C, __IDX,    \
                                 _CLK),                                         \
            .en = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C, __IDX,      \
                               _EN),                                            \
            .rst = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C, __IDX,     \
                                _RST),                                          \
            .event_irqn = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C,     \
                                       __IDX, _EVENT_IRQN),                     \
            .error_irqn = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C,     \
                                       __IDX, _ERROR_IRQN),                     \
            __VSF_HW_I2C_DMA_HW_CFG_IMP(__IDX)                                  \
        },                                                                      \
        __VSF_HW_I2C_DMA_CH_CFG_IMP                                             \
        __HAL_OP};                                                              \
    void VSF_MCONNECT(VSF_HW_INTERRUPT,                                         \
                      VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C, __IDX,  \
                                   _ERROR_IRQN))(void) {                        \
        uintptr_t irq_state = vsf_hal_irq_enter();                              \
        VSF_MCONNECT(__, VSF_I2C_CFG_IMP_PREFIX, _i2c_irqhandler)(              \
            &VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c, __IDX));                \
        vsf_hal_irq_leave(irq_state);                                           \
    }                                                                           \
    void VSF_MCONNECT(VSF_HW_INTERRUPT,                                         \
                      VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C, __IDX,  \
                                   _EVENT_IRQN))(void) {                        \
        uintptr_t irq_state = vsf_hal_irq_enter();                              \
        VSF_MCONNECT(__, VSF_I2C_CFG_IMP_PREFIX, _i2c_irqhandler)(              \
            &VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c, __IDX));                \
        vsf_hal_irq_leave(irq_state);                                           \
    }
#include "hal/driver/common/i2c/i2c_template.inc"

#endif /* VSF_HAL_USE_I2C */
