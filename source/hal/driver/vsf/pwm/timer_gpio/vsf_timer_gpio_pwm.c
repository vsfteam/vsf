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

#if VSF_HAL_USE_PWM == ENABLED && VSF_HAL_USE_TIMER_GPIO_PWM == ENABLED

#define __VSF_HAL_TIMER_GPIO_PWM_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"

/*============================ MACROS ========================================*/

#ifndef VSF_TIMER_GPIO_CFG_PROTECT_LEVEL
#   define VSF_TIMER_GPIO_CFG_PROTECT_LEVEL             interrupt
#endif

#define __vsf_timer_gpio_protect                        vsf_protect(VSF_TIMER_GPIO_CFG_PROTECT_LEVEL)
#define __vsf_timer_gpio_unprotect                      vsf_unprotect(VSF_TIMER_GPIO_CFG_PROTECT_LEVEL)

#ifndef VSF_TIMER_GPIO_MULTI_PWM_CFG_MULTI_CLASS
#   define VSF_TIMER_GPIO_MULTI_PWM_CFG_MULTI_CLASS     VSF_TIMER_GPIO_PWM_CFG_MULTI_CLASS
#endif

#ifndef VSF_TIMER_GPIO_SINGLE_PWM_CFG_MULTI_CLASS
#   define VSF_TIMER_GPIO_SINGLE_PWM_CFG_MULTI_CLASS    VSF_TIMER_GPIO_PWM_CFG_MULTI_CLASS
#endif

/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

fsm_rt_t vsf_timer_gpio_multi_pwm_disable(vsf_timer_gpio_multi_pwm_t *pwm_ptr);
fsm_rt_t vsf_timer_gpio_single_pwm_disable(vsf_timer_gpio_single_pwm_t *pwm_ptr);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_timer_gpio_multi_pwm_isrhandler(void *target_ptr, vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    vsf_timer_gpio_multi_pwm_t *pwm_ptr = (vsf_timer_gpio_multi_pwm_t *)target_ptr;
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    if (!pwm_ptr->enabled || (NULL == pwm_ptr->channels) || (0 == pwm_ptr->channel_num)) {
        return;
    }

    uint32_t period = pwm_ptr->period;
    bool cycle_start = (0 == pwm_ptr->cur_pulse) || (pwm_ptr->cur_pulse >= period);
    uint32_t cur_pulse = cycle_start ? 0 : pwm_ptr->cur_pulse;
    uint32_t next_pulse = period;
    vsf_gpio_pin_mask_t pin_mask = 0;
    vsf_gpio_pin_mask_t pin_value = 0;

    for (uint8_t i = 0; i < pwm_ptr->channel_num; i++) {
        vsf_timer_gpio_multi_pwm_channel_t *ch = &pwm_ptr->channels[i];
        if (cycle_start) {
            ch->pulse_shadow = (period > 0) ? ch->pulse : 0;
        }

        bool active = (period > 0) && (ch->pulse_shadow > cur_pulse);
        bool level = active ? !ch->reverse : !!ch->reverse;
        if (ch->pin_idx < (uint8_t)(sizeof(vsf_gpio_pin_mask_t) * 8u)) {
            vsf_gpio_pin_mask_t bit = (vsf_gpio_pin_mask_t)1u << ch->pin_idx;
            pin_mask |= bit;
            if (level) {
                pin_value |= bit;
            }
        }

        if ((period > 0) && (ch->pulse_shadow > cur_pulse) && (ch->pulse_shadow < next_pulse)) {
            next_pulse = ch->pulse_shadow;
        }
    }

    if (pin_mask != 0) {
        vsf_gpio_write(pwm_ptr->gpio, pin_mask, pin_value);
    }

    if (0 == period) {
        pwm_ptr->cur_pulse = 0;
        vsf_timer_set_period(pwm_ptr->timer, 0);
    } else {
        uint32_t delta = next_pulse - cur_pulse;
        pwm_ptr->cur_pulse = next_pulse;
        vsf_timer_set_period(pwm_ptr->timer, delta);
    }
}

vsf_err_t vsf_timer_gpio_multi_pwm_init(vsf_timer_gpio_multi_pwm_t *pwm_ptr, vsf_pwm_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    VSF_HAL_ASSERT(NULL != pwm_ptr->timer);
    VSF_HAL_ASSERT(NULL != pwm_ptr->gpio);
    VSF_HAL_ASSERT(NULL != pwm_ptr->channels);
    VSF_HAL_ASSERT(pwm_ptr->channel_num > 0);

    pwm_ptr->enabled = false;
    pwm_ptr->period = 0;
    pwm_ptr->cur_pulse = 0;
    pwm_ptr->freq = cfg_ptr->freq;
    for (uint8_t i = 0; i < pwm_ptr->channel_num; i++) {
        pwm_ptr->channels[i].pulse = 0;
        pwm_ptr->channels[i].pulse_shadow = 0;
    }

    vsf_err_t err = vsf_timer_init(pwm_ptr->timer, &(vsf_timer_cfg_t){
        .period         = 0,
        .freq           = cfg_ptr->freq,
        .isr            = {
            .handler_fn = __vsf_timer_gpio_multi_pwm_isrhandler,
            .target_ptr = pwm_ptr,
            .prio       = vsf_arch_prio_highest,
        },
    });
    if (err != VSF_ERR_NONE) {
        return err;
    }

    vsf_timer_irq_enable(pwm_ptr->timer, VSF_TIMER_IRQ_MASK_OVERFLOW);
    return VSF_ERR_NONE;
}

void vsf_timer_gpio_multi_pwm_fini(vsf_timer_gpio_multi_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->timer != NULL);

    vsf_timer_gpio_multi_pwm_disable(pwm_ptr);
    vsf_timer_fini(pwm_ptr->timer);
}

fsm_rt_t vsf_timer_gpio_multi_pwm_enable(vsf_timer_gpio_multi_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->timer != NULL);

    vsf_protect_t orig = __vsf_timer_gpio_protect();
    if (!pwm_ptr->enabled) {
        pwm_ptr->enabled = true;
        pwm_ptr->cur_pulse = 0;
        vsf_timer_enable(pwm_ptr->timer);
        __vsf_timer_gpio_multi_pwm_isrhandler(pwm_ptr, pwm_ptr->timer, VSF_TIMER_IRQ_MASK_OVERFLOW);
    }
    __vsf_timer_gpio_unprotect(orig);
    return fsm_rt_cpl;
}

fsm_rt_t vsf_timer_gpio_multi_pwm_disable(vsf_timer_gpio_multi_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->timer != NULL);

    vsf_protect_t orig = __vsf_timer_gpio_protect();
    if (pwm_ptr->enabled) {
        pwm_ptr->enabled = false;
        pwm_ptr->cur_pulse = 0;
        vsf_timer_disable(pwm_ptr->timer);
    }
    __vsf_timer_gpio_unprotect(orig);
    return fsm_rt_cpl;
}

vsf_err_t vsf_timer_gpio_multi_pwm_set(vsf_timer_gpio_multi_pwm_t *pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->channels != NULL);
    VSF_HAL_ASSERT(channel < pwm_ptr->channel_num);
    VSF_HAL_ASSERT(pulse <= period);

    vsf_protect_t orig = __vsf_timer_gpio_protect();
    if (pwm_ptr->period != 0) {
        VSF_HAL_ASSERT(period == pwm_ptr->period);
    }
    pwm_ptr->period = period;
    pwm_ptr->channels[channel].pulse = pulse;
    if (pwm_ptr->enabled && (0 == pwm_ptr->cur_pulse) && (period > 0)) {
        __vsf_timer_gpio_multi_pwm_isrhandler(pwm_ptr, pwm_ptr->timer, VSF_TIMER_IRQ_MASK_OVERFLOW);
    }
    __vsf_timer_gpio_unprotect(orig);

    return VSF_ERR_NONE;
}

uint32_t vsf_timer_gpio_multi_pwm_get_freq(vsf_timer_gpio_multi_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);

    return pwm_ptr->freq;
}

/*============================ INCLUDES ======================================*/

#define VSF_HAL_TEMPLATE_IMP_EXTERN_OP                  ENABLED
#define VSF_PWM_CFG_IMP_PREFIX                          vsf_timer_gpio_multi
#define VSF_PWM_CFG_IMP_UPCASE_PREFIX                   VSF_TIMER_GPIO_MULTI
#include "hal/driver/common/pwm/pwm_template.inc"

/*============================ IMPLEMENTATION ================================*/

static void __vsf_timer_gpio_single_pwm_update(vsf_timer_gpio_single_pwm_t *pwm_ptr)
{
    pwm_ptr->update_egde = false;
    pwm_ptr->pulse_shadow = pwm_ptr->pulse;
    pwm_ptr->period_shadow = pwm_ptr->period;

    if ((0 == pwm_ptr->pulse_shadow) || (pwm_ptr->pulse_shadow >= pwm_ptr->period_shadow)) {
        pwm_ptr->gpio_control(pwm_ptr->reverse ^ (pwm_ptr->pulse_shadow > 0));
        vsf_timer_set_period(pwm_ptr->timer, 0);
        pwm_ptr->timer_started = false;
    } else {
        pwm_ptr->gpio_control(pwm_ptr->reverse);
        vsf_timer_set_period(pwm_ptr->timer, pwm_ptr->pulse_shadow);
        pwm_ptr->timer_started = true;
    }
}

static void __vsf_timer_gpio_single_pwm_isrhandler(void *target_ptr, vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    vsf_timer_gpio_single_pwm_t *pwm_ptr = (vsf_timer_gpio_single_pwm_t *)target_ptr;
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    if (!pwm_ptr->enabled) {
        return;
    }

    if (pwm_ptr->update_egde || (pwm_ptr->period_shadow <= pwm_ptr->pulse_shadow)) {
        __vsf_timer_gpio_single_pwm_update(pwm_ptr);
    } else {
        pwm_ptr->gpio_control(!pwm_ptr->reverse);
        vsf_timer_set_period(pwm_ptr->timer, pwm_ptr->period_shadow - pwm_ptr->pulse_shadow);
        pwm_ptr->update_egde = true;
    }
}

vsf_err_t vsf_timer_gpio_single_pwm_init(vsf_timer_gpio_single_pwm_t *pwm_ptr, vsf_pwm_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    VSF_HAL_ASSERT(NULL != pwm_ptr->timer);
    VSF_HAL_ASSERT(NULL != pwm_ptr->gpio_control);

    pwm_ptr->enabled = false;
    pwm_ptr->update_egde = false;
    pwm_ptr->timer_started = false;
    pwm_ptr->period = 0;
    pwm_ptr->pulse = 0;
    pwm_ptr->period_shadow = 0;
    pwm_ptr->pulse_shadow = 0;
    pwm_ptr->freq = cfg_ptr->freq;

    vsf_err_t err = vsf_timer_init(pwm_ptr->timer, &(vsf_timer_cfg_t){
        .period         = 0,
        .freq           = cfg_ptr->freq,
        .isr            = {
            .handler_fn = __vsf_timer_gpio_single_pwm_isrhandler,
            .target_ptr = pwm_ptr,
            .prio       = vsf_arch_prio_highest,
        },
    });
    if (err != VSF_ERR_NONE) {
        return err;
    }

    vsf_timer_irq_enable(pwm_ptr->timer, VSF_TIMER_IRQ_MASK_OVERFLOW);
    return VSF_ERR_NONE;
}

void vsf_timer_gpio_single_pwm_fini(vsf_timer_gpio_single_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->timer != NULL);

    vsf_timer_gpio_single_pwm_disable(pwm_ptr);
    vsf_timer_fini(pwm_ptr->timer);
}

fsm_rt_t vsf_timer_gpio_single_pwm_enable(vsf_timer_gpio_single_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->timer != NULL);
    VSF_HAL_ASSERT(pwm_ptr->gpio_control != NULL);

    vsf_protect_t orig = __vsf_timer_gpio_protect();
    if (!pwm_ptr->enabled) {
        pwm_ptr->enabled = true;
        vsf_timer_enable(pwm_ptr->timer);
        __vsf_timer_gpio_single_pwm_update(pwm_ptr);
    }
    __vsf_timer_gpio_unprotect(orig);
    return fsm_rt_cpl;
}

fsm_rt_t vsf_timer_gpio_single_pwm_disable(vsf_timer_gpio_single_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->timer != NULL);

    vsf_protect_t orig = __vsf_timer_gpio_protect();
    if (pwm_ptr->enabled) {
        pwm_ptr->enabled = false;
        pwm_ptr->timer_started = false;
        pwm_ptr->update_egde = false;
        vsf_timer_disable(pwm_ptr->timer);
    }
    __vsf_timer_gpio_unprotect(orig);
    return fsm_rt_cpl;
}

vsf_err_t vsf_timer_gpio_single_pwm_set(vsf_timer_gpio_single_pwm_t *pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(0 == channel);
    VSF_HAL_ASSERT(pulse <= period);

    // Updating the pwm configuration needs to be protected so that it won't
    // be interrupted by timer interrupts
    vsf_protect_t orig = __vsf_timer_gpio_protect();
    pwm_ptr->period = period;
    pwm_ptr->pulse = pulse;
    if (pwm_ptr->enabled && !pwm_ptr->timer_started) {
        __vsf_timer_gpio_single_pwm_update(pwm_ptr);
    }
    __vsf_timer_gpio_unprotect(orig);

    return VSF_ERR_NONE;
}

uint32_t vsf_timer_gpio_single_pwm_get_freq(vsf_timer_gpio_single_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    return pwm_ptr->freq;
}

/*============================ INCLUDES ======================================*/

#define VSF_PWM_CFG_IMP_EXTERN_OP                       ENABLED
#define VSF_PWM_CFG_IMP_PREFIX                          vsf_timer_gpio_single
#define VSF_PWM_CFG_IMP_UPCASE_PREFIX                   VSF_TIMER_GPIO_SINGLE
#include "hal/driver/common/pwm/pwm_template.inc"

#endif      // VSF_HAL_USE_PWM
