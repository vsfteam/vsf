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

/*============================ MACROS ========================================*/

#ifndef VSF_HW_DMA_CFG_MULTI_CLASS
#   define VSF_HW_DMA_CFG_MULTI_CLASS           VSF_DMA_CFG_MULTI_CLASS
#endif

#define VSF_DMA_CFG_IMP_PREFIX                  vsf_hw
#define VSF_DMA_CFG_IMP_UPCASE_PREFIX           VSF_HW

#define VSF_HW_DMA_MAX_TRANSFER_COUNT           65536u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) {
    vsf_dma_isr_t               isr;
    vsf_dma_channel_cfg_t       cfg;
    uint32_t                    ctl_template;
    uint32_t                    total_count;
    uint32_t                    remain_count;
    uint32_t                    cur_count;
    bool                        is_mem_to_mem;
    bool                        is_busy;
} VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t);

typedef struct VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) {
#if VSF_HW_DMA_CFG_MULTI_CLASS == ENABLED
    vsf_dma_t                   vsf_dma;
#endif
    PDMA_T                      *reg;
    IRQn_Type                   irqn;
    vsf_dma_cfg_t               cfg;
    uint16_t                    channel_mask;
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t)
                                channels[VSF_HW_DMA_CHANNEL_NUM];
} VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static bool __vsf_hw_dma_encode_width(vsf_dma_channel_mode_t mode, uint32_t *txwidth_out)
{
    uint32_t src_w = mode & VSF_DMA_SRC_WIDTH_MASK;
    uint32_t dst_w = mode & VSF_DMA_DST_WIDTH_MASK;

    if ((src_w == VSF_DMA_SRC_WIDTH_BYTE_1) && (dst_w == VSF_DMA_DST_WIDTH_BYTE_1)) {
        *txwidth_out = 0x00ul << PDMA_DSCT_CTL_TXWIDTH_Pos;
        return true;
    }
    if ((src_w == VSF_DMA_SRC_WIDTH_BYTES_2) && (dst_w == VSF_DMA_DST_WIDTH_BYTES_2)) {
        *txwidth_out = 0x01ul << PDMA_DSCT_CTL_TXWIDTH_Pos;
        return true;
    }
    if ((src_w == VSF_DMA_SRC_WIDTH_BYTES_4) && (dst_w == VSF_DMA_DST_WIDTH_BYTES_4)) {
        *txwidth_out = 0x02ul << PDMA_DSCT_CTL_TXWIDTH_Pos;
        return true;
    }
    return false;
}

static bool __vsf_hw_dma_encode_inc(vsf_dma_channel_mode_t mode, uint32_t *inc_out)
{
    uint32_t src_inc = mode & VSF_DMA_SRC_ADDR_MASK;
    uint32_t dst_inc = mode & VSF_DMA_DST_ADDR_MASK;
    uint32_t val = 0;

    if (src_inc == VSF_DMA_SRC_ADDR_NO_CHANGE) {
        val |= 0x03ul << PDMA_DSCT_CTL_SAINC_Pos;
    } else if (src_inc != VSF_DMA_SRC_ADDR_INCREMENT) {
        return false;
    }

    if (dst_inc == VSF_DMA_DST_ADDR_NO_CHANGE) {
        val |= 0x03ul << PDMA_DSCT_CTL_DAINC_Pos;
    } else if (dst_inc != VSF_DMA_DST_ADDR_INCREMENT) {
        return false;
    }

    *inc_out = val;
    return true;
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_init)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    vsf_dma_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if ((NULL == dma_ptr) || (NULL == cfg_ptr)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    dma_ptr->cfg = *cfg_ptr;
    dma_ptr->channel_mask = 0;

    bool state = m480_reg_unlock();
    CLK->AHBCLK |= CLK_AHBCLK_PDMACKEN_Msk;
    SYS->IPRST0 |= SYS_IPRST0_PDMARST_Msk;
    SYS->IPRST0 &= ~SYS_IPRST0_PDMARST_Msk;
    m480_reg_lock(state);

    if (cfg_ptr->prio != vsf_arch_prio_invalid) {
        NVIC_SetPriority(dma_ptr->irqn, (uint32_t)cfg_ptr->prio);
        NVIC_EnableIRQ(dma_ptr->irqn);
    } else {
        NVIC_DisableIRQ(dma_ptr->irqn);
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_fini)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    if (NULL == dma_ptr) {
        return;
    }

    NVIC_DisableIRQ(dma_ptr->irqn);
    dma_ptr->reg->INTEN = 0;
    dma_ptr->reg->CHCTL = 0;

    bool state = m480_reg_unlock();
    CLK->AHBCLK &= ~CLK_AHBCLK_PDMACKEN_Msk;
    m480_reg_lock(state);
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_get_configuration)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    vsf_dma_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if ((NULL == dma_ptr) || (NULL == cfg_ptr)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    *cfg_ptr = dma_ptr->cfg;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_acquire)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    vsf_dma_channel_hint_t *channel_hint_ptr
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(NULL != channel_hint_ptr);
    if ((NULL == dma_ptr) || (NULL == channel_hint_ptr)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    int8_t ch = -1;
    vsf_protect_t orig = vsf_protect_int();
        if (channel_hint_ptr->channel >= 0) {
            if ((channel_hint_ptr->channel < VSF_HW_DMA_CHANNEL_NUM) &&
                !(dma_ptr->channel_mask & (1u << channel_hint_ptr->channel))) {
                ch = channel_hint_ptr->channel;
                dma_ptr->channel_mask |= (uint16_t)(1u << ch);
            }
        } else {
            for (int8_t i = 0; i < VSF_HW_DMA_CHANNEL_NUM; i++) {
                if (!(dma_ptr->channel_mask & (1u << i))) {
                    ch = i;
                    dma_ptr->channel_mask |= (uint16_t)(1u << i);
                    break;
                }
            }
        }
    vsf_unprotect_int(orig);

    if (ch < 0) {
        return VSF_ERR_NOT_AVAILABLE;
    }
    channel_hint_ptr->channel = ch;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_release)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    uint8_t channel
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    if ((NULL == dma_ptr) || (channel >= VSF_HW_DMA_CHANNEL_NUM)) {
        return;
    }

    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_cancel)(dma_ptr, channel);

    vsf_protect_t orig = vsf_protect_int();
        dma_ptr->channel_mask &= (uint16_t)~(1u << channel);
    vsf_unprotect_int(orig);
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_config)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    uint8_t channel,
    vsf_dma_channel_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if ((NULL == dma_ptr) || (channel >= VSF_HW_DMA_CHANNEL_NUM) || (NULL == cfg_ptr)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    if (cfg_ptr->irq_mask & ~VSF_DMA_IRQ_MASK_CPL) {
        return VSF_ERR_NOT_SUPPORT;
    }

    uint32_t txwidth = 0, inc_bits = 0;
    if (!__vsf_hw_dma_encode_width(cfg_ptr->mode, &txwidth) ||
        !__vsf_hw_dma_encode_inc(cfg_ptr->mode, &inc_bits)) {
        return VSF_ERR_NOT_SUPPORT;
    }

    uint32_t dir = cfg_ptr->mode & VSF_DMA_DIRECTION_MASK;
    uint8_t req_src = 0;
    bool is_m2m = false;
    if (dir == VSF_DMA_MEMORY_TO_MEMORY) {
        is_m2m = true;
    } else if (dir == VSF_DMA_MEMORY_TO_PERIPHERAL) {
        req_src = cfg_ptr->dst_request_idx;
    } else if (dir == VSF_DMA_PERIPHERAL_TO_MEMORY) {
        req_src = cfg_ptr->src_request_idx;
    } else {
        return VSF_ERR_NOT_SUPPORT;
    }

    PDMA_T *reg = dma_ptr->reg;
    if (reg->TRGSTS & (1ul << channel)) {
        return VSF_ERR_BUSY;
    }

    reg->CHCTL &= ~(1ul << channel);
    reg->TDSTS = 1ul << channel;
    reg->ABTSTS = 1ul << channel;

    __IO uint32_t *reqsel = &reg->REQSEL0_3;
    uint32_t reg_offset = channel >> 2;
    uint32_t bits_pos = (channel & 0x03u) << 3;
    reqsel[reg_offset] = (reqsel[reg_offset] & ~(PDMA_REQSEL0_3_REQSRC0_Msk << bits_pos))
                       | ((uint32_t)(req_src & 0x7Fu) << bits_pos);

    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[channel];
    ch->cfg = *cfg_ptr;
    ch->isr = cfg_ptr->isr;
    ch->is_mem_to_mem = is_m2m;
    ch->is_busy = false;
    ch->total_count = 0;
    ch->remain_count = 0;
    ch->cur_count = 0;
    ch->ctl_template = (0x01ul << PDMA_DSCT_CTL_OPMODE_Pos)
                     | (is_m2m ? ((0x00ul << PDMA_DSCT_CTL_TXTYPE_Pos) | (0x00ul << PDMA_DSCT_CTL_BURSIZE_Pos))
                               : (0x01ul << PDMA_DSCT_CTL_TXTYPE_Pos))
                     | txwidth
                     | inc_bits;

    if ((cfg_ptr->irq_mask & VSF_DMA_IRQ_MASK_CPL) && (cfg_ptr->isr.handler_fn != NULL)) {
        reg->INTEN |= 1ul << channel;
    } else {
        reg->INTEN &= ~(1ul << channel);
    }

    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_get_configuration)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    uint8_t channel,
    vsf_dma_channel_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if ((NULL == dma_ptr) || (channel >= VSF_HW_DMA_CHANNEL_NUM) || (NULL == cfg_ptr)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    *cfg_ptr = dma_ptr->channels[channel].cfg;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_start)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    uint8_t channel,
    vsf_dma_addr_t src_address,
    vsf_dma_addr_t dst_address,
    uint32_t count
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    VSF_HAL_ASSERT((0u < count) && (count <= VSF_HW_DMA_MAX_TRANSFER_COUNT));
    VSF_HAL_ASSERT(src_address != 0);
    VSF_HAL_ASSERT(dst_address != 0);
    if ((NULL == dma_ptr) || (channel >= VSF_HW_DMA_CHANNEL_NUM) ||
        (0u == count) || (count > VSF_HW_DMA_MAX_TRANSFER_COUNT) ||
        (0 == src_address) || (0 == dst_address)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    PDMA_T *reg = dma_ptr->reg;
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[channel];
    if (ch->is_busy || (reg->TRGSTS & (1ul << channel))) {
        return VSF_ERR_BUSY;
    }

    reg->CHCTL &= ~(1ul << channel);
    reg->TDSTS = 1ul << channel;
    reg->ABTSTS = 1ul << channel;

    ch->total_count = count;
    ch->cur_count = count;
    ch->remain_count = 0;
    ch->is_busy = true;

    reg->DSCT[channel].SA = (uint32_t)src_address;
    reg->DSCT[channel].DA = (uint32_t)dst_address;
    reg->DSCT[channel].NEXT = 0;
    reg->DSCT[channel].CTL = ch->ctl_template | ((count - 1u) << PDMA_DSCT_CTL_TXCNT_Pos);
    reg->CHCTL |= 1ul << channel;

    if (ch->is_mem_to_mem) {
        reg->SWREQ = 1ul << channel;
    }

    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_cancel)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    uint8_t channel
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    if ((NULL == dma_ptr) || (channel >= VSF_HW_DMA_CHANNEL_NUM)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    PDMA_T *reg = dma_ptr->reg;
    reg->CHCTL &= ~(1ul << channel);
    reg->CHRST = 1ul << channel;
    /* Hardware self-clears CHRST after aborting active bus beat (< 1 us) */
    // vsf-qa: allow-non-fifo-hw-wait (CHRST hardware self-clears within <1us)
    for (uint32_t timeout = 1000u; (timeout > 0u) && (reg->CHRST & (1ul << channel)); timeout--) {}
    reg->TDSTS = 1ul << channel;
    reg->ABTSTS = 1ul << channel;
    dma_ptr->channels[channel].is_busy = false;

    return VSF_ERR_NONE;
}

uint32_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_get_transferred_count)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    uint8_t channel
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    if ((NULL == dma_ptr) || (channel >= VSF_HW_DMA_CHANNEL_NUM)) {
        return 0;
    }

    PDMA_T *reg = dma_ptr->reg;
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[channel];
    if (ch->cur_count == 0u) {
        return 0;
    }

    uint32_t ctl = reg->DSCT[channel].CTL;
    uint32_t opmode = (ctl & PDMA_DSCT_CTL_OPMODE_Msk) >> PDMA_DSCT_CTL_OPMODE_Pos;
    if ((opmode == 0u) || (reg->TDSTS & (1ul << channel))) {
        return ch->total_count;
    }

    uint32_t rem_minus_1 = (ctl & PDMA_DSCT_CTL_TXCNT_Msk) >> PDMA_DSCT_CTL_TXCNT_Pos;
    uint32_t rem = rem_minus_1 + 1u;
    if (rem >= ch->cur_count) {
        return 0;
    }
    return ch->cur_count - rem;
}

vsf_dma_channel_status_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_status)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr,
    uint8_t channel
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    VSF_HAL_ASSERT(channel < VSF_HW_DMA_CHANNEL_NUM);
    if ((NULL == dma_ptr) || (channel >= VSF_HW_DMA_CHANNEL_NUM)) {
        return (vsf_dma_channel_status_t){ .is_busy = false };
    }

    PDMA_T *reg = dma_ptr->reg;
    bool busy = (reg->TRGSTS & (1ul << channel)) != 0u;
    if (!busy) {
        dma_ptr->channels[channel].is_busy = false;
    }
    return (vsf_dma_channel_status_t){
        .is_busy = busy,
    };
}

vsf_dma_capability_t VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_capability)(
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr
) {
    VSF_HAL_ASSERT(NULL != dma_ptr);
    return (vsf_dma_capability_t){
        .irq_mask               = VSF_DMA_IRQ_MASK_CPL,
        .channel_count          = VSF_HW_DMA_CHANNEL_NUM,
        .irq_count              = 1,
        .supported_modes        = VSF_DMA_MEMORY_TO_MEMORY
                                | VSF_DMA_MEMORY_TO_PERIPHERAL
                                | VSF_DMA_PERIPHERAL_TO_MEMORY
                                | VSF_DMA_SRC_ADDR_INCREMENT
                                | VSF_DMA_SRC_ADDR_NO_CHANGE
                                | VSF_DMA_DST_ADDR_INCREMENT
                                | VSF_DMA_DST_ADDR_NO_CHANGE
                                | VSF_DMA_SRC_WIDTH_BYTE_1
                                | VSF_DMA_SRC_WIDTH_BYTES_2
                                | VSF_DMA_SRC_WIDTH_BYTES_4
                                | VSF_DMA_DST_WIDTH_BYTE_1
                                | VSF_DMA_DST_WIDTH_BYTES_2
                                | VSF_DMA_DST_WIDTH_BYTES_4,
        .max_transfer_count     = VSF_HW_DMA_MAX_TRANSFER_COUNT,
        .addr_alignment         = 1,
        .support_scatter_gather = 0,
    };
}

static void __vsf_hw_dma_irqhandler(VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t) *dma_ptr)
{
    PDMA_T *reg = dma_ptr->reg;
    uint32_t intsts = reg->INTSTS;

    if (intsts & PDMA_INTSTS_TDIF_Msk) {
        uint32_t td = reg->TDSTS;
        reg->TDSTS = td;
        for (uint8_t i = 0; i < VSF_HW_DMA_CHANNEL_NUM; i++) {
            if (td & (1ul << i)) {
                VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_channel_t) *ch = &dma_ptr->channels[i];
                ch->is_busy = false;
                if ((ch->isr.handler_fn != NULL) && (ch->cfg.irq_mask & VSF_DMA_IRQ_MASK_CPL)) {
                    ch->isr.handler_fn(ch->isr.target_ptr, (vsf_dma_t *)dma_ptr, (int8_t)i, VSF_DMA_IRQ_MASK_CPL);
                }
            }
        }
    }

    if (intsts & PDMA_INTSTS_ABTIF_Msk) {
        uint32_t abt = reg->ABTSTS;
        reg->ABTSTS = abt;
        for (uint8_t i = 0; i < VSF_HW_DMA_CHANNEL_NUM; i++) {
            if (abt & (1ul << i)) {
                dma_ptr->channels[i].is_busy = false;
            }
        }
    }

    reg->INTSTS = intsts;
}

/*============================ INCLUDES ======================================*/

#define VSF_DMA_CFG_REIMPLEMENT_API_CAPABILITY              ENABLED
#define VSF_DMA_CFG_REIMPLEMENT_API_GET_CONFIGURATION       ENABLED
#define VSF_DMA_CFG_REIMPLEMENT_API_CHANNEL_GET_CONFIGURATION ENABLED

#define VSF_DMA_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma_t)                                \
        VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma, __IDX) = {                   \
        .reg  = VSF_MCONNECT(VSF_DMA_CFG_IMP_UPCASE_PREFIX, _DMA, __IDX, _REG), \
        .irqn = VSF_MCONNECT(VSF_DMA_CFG_IMP_UPCASE_PREFIX, _DMA, __IDX, _IRQN),\
        __HAL_OP                                                                \
    };                                                                          \
    void PDMA_IRQHandler(void)                                                  \
    {                                                                           \
        uintptr_t ctx = vsf_hal_irq_enter();                                    \
        __vsf_hw_dma_irqhandler(                                                \
            &VSF_MCONNECT(VSF_DMA_CFG_IMP_PREFIX, _dma, __IDX));                \
        vsf_hal_irq_leave(ctx);                                                 \
    }

#include "hal/driver/common/dma/dma_template.inc"

#endif /* VSF_HAL_USE_DMA == ENABLED */
/* EOF */
