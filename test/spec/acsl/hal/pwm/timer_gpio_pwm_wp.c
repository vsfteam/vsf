/* @acsl-json {"unit": "analog_pwm_timer_gpio", "description": "Timer+GPIO single/multi PWM WP/RTE + duty/lifecycle/multi-channel mutants", "mode": "wp", "cpp_args": ["-DVSF_HAL_USE_TIMER_GPIO_PWM=ENABLED", "-Isource/hal/driver/vsf/pwm/timer_gpio", "-Itest/spec/acsl/hal/pwm"], "wp_args": ["-acsl-import", "test/spec/acsl/hal/pwm/timer_gpio_pwm.acsl", "-wp-rte", "-wp-no-volatile", "-wp-model", "Typed+cast"], "functions": ["__vsf_timer_gpio_single_pwm_update", "__vsf_timer_gpio_single_pwm_isrhandler", "vsf_timer_gpio_single_pwm_init", "vsf_timer_gpio_single_pwm_enable", "vsf_timer_gpio_single_pwm_disable", "vsf_timer_gpio_single_pwm_fini", "vsf_timer_gpio_single_pwm_set", "vsf_timer_gpio_single_pwm_get_freq", "__vsf_timer_gpio_multi_pwm_isrhandler", "vsf_timer_gpio_multi_pwm_init", "vsf_timer_gpio_multi_pwm_enable", "vsf_timer_gpio_multi_pwm_disable", "vsf_timer_gpio_multi_pwm_fini", "vsf_timer_gpio_multi_pwm_set", "vsf_timer_gpio_multi_pwm_get_freq"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "single_zero_pulse_arms_timer", "file": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "old": "if ((0 == pwm_ptr->pulse_shadow) || (pwm_ptr->pulse_shadow >= pwm_ptr->period_shadow)) {", "new": "if (pwm_ptr->pulse_shadow >= pwm_ptr->period_shadow) {"}, {"name": "single_disable_omit_timer_disable", "file": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "old": "    if (pwm_ptr->enabled) {\n        pwm_ptr->enabled = false;\n        pwm_ptr->timer_started = false;\n        pwm_ptr->update_egde = false;\n        vsf_timer_disable(pwm_ptr->timer);\n    }", "new": "    if (pwm_ptr->enabled) {\n        pwm_ptr->enabled = false;\n    }"}, {"name": "multi_drop_pulse_store", "file": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "old": "    pwm_ptr->period = period;\n    pwm_ptr->channels[channel].pulse = pulse;", "new": "    pwm_ptr->period = period;"}]} */
#define VSF_HAL_USE_TIMER_GPIO_PWM    ENABLED
#define VSF_PWM_CFG_FUNCTION_RENAME   DISABLED
#define VSF_TIMER_CFG_FUNCTION_RENAME DISABLED
#define VSF_GPIO_CFG_FUNCTION_RENAME  DISABLED
#define __VSF_HAL_TIMER_GPIO_PWM_CLASS_IMPLEMENT

#include "hal/driver/driver.h"
#include "hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.h"

/*@ ghost extern vsf_timer_t * const vsf_acsl_tg_timer_expected; */
/*@ ghost extern vsf_gpio_t * const vsf_acsl_tg_gpio_expected; */
/*@ ghost extern const vsf_err_t vsf_acsl_tg_timer_init_result; */
/*@ ghost extern _Bool vsf_acsl_tg_timer_enabled; */
/*@ ghost extern _Bool vsf_acsl_tg_timer_fini_called; */
/*@ ghost extern uint32_t vsf_acsl_tg_timer_period; */
/*@ ghost extern vsf_timer_irq_mask_t vsf_acsl_tg_timer_irq_mask; */
/*@ ghost extern _Bool vsf_acsl_tg_gpio_called; */
/*@ ghost extern uint_fast8_t vsf_acsl_tg_gpio_level; */
/*@ ghost extern vsf_gpio_pin_mask_t vsf_acsl_tg_gpio_mask; */
/*@ ghost extern vsf_gpio_pin_mask_t vsf_acsl_tg_gpio_value; */

/*@
    requires timer_ptr == vsf_acsl_tg_timer_expected;
    requires \valid_read(cfg_ptr);
    assigns \nothing;
    ensures \result == \old(vsf_acsl_tg_timer_init_result);
*/
extern vsf_err_t (vsf_timer_init)(vsf_timer_t *timer_ptr, vsf_timer_cfg_t *cfg_ptr);

/*@
    requires timer_ptr == vsf_acsl_tg_timer_expected;
    assigns vsf_acsl_tg_timer_fini_called;
    ensures vsf_acsl_tg_timer_fini_called == 1;
*/
extern void (vsf_timer_fini)(vsf_timer_t *timer_ptr);

/*@
    requires timer_ptr == vsf_acsl_tg_timer_expected;
    assigns vsf_acsl_tg_timer_enabled;
    ensures vsf_acsl_tg_timer_enabled == 1;
    ensures \result == fsm_rt_cpl;
*/
extern fsm_rt_t (vsf_timer_enable)(vsf_timer_t *timer_ptr);

/*@
    requires timer_ptr == vsf_acsl_tg_timer_expected;
    assigns vsf_acsl_tg_timer_enabled;
    ensures vsf_acsl_tg_timer_enabled == 0;
    ensures \result == fsm_rt_cpl;
*/
extern fsm_rt_t (vsf_timer_disable)(vsf_timer_t *timer_ptr);

/*@
    requires timer_ptr == vsf_acsl_tg_timer_expected;
    assigns vsf_acsl_tg_timer_irq_mask;
    ensures vsf_acsl_tg_timer_irq_mask == (\old(vsf_acsl_tg_timer_irq_mask) | irq_mask);
*/
extern void (vsf_timer_irq_enable)(vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask);

/*@
    requires timer_ptr == vsf_acsl_tg_timer_expected;
    assigns vsf_acsl_tg_timer_period;
    ensures vsf_acsl_tg_timer_period == period;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t (vsf_timer_set_period)(vsf_timer_t *timer_ptr, uint32_t period);

/*@
    requires gpio_ptr == vsf_acsl_tg_gpio_expected;
    assigns vsf_acsl_tg_gpio_mask, vsf_acsl_tg_gpio_value;
    ensures vsf_acsl_tg_gpio_mask == pin_mask;
    ensures vsf_acsl_tg_gpio_value == value;
*/
extern void (vsf_gpio_write)(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value);

/*@
    assigns vsf_acsl_tg_gpio_called, vsf_acsl_tg_gpio_level;
    ensures vsf_acsl_tg_gpio_called == 1;
    ensures vsf_acsl_tg_gpio_level == value;
*/
extern void tg_gpio_control(uint_fast8_t value);

#include "hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c"
