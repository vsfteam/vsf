#define VSF_PWM_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_pwm_t * vsf_pwm_init_expected_pwm_ptr;
extern vsf_pwm_cfg_t * vsf_pwm_init_expected_cfg_ptr;
extern unsigned char vsf_pwm_init_observed;
extern vsf_err_t vsf_pwm_init_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_init_expected_pwm_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_pwm_init_expected_cfg_ptr;
    requires vsf_pwm_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_init_observed;
    ensures called_once: vsf_pwm_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_init_backend_result);
*/
extern vsf_err_t vsf_pwm_init_proof_target(vsf_pwm_t * pwm_ptr, vsf_pwm_cfg_t * cfg_ptr);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->init == &vsf_pwm_init_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_init_expected_pwm_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_pwm_init_expected_cfg_ptr;
    requires vsf_pwm_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_init_observed;
    ensures called_once: vsf_pwm_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_init_backend_result);
*/
vsf_err_t vsf_pwm_init(vsf_pwm_t * pwm_ptr, vsf_pwm_cfg_t * cfg_ptr);

extern vsf_pwm_t * vsf_pwm_fini_expected_pwm_ptr;
extern unsigned char vsf_pwm_fini_observed;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_fini_expected_pwm_ptr;
    requires vsf_pwm_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_fini_observed;
    ensures called_once: vsf_pwm_fini_observed == 1;
*/
extern void vsf_pwm_fini_proof_target(vsf_pwm_t * pwm_ptr);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->fini == &vsf_pwm_fini_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_fini_expected_pwm_ptr;
    requires vsf_pwm_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_fini_observed;
    ensures called_once: vsf_pwm_fini_observed == 1;
*/
void vsf_pwm_fini(vsf_pwm_t * pwm_ptr);

extern vsf_pwm_t * vsf_pwm_enable_expected_pwm_ptr;
extern unsigned char vsf_pwm_enable_observed;
extern fsm_rt_t vsf_pwm_enable_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_enable_expected_pwm_ptr;
    requires vsf_pwm_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_enable_observed;
    ensures called_once: vsf_pwm_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_enable_backend_result);
*/
extern fsm_rt_t vsf_pwm_enable_proof_target(vsf_pwm_t * pwm_ptr);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->enable == &vsf_pwm_enable_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_enable_expected_pwm_ptr;
    requires vsf_pwm_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_enable_observed;
    ensures called_once: vsf_pwm_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_enable_backend_result);
*/
fsm_rt_t vsf_pwm_enable(vsf_pwm_t * pwm_ptr);

extern vsf_pwm_t * vsf_pwm_disable_expected_pwm_ptr;
extern unsigned char vsf_pwm_disable_observed;
extern fsm_rt_t vsf_pwm_disable_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_disable_expected_pwm_ptr;
    requires vsf_pwm_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_disable_observed;
    ensures called_once: vsf_pwm_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_disable_backend_result);
*/
extern fsm_rt_t vsf_pwm_disable_proof_target(vsf_pwm_t * pwm_ptr);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->disable == &vsf_pwm_disable_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_disable_expected_pwm_ptr;
    requires vsf_pwm_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_disable_observed;
    ensures called_once: vsf_pwm_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_disable_backend_result);
*/
fsm_rt_t vsf_pwm_disable(vsf_pwm_t * pwm_ptr);

extern vsf_pwm_t * vsf_pwm_capability_expected_pwm_ptr;
extern unsigned char vsf_pwm_capability_observed;
extern vsf_pwm_capability_t vsf_pwm_capability_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_capability_expected_pwm_ptr;
    requires vsf_pwm_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_capability_observed;
    ensures called_once: vsf_pwm_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_capability_backend_result);
*/
extern vsf_pwm_capability_t vsf_pwm_capability_proof_target(vsf_pwm_t * pwm_ptr);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->capability == &vsf_pwm_capability_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_capability_expected_pwm_ptr;
    requires vsf_pwm_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_capability_observed;
    ensures called_once: vsf_pwm_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_capability_backend_result);
*/
vsf_pwm_capability_t vsf_pwm_capability(vsf_pwm_t * pwm_ptr);

extern vsf_pwm_t * vsf_pwm_set_expected_pwm_ptr;
extern uint8_t vsf_pwm_set_expected_channel;
extern uint32_t vsf_pwm_set_expected_period;
extern uint32_t vsf_pwm_set_expected_pulse;
extern unsigned char vsf_pwm_set_observed;
extern vsf_err_t vsf_pwm_set_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_set_expected_pwm_ptr;
    requires forwarded_channel: channel == vsf_pwm_set_expected_channel;
    requires forwarded_period: period == vsf_pwm_set_expected_period;
    requires forwarded_pulse: pulse == vsf_pwm_set_expected_pulse;
    requires vsf_pwm_set_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_set_observed;
    ensures called_once: vsf_pwm_set_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_set_backend_result);
*/
extern vsf_err_t vsf_pwm_set_proof_target(vsf_pwm_t * pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->set == &vsf_pwm_set_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_set_expected_pwm_ptr;
    requires forwarded_channel: channel == vsf_pwm_set_expected_channel;
    requires forwarded_period: period == vsf_pwm_set_expected_period;
    requires forwarded_pulse: pulse == vsf_pwm_set_expected_pulse;
    requires vsf_pwm_set_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_set_observed;
    ensures called_once: vsf_pwm_set_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_set_backend_result);
*/
vsf_err_t vsf_pwm_set(vsf_pwm_t * pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse);

extern vsf_pwm_t * vsf_pwm_get_freq_expected_pwm_ptr;
extern unsigned char vsf_pwm_get_freq_observed;
extern uint32_t vsf_pwm_get_freq_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_get_freq_expected_pwm_ptr;
    requires vsf_pwm_get_freq_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_get_freq_observed;
    ensures called_once: vsf_pwm_get_freq_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_get_freq_backend_result);
*/
extern uint32_t vsf_pwm_get_freq_proof_target(vsf_pwm_t * pwm_ptr);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->get_freq == &vsf_pwm_get_freq_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_get_freq_expected_pwm_ptr;
    requires vsf_pwm_get_freq_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_get_freq_observed;
    ensures called_once: vsf_pwm_get_freq_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_get_freq_backend_result);
*/
uint32_t vsf_pwm_get_freq(vsf_pwm_t * pwm_ptr);

extern vsf_pwm_t * vsf_pwm_get_configuration_expected_pwm_ptr;
extern vsf_pwm_cfg_t * vsf_pwm_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_pwm_get_configuration_observed;
extern vsf_err_t vsf_pwm_get_configuration_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_get_configuration_expected_pwm_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_pwm_get_configuration_expected_cfg_ptr;
    requires vsf_pwm_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_pwm_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_pwm_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_get_configuration_backend_result);
*/
extern vsf_err_t vsf_pwm_get_configuration_proof_target(vsf_pwm_t * pwm_ptr, vsf_pwm_cfg_t * cfg_ptr);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->get_configuration == &vsf_pwm_get_configuration_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_get_configuration_expected_pwm_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_pwm_get_configuration_expected_cfg_ptr;
    requires vsf_pwm_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_pwm_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_pwm_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_get_configuration_backend_result);
*/
vsf_err_t vsf_pwm_get_configuration(vsf_pwm_t * pwm_ptr, vsf_pwm_cfg_t * cfg_ptr);

extern vsf_pwm_t * vsf_pwm_ctrl_expected_pwm_ptr;
extern vsf_pwm_ctrl_t vsf_pwm_ctrl_expected_ctrl;
extern void * vsf_pwm_ctrl_expected_param;
extern unsigned char vsf_pwm_ctrl_observed;
extern vsf_err_t vsf_pwm_ctrl_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_ctrl_expected_pwm_ptr;
    requires forwarded_ctrl: ctrl == vsf_pwm_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_pwm_ctrl_expected_param;
    requires vsf_pwm_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_ctrl_observed;
    ensures called_once: vsf_pwm_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_ctrl_backend_result);
*/
extern vsf_err_t vsf_pwm_ctrl_proof_target(vsf_pwm_t * pwm_ptr, vsf_pwm_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->ctrl == &vsf_pwm_ctrl_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_ctrl_expected_pwm_ptr;
    requires forwarded_ctrl: ctrl == vsf_pwm_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_pwm_ctrl_expected_param;
    requires vsf_pwm_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_ctrl_observed;
    ensures called_once: vsf_pwm_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_ctrl_backend_result);
*/
vsf_err_t vsf_pwm_ctrl(vsf_pwm_t * pwm_ptr, vsf_pwm_ctrl_t ctrl, void * param);

extern vsf_pwm_t * vsf_pwm_irq_enable_expected_pwm_ptr;
extern vsf_pwm_irq_mask_t vsf_pwm_irq_enable_expected_irq_mask;
extern unsigned char vsf_pwm_irq_enable_observed;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_irq_enable_expected_pwm_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_pwm_irq_enable_expected_irq_mask;
    requires vsf_pwm_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_irq_enable_observed;
    ensures called_once: vsf_pwm_irq_enable_observed == 1;
*/
extern void vsf_pwm_irq_enable_proof_target(vsf_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->irq_enable == &vsf_pwm_irq_enable_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_irq_enable_expected_pwm_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_pwm_irq_enable_expected_irq_mask;
    requires vsf_pwm_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_irq_enable_observed;
    ensures called_once: vsf_pwm_irq_enable_observed == 1;
*/
void vsf_pwm_irq_enable(vsf_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

extern vsf_pwm_t * vsf_pwm_irq_disable_expected_pwm_ptr;
extern vsf_pwm_irq_mask_t vsf_pwm_irq_disable_expected_irq_mask;
extern unsigned char vsf_pwm_irq_disable_observed;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_irq_disable_expected_pwm_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_pwm_irq_disable_expected_irq_mask;
    requires vsf_pwm_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_irq_disable_observed;
    ensures called_once: vsf_pwm_irq_disable_observed == 1;
*/
extern void vsf_pwm_irq_disable_proof_target(vsf_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->irq_disable == &vsf_pwm_irq_disable_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_irq_disable_expected_pwm_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_pwm_irq_disable_expected_irq_mask;
    requires vsf_pwm_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_irq_disable_observed;
    ensures called_once: vsf_pwm_irq_disable_observed == 1;
*/
void vsf_pwm_irq_disable(vsf_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

extern vsf_pwm_t * vsf_pwm_irq_clear_expected_pwm_ptr;
extern vsf_pwm_irq_mask_t vsf_pwm_irq_clear_expected_irq_mask;
extern unsigned char vsf_pwm_irq_clear_observed;
extern vsf_pwm_irq_mask_t vsf_pwm_irq_clear_backend_result;
/*@
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_irq_clear_expected_pwm_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_pwm_irq_clear_expected_irq_mask;
    requires vsf_pwm_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_irq_clear_observed;
    ensures called_once: vsf_pwm_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_irq_clear_backend_result);
*/
extern vsf_pwm_irq_mask_t vsf_pwm_irq_clear_proof_target(vsf_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

/*@
    requires \valid_read(pwm_ptr);
    requires \valid_read(pwm_ptr->op);
    requires pwm_ptr->op->irq_clear == &vsf_pwm_irq_clear_proof_target;
    requires forwarded_pwm_ptr: pwm_ptr == vsf_pwm_irq_clear_expected_pwm_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_pwm_irq_clear_expected_irq_mask;
    requires vsf_pwm_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_pwm_irq_clear_observed;
    ensures called_once: vsf_pwm_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_pwm_irq_clear_backend_result);
*/
vsf_pwm_irq_mask_t vsf_pwm_irq_clear(vsf_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

#include "hal/driver/common/pwm/pwm_common.c"
