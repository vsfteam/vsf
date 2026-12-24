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

#include "./timer.h"

#if VSF_HAL_USE_TIMER == ENABLED

#include "hal/vsf_hal.h"
#include "../driver.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_TIMER_CFG_MULTI_CLASS
#   define VSF_HW_TIMER_CFG_MULTI_CLASS         VSF_TIMER_CFG_MULTI_CLASS
#endif

#define VSF_TIMER_CFG_IMP_PREFIX                vsf_hw
#define VSF_TIMER_CFG_IMP_UPCASE_PREFIX         VSF_HW

// ARM SP804 Dual Timer registers
#define SP804_CTRL_ONESHOT                      (1UL << 0)
#define SP804_CTRL_SIZE_32                      (1UL << 1)
#define SP804_CTRL_INTEN                        (1UL << 5)
#define SP804_CTRL_PERIODIC                     (1UL << 6)
#define SP804_CTRL_ENABLE                       (1UL << 7)

/*============================ TYPES =========================================*/

typedef struct sp804_subtimer_reg_t {
    volatile uint32_t LOAD;
    volatile uint32_t VALUE;
    volatile uint32_t CONTROL;
    volatile uint32_t INTCLR;
    volatile uint32_t RIS;
    volatile uint32_t MIS;
    volatile uint32_t BGLOAD;
    volatile uint32_t RESERVED;
} sp804_subtimer_reg_t;

typedef struct sp804_dual_timer_reg_t {
    sp804_subtimer_reg_t CH[VSF_HW_TIMER_CHANNEL_COUNT];
} sp804_dual_timer_reg_t;

typedef struct VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) {
#if VSF_HW_TIMER_CFG_MULTI_CLASS == ENABLED
    vsf_timer_t               vsf_timer;
#endif
    uintptr_t                 reg_base;
    IRQn_Type                 irqn;
    vsf_timer_cfg_t           cfg;
    vsf_timer_channel_cfg_t   channel_cfg[VSF_HW_TIMER_CHANNEL_COUNT];
    uint8_t                   channel_enabled;
    vsf_timer_irq_mask_t      irq_mask;
    vsf_timer_irq_mask_t      pending_irq;
} VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t);

/*============================ IMPLEMENTATION ================================*/

static inline sp804_dual_timer_reg_t *__sp804_regs(const vsf_hw_timer_t *timer_ptr)
{
    return (sp804_dual_timer_reg_t *)timer_ptr->reg_base;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_init)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_cfg_t *cfg_ptr
)
{
    VSF_HAL_ASSERT((timer_ptr != NULL) && (cfg_ptr != NULL));

    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    for (uint8_t ch = 0; ch < VSF_HW_TIMER_CHANNEL_COUNT; ch++) {
        regs->CH[ch].CONTROL = 0;
        regs->CH[ch].INTCLR = 1UL;
        timer_ptr->channel_cfg[ch] = (vsf_timer_channel_cfg_t){ 0 };
    }

    timer_ptr->cfg = *cfg_ptr;
    timer_ptr->channel_enabled = 0;
    timer_ptr->irq_mask = 0;
    timer_ptr->pending_irq = 0;

    uint32_t load = cfg_ptr->period;
    if (load > 0UL) {
        regs->CH[0].LOAD = load;
        regs->CH[0].BGLOAD = load;
    } else {
        regs->CH[0].LOAD = 0xFFFFFFFFUL;
    }

    if (cfg_ptr->isr.handler_fn != NULL) {
        vsf_hw_versatilepb_irq_enable(timer_ptr->irqn);
    } else {
        vsf_hw_versatilepb_irq_disable(timer_ptr->irqn);
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_fini)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    vsf_hw_versatilepb_irq_disable(timer_ptr->irqn);
    for (uint8_t ch = 0; ch < VSF_HW_TIMER_CHANNEL_COUNT; ch++) {
        regs->CH[ch].CONTROL = 0;
        regs->CH[ch].INTCLR = 1UL;
    }
    timer_ptr->channel_enabled = 0;
    timer_ptr->irq_mask = 0;
    timer_ptr->pending_irq = 0;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_get_configuration)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_cfg_t *cfg_ptr
)
{
    VSF_HAL_ASSERT((timer_ptr != NULL) && (cfg_ptr != NULL));
    *cfg_ptr = timer_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_enable)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    uint32_t ctrl = SP804_CTRL_SIZE_32 | SP804_CTRL_ENABLE;
    if (timer_ptr->cfg.period > 0UL) {
        ctrl |= SP804_CTRL_PERIODIC;
    }
    if (timer_ptr->irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) {
        ctrl |= SP804_CTRL_INTEN;
    }
    regs->CH[0].CONTROL = ctrl;
    timer_ptr->channel_enabled |= (1U << 0);
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_disable)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    for (uint8_t ch = 0; ch < VSF_HW_TIMER_CHANNEL_COUNT; ch++) {
        regs->CH[ch].CONTROL &= ~SP804_CTRL_ENABLE;
    }
    timer_ptr->channel_enabled = 0;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_irq_enable)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_irq_mask_t irq_mask
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    timer_ptr->irq_mask |= irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW;
    if (timer_ptr->irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) {
        sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
        for (uint8_t ch = 0; ch < VSF_HW_TIMER_CHANNEL_COUNT; ch++) {
            if (timer_ptr->channel_enabled & (1U << ch)) {
                regs->CH[ch].CONTROL |= SP804_CTRL_INTEN;
            }
        }
    }
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_irq_disable)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_irq_mask_t irq_mask
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    timer_ptr->irq_mask &= ~(irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW);
    if (!(timer_ptr->irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW)) {
        sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
        for (uint8_t ch = 0; ch < VSF_HW_TIMER_CHANNEL_COUNT; ch++) {
            regs->CH[ch].CONTROL &= ~SP804_CTRL_INTEN;
        }
    }
}

vsf_timer_irq_mask_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_irq_clear)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_irq_mask_t irq_mask
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    vsf_timer_irq_mask_t result = timer_ptr->pending_irq & irq_mask;
    if (irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) {
        for (uint8_t ch = 0; ch < VSF_HW_TIMER_CHANNEL_COUNT; ch++) {
            if (regs->CH[ch].RIS & 1UL) {
                result |= VSF_TIMER_IRQ_MASK_OVERFLOW;
            }
            regs->CH[ch].INTCLR = 1UL;
        }
        timer_ptr->pending_irq &= ~VSF_TIMER_IRQ_MASK_OVERFLOW;
    }
    return result;
}

vsf_timer_status_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_status)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    return (vsf_timer_status_t){
        .value = (timer_ptr->channel_enabled != 0U) ? 1UL : 0UL,
    };
}

vsf_timer_capability_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_capability)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    return (vsf_timer_capability_t){
        .irq_mask               = VSF_TIMER_IRQ_MASK_OVERFLOW,
        .timer_bitlen           = 32,
        .support_pwm            = 0,
        .support_output_compare = 0,
        .support_input_capture  = 0,
        .support_one_pulse      = 1,
        .channel_cnt            = VSF_HW_TIMER_CHANNEL_COUNT,
    };
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_set_period)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint32_t period
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    timer_ptr->cfg.period = period;
    regs->CH[0].BGLOAD = period;
    regs->CH[0].LOAD = period;
    return VSF_ERR_NONE;
}

uint32_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_get_counter)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    return __sp804_regs(timer_ptr)->CH[0].VALUE;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_set_counter)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint32_t value,
    vsf_timer_set_counter_mode_t mode
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    if (mode == VSF_TIMER_SET_COUNTER_PRELOAD) {
        regs->CH[0].BGLOAD = value;
        return VSF_ERR_NONE;
    }
    if (mode == VSF_TIMER_SET_COUNTER_IMMEDIATE) {
        regs->CH[0].LOAD = value;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_INVALID_PARAMETER;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_ctrl)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    vsf_timer_ctrl_t ctrl,
    void *param
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_config)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel,
    vsf_timer_channel_cfg_t *cfg_ptr
)
{
    VSF_HAL_ASSERT((timer_ptr != NULL) && (cfg_ptr != NULL));
    if (channel >= VSF_HW_TIMER_CHANNEL_COUNT) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    timer_ptr->channel_cfg[channel] = *cfg_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_start)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    if (channel >= VSF_HW_TIMER_CHANNEL_COUNT) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    uint32_t period = timer_ptr->channel_cfg[channel].pulse;
    if (period == 0UL) {
        period = timer_ptr->cfg.period;
    }

    regs->CH[channel].CONTROL = 0;
    regs->CH[channel].INTCLR = 1UL;
    regs->CH[channel].LOAD = period;

    uint32_t ctrl = SP804_CTRL_SIZE_32 | SP804_CTRL_ENABLE;
    if (timer_ptr->channel_cfg[channel].mode & VSF_TIMER_BASE_CONTINUES) {
        ctrl |= SP804_CTRL_PERIODIC;
    } else {
        ctrl |= SP804_CTRL_ONESHOT;
    }
    if (timer_ptr->irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) {
        ctrl |= SP804_CTRL_INTEN;
    }
    regs->CH[channel].CONTROL = ctrl;
    timer_ptr->channel_enabled |= (uint8_t)(1U << channel);
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_stop)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    if (channel >= VSF_HW_TIMER_CHANNEL_COUNT) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    regs->CH[channel].CONTROL &= ~SP804_CTRL_ENABLE;
    regs->CH[channel].INTCLR = 1UL;
    timer_ptr->channel_enabled &= (uint8_t)~(1U << channel);
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_request_start)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel,
    vsf_timer_channel_request_t *request_ptr
)
{
    VSF_HAL_ASSERT((timer_ptr != NULL) && (request_ptr != NULL));
    if (channel >= VSF_HW_TIMER_CHANNEL_COUNT) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if ((request_ptr->length > 0U) && (request_ptr->period_buffer != NULL)) {
        timer_ptr->channel_cfg[channel].pulse = request_ptr->period_buffer[0];
    }
    return VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_start)(timer_ptr, channel);
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_request_stop)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    return VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_stop)(timer_ptr, channel);
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_channel_ctrl)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr,
    uint8_t channel,
    vsf_timer_channel_ctrl_t ctrl,
    void *param
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static void VSF_MCONNECT(__, VSF_TIMER_CFG_IMP_PREFIX, _timer_irqhandler)(
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) *timer_ptr
)
{
    VSF_HAL_ASSERT(timer_ptr != NULL);
    sp804_dual_timer_reg_t *regs = __sp804_regs(timer_ptr);
    vsf_timer_irq_mask_t fired = 0;

    for (uint8_t ch = 0; ch < VSF_HW_TIMER_CHANNEL_COUNT; ch++) {
        if (regs->CH[ch].MIS & 1UL) {
            regs->CH[ch].INTCLR = 1UL;
            fired |= VSF_TIMER_IRQ_MASK_OVERFLOW;
            if ((regs->CH[ch].CONTROL & SP804_CTRL_ONESHOT) != 0UL) {
                timer_ptr->channel_enabled &= (uint8_t)~(1U << ch);
            }
        }
    }

    if (fired != 0) {
        timer_ptr->pending_irq |= fired;
        if (timer_ptr->cfg.isr.handler_fn != NULL) {
            timer_ptr->cfg.isr.handler_fn(
                timer_ptr->cfg.isr.target_ptr,
                (vsf_timer_t *)timer_ptr,
                fired
            );
        }
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_TIMER_CFG_MODE_CHECK_UNIQUE                     VSF_HAL_CHECK_MODE_LOOSE
#define VSF_TIMER_CFG_IRQ_MASK_CHECK_UNIQUE                 VSF_HAL_CHECK_MODE_STRICT
#define VSF_TIMER_CFG_SET_COUNTER_MODE_CHECK_UNIQUE         VSF_HAL_CHECK_MODE_STRICT

#define VSF_TIMER_CFG_REIMPLEMENT_API_CAPABILITY            ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_GET_CONFIGURATION     ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_IRQ_CLEAR             ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CTRL                  ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_STATUS                ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_GET_COUNTER           ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_SET_COUNTER           ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_CONFIG        ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_START         ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_STOP          ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_REQUEST_START ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_REQUEST_STOP  ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL_CTRL          ENABLED

#define VSF_TIMER_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t)                            \
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer, __IDX) = {                   \
        .reg_base = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX, _TIMER, __IDX, _REG), \
        .irqn     = VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX, _TIMER, __IDX, _IRQN), \
        __HAL_OP                                                                \
    };                                                                          \
    VSF_CAL_ROOT void VSF_MCONNECT(VSF_TIMER_CFG_IMP_UPCASE_PREFIX, _TIMER, __IDX, _IRQHandler)(void) \
    {                                                                           \
        uintptr_t ctx = vsf_hal_irq_enter();                                    \
        VSF_MCONNECT(__, VSF_TIMER_CFG_IMP_PREFIX, _timer_irqhandler)(          \
            &VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer, __IDX));            \
        vsf_hal_irq_leave(ctx);                                                 \
    }

#include "hal/driver/common/timer/timer_template.inc"

#endif      // VSF_HAL_USE_TIMER == ENABLED
/* EOF */
