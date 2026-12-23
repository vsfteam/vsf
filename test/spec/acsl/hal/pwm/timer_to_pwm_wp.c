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

typedef struct hal_pwm_timer_observation_t {
    vsf_err_t stop_result;
    vsf_err_t period_result;
    vsf_err_t config_result;
    vsf_err_t start_result;
    unsigned int stage;
    uint8_t stopped_channel;
    uint32_t ticks;
    uint8_t configured_channel;
    uint32_t pulse;
    uint8_t started_channel;
} hal_pwm_timer_observation_t;

extern hal_pwm_timer_observation_t hal_pwm_timer_observation;

/*@
  requires hal_pwm_timer_observation.stage == 0;
  requires channel < 32;
  assigns hal_pwm_timer_observation.stage, hal_pwm_timer_observation.stopped_channel;
  ensures \result == \old(hal_pwm_timer_observation.stop_result);
  ensures hal_pwm_timer_observation.stage == 1;
  ensures hal_pwm_timer_observation.stopped_channel == channel;
*/
extern vsf_err_t (vsf_timer_channel_stop)(vsf_timer_t *timer_ptr, uint8_t channel);

/*@
  requires hal_pwm_timer_observation.stage == 1;
  requires hal_pwm_timer_observation.stop_result == VSF_ERR_NONE;
  assigns hal_pwm_timer_observation.stage, hal_pwm_timer_observation.ticks;
  ensures \result == \old(hal_pwm_timer_observation.period_result);
  ensures hal_pwm_timer_observation.stage == 2;
  ensures hal_pwm_timer_observation.ticks == period;
*/
extern vsf_err_t (vsf_timer_set_period)(vsf_timer_t *timer_ptr, uint32_t period);

/*@
  requires \valid_read(channel_cfg_ptr);
  requires \separated(channel_cfg_ptr, &hal_pwm_timer_observation);
  requires channel_cfg_ptr->mode == 1;
  requires hal_pwm_timer_observation.stage == 1 ||
           (hal_pwm_timer_observation.stage == 2 &&
            hal_pwm_timer_observation.period_result == VSF_ERR_NONE);
  requires hal_pwm_timer_observation.stop_result == VSF_ERR_NONE;
  requires channel == hal_pwm_timer_observation.stopped_channel;
  assigns hal_pwm_timer_observation.stage, hal_pwm_timer_observation.configured_channel,
          hal_pwm_timer_observation.pulse;
  ensures \result == \old(hal_pwm_timer_observation.config_result);
  ensures hal_pwm_timer_observation.stage == 3;
  ensures hal_pwm_timer_observation.configured_channel == channel;
  ensures hal_pwm_timer_observation.pulse == \old(channel_cfg_ptr->pulse);
*/
extern vsf_err_t (vsf_timer_channel_config)(vsf_timer_t *timer_ptr, uint8_t channel,
                                            vsf_timer_channel_cfg_t *channel_cfg_ptr);

/*@
  requires hal_pwm_timer_observation.stage == 3;
  requires hal_pwm_timer_observation.config_result == VSF_ERR_NONE;
  requires channel == hal_pwm_timer_observation.configured_channel;
  assigns hal_pwm_timer_observation.stage, hal_pwm_timer_observation.started_channel;
  ensures \result == \old(hal_pwm_timer_observation.start_result);
  ensures hal_pwm_timer_observation.stage == 4;
  ensures hal_pwm_timer_observation.started_channel == channel;
*/
extern vsf_err_t (vsf_timer_channel_start)(vsf_timer_t *timer_ptr, uint8_t channel);

/*@
  predicate pwm_period_conflict{L}(vsf_hw_pwm_t *pwm, integer channel, integer period) =
      pwm->period != 0 && pwm->period != period &&
      (pwm->configured_mask & (uint32_t)~(uint32_t)(1 << channel)) != 0;
*/

/*@
  requires pwm_memory: \valid(hw_pwm_ptr);
  requires timer_reference: \valid(hw_pwm_ptr->timer);
  requires independent_observation: \separated(hw_pwm_ptr, &hal_pwm_timer_observation);
  requires new_observation: hal_pwm_timer_observation.stage == 0;
  requires channel_range: channel < 32;
  requires pulse_range: pulse <= period;

  behavior conflict:
    assumes pwm_period_conflict(hw_pwm_ptr, channel, period);
    assigns \nothing;
    ensures rejected: \result == VSF_ERR_NOT_SUPPORT;

  behavior admitted:
    assumes !pwm_period_conflict(hw_pwm_ptr, channel, period);
    assigns hw_pwm_ptr->period, hw_pwm_ptr->configured_mask,
            hal_pwm_timer_observation.stage, hal_pwm_timer_observation.stopped_channel,
            hal_pwm_timer_observation.ticks, hal_pwm_timer_observation.configured_channel,
            hal_pwm_timer_observation.pulse, hal_pwm_timer_observation.started_channel;
    ensures stopped: hal_pwm_timer_observation.stopped_channel == channel;
    ensures stop_failed: \old(hal_pwm_timer_observation.stop_result) != VSF_ERR_NONE ==>
        \result == \old(hal_pwm_timer_observation.stop_result) &&
        hal_pwm_timer_observation.stage == 1;
    ensures period_failed:
        \old(hal_pwm_timer_observation.stop_result) == VSF_ERR_NONE &&
        \old(hw_pwm_ptr->period) != period &&
        \old(hal_pwm_timer_observation.period_result) != VSF_ERR_NONE ==>
        \result == \old(hal_pwm_timer_observation.period_result) &&
        hal_pwm_timer_observation.stage == 2;
    ensures period_cached: hw_pwm_ptr->period ==
        (\old(hal_pwm_timer_observation.stop_result) == VSF_ERR_NONE &&
         \old(hal_pwm_timer_observation.period_result) == VSF_ERR_NONE
            ? period : \old(hw_pwm_ptr->period));
    ensures period_forwarded:
        \old(hal_pwm_timer_observation.stop_result) == VSF_ERR_NONE &&
        \old(hw_pwm_ptr->period) != period ==>
        hal_pwm_timer_observation.ticks == period;
    ensures no_redundant_period_write:
        \old(hw_pwm_ptr->period) == period ==>
        hal_pwm_timer_observation.ticks == \old(hal_pwm_timer_observation.ticks);
    ensures mask_update: hw_pwm_ptr->configured_mask ==
        (hal_pwm_timer_observation.stage >= 3 &&
         \old(hal_pwm_timer_observation.config_result) == VSF_ERR_NONE
            ? (\old(hw_pwm_ptr->configured_mask) | (uint32_t)(1 << channel))
            : \old(hw_pwm_ptr->configured_mask));
    ensures configured:
        \old(hal_pwm_timer_observation.stop_result) == VSF_ERR_NONE &&
        (\old(hw_pwm_ptr->period) == period ||
         \old(hal_pwm_timer_observation.period_result) == VSF_ERR_NONE) ==>
        hal_pwm_timer_observation.configured_channel == channel &&
        hal_pwm_timer_observation.pulse == pulse &&
        ((\old(hal_pwm_timer_observation.config_result) != VSF_ERR_NONE ||
          !\old(hw_pwm_ptr->enabled))
            ? (hal_pwm_timer_observation.stage == 3 &&
               \result == \old(hal_pwm_timer_observation.config_result))
            : (hal_pwm_timer_observation.stage == 4 &&
               hal_pwm_timer_observation.started_channel == channel &&
               \result == \old(hal_pwm_timer_observation.start_result)));

  complete behaviors;
  disjoint behaviors;
*/
vsf_err_t vsf_hw_pwm_set(vsf_hw_pwm_t *hw_pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse);

#include "hal/driver/common/pwm/timer_to_pwm.inc"
