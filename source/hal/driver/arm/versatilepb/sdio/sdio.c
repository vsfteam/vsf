/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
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

#include "./sdio.h"

#if VSF_HAL_USE_SDIO == ENABLED

#include "hal/vsf_hal.h"
#include "../driver.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_SDIO_CFG_MULTI_CLASS
#   define VSF_HW_SDIO_CFG_MULTI_CLASS          VSF_SDIO_CFG_MULTI_CLASS
#endif

#define VSF_SDIO_CFG_IMP_PREFIX                 vsf_hw
#define VSF_SDIO_CFG_IMP_UPCASE_PREFIX          VSF_HW

// ARM PrimeCell PL181 MMCI register offsets & bitfields
#define PL181_REG_POWER                         0x000UL
#define PL181_REG_CLOCK                         0x004UL
#define PL181_REG_ARGUMENT                      0x008UL
#define PL181_REG_COMMAND                       0x00CUL
#define PL181_REG_RESP0                         0x014UL
#define PL181_REG_RESP1                         0x018UL
#define PL181_REG_RESP2                         0x01CUL
#define PL181_REG_RESP3                         0x020UL
#define PL181_REG_DATATIMER                     0x024UL
#define PL181_REG_DATALENGTH                    0x028UL
#define PL181_REG_DATACTRL                      0x02CUL
#define PL181_REG_STATUS                        0x034UL
#define PL181_REG_CLEAR                         0x038UL
#define PL181_REG_MASK0                         0x03CUL
#define PL181_REG_FIFO                          0x080UL

#define PL181_POWER_ON                          0x03UL

#define PL181_CLK_DIV_MASK                      0x00FFUL
#define PL181_CLK_ENABLE                        (1UL << 8)
#define PL181_CLK_BYPASS                        (1UL << 10)
#define PL181_CLK_WIDEBUS                       (1UL << 11)

#define PL181_CMD_INDEX_MASK                    0x003FUL
#define PL181_CMD_WAITRESP                      (1UL << 6)
#define PL181_CMD_LONGRESP                      (1UL << 7)
#define PL181_CMD_CPSMEN                        (1UL << 10)

#define PL181_DCTRL_ENABLE                      (1UL << 0)
#define PL181_DCTRL_DIR_READ                    (1UL << 1)

#define PL181_STAT_CMDCRCFAIL                   (1UL << 0)
#define PL181_STAT_DATACRCFAIL                  (1UL << 1)
#define PL181_STAT_CMDTIMEOUT                   (1UL << 2)
#define PL181_STAT_DATATIMEOUT                  (1UL << 3)
#define PL181_STAT_TXUNDERRUN                   (1UL << 4)
#define PL181_STAT_RXOVERRUN                    (1UL << 5)
#define PL181_STAT_CMDRESPEND                   (1UL << 6)
#define PL181_STAT_CMDSENT                      (1UL << 7)
#define PL181_STAT_DATAEND                      (1UL << 8)
#define PL181_STAT_CMDACTIVE                    (1UL << 11)
#define PL181_STAT_TXACTIVE                     (1UL << 12)
#define PL181_STAT_RXACTIVE                     (1UL << 13)
#define PL181_STAT_TXFIFOHALFEMPTY              (1UL << 14)
#define PL181_STAT_RXDATAAVLBL                  (1UL << 21)
#define PL181_STAT_CLEAR_MASK                   0x07FFUL

#define PL181_RESP_IRQ_BITS                                                     \
    (PL181_STAT_CMDCRCFAIL | PL181_STAT_CMDTIMEOUT |                            \
     PL181_STAT_CMDRESPEND | PL181_STAT_CMDSENT)

#define PL181_DATA_IRQ_BITS                                                     \
    (PL181_STAT_DATACRCFAIL | PL181_STAT_DATATIMEOUT |                          \
     PL181_STAT_TXUNDERRUN | PL181_STAT_RXOVERRUN |                             \
     PL181_STAT_DATAEND)

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) {
#if VSF_HW_SDIO_CFG_MULTI_CLASS == ENABLED
    vsf_sdio_t          vsf_sdio;
#endif
    uintptr_t           reg_base;
    IRQn_Type           irqn;
    vsf_sdio_cfg_t      cfg;
    vsf_sdio_irq_mask_t irq_mask;
    vsf_sdio_reqop_t    cur_op;
    uint8_t            *data_buf;
    uint32_t            data_remaining;
    uint32_t            data_offset;
    bool                data_active;
    bool                data_is_read;
    bool                cmd_active;
} VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t);

/*============================ IMPLEMENTATION ================================*/

static inline volatile uint32_t *__pl181_reg(const vsf_hw_sdio_t *sdio_ptr, uint32_t off)
{
    return (volatile uint32_t *)(sdio_ptr->reg_base + off);
}

static void __pl181_update_mask0(const vsf_hw_sdio_t *sdio_ptr)
{
    uint32_t mask0 = 0;
    if (sdio_ptr->irq_mask & SDIO_IRQ_MASK_HOST_RESP_DONE) {
        mask0 |= PL181_RESP_IRQ_BITS;
    }
    if (sdio_ptr->irq_mask & SDIO_IRQ_MASK_HOST_DATA_DONE) {
        mask0 |= PL181_DATA_IRQ_BITS;
        if (sdio_ptr->data_active && !sdio_ptr->data_is_read &&
            (sdio_ptr->data_offset < sdio_ptr->data_remaining)) {
            mask0 |= PL181_STAT_TXFIFOHALFEMPTY;
        }
    }
    *__pl181_reg(sdio_ptr, PL181_REG_MASK0) = mask0;
}

static void __pl181_drain_rx_fifo(vsf_hw_sdio_t *sdio_ptr)
{
    if (!sdio_ptr->data_active || !sdio_ptr->data_is_read || (sdio_ptr->data_buf == NULL)) {
        return;
    }

    while ((*__pl181_reg(sdio_ptr, PL181_REG_STATUS) & PL181_STAT_RXDATAAVLBL) &&
           (sdio_ptr->data_offset < sdio_ptr->data_remaining)) {
        uint32_t word = *__pl181_reg(sdio_ptr, PL181_REG_FIFO);
        uint32_t left = sdio_ptr->data_remaining - sdio_ptr->data_offset;
        uint32_t copy = left < 4UL ? left : 4UL;
        for (uint32_t i = 0; i < copy; i++) {
            sdio_ptr->data_buf[sdio_ptr->data_offset + i] = (uint8_t)((word >> (i * 8U)) & 0xFFU);
        }
        sdio_ptr->data_offset += copy;
    }
}

static void __pl181_push_tx_fifo(vsf_hw_sdio_t *sdio_ptr)
{
    if (!sdio_ptr->data_active || sdio_ptr->data_is_read || (sdio_ptr->data_buf == NULL)) {
        return;
    }

    uint32_t words = 0;
    while ((sdio_ptr->data_offset < sdio_ptr->data_remaining) && (words < 8UL)) {
        uint32_t word = 0;
        uint32_t left = sdio_ptr->data_remaining - sdio_ptr->data_offset;
        uint32_t copy = left < 4UL ? left : 4UL;
        for (uint32_t i = 0; i < copy; i++) {
            word |= ((uint32_t)sdio_ptr->data_buf[sdio_ptr->data_offset + i]) << (i * 8U);
        }
        *__pl181_reg(sdio_ptr, PL181_REG_FIFO) = word;
        sdio_ptr->data_offset += copy;
        words++;
    }
}

static vsf_sdio_irq_mask_t __pl181_stat_to_irq_mask(uint32_t stat)
{
    vsf_sdio_irq_mask_t mask = 0;
    if (stat & PL181_RESP_IRQ_BITS) {
        mask |= SDIO_IRQ_MASK_HOST_RESP_DONE;
    }
    if (stat & PL181_DATA_IRQ_BITS) {
        mask |= SDIO_IRQ_MASK_HOST_DATA_DONE;
    }
    return mask;
}

static void __pl181_read_resp(const vsf_hw_sdio_t *sdio_ptr, uint32_t resp[4])
{
    uint32_t resp_mode = sdio_ptr->cur_op & (3UL << 5);
    if (resp_mode == __SDIO_CMDOP_RESP_LONG_CRC) {
        resp[0] = *__pl181_reg(sdio_ptr, PL181_REG_RESP3);
        resp[1] = *__pl181_reg(sdio_ptr, PL181_REG_RESP2);
        resp[2] = *__pl181_reg(sdio_ptr, PL181_REG_RESP1);
        resp[3] = *__pl181_reg(sdio_ptr, PL181_REG_RESP0);
    } else {
        resp[0] = *__pl181_reg(sdio_ptr, PL181_REG_RESP0);
        resp[1] = 0;
        resp[2] = 0;
        resp[3] = 0;
    }
}

static vsf_sdio_reqsts_t __pl181_stat_to_reqsts(const vsf_hw_sdio_t *sdio_ptr, uint32_t stat)
{
    vsf_sdio_reqsts_t reqsts = SDIO_REQSTS_DONE;
    uint32_t resp_mode = sdio_ptr->cur_op & (3UL << 5);

    if (stat & (PL181_STAT_CMDTIMEOUT | PL181_STAT_DATATIMEOUT |
                PL181_STAT_TXUNDERRUN | PL181_STAT_RXOVERRUN)) {
        reqsts |= SDIO_REQSTS_ERR_RESP_NONE;
    }
    // PL181 asserts CMDCRCFAIL on R3 (OCR has no CRC7); ignore CRC failure for short non-CRC responses.
    if ((stat & PL181_STAT_CMDCRCFAIL) && (resp_mode != __SDIO_CMDOP_RESP_SHORT)) {
        reqsts |= SDIO_REQSTS_ERR_RESP_CRC;
    }
    if (stat & PL181_STAT_DATACRCFAIL) {
        reqsts |= SDIO_REQSTS_ERR_DATA_CRC;
    }
    return reqsts;
}

static void VSF_MCONNECT(__, VSF_SDIO_CFG_IMP_PREFIX, _sdio_irqhandler)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);

    __pl181_drain_rx_fifo(sdio_ptr);

    uint32_t stat = *__pl181_reg(sdio_ptr, PL181_REG_STATUS);
    uint32_t mask0 = *__pl181_reg(sdio_ptr, PL181_REG_MASK0);
    *__pl181_reg(sdio_ptr, PL181_REG_CLEAR) = stat & PL181_STAT_CLEAR_MASK;

    if ((stat & PL181_STAT_TXFIFOHALFEMPTY) && sdio_ptr->data_active && !sdio_ptr->data_is_read) {
        __pl181_push_tx_fifo(sdio_ptr);
        __pl181_update_mask0(sdio_ptr);
    }

    uint32_t fired = stat & mask0;
    vsf_sdio_irq_mask_t irq_evt = __pl181_stat_to_irq_mask(fired) & sdio_ptr->irq_mask;
    if (!sdio_ptr->cmd_active && !(fired & PL181_DATA_IRQ_BITS)) {
        return;
    }

    if (irq_evt & SDIO_IRQ_MASK_HOST_RESP_DONE) {
        sdio_ptr->cmd_active = false;
    }
    if (irq_evt & SDIO_IRQ_MASK_HOST_DATA_DONE) {
        sdio_ptr->data_active = false;
        *__pl181_reg(sdio_ptr, PL181_REG_DATACTRL) = 0;
        __pl181_update_mask0(sdio_ptr);
    }

    if ((irq_evt != 0) && (sdio_ptr->cfg.isr.handler_fn != NULL)) {
        uint32_t resp[4];
        __pl181_read_resp(sdio_ptr, resp);
        vsf_sdio_reqsts_t reqsts = __pl181_stat_to_reqsts(sdio_ptr, stat);
        sdio_ptr->cfg.isr.handler_fn(
            sdio_ptr->cfg.isr.target_ptr,
            (vsf_sdio_t *)sdio_ptr,
            irq_evt,
            reqsts,
            resp
        );
    }
}

vsf_err_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_init)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    vsf_sdio_cfg_t *cfg_ptr
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (cfg_ptr->mode != SDIO_MODE_HOST) {
        return VSF_ERR_NOT_SUPPORT;
    }

    sdio_ptr->cfg = *cfg_ptr;
    sdio_ptr->irq_mask = 0;
    sdio_ptr->cur_op = 0;
    sdio_ptr->data_buf = NULL;
    sdio_ptr->data_remaining = 0;
    sdio_ptr->data_offset = 0;
    sdio_ptr->data_active = false;
    sdio_ptr->data_is_read = false;
    sdio_ptr->cmd_active = false;

    *__pl181_reg(sdio_ptr, PL181_REG_MASK0) = 0;
    *__pl181_reg(sdio_ptr, PL181_REG_DATACTRL) = 0;
    *__pl181_reg(sdio_ptr, PL181_REG_CLEAR) = PL181_STAT_CLEAR_MASK;
    *__pl181_reg(sdio_ptr, PL181_REG_POWER) = PL181_POWER_ON;

    vsf_hw_sdio_set_clock(sdio_ptr, 400000UL, false);
    vsf_hw_sdio_set_bus_width(sdio_ptr, 1U);

    if (cfg_ptr->isr.handler_fn != NULL) {
        vsf_hw_versatilepb_irq_enable(sdio_ptr->irqn);
    } else {
        vsf_hw_versatilepb_irq_disable(sdio_ptr->irqn);
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_fini)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    vsf_hw_versatilepb_irq_disable(sdio_ptr->irqn);
    *__pl181_reg(sdio_ptr, PL181_REG_MASK0) = 0;
    *__pl181_reg(sdio_ptr, PL181_REG_DATACTRL) = 0;
    *__pl181_reg(sdio_ptr, PL181_REG_CLOCK) = 0;
    *__pl181_reg(sdio_ptr, PL181_REG_POWER) = 0;
    *__pl181_reg(sdio_ptr, PL181_REG_CLEAR) = PL181_STAT_CLEAR_MASK;
    sdio_ptr->irq_mask = 0;
    sdio_ptr->cmd_active = false;
    sdio_ptr->data_active = false;
    sdio_ptr->cfg.isr.handler_fn = NULL;
}

vsf_err_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_get_configuration)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    vsf_sdio_cfg_t *cfg_ptr
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    *cfg_ptr = sdio_ptr->cfg;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_irq_enable)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    vsf_sdio_irq_mask_t irq_mask
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    sdio_ptr->irq_mask |= irq_mask & SDIO_IRQ_MASK_HOST_ALL;
    __pl181_update_mask0(sdio_ptr);
}

void VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_irq_disable)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    vsf_sdio_irq_mask_t irq_mask
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    sdio_ptr->irq_mask &= ~(irq_mask & SDIO_IRQ_MASK_HOST_ALL);
    __pl181_update_mask0(sdio_ptr);
}

vsf_sdio_irq_mask_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_irq_clear)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    vsf_sdio_irq_mask_t irq_mask
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    uint32_t stat = *__pl181_reg(sdio_ptr, PL181_REG_STATUS);
    vsf_sdio_irq_mask_t prev = __pl181_stat_to_irq_mask(stat);
    uint32_t clear_bits = 0;
    if (irq_mask & SDIO_IRQ_MASK_HOST_RESP_DONE) {
        clear_bits |= PL181_RESP_IRQ_BITS;
    }
    if (irq_mask & SDIO_IRQ_MASK_HOST_DATA_DONE) {
        clear_bits |= PL181_DATA_IRQ_BITS;
    }
    *__pl181_reg(sdio_ptr, PL181_REG_CLEAR) = stat & clear_bits;
    return prev & irq_mask;
}

vsf_sdio_status_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_status)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    uint32_t stat = *__pl181_reg(sdio_ptr, PL181_REG_STATUS);
    vsf_sdio_status_t status = { 0 };
    if (stat & (PL181_STAT_CMDACTIVE | PL181_STAT_TXACTIVE | PL181_STAT_RXACTIVE)) {
        status.req_status = SDIO_REQSTS_BUSY;
    }
    return status;
}

vsf_sdio_capability_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_capability)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    return (vsf_sdio_capability_t){
        .bus_width           = SDIO_CAP_BUS_WIDTH_1 | SDIO_CAP_BUS_WIDTH_4,
        .max_freq_hz         = VSF_VERSATILEPB_MMCI_CLK_HZ,
        .data_ptr_alignment  = 4U,
        .data_size_alignment = 4U,
        .support_ddr         = false,
        .max_data_size       = 65535U,
    };
}

vsf_err_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_set_clock)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    uint32_t clock_hz,
    bool is_ddr
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    if ((clock_hz == 0) || is_ddr) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    uint32_t clk = *__pl181_reg(sdio_ptr, PL181_REG_CLOCK) & ~(PL181_CLK_DIV_MASK | PL181_CLK_BYPASS);
    if (clock_hz >= VSF_VERSATILEPB_MMCI_CLK_HZ) {
        clk |= PL181_CLK_BYPASS;
    } else {
        uint32_t div = VSF_VERSATILEPB_MMCI_CLK_HZ / (2UL * clock_hz);
        if (div > 0UL) {
            div--;
        }
        if (div > PL181_CLK_DIV_MASK) {
            div = PL181_CLK_DIV_MASK;
        }
        clk |= div;
    }
    *__pl181_reg(sdio_ptr, PL181_REG_CLOCK) = clk | PL181_CLK_ENABLE;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_set_bus_width)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    uint8_t bus_width
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    uint32_t clk = *__pl181_reg(sdio_ptr, PL181_REG_CLOCK) & ~PL181_CLK_WIDEBUS;
    if (bus_width == 1U) {
        *__pl181_reg(sdio_ptr, PL181_REG_CLOCK) = clk;
        return VSF_ERR_NONE;
    }
    if (bus_width == 4U) {
        *__pl181_reg(sdio_ptr, PL181_REG_CLOCK) = clk | PL181_CLK_WIDEBUS;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_INVALID_PARAMETER;
}

vsf_err_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_host_request)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    vsf_sdio_req_t *req_ptr
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    VSF_HAL_ASSERT(req_ptr != NULL);
    if (req_ptr->cmd & ~PL181_CMD_INDEX_MASK) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    uint32_t xfer_mode = req_ptr->op & 0x03UL;
    bool has_data = (xfer_mode != SDIO_CMDOP_BYTE);
    if (has_data && ((req_ptr->buffer == NULL) || (req_ptr->count == 0) || (req_ptr->block_size_bits > 11U))) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    *__pl181_reg(sdio_ptr, PL181_REG_CLEAR) = PL181_STAT_CLEAR_MASK;
    sdio_ptr->cur_op = req_ptr->op;
    sdio_ptr->cmd_active = true;

    if (has_data) {
        sdio_ptr->data_buf = req_ptr->buffer;
        sdio_ptr->data_remaining = req_ptr->count;
        sdio_ptr->data_offset = 0;
        sdio_ptr->data_active = true;
        sdio_ptr->data_is_read = !(req_ptr->op & SDIO_CMDOP_WRITE);

        *__pl181_reg(sdio_ptr, PL181_REG_DATATIMER) = 0xFFFFFFFFUL;
        *__pl181_reg(sdio_ptr, PL181_REG_DATALENGTH) = req_ptr->count;
        uint32_t dctrl = PL181_DCTRL_ENABLE | ((uint32_t)req_ptr->block_size_bits << 4);
        if (sdio_ptr->data_is_read) {
            dctrl |= PL181_DCTRL_DIR_READ;
        }
        *__pl181_reg(sdio_ptr, PL181_REG_DATACTRL) = dctrl;
        if (!sdio_ptr->data_is_read) {
            __pl181_push_tx_fifo(sdio_ptr);
        }
        __pl181_update_mask0(sdio_ptr);
    } else {
        sdio_ptr->data_active = false;
        *__pl181_reg(sdio_ptr, PL181_REG_DATACTRL) = 0;
        __pl181_update_mask0(sdio_ptr);
    }

    uint32_t cmd = (req_ptr->cmd & PL181_CMD_INDEX_MASK) | PL181_CMD_CPSMEN;
    if (req_ptr->op & __SDIO_CMDOP_RESP) {
        cmd |= PL181_CMD_WAITRESP;
        if ((req_ptr->op & (3UL << 5)) == __SDIO_CMDOP_RESP_LONG_CRC) {
            cmd |= PL181_CMD_LONGRESP;
        }
    }

    *__pl181_reg(sdio_ptr, PL181_REG_ARGUMENT) = req_ptr->arg;
    *__pl181_reg(sdio_ptr, PL181_REG_COMMAND) = cmd;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_ctrl)(
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t) *sdio_ptr,
    vsf_sdio_ctrl_t ctrl,
    void *param
)
{
    VSF_HAL_ASSERT(sdio_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

/*============================ INCLUDES ======================================*/

#define VSF_SDIO_CFG_MODE_CHECK_UNIQUE                  VSF_HAL_CHECK_MODE_LOOSE
#define VSF_SDIO_CFG_IRQ_MASK_CHECK_UNIQUE              VSF_HAL_CHECK_MODE_STRICT
#define VSF_SDIO_CFG_REQOP_CHECK_UNIQUE                 VSF_HAL_CHECK_MODE_LOOSE
#define VSF_SDIO_CFG_REQSTS_CHECK_UNIQUE                VSF_HAL_CHECK_MODE_STRICT

#define VSF_SDIO_CFG_REIMPLEMENT_API_CAPABILITY         ENABLED
#define VSF_SDIO_CFG_REIMPLEMENT_API_CTRL               ENABLED
#define VSF_SDIO_CFG_REIMPLEMENT_API_GET_CONFIGURATION  ENABLED
#define VSF_SDIO_CFG_REIMPLEMENT_API_IRQ_CLEAR          ENABLED

#define VSF_SDIO_CFG_IMP_LV0(__IDX, __HAL_OP)                                   \
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio_t)                              \
    VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio, __IDX) = {                     \
        __HAL_OP                                                                \
        .reg_base   = VSF_MCONNECT(VSF_SDIO_CFG_IMP_UPCASE_PREFIX, _SDIO, __IDX, _REG), \
        .irqn       = VSF_MCONNECT(VSF_SDIO_CFG_IMP_UPCASE_PREFIX, _SDIO, __IDX, _IRQN), \
    };                                                                          \
    VSF_CAL_ROOT void VSF_MCONNECT(VSF_SDIO_CFG_IMP_UPCASE_PREFIX, _SDIO, __IDX, _IRQHandler)(void) \
    {                                                                           \
        uintptr_t ctx = vsf_hal_irq_enter();                                    \
        VSF_MCONNECT(__, VSF_SDIO_CFG_IMP_PREFIX, _sdio_irqhandler)(            \
            &VSF_MCONNECT(VSF_SDIO_CFG_IMP_PREFIX, _sdio, __IDX));              \
        vsf_hal_irq_leave(ctx);                                                 \
    }

#include "hal/driver/common/sdio/sdio_template.inc"

#endif      // VSF_HAL_USE_SDIO == ENABLED
/* EOF */
