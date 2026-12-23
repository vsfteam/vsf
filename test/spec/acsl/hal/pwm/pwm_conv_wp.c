#define VSF_PWM_CFG_FUNCTION_RENAME DISABLED
#define VSF_PWM_CFG_MULTI_CLASS     DISABLED

#include "hal/driver/driver.h"

typedef struct hal_pwm_conversion_observation_t {
    uint32_t frequency;
    vsf_err_t set_result;
    uint8_t set_called;
    uint8_t channel;
    uint32_t period;
    uint32_t pulse;
} hal_pwm_conversion_observation_t;

extern hal_pwm_conversion_observation_t hal_pwm_conversion_observation;

/*@
  assigns \nothing;
  ensures \result == hal_pwm_conversion_observation.frequency;
*/
extern uint32_t (vsf_pwm_get_freq)(vsf_pwm_t *pwm_ptr);

/*@
  assigns hal_pwm_conversion_observation.set_called, hal_pwm_conversion_observation.channel,
          hal_pwm_conversion_observation.period, hal_pwm_conversion_observation.pulse;
  ensures \result == \old(hal_pwm_conversion_observation.set_result);
  ensures hal_pwm_conversion_observation.set_called;
  ensures hal_pwm_conversion_observation.channel == channel;
  ensures hal_pwm_conversion_observation.period == period;
  ensures hal_pwm_conversion_observation.pulse == pulse;
*/
extern vsf_err_t (vsf_pwm_set)(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse);

/*@
  requires object_valid: \valid(pwm_ptr);
  requires independent_observation: \separated(pwm_ptr, &hal_pwm_conversion_observation);
  requires new_observation: !hal_pwm_conversion_observation.set_called;

  behavior zero_frequency:
    assumes hal_pwm_conversion_observation.frequency == 0;
    assigns \nothing;
    ensures rejected: \result == VSF_ERR_FAIL;

  behavior nonzero_frequency:
    assumes hal_pwm_conversion_observation.frequency != 0;
    assigns hal_pwm_conversion_observation.set_called, hal_pwm_conversion_observation.channel,
            hal_pwm_conversion_observation.period, hal_pwm_conversion_observation.pulse;
    ensures dispatch: hal_pwm_conversion_observation.set_called &&
        hal_pwm_conversion_observation.channel == channel;
    ensures propagated: \result == \old(hal_pwm_conversion_observation.set_result);
    ensures period_ticks: hal_pwm_conversion_observation.period ==
        (uint32_t)(((integer)period_ns * \old(hal_pwm_conversion_observation.frequency)) / 1000000000);
    ensures pulse_ticks: hal_pwm_conversion_observation.pulse ==
        (uint32_t)(((integer)pulse_ns * \old(hal_pwm_conversion_observation.frequency)) / 1000000000);
    ensures ordered_if_representable:
        pulse_ns <= period_ns &&
        ((integer)period_ns * \old(hal_pwm_conversion_observation.frequency)) / 1000000000 <= 4294967295
        ==> hal_pwm_conversion_observation.pulse <= hal_pwm_conversion_observation.period;

  complete behaviors;
  disjoint behaviors;
*/
vsf_err_t vsf_pwm_set_ns(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period_ns, uint32_t pulse_ns);

/*@
  requires object_valid: \valid(pwm_ptr);
  requires independent_observation: \separated(pwm_ptr, &hal_pwm_conversion_observation);
  requires new_observation: !hal_pwm_conversion_observation.set_called;

  behavior zero_frequency:
    assumes hal_pwm_conversion_observation.frequency == 0;
    assigns \nothing;
    ensures rejected: \result == VSF_ERR_FAIL;

  behavior nonzero_frequency:
    assumes hal_pwm_conversion_observation.frequency != 0;
    assigns hal_pwm_conversion_observation.set_called, hal_pwm_conversion_observation.channel,
            hal_pwm_conversion_observation.period, hal_pwm_conversion_observation.pulse;
    ensures dispatch: hal_pwm_conversion_observation.set_called &&
        hal_pwm_conversion_observation.channel == channel;
    ensures propagated: \result == \old(hal_pwm_conversion_observation.set_result);
    ensures period_ticks: hal_pwm_conversion_observation.period ==
        (uint32_t)(((integer)period_us * \old(hal_pwm_conversion_observation.frequency)) / 1000000);
    ensures pulse_ticks: hal_pwm_conversion_observation.pulse ==
        (uint32_t)(((integer)pulse_us * \old(hal_pwm_conversion_observation.frequency)) / 1000000);
    ensures ordered_if_representable:
        pulse_us <= period_us &&
        ((integer)period_us * \old(hal_pwm_conversion_observation.frequency)) / 1000000 <= 4294967295
        ==> hal_pwm_conversion_observation.pulse <= hal_pwm_conversion_observation.period;

  complete behaviors;
  disjoint behaviors;
*/
vsf_err_t vsf_pwm_set_us(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period_us, uint32_t pulse_us);

/*@
  requires object_valid: \valid(pwm_ptr);
  requires independent_observation: \separated(pwm_ptr, &hal_pwm_conversion_observation);
  requires new_observation: !hal_pwm_conversion_observation.set_called;

  behavior zero_frequency:
    assumes hal_pwm_conversion_observation.frequency == 0;
    assigns \nothing;
    ensures rejected: \result == VSF_ERR_FAIL;

  behavior nonzero_frequency:
    assumes hal_pwm_conversion_observation.frequency != 0;
    assigns hal_pwm_conversion_observation.set_called, hal_pwm_conversion_observation.channel,
            hal_pwm_conversion_observation.period, hal_pwm_conversion_observation.pulse;
    ensures dispatch: hal_pwm_conversion_observation.set_called &&
        hal_pwm_conversion_observation.channel == channel;
    ensures propagated: \result == \old(hal_pwm_conversion_observation.set_result);
    ensures period_ticks: hal_pwm_conversion_observation.period ==
        (uint32_t)(((integer)period_ms * \old(hal_pwm_conversion_observation.frequency)) / 1000);
    ensures pulse_ticks: hal_pwm_conversion_observation.pulse ==
        (uint32_t)(((integer)pulse_ms * \old(hal_pwm_conversion_observation.frequency)) / 1000);
    ensures ordered_if_representable:
        pulse_ms <= period_ms &&
        ((integer)period_ms * \old(hal_pwm_conversion_observation.frequency)) / 1000 <= 4294967295
        ==> hal_pwm_conversion_observation.pulse <= hal_pwm_conversion_observation.period;

  complete behaviors;
  disjoint behaviors;
*/
vsf_err_t vsf_pwm_set_ms(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period_ms, uint32_t pulse_ms);

#include "hal/driver/common/pwm/pwm_common.c"
