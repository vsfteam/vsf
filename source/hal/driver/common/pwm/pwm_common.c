/*****************************************************************************
 *   Copyright(C)2009-2019 by VSF Team                                       *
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

#define VSF_PWM_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

#if VSF_HAL_USE_PWM == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

/*============================ IMPLEMENTATION ================================*/

#if VSF_PWM_CFG_MULTI_CLASS == ENABLED

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->init != \null;
*/
vsf_err_t vsf_pwm_init(vsf_pwm_t *pwm_ptr, vsf_pwm_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->init != NULL);

    return pwm_ptr->op->init(pwm_ptr, cfg_ptr);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->fini != \null;
*/
void vsf_pwm_fini(vsf_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->fini != NULL);

    pwm_ptr->op->fini(pwm_ptr);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->enable != \null;
*/
fsm_rt_t vsf_pwm_enable(vsf_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->enable != NULL);

    return pwm_ptr->op->enable(pwm_ptr);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->disable != \null;
*/
fsm_rt_t vsf_pwm_disable(vsf_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->disable != NULL);

    return pwm_ptr->op->disable(pwm_ptr);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->capability != \null;
*/
vsf_pwm_capability_t vsf_pwm_capability(vsf_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->capability != NULL);

    return pwm_ptr->op->capability(pwm_ptr);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->set != \null;
*/
vsf_err_t vsf_pwm_set(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->set != NULL);

    return pwm_ptr->op->set(pwm_ptr, channel, period, pulse);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->get_freq != \null;
*/
uint32_t vsf_pwm_get_freq(vsf_pwm_t *pwm_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->get_freq != NULL);

    return pwm_ptr->op->get_freq(pwm_ptr);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->get_configuration != \null;
    requires cfg_ptr != \null;
*/
vsf_err_t vsf_pwm_get_configuration(vsf_pwm_t *pwm_ptr, vsf_pwm_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->get_configuration != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    return pwm_ptr->op->get_configuration(pwm_ptr, cfg_ptr);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->ctrl != \null;
*/
vsf_err_t vsf_pwm_ctrl(vsf_pwm_t *pwm_ptr, vsf_pwm_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->ctrl != NULL);

    return pwm_ptr->op->ctrl(pwm_ptr, ctrl, param);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->irq_enable != \null;
*/
void vsf_pwm_irq_enable(vsf_pwm_t *pwm_ptr, vsf_pwm_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->irq_enable != NULL);

    pwm_ptr->op->irq_enable(pwm_ptr, irq_mask);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->irq_disable != \null;
*/
void vsf_pwm_irq_disable(vsf_pwm_t *pwm_ptr, vsf_pwm_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->irq_disable != NULL);

    pwm_ptr->op->irq_disable(pwm_ptr, irq_mask);
}

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->irq_clear != \null;
*/
vsf_pwm_irq_mask_t vsf_pwm_irq_clear(vsf_pwm_t *pwm_ptr, vsf_pwm_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(pwm_ptr != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op != NULL);
    VSF_HAL_ASSERT(pwm_ptr->op->irq_clear != NULL);

    return pwm_ptr->op->irq_clear(pwm_ptr, irq_mask);
}

#endif /* VSF_PWM_CFG_MULTI_CLASS == ENABLED */


/*@ ghost extern const uint32_t vsf_acsl_pwm_conv_freq; */
/*@ ghost extern const vsf_err_t vsf_acsl_pwm_conv_set_result; */
/*@ ghost extern uint8_t vsf_acsl_pwm_conv_set_called; */
/*@ ghost extern uint8_t vsf_acsl_pwm_conv_channel; */
/*@ ghost extern uint32_t vsf_acsl_pwm_conv_period; */
/*@ ghost extern uint32_t vsf_acsl_pwm_conv_pulse; */

/*@
  requires object_valid: \valid(pwm_ptr);
  requires new_observation: !vsf_acsl_pwm_conv_set_called;

  behavior zero_frequency:
    assumes vsf_acsl_pwm_conv_freq == 0;
    assigns \nothing;
    ensures rejected: \result == VSF_ERR_FAIL;

  behavior nonzero_frequency:
    assumes vsf_acsl_pwm_conv_freq != 0;
    assigns vsf_acsl_pwm_conv_set_called, vsf_acsl_pwm_conv_channel,
            vsf_acsl_pwm_conv_period, vsf_acsl_pwm_conv_pulse;
    ensures dispatch: vsf_acsl_pwm_conv_set_called &&
        vsf_acsl_pwm_conv_channel == channel;
    ensures propagated: \result == \old(vsf_acsl_pwm_conv_set_result);
    ensures period_ticks: vsf_acsl_pwm_conv_period ==
        (uint32_t)(((integer)period_ns * \old(vsf_acsl_pwm_conv_freq)) / 1000000000);
    ensures pulse_ticks: vsf_acsl_pwm_conv_pulse ==
        (uint32_t)(((integer)pulse_ns * \old(vsf_acsl_pwm_conv_freq)) / 1000000000);
    ensures ordered_if_representable:
        pulse_ns <= period_ns &&
        ((integer)period_ns * \old(vsf_acsl_pwm_conv_freq)) / 1000000000 <= 4294967295
        ==> vsf_acsl_pwm_conv_pulse <= vsf_acsl_pwm_conv_period;

  complete behaviors;
  disjoint behaviors;
*/
vsf_err_t vsf_pwm_set_ns(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period_ns, uint32_t pulse_ns)
{
    uint32_t freq = vsf_pwm_get_freq(pwm_ptr);
    if (0 == freq) {
        return VSF_ERR_FAIL;
    }
    uint32_t period_tick = (uint32_t)((uint64_t)period_ns * freq / 1000000000ull);
    uint32_t pulse_tick  = (uint32_t)((uint64_t)pulse_ns  * freq / 1000000000ull);

    return vsf_pwm_set(pwm_ptr, channel, period_tick, pulse_tick);
}

/*@
  requires object_valid: \valid(pwm_ptr);
  requires new_observation: !vsf_acsl_pwm_conv_set_called;

  behavior zero_frequency:
    assumes vsf_acsl_pwm_conv_freq == 0;
    assigns \nothing;
    ensures rejected: \result == VSF_ERR_FAIL;

  behavior nonzero_frequency:
    assumes vsf_acsl_pwm_conv_freq != 0;
    assigns vsf_acsl_pwm_conv_set_called, vsf_acsl_pwm_conv_channel,
            vsf_acsl_pwm_conv_period, vsf_acsl_pwm_conv_pulse;
    ensures dispatch: vsf_acsl_pwm_conv_set_called &&
        vsf_acsl_pwm_conv_channel == channel;
    ensures propagated: \result == \old(vsf_acsl_pwm_conv_set_result);
    ensures period_ticks: vsf_acsl_pwm_conv_period ==
        (uint32_t)(((integer)period_us * \old(vsf_acsl_pwm_conv_freq)) / 1000000);
    ensures pulse_ticks: vsf_acsl_pwm_conv_pulse ==
        (uint32_t)(((integer)pulse_us * \old(vsf_acsl_pwm_conv_freq)) / 1000000);
    ensures ordered_if_representable:
        pulse_us <= period_us &&
        ((integer)period_us * \old(vsf_acsl_pwm_conv_freq)) / 1000000 <= 4294967295
        ==> vsf_acsl_pwm_conv_pulse <= vsf_acsl_pwm_conv_period;

  complete behaviors;
  disjoint behaviors;
*/
vsf_err_t vsf_pwm_set_us(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period_us, uint32_t pulse_us)
{
    uint32_t freq = vsf_pwm_get_freq(pwm_ptr);
    if (0 == freq) {
        return VSF_ERR_FAIL;
    }
    uint32_t period_tick = (uint32_t)((uint64_t)period_us * freq / 1000000ull);
    uint32_t pulse_tick  = (uint32_t)((uint64_t)pulse_us  * freq / 1000000ull);

    return vsf_pwm_set(pwm_ptr, channel, period_tick, pulse_tick);
}

/*@
  requires object_valid: \valid(pwm_ptr);
  requires new_observation: !vsf_acsl_pwm_conv_set_called;

  behavior zero_frequency:
    assumes vsf_acsl_pwm_conv_freq == 0;
    assigns \nothing;
    ensures rejected: \result == VSF_ERR_FAIL;

  behavior nonzero_frequency:
    assumes vsf_acsl_pwm_conv_freq != 0;
    assigns vsf_acsl_pwm_conv_set_called, vsf_acsl_pwm_conv_channel,
            vsf_acsl_pwm_conv_period, vsf_acsl_pwm_conv_pulse;
    ensures dispatch: vsf_acsl_pwm_conv_set_called &&
        vsf_acsl_pwm_conv_channel == channel;
    ensures propagated: \result == \old(vsf_acsl_pwm_conv_set_result);
    ensures period_ticks: vsf_acsl_pwm_conv_period ==
        (uint32_t)(((integer)period_ms * \old(vsf_acsl_pwm_conv_freq)) / 1000);
    ensures pulse_ticks: vsf_acsl_pwm_conv_pulse ==
        (uint32_t)(((integer)pulse_ms * \old(vsf_acsl_pwm_conv_freq)) / 1000);
    ensures ordered_if_representable:
        pulse_ms <= period_ms &&
        ((integer)period_ms * \old(vsf_acsl_pwm_conv_freq)) / 1000 <= 4294967295
        ==> vsf_acsl_pwm_conv_pulse <= vsf_acsl_pwm_conv_period;

  complete behaviors;
  disjoint behaviors;
*/
vsf_err_t vsf_pwm_set_ms(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period_ms, uint32_t pulse_ms)
{
    uint32_t freq = vsf_pwm_get_freq(pwm_ptr);
    if (0 == freq) {
        return VSF_ERR_FAIL;
    }
    uint32_t period_tick = (uint32_t)((uint64_t)period_ms * freq / 1000ull);
    uint32_t pulse_tick  = (uint32_t)((uint64_t)pulse_ms  * freq / 1000ull);

    return vsf_pwm_set(pwm_ptr, channel, period_tick, pulse_tick);
}

#endif /* VSF_HAL_USE_PWM == ENABLED */
