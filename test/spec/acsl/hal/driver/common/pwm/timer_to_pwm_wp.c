/* @acsl-json {"unit": "analog_pwm_timer", "description": "Timer-to-PWM set adapter WP/RTE + wrong_mask mutant", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["vsf_hw_pwm_set"], "provers": "qed,alt-ergo", "timeout": 5, "mutants": [{"name": "wrong_mask", "file": "source/hal/driver/common/pwm/timer_to_pwm.inc", "old": "hw_pwm_ptr->configured_mask |= ch_bit;", "new": "hw_pwm_ptr->configured_mask = ch_bit;"}]} */
#define VSF_TIMER_CFG_FUNCTION_RENAME DISABLED
#define VSF_PWM_CFG_FUNCTION_RENAME   DISABLED

#include "hal/driver/driver.h"
#include "hal/driver/common/pwm/timer_to_pwm.h"

#undef VSF_HAL_ASSERT
#define VSF_HAL_ASSERT(expr) ((void)0)
#define VSF_HW_PWM_MASK 0
#ifndef VSF_TIMER_CHANNEL_MODE_PWM
#define VSF_TIMER_CHANNEL_MODE_PWM ((vsf_timer_channel_mode_t)(1u << 0))
#endif
_Static_assert(VSF_TIMER_CHANNEL_MODE_PWM == 1, "PWM host mode encoding");

/*@ ghost extern const vsf_err_t vsf_acsl_pwm_timer_stop_result; */
/*@ ghost extern const vsf_err_t vsf_acsl_pwm_timer_period_result; */
/*@ ghost extern const vsf_err_t vsf_acsl_pwm_timer_config_result; */
/*@ ghost extern const vsf_err_t vsf_acsl_pwm_timer_start_result; */
/*@ ghost extern unsigned int vsf_acsl_pwm_timer_stage; */
/*@ ghost extern uint8_t vsf_acsl_pwm_timer_stopped_ch; */
/*@ ghost extern uint32_t vsf_acsl_pwm_timer_ticks; */
/*@ ghost extern uint8_t vsf_acsl_pwm_timer_configured_ch; */
/*@ ghost extern uint32_t vsf_acsl_pwm_timer_pulse; */
/*@ ghost extern uint8_t vsf_acsl_pwm_timer_started_ch; */

/*@
  requires vsf_acsl_pwm_timer_stage == 0;
  requires channel < 32;
  assigns vsf_acsl_pwm_timer_stage, vsf_acsl_pwm_timer_stopped_ch;
  ensures \result == \old(vsf_acsl_pwm_timer_stop_result);
  ensures vsf_acsl_pwm_timer_stage == 1;
  ensures vsf_acsl_pwm_timer_stopped_ch == channel;
*/
extern vsf_err_t (vsf_timer_channel_stop)(vsf_timer_t *timer_ptr, uint8_t channel);

/*@
  requires vsf_acsl_pwm_timer_stage == 1;
  requires vsf_acsl_pwm_timer_stop_result == VSF_ERR_NONE;
  assigns vsf_acsl_pwm_timer_stage, vsf_acsl_pwm_timer_ticks;
  ensures \result == \old(vsf_acsl_pwm_timer_period_result);
  ensures vsf_acsl_pwm_timer_stage == 2;
  ensures vsf_acsl_pwm_timer_ticks == period;
*/
extern vsf_err_t (vsf_timer_set_period)(vsf_timer_t *timer_ptr, uint32_t period);

/*@
  requires \valid_read(channel_cfg_ptr);
  requires channel_cfg_ptr->mode == 1;
  requires vsf_acsl_pwm_timer_stage == 1 ||
           (vsf_acsl_pwm_timer_stage == 2 &&
            vsf_acsl_pwm_timer_period_result == VSF_ERR_NONE);
  requires vsf_acsl_pwm_timer_stop_result == VSF_ERR_NONE;
  requires channel == vsf_acsl_pwm_timer_stopped_ch;
  assigns vsf_acsl_pwm_timer_stage, vsf_acsl_pwm_timer_configured_ch,
          vsf_acsl_pwm_timer_pulse;
  ensures \result == \old(vsf_acsl_pwm_timer_config_result);
  ensures vsf_acsl_pwm_timer_stage == 3;
  ensures vsf_acsl_pwm_timer_configured_ch == channel;
  ensures vsf_acsl_pwm_timer_pulse == \old(channel_cfg_ptr->pulse);
*/
extern vsf_err_t (vsf_timer_channel_config)(vsf_timer_t *timer_ptr, uint8_t channel,
                                            vsf_timer_channel_cfg_t *channel_cfg_ptr);

/*@
  requires vsf_acsl_pwm_timer_stage == 3;
  requires vsf_acsl_pwm_timer_config_result == VSF_ERR_NONE;
  requires channel == vsf_acsl_pwm_timer_configured_ch;
  assigns vsf_acsl_pwm_timer_stage, vsf_acsl_pwm_timer_started_ch;
  ensures \result == \old(vsf_acsl_pwm_timer_start_result);
  ensures vsf_acsl_pwm_timer_stage == 4;
  ensures vsf_acsl_pwm_timer_started_ch == channel;
*/
extern vsf_err_t (vsf_timer_channel_start)(vsf_timer_t *timer_ptr, uint8_t channel);

#include "hal/driver/common/pwm/timer_to_pwm.inc"
