#define VSF_PWM_CFG_FUNCTION_RENAME DISABLED
#define VSF_REMAPPED_PWM_CFG_FUNCTION_RENAME DISABLED
#define __VSF_REMAPPED_PWM_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"
#include "hal/utilities/remap/pwm/vsf_remapped_pwm.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_pwm_t * vsf_remapped_pwm_init_expected_pwm;
extern vsf_pwm_cfg_t * vsf_remapped_pwm_init_expected_cfg;
extern unsigned char vsf_remapped_pwm_init_observed;
extern vsf_err_t vsf_remapped_pwm_init_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_init_expected_pwm;
    requires forwarded_cfg: cfg == vsf_remapped_pwm_init_expected_cfg;
    requires vsf_remapped_pwm_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_init_observed;
    ensures called_once: vsf_remapped_pwm_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_init_backend_result);
*/
extern vsf_err_t (vsf_pwm_init)(vsf_pwm_t * pwm, vsf_pwm_cfg_t * cfg);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_init_expected_pwm;
    requires forwarded_cfg: cfg == vsf_remapped_pwm_init_expected_cfg;
    requires vsf_remapped_pwm_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_init_observed;
    ensures called_once: vsf_remapped_pwm_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_init_backend_result);
*/
vsf_err_t vsf_remapped_pwm_init(vsf_remapped_pwm_t * pwm, vsf_pwm_cfg_t * cfg);

extern vsf_pwm_t * vsf_remapped_pwm_fini_expected_pwm;
extern unsigned char vsf_remapped_pwm_fini_observed;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_fini_expected_pwm;
    requires vsf_remapped_pwm_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_fini_observed;
    ensures called_once: vsf_remapped_pwm_fini_observed == 1;
*/
extern void (vsf_pwm_fini)(vsf_pwm_t * pwm);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_fini_expected_pwm;
    requires vsf_remapped_pwm_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_fini_observed;
    ensures called_once: vsf_remapped_pwm_fini_observed == 1;
*/
void vsf_remapped_pwm_fini(vsf_remapped_pwm_t * pwm);

extern vsf_pwm_t * vsf_remapped_pwm_get_configuration_expected_pwm;
extern vsf_pwm_cfg_t * vsf_remapped_pwm_get_configuration_expected_cfg;
extern unsigned char vsf_remapped_pwm_get_configuration_observed;
extern vsf_err_t vsf_remapped_pwm_get_configuration_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_get_configuration_expected_pwm;
    requires forwarded_cfg: cfg == vsf_remapped_pwm_get_configuration_expected_cfg;
    requires vsf_remapped_pwm_get_configuration_observed == 0;
    requires \valid(cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_get_configuration_observed, *cfg;
    ensures called_once: vsf_remapped_pwm_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_pwm_get_configuration)(vsf_pwm_t * pwm, vsf_pwm_cfg_t * cfg);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_get_configuration_expected_pwm;
    requires forwarded_cfg: cfg == vsf_remapped_pwm_get_configuration_expected_cfg;
    requires vsf_remapped_pwm_get_configuration_observed == 0;
    requires \valid(cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_get_configuration_observed, *cfg;
    ensures called_once: vsf_remapped_pwm_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_pwm_get_configuration(vsf_remapped_pwm_t * pwm, vsf_pwm_cfg_t * cfg);

extern vsf_pwm_t * vsf_remapped_pwm_enable_expected_pwm;
extern unsigned char vsf_remapped_pwm_enable_observed;
extern fsm_rt_t vsf_remapped_pwm_enable_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_enable_expected_pwm;
    requires vsf_remapped_pwm_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_enable_observed;
    ensures called_once: vsf_remapped_pwm_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_enable_backend_result);
*/
extern fsm_rt_t (vsf_pwm_enable)(vsf_pwm_t * pwm);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_enable_expected_pwm;
    requires vsf_remapped_pwm_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_enable_observed;
    ensures called_once: vsf_remapped_pwm_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_enable_backend_result);
*/
fsm_rt_t vsf_remapped_pwm_enable(vsf_remapped_pwm_t * pwm);

extern vsf_pwm_t * vsf_remapped_pwm_disable_expected_pwm;
extern unsigned char vsf_remapped_pwm_disable_observed;
extern fsm_rt_t vsf_remapped_pwm_disable_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_disable_expected_pwm;
    requires vsf_remapped_pwm_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_disable_observed;
    ensures called_once: vsf_remapped_pwm_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_disable_backend_result);
*/
extern fsm_rt_t (vsf_pwm_disable)(vsf_pwm_t * pwm);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_disable_expected_pwm;
    requires vsf_remapped_pwm_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_disable_observed;
    ensures called_once: vsf_remapped_pwm_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_disable_backend_result);
*/
fsm_rt_t vsf_remapped_pwm_disable(vsf_remapped_pwm_t * pwm);

extern vsf_pwm_t * vsf_remapped_pwm_capability_expected_pwm;
extern unsigned char vsf_remapped_pwm_capability_observed;
extern vsf_pwm_capability_t vsf_remapped_pwm_capability_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_capability_expected_pwm;
    requires vsf_remapped_pwm_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_capability_observed;
    ensures called_once: vsf_remapped_pwm_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_capability_backend_result);
*/
extern vsf_pwm_capability_t (vsf_pwm_capability)(vsf_pwm_t * pwm);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_capability_expected_pwm;
    requires vsf_remapped_pwm_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_capability_observed;
    ensures called_once: vsf_remapped_pwm_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_capability_backend_result);
*/
vsf_pwm_capability_t vsf_remapped_pwm_capability(vsf_remapped_pwm_t * pwm);

extern vsf_pwm_t * vsf_remapped_pwm_set_expected_pwm;
extern uint8_t vsf_remapped_pwm_set_expected_channel;
extern uint32_t vsf_remapped_pwm_set_expected_period;
extern uint32_t vsf_remapped_pwm_set_expected_pulse;
extern unsigned char vsf_remapped_pwm_set_observed;
extern vsf_err_t vsf_remapped_pwm_set_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_set_expected_pwm;
    requires forwarded_channel: channel == vsf_remapped_pwm_set_expected_channel;
    requires forwarded_period: period == vsf_remapped_pwm_set_expected_period;
    requires forwarded_pulse: pulse == vsf_remapped_pwm_set_expected_pulse;
    requires vsf_remapped_pwm_set_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_set_observed;
    ensures called_once: vsf_remapped_pwm_set_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_set_backend_result);
*/
extern vsf_err_t (vsf_pwm_set)(vsf_pwm_t * pwm, uint8_t channel, uint32_t period, uint32_t pulse);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_set_expected_pwm;
    requires forwarded_channel: channel == vsf_remapped_pwm_set_expected_channel;
    requires forwarded_period: period == vsf_remapped_pwm_set_expected_period;
    requires forwarded_pulse: pulse == vsf_remapped_pwm_set_expected_pulse;
    requires vsf_remapped_pwm_set_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_set_observed;
    ensures called_once: vsf_remapped_pwm_set_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_set_backend_result);
*/
vsf_err_t vsf_remapped_pwm_set(vsf_remapped_pwm_t * pwm, uint8_t channel, uint32_t period, uint32_t pulse);

extern vsf_pwm_t * vsf_remapped_pwm_set_ms_expected_pwm;
extern uint8_t vsf_remapped_pwm_set_ms_expected_channel;
extern uint32_t vsf_remapped_pwm_set_ms_expected_period;
extern uint32_t vsf_remapped_pwm_set_ms_expected_pulse;
extern unsigned char vsf_remapped_pwm_set_ms_observed;
extern vsf_err_t vsf_remapped_pwm_set_ms_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_set_ms_expected_pwm;
    requires forwarded_channel: channel == vsf_remapped_pwm_set_ms_expected_channel;
    requires forwarded_period: period == vsf_remapped_pwm_set_ms_expected_period;
    requires forwarded_pulse: pulse == vsf_remapped_pwm_set_ms_expected_pulse;
    requires vsf_remapped_pwm_set_ms_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_set_ms_observed;
    ensures called_once: vsf_remapped_pwm_set_ms_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_set_ms_backend_result);
*/
extern vsf_err_t (vsf_pwm_set_ms)(vsf_pwm_t * pwm, uint8_t channel, uint32_t period, uint32_t pulse);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_set_ms_expected_pwm;
    requires forwarded_channel: channel == vsf_remapped_pwm_set_ms_expected_channel;
    requires forwarded_period: period == vsf_remapped_pwm_set_ms_expected_period;
    requires forwarded_pulse: pulse == vsf_remapped_pwm_set_ms_expected_pulse;
    requires vsf_remapped_pwm_set_ms_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_set_ms_observed;
    ensures called_once: vsf_remapped_pwm_set_ms_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_set_ms_backend_result);
*/
vsf_err_t vsf_remapped_pwm_set_ms(vsf_remapped_pwm_t * pwm, uint8_t channel, uint32_t period, uint32_t pulse);

extern vsf_pwm_t * vsf_remapped_pwm_set_us_expected_pwm;
extern uint8_t vsf_remapped_pwm_set_us_expected_channel;
extern uint32_t vsf_remapped_pwm_set_us_expected_period;
extern uint32_t vsf_remapped_pwm_set_us_expected_pulse;
extern unsigned char vsf_remapped_pwm_set_us_observed;
extern vsf_err_t vsf_remapped_pwm_set_us_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_set_us_expected_pwm;
    requires forwarded_channel: channel == vsf_remapped_pwm_set_us_expected_channel;
    requires forwarded_period: period == vsf_remapped_pwm_set_us_expected_period;
    requires forwarded_pulse: pulse == vsf_remapped_pwm_set_us_expected_pulse;
    requires vsf_remapped_pwm_set_us_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_set_us_observed;
    ensures called_once: vsf_remapped_pwm_set_us_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_set_us_backend_result);
*/
extern vsf_err_t (vsf_pwm_set_us)(vsf_pwm_t * pwm, uint8_t channel, uint32_t period, uint32_t pulse);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_set_us_expected_pwm;
    requires forwarded_channel: channel == vsf_remapped_pwm_set_us_expected_channel;
    requires forwarded_period: period == vsf_remapped_pwm_set_us_expected_period;
    requires forwarded_pulse: pulse == vsf_remapped_pwm_set_us_expected_pulse;
    requires vsf_remapped_pwm_set_us_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_set_us_observed;
    ensures called_once: vsf_remapped_pwm_set_us_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_set_us_backend_result);
*/
vsf_err_t vsf_remapped_pwm_set_us(vsf_remapped_pwm_t * pwm, uint8_t channel, uint32_t period, uint32_t pulse);

extern vsf_pwm_t * vsf_remapped_pwm_set_ns_expected_pwm;
extern uint8_t vsf_remapped_pwm_set_ns_expected_channel;
extern uint32_t vsf_remapped_pwm_set_ns_expected_period;
extern uint32_t vsf_remapped_pwm_set_ns_expected_pulse;
extern unsigned char vsf_remapped_pwm_set_ns_observed;
extern vsf_err_t vsf_remapped_pwm_set_ns_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_set_ns_expected_pwm;
    requires forwarded_channel: channel == vsf_remapped_pwm_set_ns_expected_channel;
    requires forwarded_period: period == vsf_remapped_pwm_set_ns_expected_period;
    requires forwarded_pulse: pulse == vsf_remapped_pwm_set_ns_expected_pulse;
    requires vsf_remapped_pwm_set_ns_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_set_ns_observed;
    ensures called_once: vsf_remapped_pwm_set_ns_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_set_ns_backend_result);
*/
extern vsf_err_t (vsf_pwm_set_ns)(vsf_pwm_t * pwm, uint8_t channel, uint32_t period, uint32_t pulse);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_set_ns_expected_pwm;
    requires forwarded_channel: channel == vsf_remapped_pwm_set_ns_expected_channel;
    requires forwarded_period: period == vsf_remapped_pwm_set_ns_expected_period;
    requires forwarded_pulse: pulse == vsf_remapped_pwm_set_ns_expected_pulse;
    requires vsf_remapped_pwm_set_ns_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_set_ns_observed;
    ensures called_once: vsf_remapped_pwm_set_ns_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_set_ns_backend_result);
*/
vsf_err_t vsf_remapped_pwm_set_ns(vsf_remapped_pwm_t * pwm, uint8_t channel, uint32_t period, uint32_t pulse);

extern vsf_pwm_t * vsf_remapped_pwm_get_freq_expected_pwm;
extern unsigned char vsf_remapped_pwm_get_freq_observed;
extern uint32_t vsf_remapped_pwm_get_freq_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_get_freq_expected_pwm;
    requires vsf_remapped_pwm_get_freq_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_get_freq_observed;
    ensures called_once: vsf_remapped_pwm_get_freq_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_get_freq_backend_result);
*/
extern uint32_t (vsf_pwm_get_freq)(vsf_pwm_t * pwm);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_get_freq_expected_pwm;
    requires vsf_remapped_pwm_get_freq_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_get_freq_observed;
    ensures called_once: vsf_remapped_pwm_get_freq_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_get_freq_backend_result);
*/
uint32_t vsf_remapped_pwm_get_freq(vsf_remapped_pwm_t * pwm);

extern vsf_pwm_t * vsf_remapped_pwm_ctrl_expected_pwm;
extern vsf_pwm_ctrl_t vsf_remapped_pwm_ctrl_expected_ctrl;
extern void * vsf_remapped_pwm_ctrl_expected_param;
extern unsigned char vsf_remapped_pwm_ctrl_observed;
extern vsf_err_t vsf_remapped_pwm_ctrl_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_ctrl_expected_pwm;
    requires forwarded_ctrl: ctrl == vsf_remapped_pwm_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_pwm_ctrl_expected_param;
    requires vsf_remapped_pwm_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_ctrl_observed;
    ensures called_once: vsf_remapped_pwm_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_ctrl_backend_result);
*/
extern vsf_err_t (vsf_pwm_ctrl)(vsf_pwm_t * pwm, vsf_pwm_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_ctrl_expected_pwm;
    requires forwarded_ctrl: ctrl == vsf_remapped_pwm_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_pwm_ctrl_expected_param;
    requires vsf_remapped_pwm_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_ctrl_observed;
    ensures called_once: vsf_remapped_pwm_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_ctrl_backend_result);
*/
vsf_err_t vsf_remapped_pwm_ctrl(vsf_remapped_pwm_t * pwm, vsf_pwm_ctrl_t ctrl, void * param);

extern vsf_pwm_t * vsf_remapped_pwm_irq_enable_expected_pwm;
extern vsf_pwm_irq_mask_t vsf_remapped_pwm_irq_enable_expected_irq_mask;
extern unsigned char vsf_remapped_pwm_irq_enable_observed;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_irq_enable_expected_pwm;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_pwm_irq_enable_expected_irq_mask;
    requires vsf_remapped_pwm_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_irq_enable_observed;
    ensures called_once: vsf_remapped_pwm_irq_enable_observed == 1;
*/
extern void (vsf_pwm_irq_enable)(vsf_pwm_t * pwm, vsf_pwm_irq_mask_t irq_mask);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_irq_enable_expected_pwm;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_pwm_irq_enable_expected_irq_mask;
    requires vsf_remapped_pwm_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_irq_enable_observed;
    ensures called_once: vsf_remapped_pwm_irq_enable_observed == 1;
*/
void vsf_remapped_pwm_irq_enable(vsf_remapped_pwm_t * pwm, vsf_pwm_irq_mask_t irq_mask);

extern vsf_pwm_t * vsf_remapped_pwm_irq_disable_expected_pwm;
extern vsf_pwm_irq_mask_t vsf_remapped_pwm_irq_disable_expected_irq_mask;
extern unsigned char vsf_remapped_pwm_irq_disable_observed;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_irq_disable_expected_pwm;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_pwm_irq_disable_expected_irq_mask;
    requires vsf_remapped_pwm_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_irq_disable_observed;
    ensures called_once: vsf_remapped_pwm_irq_disable_observed == 1;
*/
extern void (vsf_pwm_irq_disable)(vsf_pwm_t * pwm, vsf_pwm_irq_mask_t irq_mask);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_irq_disable_expected_pwm;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_pwm_irq_disable_expected_irq_mask;
    requires vsf_remapped_pwm_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_irq_disable_observed;
    ensures called_once: vsf_remapped_pwm_irq_disable_observed == 1;
*/
void vsf_remapped_pwm_irq_disable(vsf_remapped_pwm_t * pwm, vsf_pwm_irq_mask_t irq_mask);

extern vsf_pwm_t * vsf_remapped_pwm_irq_clear_expected_pwm;
extern vsf_pwm_irq_mask_t vsf_remapped_pwm_irq_clear_expected_irq_mask;
extern unsigned char vsf_remapped_pwm_irq_clear_observed;
extern vsf_pwm_irq_mask_t vsf_remapped_pwm_irq_clear_backend_result;
/*@
    requires forwarded_pwm: pwm == vsf_remapped_pwm_irq_clear_expected_pwm;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_pwm_irq_clear_expected_irq_mask;
    requires vsf_remapped_pwm_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_irq_clear_observed;
    ensures called_once: vsf_remapped_pwm_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_irq_clear_backend_result);
*/
extern vsf_pwm_irq_mask_t (vsf_pwm_irq_clear)(vsf_pwm_t * pwm, vsf_pwm_irq_mask_t irq_mask);

/*@
    requires \valid_read(pwm);
    requires \valid_read(pwm->target);
    requires pwm->target == vsf_remapped_pwm_irq_clear_expected_pwm;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_pwm_irq_clear_expected_irq_mask;
    requires vsf_remapped_pwm_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_pwm_irq_clear_observed;
    ensures called_once: vsf_remapped_pwm_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_pwm_irq_clear_backend_result);
*/
vsf_pwm_irq_mask_t vsf_remapped_pwm_irq_clear(vsf_remapped_pwm_t * pwm, vsf_pwm_irq_mask_t irq_mask);

#include "hal/utilities/remap/pwm/vsf_remapped_pwm.c"
