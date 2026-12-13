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

#if VSF_HAL_USE_DMA == ENABLED

#include "hal/vsf_hal.h"
#include "hal/driver/vendor_driver.h"

/*============================ MACROS ========================================*/

#define VSF_HW_DMA_MAX_TRANSFER_COUNT          0xFFFFu

/* AT32F43X DMAMUX parameter limits (7-bit request/sync IDs, 5-bit request count) */
#define VSF_HW_DMA_MUX_REQ_IDX_MAX             127u
#define VSF_HW_DMA_MUX_SYNC_REQCNT_MAX         32u
#define VSF_HW_DMA_MUX_SYNC_SIGNAL_MAX         127u

/* AT32F43X DMAMUX_CxCTRL field shifts:
 * - bits [18:8]  : SYNCEN / EVGEN / SYNCPOL (encoded in upper 16 bits of vsf_dma_channel_mode_t)
 * - bits [23:19] : REQCNT (request count - 1)
 * - bits [28:24] : SYNCSEL (synchronization input signal) */
#define VSF_HW_DMAMUX_MODE_SRC_SHIFT           16u
#define VSF_HW_DMAMUX_CTRL_MODE_SHIFT          8u
#define VSF_HW_DMAMUX_CTRL_REQCNT_SHIFT        19u
#define VSF_HW_DMAMUX_CTRL_SYNCSEL_SHIFT       24u

/* AT32F43X DMA_CxCTRL field definitions for M2P src/dst swap:
 * In MEMORY_TO_PERIPHERAL mode, hardware maps paddr=dst and maddr=src, so VSF's
 * src/dst increment and data-width bits must be swapped between PINCM(bit6)/MINCM(bit7)
 * and PWIDTH(bits9:8)/MWIDTH(bits11:10). */
#define VSF_HW_DMA_CTRL_PINCM_BIT              (1u << 6)
#define VSF_HW_DMA_CTRL_MINCM_BIT              (1u << 7)
#define VSF_HW_DMA_CTRL_INC_MASK               (0x03u << 6)
#define VSF_HW_DMA_CTRL_PWIDTH_MASK            (0x03u << 8)
#define VSF_HW_DMA_CTRL_MWIDTH_MASK            (0x03u << 10)
#define VSF_HW_DMA_CTRL_WIDTH_ALL_MASK         (0x0Fu << 8)
#define VSF_HW_DMA_CTRL_WIDTH_BIT_GAP          2u

/* AT32F43X DMA_STS / DMA_CLR allocates 4 bits per channel:
 * bit0=GF, bit1=FDTF (full transfer complete), bit2=HDTF, bit3=DTERRF. */
#define VSF_HW_DMA_CH_STS_SHIFT(__CH)          ((uint32_t)(__CH) << 2)
#define VSF_HW_DMA_CH_STS_FDTF_MASK            0x02u
#define VSF_HW_DMA_CH_CLR_ALL_MASK             0x0Fu

/* AT32F43X vendor dma_type exposes per-channel register blocks (0x14 B stride =
 * 4 channel regs + 1 reserved word) via reg->reserved1, and DMAMUX channel regs
 * via reg->reserved2. */
#define VSF_HW_DMA_CHANNEL_REG(__REG, __CH)    (&((vsf_hw_dma_channel_reg_t *)(__REG)->reserved1)[(__CH)])
#define VSF_HW_DMAMUX_CHANNEL_REG(__REG, __CH) (&((dmamux_channel_type *)(__REG)->reserved2)[(__CH)])

#ifndef VSF_HW_DMA_CFG_MULTI_CLASS
#define VSF_HW_DMA_CFG_MULTI_CLASS VSF_DMA_CFG_MULTI_CLASS
#endif

#define VSF_DMA_CFG_IMP_PREFIX        vsf_hw
#define VSF_DMA_CFG_IMP_UPCASE_PREFIX VSF_HW

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) {
    vsf_dma_isr_t isr;
    vsf_dma_irq_mask_t enabled_irq_mask;
    uint32_t total_count;
    uint32_t remain_count;
    uint16_t cur_count;
    uint8_t irqn;
    vsf_dma_channel_mode_t mode;
} VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t);

typedef struct VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) {
#if VSF_HW_DMA_CFG_MULTI_CLASS == ENABLED
    vsf_dma_t vsf_dma;
#endif
    dma_type *reg;
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t)
    channels[VSF_HW_DMA_CHANNEL_NUM];
    vsf_hw_peripheral_en_t en;
    vsf_hw_peripheral_rst_t rst;
    uint8_t channel_mask;
} VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t);

/* Per-channel register block padded to match AT32F43X 0x14-byte hardware stride */
typedef struct vsf_hw_dma_channel_reg_t {
    dma_channel_type;
    __IO uint32_t reserved1;
} vsf_hw_dma_channel_reg_t;

/*============================ IMPLEMENTATION ================================*/

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_init)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr,
                                                          vsf_dma_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    vsf_hw_peripheral_enable(dma_ptr->en);
    dma_ptr->reg->muxsel_bit.tblsel = 1;

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_fini)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    if (dma_ptr->channel_mask == 0) {
        vsf_hw_peripheral_disable(dma_ptr->en);
    }
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX,
                       _dma_channel_acquire)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr,
                                             vsf_dma_channel_hint_t *channel_hint_ptr)
{
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel_hint_ptr != NULL);

    int8_t channel;

    vsf_protect_t orig = vsf_protect_int();
    channel = vsf_ffz32(dma_ptr->channel_mask);
    if (channel >= VSF_HW_DMA_CHANNEL_NUM) {
        channel = -1;
    }
    if (channel >= 0) {
        dma_ptr->channel_mask |= 1 << channel;
    }
    vsf_unprotect_int(orig);

    if (channel >= 0) {
        vsf_hw_peripheral_enable(dma_ptr->en);
        dma_ptr->reg->muxsel_bit.tblsel = 1;
        channel_hint_ptr->channel = channel;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_FAIL;
}

void VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_release)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr,
                                                                uint8_t channel)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);

    vsf_protect_t orig = vsf_protect_int();
    dma_ptr->channel_mask &= ~(1 << channel);
    vsf_unprotect_int(orig);

    dma_type *reg = dma_ptr->reg;
    vsf_hw_dma_channel_reg_t *channel_reg = VSF_HW_DMA_CHANNEL_REG(reg, channel);
    dmamux_channel_type *mux_channel_reg = VSF_HW_DMAMUX_CHANNEL_REG(reg, channel);
    channel_reg->ctrl = 0;
    mux_channel_reg->muxctrl = 0;
    reg->clr = VSF_HW_DMA_CH_CLR_ALL_MASK << VSF_HW_DMA_CH_STS_SHIFT(channel);
    dma_ptr->channels[channel].remain_count = 0;
    dma_ptr->channels[channel].cur_count = 0;
    NVIC_DisableIRQ(dma_ptr->channels[channel].irqn);
    NVIC_ClearPendingIRQ(dma_ptr->channels[channel].irqn);
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX,
                       _dma_channel_config)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr, uint8_t channel,
                                            vsf_dma_channel_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr->dst_request_idx <= VSF_HW_DMA_MUX_REQ_IDX_MAX);
    VSF_HAL_ASSERT(cfg_ptr->src_request_idx <= VSF_HW_DMA_MUX_REQ_IDX_MAX);
    VSF_HAL_ASSERT(cfg_ptr->sync_reqcnt <= VSF_HW_DMA_MUX_SYNC_REQCNT_MAX);
    VSF_HAL_ASSERT(cfg_ptr->sync_signal <= VSF_HW_DMA_MUX_SYNC_SIGNAL_MAX);
    if ((cfg_ptr->isr.handler_fn != NULL) && (cfg_ptr->prio == vsf_arch_prio_invalid)) {
        VSF_HAL_ASSERT(0);
        return VSF_ERR_INVALID_PARAMETER;
    }

    dma_type *reg = dma_ptr->reg;
    vsf_hw_dma_channel_reg_t *channel_reg = VSF_HW_DMA_CHANNEL_REG(reg, channel);
    dmamux_channel_type *mux_channel_reg = VSF_HW_DMAMUX_CHANNEL_REG(reg, channel);
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[channel];

    channel_reg->ctrl_bit.chen = 0;

    vsf_dma_channel_mode_t mode = cfg_ptr->mode;

    switch (mode & VSF_DMA_DIRECTION_MASK) {
    case VSF_DMA_MEMORY_TO_PERIPHERAL:
        mode = ((mode & VSF_HW_DMA_CTRL_PINCM_BIT) << 1) | ((mode & VSF_HW_DMA_CTRL_MINCM_BIT) >> 1) |
               (mode & ~VSF_HW_DMA_CTRL_INC_MASK);
        mode = ((mode & VSF_HW_DMA_CTRL_PWIDTH_MASK) << VSF_HW_DMA_CTRL_WIDTH_BIT_GAP) |
               ((mode & VSF_HW_DMA_CTRL_MWIDTH_MASK) >> VSF_HW_DMA_CTRL_WIDTH_BIT_GAP) |
               (mode & ~VSF_HW_DMA_CTRL_WIDTH_ALL_MASK);
        mux_channel_reg->muxctrl = cfg_ptr->dst_request_idx;
        break;

    case VSF_DMA_PERIPHERAL_TO_MEMORY:
        mux_channel_reg->muxctrl = cfg_ptr->src_request_idx;
        break;

    default:
        mux_channel_reg->muxctrl = 0;
        break;
    }

    uint32_t dmamux_mode = (uint32_t)(cfg_ptr->mode & (VSF_DMA_EVENT | VSF_DMA_SYNC_RISING_AND_FALLING));
    uint32_t reqcnt_enc = (cfg_ptr->sync_reqcnt > 0u) ? ((uint32_t)(cfg_ptr->sync_reqcnt - 1u) & 0x1Fu) : 0u;
    mux_channel_reg->muxctrl |= ((dmamux_mode >> VSF_HW_DMAMUX_MODE_SRC_SHIFT)
                                 << VSF_HW_DMAMUX_CTRL_MODE_SHIFT) |
                                (reqcnt_enc << VSF_HW_DMAMUX_CTRL_REQCNT_SHIFT) |
                                ((uint32_t)cfg_ptr->sync_signal << VSF_HW_DMAMUX_CTRL_SYNCSEL_SHIFT);

    reg->clr = VSF_HW_DMA_CH_CLR_ALL_MASK << VSF_HW_DMA_CH_STS_SHIFT(channel);
    NVIC_ClearPendingIRQ(ch->irqn);
    uint32_t ctrl = (mode & VSF_HW_DMA_CTRL_CONFIG_MASK) | cfg_ptr->irq_mask;
    channel_reg->ctrl = ctrl;

    ch->isr = cfg_ptr->isr;
    ch->enabled_irq_mask = cfg_ptr->irq_mask;
    ch->mode = mode;
    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(ch->irqn, cfg_ptr->prio);
        NVIC_EnableIRQ(ch->irqn);
    } else {
        NVIC_DisableIRQ(ch->irqn);
    }

    return VSF_ERR_NONE;
}

static bool VSF_MCONNECT(__, VSF_DMA_CFG_IMP_PREFIX,
                         _dma_channel_update)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) * ch,
                                              vsf_hw_dma_channel_reg_t *channel_reg)
{
    if (ch->remain_count > 0) {
        ch->cur_count = vsf_min(ch->remain_count, VSF_HW_DMA_MAX_TRANSFER_COUNT);
        channel_reg->dtcnt = ch->cur_count;
        ch->remain_count -= ch->cur_count;
        channel_reg->ctrl_bit.chen = 1;
        return false;
    }
    return true;
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX,
                       _dma_channel_start)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr, uint8_t channel,
                                           vsf_dma_addr_t src_address, vsf_dma_addr_t dst_address, uint32_t count)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    VSF_HAL_ASSERT(count > 0);

    dma_type *reg = dma_ptr->reg;
    vsf_hw_dma_channel_reg_t *channel_reg = VSF_HW_DMA_CHANNEL_REG(reg, channel);
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[channel];

    channel_reg->ctrl_bit.chen = 0;

    vsf_dma_channel_mode_t direction = ch->mode & VSF_DMA_DIRECTION_MASK;
    uint32_t paddr, maddr;
    if (direction == VSF_DMA_MEMORY_TO_PERIPHERAL) {
        paddr = (uint32_t)dst_address;
        maddr = (uint32_t)src_address;
    } else if (direction == VSF_DMA_PERIPHERAL_TO_MEMORY) {
        paddr = (uint32_t)src_address;
        maddr = (uint32_t)dst_address;
    } else {
        paddr = (uint32_t)src_address;
        maddr = (uint32_t)dst_address;
    }
    channel_reg->paddr = paddr;
    channel_reg->maddr = maddr;

    ch->total_count = ch->remain_count = count;

    reg->clr = VSF_HW_DMA_CH_CLR_ALL_MASK << VSF_HW_DMA_CH_STS_SHIFT(channel);
    NVIC_ClearPendingIRQ(ch->irqn);
    VSF_MCONNECT(__, VSF_DMA_CFG_IMP_PREFIX, _dma_channel_update)(ch, channel_reg);

    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX,
                       _dma_channel_cancel)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr, uint8_t channel)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);

    dma_type *reg = dma_ptr->reg;
    vsf_hw_dma_channel_reg_t *channel_reg = VSF_HW_DMA_CHANNEL_REG(reg, channel);
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[channel];

    vsf_protect_t orig = vsf_protect_int();
    channel_reg->ctrl_bit.chen = 0;
    reg->clr = VSF_HW_DMA_CH_CLR_ALL_MASK << VSF_HW_DMA_CH_STS_SHIFT(channel);
    NVIC_ClearPendingIRQ(ch->irqn);
    ch->remain_count = 0;
    ch->cur_count = 0;
    vsf_unprotect_int(orig);
    return VSF_ERR_NONE;
}

uint32_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX,
                      _dma_channel_get_transferred_count)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr,
                                                          uint8_t channel)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);

    dma_type *reg = dma_ptr->reg;
    vsf_hw_dma_channel_reg_t *channel_reg = VSF_HW_DMA_CHANNEL_REG(reg, channel);
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[channel];
    uint32_t remaining = ch->remain_count + channel_reg->dtcnt;

    if (remaining >= ch->total_count) {
        return 0;
    }
    return ch->total_count - remaining;
}

vsf_dma_channel_status_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX,
                                      _dma_channel_status)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr,
                                                           uint8_t channel)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);

    dma_type *reg = dma_ptr->reg;
    vsf_hw_dma_channel_reg_t *channel_reg = VSF_HW_DMA_CHANNEL_REG(reg, channel);
    return (vsf_dma_channel_status_t){
        .is_busy = !!(channel_reg->ctrl_bit.chen &&
                      !(reg->sts & (VSF_HW_DMA_CH_STS_FDTF_MASK << VSF_HW_DMA_CH_STS_SHIFT(channel)))),
    };
}

static vsf_dma_irq_mask_t VSF_MCONNECT(__, VSF_DMA_CFG_IMP_PREFIX,
                                       _dma_irq_clear)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr,
                                                       uint8_t channel)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);

    dma_type *reg = dma_ptr->reg;
    uint32_t sts_shift = VSF_HW_DMA_CH_STS_SHIFT(channel);
    uint32_t sts_mask = reg->sts >> sts_shift;
    vsf_dma_irq_mask_t irq_mask = sts_mask & VSF_DMA_IRQ_ALL_BITS_MASK;

    if (irq_mask != 0u) {
        reg->clr = (uint32_t)irq_mask << sts_shift;
    }

    return irq_mask;
}

static void VSF_MCONNECT(__, VSF_DMA_CFG_IMP_PREFIX,
                         _dma_irqhandler)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr, uint8_t channel)
{
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);

    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[channel];
    dma_type *reg = dma_ptr->reg;
    vsf_hw_dma_channel_reg_t *channel_reg = VSF_HW_DMA_CHANNEL_REG(reg, channel);

    if (ch->isr.handler_fn == NULL) {
        channel_reg->ctrl_bit.fdtien = 0;
        channel_reg->ctrl_bit.hdtien = 0;
        channel_reg->ctrl_bit.dterrien = 0;
        reg->clr = VSF_HW_DMA_CH_CLR_ALL_MASK << VSF_HW_DMA_CH_STS_SHIFT(channel);
        VSF_HAL_ASSERT(0);
        return;
    }

    vsf_dma_irq_mask_t hw_irq_mask = VSF_MCONNECT(__, VSF_DMA_CFG_IMP_PREFIX, _dma_irq_clear)(dma_ptr, channel);
    if (hw_irq_mask == 0) {
        return;
    }

    vsf_dma_irq_mask_t irq_mask = hw_irq_mask & ch->enabled_irq_mask;

    if (hw_irq_mask & VSF_DMA_IRQ_MASK_ERROR) {
        channel_reg->ctrl_bit.chen = 0;
    } else if (hw_irq_mask & VSF_DMA_IRQ_MASK_CPL) {
        if (ch->remain_count > 0) {
            channel_reg->ctrl_bit.chen = 0;
            if (ch->mode & VSF_HW_DMA_CTRL_PINCM_BIT) {
                uint32_t pwidth_shift = ((uint32_t)ch->mode & VSF_HW_DMA_CTRL_PWIDTH_MASK) >> 8u;
                channel_reg->paddr += (uint32_t)ch->cur_count << pwidth_shift;
            }
            if (ch->mode & VSF_HW_DMA_CTRL_MINCM_BIT) {
                uint32_t mwidth_shift = ((uint32_t)ch->mode & VSF_HW_DMA_CTRL_MWIDTH_MASK) >> 10u;
                channel_reg->maddr += (uint32_t)ch->cur_count << mwidth_shift;
            }
            VSF_MCONNECT(__, VSF_DMA_CFG_IMP_PREFIX, _dma_channel_update)(ch, channel_reg);
            irq_mask &= ~VSF_DMA_IRQ_MASK_CPL;
        } else {
            channel_reg->ctrl_bit.chen = 0;
            ch->cur_count = 0;
        }
    }

    if ((irq_mask != 0) && (ch->isr.handler_fn != NULL)) {
        ch->isr.handler_fn(ch->isr.target_ptr, (vsf_dma_t *)dma_ptr, channel, irq_mask);
    }
}

vsf_dma_capability_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX,
                                  _dma_capability)(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) * dma_ptr)
{
    VSF_HAL_ASSERT(dma_ptr != NULL);
    return (vsf_dma_capability_t){
        .irq_mask = VSF_DMA_IRQ_ALL_BITS_MASK,
        .channel_count = VSF_HW_DMA_CHANNEL_NUM,
        .irq_count = VSF_HW_DMA_CHANNEL_NUM,
        .supported_modes = VSF_DMA_MODE_ALL_BITS_MASK | VSF_DMA_EVENT | VSF_DMA_SYNC_RISING | VSF_DMA_SYNC_FALLING |
                           VSF_DMA_SYNC_RISING_AND_FALLING,
        .max_transfer_count = VSF_HW_DMA_MAX_TRANSFER_COUNT,
        .addr_alignment = 1,
        .support_scatter_gather = 0,
    };
}

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_DMA_CFG_REIMPLEMENT_API_CAPABILITY ENABLED

#define VSF_DMA_IMP_IRQHANDLER(__CHANNEL_IDX, __DMA_IDX)                                                       \
    void VSF_MCONNECT(VSF_HW_INTERRUPT, VSF_MCONNECT(VSF_DMA_CFG_IMP_UPCASE_PREFIX, _DMA, __DMA_IDX, _CHANNEL, \
                                                     __CHANNEL_IDX, _IRQN))(void)                              \
    {                                                                                                          \
        uintptr_t ctx = vsf_hal_irq_enter();                                                                   \
        VSF_MCONNECT(__, VSF_DMA_CFG_IMP_PREFIX, _dma_irqhandler)(                                             \
            &VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma, __DMA_IDX), __CHANNEL_IDX);                            \
        vsf_hal_irq_leave(ctx);                                                                                \
    }
#define VSF_DMA_IMP_CHANNEL(__CHANNEL_IDX, __DMA_IDX)                                                         \
    [__CHANNEL_IDX] = {                                                                                       \
        .irqn = VSF_MCONNECT(VSF_DMA_CFG_IMP_UPCASE_PREFIX, _DMA, __DMA_IDX, _CHANNEL, __CHANNEL_IDX, _IRQN), \
    },

#define VSF_DMA_CFG_IMP_LV0(__IDX, __HAL_OP)                                                                 \
    VSF_MREPEAT(VSF_HW_DMA_CHANNEL_NUM, VSF_DMA_IMP_IRQHANDLER, __IDX)                                       \
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t)                                                             \
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma,                                                               \
                 __IDX) = { .reg = VSF_MCONNECT(VSF_DMA_CFG_IMP_UPCASE_PREFIX, _DMA, __IDX, _REG),           \
                            .en = VSF_MCONNECT(VSF_DMA_CFG_IMP_UPCASE_PREFIX, _DMA, __IDX, _EN),             \
                            .rst = VSF_MCONNECT(VSF_DMA_CFG_IMP_UPCASE_PREFIX, _DMA, __IDX, _RST),           \
                            .channels = { VSF_MREPEAT(VSF_HW_DMA_CHANNEL_NUM, VSF_DMA_IMP_CHANNEL, __IDX) }, \
                            __HAL_OP };
#include "hal/driver/common/dma/dma_template.inc"

#endif /* VSF_HAL_USE_DMA */
