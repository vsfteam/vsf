/* @acsl-json {"unit": "analog_pwm_conv", "description": "PWM unit conversion WP/RTE + wrong_scale mutant", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["vsf_pwm_set_ns", "vsf_pwm_set_us", "vsf_pwm_set_ms"], "provers": "qed,alt-ergo,z3", "timeout": 5, "mutants": [{"name": "wrong_scale", "file": "source/hal/driver/common/pwm/pwm_common.c", "old": "(uint64_t)period_us * freq / 1000000ull", "new": "(uint64_t)period_us * freq / 1000ull"}]} */
#define VSF_PWM_CFG_FUNCTION_RENAME DISABLED
#define VSF_PWM_CFG_MULTI_CLASS     DISABLED

#include "hal/driver/driver.h"

/*@ ghost extern const uint32_t vsf_acsl_pwm_conv_freq; */
/*@ ghost extern const vsf_err_t vsf_acsl_pwm_conv_set_result; */
/*@ ghost extern uint8_t vsf_acsl_pwm_conv_set_called; */
/*@ ghost extern uint8_t vsf_acsl_pwm_conv_channel; */
/*@ ghost extern uint32_t vsf_acsl_pwm_conv_period; */
/*@ ghost extern uint32_t vsf_acsl_pwm_conv_pulse; */

/*@
  assigns \nothing;
  ensures \result == vsf_acsl_pwm_conv_freq;
*/
extern uint32_t (vsf_pwm_get_freq)(vsf_pwm_t *pwm_ptr);

/*@
  assigns vsf_acsl_pwm_conv_set_called, vsf_acsl_pwm_conv_channel,
          vsf_acsl_pwm_conv_period, vsf_acsl_pwm_conv_pulse;
  ensures \result == \old(vsf_acsl_pwm_conv_set_result);
  ensures vsf_acsl_pwm_conv_set_called;
  ensures vsf_acsl_pwm_conv_channel == channel;
  ensures vsf_acsl_pwm_conv_period == period;
  ensures vsf_acsl_pwm_conv_pulse == pulse;
*/
extern vsf_err_t (vsf_pwm_set)(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse);

#include "hal/driver/common/pwm/pwm_common.c"
