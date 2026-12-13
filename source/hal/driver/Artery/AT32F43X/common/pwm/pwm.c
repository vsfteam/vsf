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
 * Implemented capabilities (AT32F43X TMR PWM output):
 * - init/fini, get_configuration, enable/disable, capability
 * - set(channel 0..3, period ticks, pulse ticks) in PWM Mode A
 * - get_freq (returns actual counter tick frequency in Hz)
 * - irq_enable/irq_disable/irq_clear (VSF_PWM_IRQ_MASK_WRAP)
 *
 * Unimplemented / not supported:
 * - Complementary outputs / deadtime insertion / break input
 * - ctrl commands (returns VSF_ERR_NOT_SUPPORT)
 */

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_PWM == ENABLED

#include "hal/vsf_hal.h"

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_PWM_CFG_MULTI_CLASS
#   define VSF_HW_PWM_CFG_MULTI_CLASS           VSF_PWM_CFG_MULTI_CLASS
#endif

#define VSF_PWM_CFG_IMP_PREFIX                  vsf_hw
#define VSF_PWM_CFG_IMP_UPCASE_PREFIX           VSF_HW

/* AT32F43X TMR register bits for PWM */
#define __VSF_HW_PWM_CTRL1_TMREN_BIT            (1UL << 0)  /* Counter enable */
#define __VSF_HW_PWM_CTRL1_OVFS_BIT             (1UL << 2)  /* Overflow request source */
#define __VSF_HW_PWM_IDEN_OVFIEN_BIT            (1UL << 0)  /* Overflow/wrap IRQ enable */
#define __VSF_HW_PWM_ISTS_OVFIF_BIT             (1UL << 0)  /* Overflow/wrap IRQ flag */
#define __VSF_HW_PWM_SWEVT_OVFSWTR_BIT          (1UL << 0)  /* Software overflow event */
#define __VSF_HW_PWM_CM_PWMA_PAIR               0x6060UL    /* Two channels in PWM mode A (OCTRL=6) */
#define __VSF_HW_PWM_CCTRL_EN_SHIFT(__CH)       ((uint32_t)(__CH) * 4U)
#define __VSF_HW_PWM_DEFAULT_PERIOD_TICKS       100U
#define __VSF_HW_PWM_MAX_DIV                    0xFFFFU
#define __VSF_HW_PWM_MAX_PERIOD                 0x10000U

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) {
#if VSF_HW_PWM_CFG_MULTI_CLASS == ENABLED
    vsf_pwm_t                                   vsf_pwm;
#endif
    struct {
        tmr_type                                *reg;
        const vsf_hw_clk_t                      *clk;
        vsf_hw_peripheral_en_t                  en;
        vsf_hw_peripheral_rst_t                 rst;
        uint8_t                                 irqn;
        uint8_t                                 channel_count;
        uint8_t                                 is_apb2;
    } hw;
    struct {
        vsf_pwm_isr_t                           isr;
        vsf_pwm_irq_mask_t                      mask;
    } irq;
    struct {
        uint32_t                                freq;
    } state;
} VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

vsf_err_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_init)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr,
    vsf_pwm_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    if (cfg_ptr->freq == 0U) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    vsf_hw_peripheral_enable(pwm_ptr->hw.en);
    vsf_hw_peripheral_rst_set(pwm_ptr->hw.rst);
    vsf_hw_peripheral_rst_clear(pwm_ptr->hw.rst);

    uint32_t clk_hz = vsf_hw_tmr_get_input_clk_hz(pwm_ptr->hw.clk, pwm_ptr->hw.is_apb2);
    uint32_t div = clk_hz / cfg_ptr->freq;
    if (div == 0U) {
        div = 1U;
    }
    if ((div - 1U) > __VSF_HW_PWM_MAX_DIV) {
        vsf_hw_peripheral_disable(pwm_ptr->hw.en);
        return VSF_ERR_INVALID_PARAMETER;
    }

    tmr_type *reg = pwm_ptr->hw.reg;
    reg->ctrl1 = __VSF_HW_PWM_CTRL1_OVFS_BIT;
    reg->iden  = 0U;
    reg->cctrl = 0U;
    reg->cm1   = __VSF_HW_PWM_CM_PWMA_PAIR;
    reg->cm2   = __VSF_HW_PWM_CM_PWMA_PAIR;
    reg->div   = div - 1U;
    reg->pr    = __VSF_HW_PWM_DEFAULT_PERIOD_TICKS - 1U;
    reg->c1dt  = 0U;
    reg->c2dt  = 0U;
    reg->c3dt  = 0U;
    reg->c4dt  = 0U;
    reg->cval  = 0U;
    reg->swevt = __VSF_HW_PWM_SWEVT_OVFSWTR_BIT;
    reg->ists  = 0U;

    pwm_ptr->state.freq = clk_hz / div;
    pwm_ptr->irq.isr = cfg_ptr->isr;
    pwm_ptr->irq.mask = 0;

    NVIC_ClearPendingIRQ(pwm_ptr->hw.irqn);
    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(pwm_ptr->hw.irqn, (uint32_t)cfg_ptr->isr.prio);
        NVIC_EnableIRQ(pwm_ptr->hw.irqn);
    } else {
        NVIC_DisableIRQ(pwm_ptr->hw.irqn);
    NVIC_ClearPendingIRQ(pwm_ptr->hw.irqn);
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_fini)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);

    tmr_type *reg = pwm_ptr->hw.reg;
    NVIC_DisableIRQ(pwm_ptr->hw.irqn);
    NVIC_ClearPendingIRQ(pwm_ptr->hw.irqn);
    reg->ctrl1 &= ~__VSF_HW_PWM_CTRL1_TMREN_BIT;
    reg->cctrl = 0U;
    reg->iden = 0U;
    reg->ists = 0U;
    vsf_hw_peripheral_disable(pwm_ptr->hw.en);
    pwm_ptr->irq.mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_get_configuration)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr,
    vsf_pwm_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    cfg_ptr->freq = pwm_ptr->state.freq;
    cfg_ptr->isr  = pwm_ptr->irq.isr;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_enable)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);

    pwm_ptr->hw.reg->ctrl1 |= __VSF_HW_PWM_CTRL1_TMREN_BIT;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_disable)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);

    pwm_ptr->hw.reg->ctrl1 &= ~__VSF_HW_PWM_CTRL1_TMREN_BIT;
    return fsm_rt_cpl;
}

vsf_pwm_capability_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_capability)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    uint32_t clk_hz = vsf_hw_tmr_get_input_clk_hz(pwm_ptr->hw.clk, pwm_ptr->hw.is_apb2);
    uint32_t min_freq = (clk_hz + __VSF_HW_PWM_MAX_DIV) / (__VSF_HW_PWM_MAX_DIV + 1U);
    if (min_freq == 0U) {
        min_freq = 1U;
    }
    return (vsf_pwm_capability_t) {
        .max_freq = clk_hz,
        .min_freq = min_freq,
    };
}

vsf_err_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_set)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr,
    uint8_t channel,
    uint32_t period,
    uint32_t pulse
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    if ((channel >= pwm_ptr->hw.channel_count) || (period == 0U) || (period > __VSF_HW_PWM_MAX_PERIOD)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (pulse > period) {
        pulse = period;
    }

    tmr_type *reg = pwm_ptr->hw.reg;
    reg->pr = period - 1U;
    if (reg->cval >= period) {
        reg->cval = 0U;
    }

    volatile uint32_t *cc_regs[4] = { &reg->c1dt, &reg->c2dt, &reg->c3dt, &reg->c4dt };
    *cc_regs[channel] = pulse;
    reg->cctrl |= (1UL << __VSF_HW_PWM_CCTRL_EN_SHIFT(channel));
    return VSF_ERR_NONE;
}

uint32_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_get_freq)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    return pwm_ptr->state.freq;
}

void VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_irq_enable)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr,
    vsf_pwm_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT((irq_mask & ~VSF_PWM_IRQ_ALL_BITS_MASK) == 0);

    pwm_ptr->irq.mask |= irq_mask;
    if ((irq_mask & VSF_PWM_IRQ_MASK_WRAP) != 0) {
        pwm_ptr->hw.reg->ists = ~__VSF_HW_PWM_ISTS_OVFIF_BIT;
        pwm_ptr->hw.reg->iden |= __VSF_HW_PWM_IDEN_OVFIEN_BIT;
    }
}

void VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_irq_disable)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr,
    vsf_pwm_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT((irq_mask & ~VSF_PWM_IRQ_ALL_BITS_MASK) == 0);

    pwm_ptr->irq.mask &= ~irq_mask;
    if ((irq_mask & VSF_PWM_IRQ_MASK_WRAP) != 0) {
        pwm_ptr->hw.reg->iden &= ~__VSF_HW_PWM_IDEN_OVFIEN_BIT;
    }
}

vsf_pwm_irq_mask_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_irq_clear)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr,
    vsf_pwm_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);

    tmr_type *reg = pwm_ptr->hw.reg;
    vsf_pwm_irq_mask_t pending = 0;
    if (((irq_mask & VSF_PWM_IRQ_MASK_WRAP) != 0) &&
        ((reg->ists & __VSF_HW_PWM_ISTS_OVFIF_BIT) != 0U)) {
        reg->ists = ~__VSF_HW_PWM_ISTS_OVFIF_BIT;
        pending |= VSF_PWM_IRQ_MASK_WRAP;
    }
    return pending;
}

vsf_err_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_ctrl)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr,
    vsf_pwm_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static void VSF_MCONNECT(__, VSF_PWM_CFG_IMP_PREFIX, _pwm_irqhandler)(
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) *pwm_ptr
) {
    VSF_HAL_ASSERT(pwm_ptr != NULL);

    tmr_type *reg = pwm_ptr->hw.reg;
    uint32_t active = reg->ists & reg->iden;
    if ((active & __VSF_HW_PWM_ISTS_OVFIF_BIT) != 0U) {
        reg->ists = ~__VSF_HW_PWM_ISTS_OVFIF_BIT;
        if (((pwm_ptr->irq.mask & VSF_PWM_IRQ_MASK_WRAP) != 0) &&
            (pwm_ptr->irq.isr.handler_fn != NULL)) {
            pwm_ptr->irq.isr.handler_fn(
                pwm_ptr->irq.isr.target_ptr,
                (vsf_pwm_t *)pwm_ptr,
                VSF_PWM_IRQ_MASK_WRAP
            );
        }
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_PWM_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_IRQ_ENABLE        ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_IRQ_DISABLE       ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_CTRL              ENABLED

#define VSF_PWM_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t)                                \
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm, __IDX) = {                       \
        .hw = {                                                                 \
            .reg           = VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX,        \
                                          _PWM, __IDX, _REG),                   \
            .clk           = &VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX,       \
                                           _PWM, __IDX, _CLK),                  \
            .en            = VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX,        \
                                          _PWM, __IDX, _EN),                    \
            .rst           = VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX,        \
                                          _PWM, __IDX, _RST),                   \
            .irqn          = VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX,        \
                                          _PWM, __IDX, _IRQN),                  \
            .channel_count = VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX,        \
                                          _PWM, __IDX, _CHANNEL_COUNT),         \
            .is_apb2       = VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX,        \
                                          _PWM, __IDX, _IS_APB2),               \
        },                                                                      \
        __HAL_OP};                                                              \
    void VSF_MCONNECT(VSF_HW_INTERRUPT,                                         \
                      VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX, _PWM, __IDX,  \
                                   _IRQN))(void) {                              \
        uintptr_t irq_state = vsf_hal_irq_enter();                              \
        VSF_MCONNECT(__, VSF_PWM_CFG_IMP_PREFIX, _pwm_irqhandler)(              \
            &VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm, __IDX));                \
        vsf_hal_irq_leave(irq_state);                                           \
    }
#include "hal/driver/common/pwm/pwm_template.inc"

#endif /* VSF_HAL_USE_PWM == ENABLED */
/* EOF */
