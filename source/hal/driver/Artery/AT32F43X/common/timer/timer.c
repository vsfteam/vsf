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

/*
 * Implemented capabilities (AT32F43X TMR basic/general timer):
 * - init/fini, get_configuration, enable/disable, status, capability
 * - irq_enable/irq_disable/irq_clear (VSF_TIMER_IRQ_MASK_OVERFLOW)
 * - set_period, get_counter, set_counter
 * - channel_config / channel_start / channel_stop for VSF_TIMER_CHANNEL_MODE_BASE
 *   (oneshot via CTRL1.OCMEN and continuous overflow mode)
 *
 * Unimplemented / not supported:
 * - PWM / output compare / input capture / encoder channel modes (use hal_pwm for PWM)
 * - DMA channel_request_start / channel_request_stop / channel_ctrl / ctrl
 */

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_TIMER == ENABLED

#include "hal/vsf_hal.h"

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_TIMER_CFG_MULTI_CLASS
#   define VSF_HW_TIMER_CFG_MULTI_CLASS         VSF_TIMER_CFG_MULTI_CLASS
#endif

#define VSF_TIMER_CFG_IMP_PREFIX                vsf_hw
#define VSF_TIMER_CFG_IMP_UPCASE_PREFIX         VSF_HW

/* AT32F43X TMR register bits */
#define __VSF_HW_TMR_CTRL1_TMREN_BIT            (1UL << 0)  /* Counter enable */
#define __VSF_HW_TMR_CTRL1_OVFS_BIT             (1UL << 2)  /* Overflow request source (counter only) */
#define __VSF_HW_TMR_CTRL1_OCMEN_BIT            (1UL << 3)  /* One-cycle (oneshot) mode */
#define __VSF_HW_TMR_CTRL1_PMEN_BIT             (1UL << 10) /* Plus mode (32-bit) enable */
#define __VSF_HW_TMR_IDEN_OVFIEN_BIT            (1UL << 0)  /* Overflow interrupt enable */
#define __VSF_HW_TMR_IDEN_C1IEN_BIT             (1UL << 1)  /* Channel 1 compare interrupt enable */
#define __VSF_HW_TMR_ISTS_OVFIF_BIT             (1UL << 0)  /* Overflow interrupt flag */
#define __VSF_HW_TMR_ISTS_C1IF_BIT              (1UL << 1)  /* Channel 1 compare interrupt flag */
#define __VSF_HW_TMR_SWEVT_OVFSWTR_BIT          (1UL << 0)  /* Software overflow event trigger */

#define __VSF_HW_TMR_IRQ_ALL_BITS_MASK          (VSF_TIMER_IRQ_MASK_OVERFLOW \
                                                | VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE)
#define __VSF_HW_TMR_MAX_DIV                    0xFFFFU
#define __VSF_HW_TMR_MAX_16BIT_PERIOD           0x10000ULL
#define __VSF_HW_TMR_BITLEN_16                  16U
#define __VSF_HW_TMR_MAX_CHANNELS               4U

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) {
#if VSF_HW_TIMER_CFG_MULTI_CLASS == ENABLED
    vsf_timer_t                                 vsf_timer;
#endif
    struct {
        tmr_type                                *reg;
        const vsf_hw_clk_t                      *clk;
        vsf_hw_peripheral_en_t                  en;
        vsf_hw_peripheral_rst_t                 rst;
        uint8_t                                 irqn;
        uint8_t                                 bitlen;
        uint8_t                                 channel_num;
        uint8_t                                 is_apb2;
    } hw;
    struct {
        vsf_timer_isr_t                         isr;
        vsf_timer_irq_mask_t                    mask;
    } irq;
    struct {
        vsf_timer_cfg_t                         cfg;
        uint8_t                                 ch_en_mask;
    } state;
} VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static bool __vsf_hw_timer_is_period_valid(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint32_t period
) {
    if (period == 0U) {
        return false;
    }
    if ((timer_ptr->hw.bitlen == __VSF_HW_TMR_BITLEN_16) && ((uint64_t)period > __VSF_HW_TMR_MAX_16BIT_PERIOD)) {
        return false;
    }
    return true;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_init)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    if ((cfg_ptr->freq == 0U) || !__vsf_hw_timer_is_period_valid(timer_ptr, cfg_ptr->period)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    vsf_hw_peripheral_enable(timer_ptr->hw.en);
    vsf_hw_peripheral_rst_set(timer_ptr->hw.rst);
    vsf_hw_peripheral_rst_clear(timer_ptr->hw.rst);

    uint32_t clk_hz = vsf_hw_tmr_get_input_clk_hz(timer_ptr->hw.clk, timer_ptr->hw.is_apb2);
    uint32_t div = clk_hz / cfg_ptr->freq;
    if (div == 0U) {
        div = 1U;
    }
    if ((div - 1U) > __VSF_HW_TMR_MAX_DIV) {
        vsf_hw_peripheral_disable(timer_ptr->hw.en);
        return VSF_ERR_INVALID_PARAMETER;
    }

    tmr_type *reg = timer_ptr->hw.reg;
    reg->ctrl1 = __VSF_HW_TMR_CTRL1_OVFS_BIT
               | ((timer_ptr->hw.bitlen > __VSF_HW_TMR_BITLEN_16) ? __VSF_HW_TMR_CTRL1_PMEN_BIT : 0U);
    reg->iden  = 0U;
    reg->div   = div - 1U;
    reg->pr    = cfg_ptr->period - 1U;
    reg->cval  = 0U;
    reg->swevt = __VSF_HW_TMR_SWEVT_OVFSWTR_BIT;
    reg->ists  = 0U;

    timer_ptr->state.cfg = *cfg_ptr;
    timer_ptr->state.cfg.freq = clk_hz / div;
    timer_ptr->state.ch_en_mask = 0U;
    timer_ptr->irq.isr = cfg_ptr->isr;
    timer_ptr->irq.mask = 0;

    NVIC_ClearPendingIRQ(timer_ptr->hw.irqn);
    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(timer_ptr->hw.irqn, (uint32_t)cfg_ptr->isr.prio);
        NVIC_EnableIRQ(timer_ptr->hw.irqn);
    } else {
        NVIC_DisableIRQ(timer_ptr->hw.irqn);
    NVIC_ClearPendingIRQ(timer_ptr->hw.irqn);
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_fini)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);

    tmr_type *reg = timer_ptr->hw.reg;
    NVIC_DisableIRQ(timer_ptr->hw.irqn);
    NVIC_ClearPendingIRQ(timer_ptr->hw.irqn);
    reg->ctrl1 &= ~__VSF_HW_TMR_CTRL1_TMREN_BIT;
    reg->iden = 0U;
    reg->ists = 0U;
    vsf_hw_peripheral_disable(timer_ptr->hw.en);
    timer_ptr->irq.mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_get_configuration)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    *cfg_ptr = timer_ptr->state.cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_enable)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);

    timer_ptr->hw.reg->ctrl1 |= __VSF_HW_TMR_CTRL1_TMREN_BIT;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_disable)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);

    timer_ptr->hw.reg->ctrl1 &= ~__VSF_HW_TMR_CTRL1_TMREN_BIT;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_irq_enable)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    VSF_HAL_ASSERT((irq_mask & ~__VSF_HW_TMR_IRQ_ALL_BITS_MASK) == 0);

    timer_ptr->irq.mask |= irq_mask;
    if ((irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0) {
        timer_ptr->hw.reg->ists = ~__VSF_HW_TMR_ISTS_OVFIF_BIT;
        timer_ptr->hw.reg->iden |= __VSF_HW_TMR_IDEN_OVFIEN_BIT;
    }
    if ((irq_mask & VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE) != 0) {
        timer_ptr->hw.reg->ists = ~__VSF_HW_TMR_ISTS_C1IF_BIT;
        timer_ptr->hw.reg->iden |= __VSF_HW_TMR_IDEN_C1IEN_BIT;
    }
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_irq_disable)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    VSF_HAL_ASSERT((irq_mask & ~__VSF_HW_TMR_IRQ_ALL_BITS_MASK) == 0);

    timer_ptr->irq.mask &= ~irq_mask;
    if ((irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0) {
        timer_ptr->hw.reg->iden &= ~__VSF_HW_TMR_IDEN_OVFIEN_BIT;
    }
    if ((irq_mask & VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE) != 0) {
        timer_ptr->hw.reg->iden &= ~__VSF_HW_TMR_IDEN_C1IEN_BIT;
    }
}

vsf_timer_irq_mask_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_irq_clear)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);

    tmr_type *reg = timer_ptr->hw.reg;
    vsf_timer_irq_mask_t pending = 0;
    if (((irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0) &&
        ((reg->ists & __VSF_HW_TMR_ISTS_OVFIF_BIT) != 0U)) {
        reg->ists = ~__VSF_HW_TMR_ISTS_OVFIF_BIT;
        pending |= VSF_TIMER_IRQ_MASK_OVERFLOW;
    }
    if (((irq_mask & VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE) != 0) &&
        ((reg->ists & __VSF_HW_TMR_ISTS_C1IF_BIT) != 0U)) {
        reg->ists = ~__VSF_HW_TMR_ISTS_C1IF_BIT;
        pending |= VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE;
    }
    return pending;
}

vsf_timer_status_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_status)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    return (vsf_timer_status_t) {
        .use_as__vsf_peripheral_status_t.is_busy =
            (timer_ptr->hw.reg->ctrl1 & __VSF_HW_TMR_CTRL1_TMREN_BIT) != 0U,
    };
}

vsf_timer_capability_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_capability)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    return (vsf_timer_capability_t) {
        .irq_mask               = VSF_TIMER_IRQ_MASK_OVERFLOW
                                | ((timer_ptr->hw.channel_num > 0U)
                                    ? VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE
                                    : (vsf_timer_irq_mask_t)0),
        .timer_bitlen           = timer_ptr->hw.bitlen,
        .channel_cnt            = timer_ptr->hw.channel_num,
        .support_pwm            = 0,
        .support_output_compare = (timer_ptr->hw.channel_num > 0U) ? 1 : 0,
        .support_input_capture  = 0,
        .support_one_pulse      = 0,
    };
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_set_period)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint32_t period
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    if (!__vsf_hw_timer_is_period_valid(timer_ptr, period)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    timer_ptr->hw.reg->pr = period - 1U;
    if (timer_ptr->hw.reg->cval >= period) {
        timer_ptr->hw.reg->cval = 0U;
    }
    timer_ptr->state.cfg.period = period;
    return VSF_ERR_NONE;
}

uint32_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_get_counter)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    return timer_ptr->hw.reg->cval;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_set_counter)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint32_t value,
    vsf_timer_set_counter_mode_t mode
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    VSF_UNUSED_PARAM(mode);

    timer_ptr->hw.reg->cval = value;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_config)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel,
    vsf_timer_channel_cfg_t *channel_cfg_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    VSF_HAL_ASSERT(channel_cfg_ptr != NULL);

    if (channel >= timer_ptr->hw.channel_num) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    vsf_timer_channel_mode_t ch_mode = channel_cfg_ptr->mode & VSF_TIMER_CHANNEL_MODE_MASK;
    if (ch_mode == VSF_TIMER_CHANNEL_MODE_OUTPUT_COMPARE) {
        if (channel != 0U) {
            return VSF_ERR_NOT_SUPPORT;
        }
        timer_ptr->hw.reg->c1dt = channel_cfg_ptr->pulse;
        return VSF_ERR_NONE;
    }
    if (ch_mode != VSF_TIMER_CHANNEL_MODE_BASE) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    if ((channel_cfg_ptr->mode & VSF_TIMER_BASE_COUNTER_MASK) == VSF_TIMER_BASE_ONESHOT) {
        timer_ptr->hw.reg->ctrl1 |= __VSF_HW_TMR_CTRL1_OCMEN_BIT;
    } else {
        timer_ptr->hw.reg->ctrl1 &= ~__VSF_HW_TMR_CTRL1_OCMEN_BIT;
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_start)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    if (channel >= timer_ptr->hw.channel_num) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    timer_ptr->state.ch_en_mask |= (uint8_t)(1U << channel);
    timer_ptr->hw.reg->ctrl1 |= __VSF_HW_TMR_CTRL1_TMREN_BIT;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_stop)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);
    if (channel >= timer_ptr->hw.channel_num) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    timer_ptr->state.ch_en_mask &= (uint8_t)~(1U << channel);
    if (timer_ptr->state.ch_en_mask == 0U) {
        timer_ptr->hw.reg->ctrl1 &= ~__VSF_HW_TMR_CTRL1_TMREN_BIT;
    }
    return VSF_ERR_NONE;
}

static void VSF_MCONNECT(__, VSF_TIMER_CFG_IMP_PREFIX, _timer_irqhandler)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
) {
    VSF_HAL_ASSERT(timer_ptr != NULL);

    tmr_type *reg = timer_ptr->hw.reg;
    uint32_t active = reg->ists & reg->iden;
    vsf_timer_irq_mask_t dispatch_mask = 0;

    if ((active & __VSF_HW_TMR_ISTS_OVFIF_BIT) != 0U) {
        reg->ists = ~__VSF_HW_TMR_ISTS_OVFIF_BIT;
        if ((timer_ptr->irq.mask & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0) {
            dispatch_mask |= VSF_TIMER_IRQ_MASK_OVERFLOW;
        }
    }
    if ((active & __VSF_HW_TMR_ISTS_C1IF_BIT) != 0U) {
        reg->ists = ~__VSF_HW_TMR_ISTS_C1IF_BIT;
        if ((timer_ptr->irq.mask & VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE) != 0) {
            dispatch_mask |= VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE;
        }
    }
    if ((dispatch_mask != 0) && (timer_ptr->irq.isr.handler_fn != NULL)) {
        timer_ptr->irq.isr.handler_fn(
            timer_ptr->irq.isr.target_ptr,
            (vsf_timer_t *)timer_ptr,
            dispatch_mask
        );
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_TIMER_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_STATUS            ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_GET_COUNTER       ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_SET_COUNTER       ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_CONFIG    ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_START     ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_STOP      ENABLED

#define VSF_TIMER_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t)                            \
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer, __IDX) = {                   \
        .hw = {                                                                 \
            .reg         = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX,        \
                                        _TIMER, __IDX, _REG),                   \
            .clk         = &VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX,       \
                                         _TIMER, __IDX, _CLK),                  \
            .en          = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX,        \
                                        _TIMER, __IDX, _EN),                    \
            .rst         = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX,        \
                                        _TIMER, __IDX, _RST),                   \
            .irqn        = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX,        \
                                        _TIMER, __IDX, _IRQN),                  \
            .bitlen      = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX,        \
                                        _TIMER, __IDX, _BITLEN),                \
            .channel_num = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX,        \
                                        _TIMER, __IDX, _CHANNEL_NUM),           \
            .is_apb2     = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX,        \
                                        _TIMER, __IDX, _IS_APB2),               \
        },                                                                      \
        __HAL_OP};                                                              \
    void VSF_MCONNECT(VSF_HW_INTERRUPT,                                         \
                      VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX, _TIMER,     \
                                   __IDX, _IRQN))(void) {                       \
        uintptr_t irq_state = vsf_hal_irq_enter();                              \
        VSF_MCONNECT(__, VSF_TIMER_CFG_IMP_PREFIX, _timer_irqhandler)(          \
            &VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer, __IDX));            \
        vsf_hal_irq_leave(irq_state);                                           \
    }
#include "hal/driver/common/timer/timer_template.inc"

#endif /* VSF_HAL_USE_TIMER == ENABLED */
/* EOF */
