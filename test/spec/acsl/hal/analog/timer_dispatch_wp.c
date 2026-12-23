#define VSF_TIMER_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_timer_t * vsf_timer_init_expected_timer_ptr;
extern vsf_timer_cfg_t * vsf_timer_init_expected_cfg_ptr;
extern unsigned char vsf_timer_init_observed;
extern vsf_err_t vsf_timer_init_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_init_expected_timer_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_timer_init_expected_cfg_ptr;
    requires vsf_timer_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_init_observed;
    ensures called_once: vsf_timer_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_init_backend_result);
*/
extern vsf_err_t vsf_timer_init_proof_target(vsf_timer_t * timer_ptr, vsf_timer_cfg_t * cfg_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->init == &vsf_timer_init_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_init_expected_timer_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_timer_init_expected_cfg_ptr;
    requires vsf_timer_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_init_observed;
    ensures called_once: vsf_timer_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_init_backend_result);
*/
vsf_err_t vsf_timer_init(vsf_timer_t * timer_ptr, vsf_timer_cfg_t * cfg_ptr);

extern vsf_timer_t * vsf_timer_fini_expected_timer_ptr;
extern unsigned char vsf_timer_fini_observed;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_fini_expected_timer_ptr;
    requires vsf_timer_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_fini_observed;
    ensures called_once: vsf_timer_fini_observed == 1;
*/
extern void vsf_timer_fini_proof_target(vsf_timer_t * timer_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->fini == &vsf_timer_fini_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_fini_expected_timer_ptr;
    requires vsf_timer_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_fini_observed;
    ensures called_once: vsf_timer_fini_observed == 1;
*/
void vsf_timer_fini(vsf_timer_t * timer_ptr);

extern vsf_timer_t * vsf_timer_enable_expected_timer_ptr;
extern unsigned char vsf_timer_enable_observed;
extern fsm_rt_t vsf_timer_enable_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_enable_expected_timer_ptr;
    requires vsf_timer_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_enable_observed;
    ensures called_once: vsf_timer_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_enable_backend_result);
*/
extern fsm_rt_t vsf_timer_enable_proof_target(vsf_timer_t * timer_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->enable == &vsf_timer_enable_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_enable_expected_timer_ptr;
    requires vsf_timer_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_enable_observed;
    ensures called_once: vsf_timer_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_enable_backend_result);
*/
fsm_rt_t vsf_timer_enable(vsf_timer_t * timer_ptr);

extern vsf_timer_t * vsf_timer_disable_expected_timer_ptr;
extern unsigned char vsf_timer_disable_observed;
extern fsm_rt_t vsf_timer_disable_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_disable_expected_timer_ptr;
    requires vsf_timer_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_disable_observed;
    ensures called_once: vsf_timer_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_disable_backend_result);
*/
extern fsm_rt_t vsf_timer_disable_proof_target(vsf_timer_t * timer_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->disable == &vsf_timer_disable_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_disable_expected_timer_ptr;
    requires vsf_timer_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_disable_observed;
    ensures called_once: vsf_timer_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_disable_backend_result);
*/
fsm_rt_t vsf_timer_disable(vsf_timer_t * timer_ptr);

extern vsf_timer_t * vsf_timer_irq_enable_expected_timer_ptr;
extern vsf_timer_irq_mask_t vsf_timer_irq_enable_expected_irq_mask;
extern unsigned char vsf_timer_irq_enable_observed;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_irq_enable_expected_timer_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_timer_irq_enable_expected_irq_mask;
    requires vsf_timer_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_irq_enable_observed;
    ensures called_once: vsf_timer_irq_enable_observed == 1;
*/
extern void vsf_timer_irq_enable_proof_target(vsf_timer_t * timer_ptr, vsf_timer_irq_mask_t irq_mask);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->irq_enable == &vsf_timer_irq_enable_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_irq_enable_expected_timer_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_timer_irq_enable_expected_irq_mask;
    requires vsf_timer_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_irq_enable_observed;
    ensures called_once: vsf_timer_irq_enable_observed == 1;
*/
void vsf_timer_irq_enable(vsf_timer_t * timer_ptr, vsf_timer_irq_mask_t irq_mask);

extern vsf_timer_t * vsf_timer_irq_disable_expected_timer_ptr;
extern vsf_timer_irq_mask_t vsf_timer_irq_disable_expected_irq_mask;
extern unsigned char vsf_timer_irq_disable_observed;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_irq_disable_expected_timer_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_timer_irq_disable_expected_irq_mask;
    requires vsf_timer_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_irq_disable_observed;
    ensures called_once: vsf_timer_irq_disable_observed == 1;
*/
extern void vsf_timer_irq_disable_proof_target(vsf_timer_t * timer_ptr, vsf_timer_irq_mask_t irq_mask);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->irq_disable == &vsf_timer_irq_disable_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_irq_disable_expected_timer_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_timer_irq_disable_expected_irq_mask;
    requires vsf_timer_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_irq_disable_observed;
    ensures called_once: vsf_timer_irq_disable_observed == 1;
*/
void vsf_timer_irq_disable(vsf_timer_t * timer_ptr, vsf_timer_irq_mask_t irq_mask);

extern vsf_timer_t * vsf_timer_irq_clear_expected_timer_ptr;
extern vsf_timer_irq_mask_t vsf_timer_irq_clear_expected_irq_mask;
extern unsigned char vsf_timer_irq_clear_observed;
extern vsf_timer_irq_mask_t vsf_timer_irq_clear_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_irq_clear_expected_timer_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_timer_irq_clear_expected_irq_mask;
    requires vsf_timer_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_irq_clear_observed;
    ensures called_once: vsf_timer_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_irq_clear_backend_result);
*/
extern vsf_timer_irq_mask_t vsf_timer_irq_clear_proof_target(vsf_timer_t * timer_ptr, vsf_timer_irq_mask_t irq_mask);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->irq_clear == &vsf_timer_irq_clear_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_irq_clear_expected_timer_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_timer_irq_clear_expected_irq_mask;
    requires vsf_timer_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_irq_clear_observed;
    ensures called_once: vsf_timer_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_irq_clear_backend_result);
*/
vsf_timer_irq_mask_t vsf_timer_irq_clear(vsf_timer_t * timer_ptr, vsf_timer_irq_mask_t irq_mask);

extern vsf_timer_t * vsf_timer_status_expected_timer_ptr;
extern unsigned char vsf_timer_status_observed;
extern vsf_timer_status_t vsf_timer_status_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_status_expected_timer_ptr;
    requires vsf_timer_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_status_observed;
    ensures called_once: vsf_timer_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_status_backend_result);
*/
extern vsf_timer_status_t vsf_timer_status_proof_target(vsf_timer_t * timer_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->status == &vsf_timer_status_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_status_expected_timer_ptr;
    requires vsf_timer_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_status_observed;
    ensures called_once: vsf_timer_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_status_backend_result);
*/
vsf_timer_status_t vsf_timer_status(vsf_timer_t * timer_ptr);

extern vsf_timer_t * vsf_timer_capability_expected_timer_ptr;
extern unsigned char vsf_timer_capability_observed;
extern vsf_timer_capability_t vsf_timer_capability_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_capability_expected_timer_ptr;
    requires vsf_timer_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_capability_observed;
    ensures called_once: vsf_timer_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_capability_backend_result);
*/
extern vsf_timer_capability_t vsf_timer_capability_proof_target(vsf_timer_t * timer_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->capability == &vsf_timer_capability_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_capability_expected_timer_ptr;
    requires vsf_timer_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_capability_observed;
    ensures called_once: vsf_timer_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_capability_backend_result);
*/
vsf_timer_capability_t vsf_timer_capability(vsf_timer_t * timer_ptr);

extern vsf_timer_t * vsf_timer_set_period_expected_timer_ptr;
extern uint32_t vsf_timer_set_period_expected_period;
extern unsigned char vsf_timer_set_period_observed;
extern vsf_err_t vsf_timer_set_period_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_set_period_expected_timer_ptr;
    requires forwarded_period: period == vsf_timer_set_period_expected_period;
    requires vsf_timer_set_period_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_set_period_observed;
    ensures called_once: vsf_timer_set_period_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_set_period_backend_result);
*/
extern vsf_err_t vsf_timer_set_period_proof_target(vsf_timer_t * timer_ptr, uint32_t period);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->set_period == &vsf_timer_set_period_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_set_period_expected_timer_ptr;
    requires forwarded_period: period == vsf_timer_set_period_expected_period;
    requires vsf_timer_set_period_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_set_period_observed;
    ensures called_once: vsf_timer_set_period_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_set_period_backend_result);
*/
vsf_err_t vsf_timer_set_period(vsf_timer_t * timer_ptr, uint32_t period);

extern vsf_timer_t * vsf_timer_get_counter_expected_timer_ptr;
extern unsigned char vsf_timer_get_counter_observed;
extern uint32_t vsf_timer_get_counter_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_get_counter_expected_timer_ptr;
    requires vsf_timer_get_counter_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_get_counter_observed;
    ensures called_once: vsf_timer_get_counter_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_get_counter_backend_result);
*/
extern uint32_t vsf_timer_get_counter_proof_target(vsf_timer_t * timer_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->get_counter == &vsf_timer_get_counter_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_get_counter_expected_timer_ptr;
    requires vsf_timer_get_counter_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_get_counter_observed;
    ensures called_once: vsf_timer_get_counter_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_get_counter_backend_result);
*/
uint32_t vsf_timer_get_counter(vsf_timer_t * timer_ptr);

extern vsf_timer_t * vsf_timer_set_counter_expected_timer_ptr;
extern uint32_t vsf_timer_set_counter_expected_value;
extern vsf_timer_set_counter_mode_t vsf_timer_set_counter_expected_mode;
extern unsigned char vsf_timer_set_counter_observed;
extern vsf_err_t vsf_timer_set_counter_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_set_counter_expected_timer_ptr;
    requires forwarded_value: value == vsf_timer_set_counter_expected_value;
    requires forwarded_mode: mode == vsf_timer_set_counter_expected_mode;
    requires vsf_timer_set_counter_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_set_counter_observed;
    ensures called_once: vsf_timer_set_counter_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_set_counter_backend_result);
*/
extern vsf_err_t vsf_timer_set_counter_proof_target(vsf_timer_t * timer_ptr, uint32_t value, vsf_timer_set_counter_mode_t mode);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->set_counter == &vsf_timer_set_counter_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_set_counter_expected_timer_ptr;
    requires forwarded_value: value == vsf_timer_set_counter_expected_value;
    requires forwarded_mode: mode == vsf_timer_set_counter_expected_mode;
    requires vsf_timer_set_counter_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_set_counter_observed;
    ensures called_once: vsf_timer_set_counter_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_set_counter_backend_result);
*/
vsf_err_t vsf_timer_set_counter(vsf_timer_t * timer_ptr, uint32_t value, vsf_timer_set_counter_mode_t mode);

extern vsf_timer_t * vsf_timer_ctrl_expected_timer_ptr;
extern vsf_timer_ctrl_t vsf_timer_ctrl_expected_ctrl;
extern void * vsf_timer_ctrl_expected_param;
extern unsigned char vsf_timer_ctrl_observed;
extern vsf_err_t vsf_timer_ctrl_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_ctrl_expected_timer_ptr;
    requires forwarded_ctrl: ctrl == vsf_timer_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_timer_ctrl_expected_param;
    requires vsf_timer_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_ctrl_observed;
    ensures called_once: vsf_timer_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_ctrl_backend_result);
*/
extern vsf_err_t vsf_timer_ctrl_proof_target(vsf_timer_t * timer_ptr, vsf_timer_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->ctrl == &vsf_timer_ctrl_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_ctrl_expected_timer_ptr;
    requires forwarded_ctrl: ctrl == vsf_timer_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_timer_ctrl_expected_param;
    requires vsf_timer_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_ctrl_observed;
    ensures called_once: vsf_timer_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_ctrl_backend_result);
*/
vsf_err_t vsf_timer_ctrl(vsf_timer_t * timer_ptr, vsf_timer_ctrl_t ctrl, void * param);

extern vsf_timer_t * vsf_timer_channel_config_expected_timer_ptr;
extern uint8_t vsf_timer_channel_config_expected_channel;
extern vsf_timer_channel_cfg_t * vsf_timer_channel_config_expected_channel_ptr;
extern unsigned char vsf_timer_channel_config_observed;
extern vsf_err_t vsf_timer_channel_config_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_config_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_config_expected_channel;
    requires forwarded_channel_ptr: channel_ptr == vsf_timer_channel_config_expected_channel_ptr;
    requires vsf_timer_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_config_observed;
    ensures called_once: vsf_timer_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_config_backend_result);
*/
extern vsf_err_t vsf_timer_channel_config_proof_target(vsf_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_cfg_t * channel_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->channel_config == &vsf_timer_channel_config_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_config_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_config_expected_channel;
    requires forwarded_channel_ptr: channel_ptr == vsf_timer_channel_config_expected_channel_ptr;
    requires vsf_timer_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_config_observed;
    ensures called_once: vsf_timer_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_config_backend_result);
*/
vsf_err_t vsf_timer_channel_config(vsf_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_cfg_t * channel_ptr);

extern vsf_timer_t * vsf_timer_channel_start_expected_timer_ptr;
extern uint8_t vsf_timer_channel_start_expected_channel;
extern unsigned char vsf_timer_channel_start_observed;
extern vsf_err_t vsf_timer_channel_start_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_start_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_start_expected_channel;
    requires vsf_timer_channel_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_start_observed;
    ensures called_once: vsf_timer_channel_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_start_backend_result);
*/
extern vsf_err_t vsf_timer_channel_start_proof_target(vsf_timer_t * timer_ptr, uint8_t channel);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->channel_start == &vsf_timer_channel_start_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_start_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_start_expected_channel;
    requires vsf_timer_channel_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_start_observed;
    ensures called_once: vsf_timer_channel_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_start_backend_result);
*/
vsf_err_t vsf_timer_channel_start(vsf_timer_t * timer_ptr, uint8_t channel);

extern vsf_timer_t * vsf_timer_channel_stop_expected_timer_ptr;
extern uint8_t vsf_timer_channel_stop_expected_channel;
extern unsigned char vsf_timer_channel_stop_observed;
extern vsf_err_t vsf_timer_channel_stop_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_stop_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_stop_expected_channel;
    requires vsf_timer_channel_stop_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_stop_observed;
    ensures called_once: vsf_timer_channel_stop_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_stop_backend_result);
*/
extern vsf_err_t vsf_timer_channel_stop_proof_target(vsf_timer_t * timer_ptr, uint8_t channel);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->channel_stop == &vsf_timer_channel_stop_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_stop_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_stop_expected_channel;
    requires vsf_timer_channel_stop_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_stop_observed;
    ensures called_once: vsf_timer_channel_stop_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_stop_backend_result);
*/
vsf_err_t vsf_timer_channel_stop(vsf_timer_t * timer_ptr, uint8_t channel);

extern vsf_timer_t * vsf_timer_channel_request_start_expected_timer_ptr;
extern uint8_t vsf_timer_channel_request_start_expected_channel;
extern vsf_timer_channel_request_t * vsf_timer_channel_request_start_expected_request_ptr;
extern unsigned char vsf_timer_channel_request_start_observed;
extern vsf_err_t vsf_timer_channel_request_start_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_request_start_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_request_start_expected_channel;
    requires forwarded_request_ptr: request_ptr == vsf_timer_channel_request_start_expected_request_ptr;
    requires vsf_timer_channel_request_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_request_start_observed;
    ensures called_once: vsf_timer_channel_request_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_request_start_backend_result);
*/
extern vsf_err_t vsf_timer_channel_request_start_proof_target(vsf_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_request_t * request_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->channel_request_start == &vsf_timer_channel_request_start_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_request_start_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_request_start_expected_channel;
    requires forwarded_request_ptr: request_ptr == vsf_timer_channel_request_start_expected_request_ptr;
    requires vsf_timer_channel_request_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_request_start_observed;
    ensures called_once: vsf_timer_channel_request_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_request_start_backend_result);
*/
vsf_err_t vsf_timer_channel_request_start(vsf_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_request_t * request_ptr);

extern vsf_timer_t * vsf_timer_channel_request_stop_expected_timer_ptr;
extern uint8_t vsf_timer_channel_request_stop_expected_channel;
extern unsigned char vsf_timer_channel_request_stop_observed;
extern vsf_err_t vsf_timer_channel_request_stop_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_request_stop_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_request_stop_expected_channel;
    requires vsf_timer_channel_request_stop_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_request_stop_observed;
    ensures called_once: vsf_timer_channel_request_stop_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_request_stop_backend_result);
*/
extern vsf_err_t vsf_timer_channel_request_stop_proof_target(vsf_timer_t * timer_ptr, uint8_t channel);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->channel_request_stop == &vsf_timer_channel_request_stop_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_request_stop_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_request_stop_expected_channel;
    requires vsf_timer_channel_request_stop_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_request_stop_observed;
    ensures called_once: vsf_timer_channel_request_stop_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_request_stop_backend_result);
*/
vsf_err_t vsf_timer_channel_request_stop(vsf_timer_t * timer_ptr, uint8_t channel);

extern vsf_timer_t * vsf_timer_channel_ctrl_expected_timer_ptr;
extern uint8_t vsf_timer_channel_ctrl_expected_channel;
extern vsf_timer_channel_ctrl_t vsf_timer_channel_ctrl_expected_ctrl;
extern void * vsf_timer_channel_ctrl_expected_param;
extern unsigned char vsf_timer_channel_ctrl_observed;
extern vsf_err_t vsf_timer_channel_ctrl_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_ctrl_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_ctrl_expected_channel;
    requires forwarded_ctrl: ctrl == vsf_timer_channel_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_timer_channel_ctrl_expected_param;
    requires vsf_timer_channel_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_ctrl_observed;
    ensures called_once: vsf_timer_channel_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_ctrl_backend_result);
*/
extern vsf_err_t vsf_timer_channel_ctrl_proof_target(vsf_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->channel_ctrl == &vsf_timer_channel_ctrl_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_channel_ctrl_expected_timer_ptr;
    requires forwarded_channel: channel == vsf_timer_channel_ctrl_expected_channel;
    requires forwarded_ctrl: ctrl == vsf_timer_channel_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_timer_channel_ctrl_expected_param;
    requires vsf_timer_channel_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_timer_channel_ctrl_observed;
    ensures called_once: vsf_timer_channel_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_channel_ctrl_backend_result);
*/
vsf_err_t vsf_timer_channel_ctrl(vsf_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_ctrl_t ctrl, void * param);

extern vsf_timer_t * vsf_timer_get_configuration_expected_timer_ptr;
extern vsf_timer_cfg_t * vsf_timer_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_timer_get_configuration_observed;
extern vsf_err_t vsf_timer_get_configuration_backend_result;
/*@
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_get_configuration_expected_timer_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_timer_get_configuration_expected_cfg_ptr;
    requires vsf_timer_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_timer_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_timer_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_get_configuration_backend_result);
*/
extern vsf_err_t vsf_timer_get_configuration_proof_target(vsf_timer_t * timer_ptr, vsf_timer_cfg_t * cfg_ptr);

/*@
    requires \valid_read(timer_ptr);
    requires \valid_read(timer_ptr->op);
    requires timer_ptr->op->get_configuration == &vsf_timer_get_configuration_proof_target;
    requires forwarded_timer_ptr: timer_ptr == vsf_timer_get_configuration_expected_timer_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_timer_get_configuration_expected_cfg_ptr;
    requires vsf_timer_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_timer_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_timer_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_timer_get_configuration_backend_result);
*/
vsf_err_t vsf_timer_get_configuration(vsf_timer_t * timer_ptr, vsf_timer_cfg_t * cfg_ptr);

#include "hal/driver/common/timer/timer_common.c"
