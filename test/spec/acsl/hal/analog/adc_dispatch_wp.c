#define VSF_ADC_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_adc_t * vsf_adc_init_expected_adc_ptr;
extern vsf_adc_cfg_t * vsf_adc_init_expected_cfg_ptr;
extern unsigned char vsf_adc_init_observed;
extern vsf_err_t vsf_adc_init_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_init_expected_adc_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_adc_init_expected_cfg_ptr;
    requires vsf_adc_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_init_observed;
    ensures called_once: vsf_adc_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_init_backend_result);
*/
extern vsf_err_t vsf_adc_init_proof_target(vsf_adc_t * adc_ptr, vsf_adc_cfg_t * cfg_ptr);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->init == &vsf_adc_init_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_init_expected_adc_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_adc_init_expected_cfg_ptr;
    requires vsf_adc_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_init_observed;
    ensures called_once: vsf_adc_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_init_backend_result);
*/
vsf_err_t vsf_adc_init(vsf_adc_t * adc_ptr, vsf_adc_cfg_t * cfg_ptr);

extern vsf_adc_t * vsf_adc_fini_expected_adc_ptr;
extern unsigned char vsf_adc_fini_observed;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_fini_expected_adc_ptr;
    requires vsf_adc_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_fini_observed;
    ensures called_once: vsf_adc_fini_observed == 1;
*/
extern void vsf_adc_fini_proof_target(vsf_adc_t * adc_ptr);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->fini == &vsf_adc_fini_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_fini_expected_adc_ptr;
    requires vsf_adc_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_fini_observed;
    ensures called_once: vsf_adc_fini_observed == 1;
*/
void vsf_adc_fini(vsf_adc_t * adc_ptr);

extern vsf_adc_t * vsf_adc_get_configuration_expected_adc_ptr;
extern vsf_adc_cfg_t * vsf_adc_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_adc_get_configuration_observed;
extern vsf_err_t vsf_adc_get_configuration_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_get_configuration_expected_adc_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_adc_get_configuration_expected_cfg_ptr;
    requires vsf_adc_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_adc_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_adc_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_get_configuration_backend_result);
*/
extern vsf_err_t vsf_adc_get_configuration_proof_target(vsf_adc_t * adc_ptr, vsf_adc_cfg_t * cfg_ptr);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->get_configuration == &vsf_adc_get_configuration_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_get_configuration_expected_adc_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_adc_get_configuration_expected_cfg_ptr;
    requires vsf_adc_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_adc_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_adc_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_get_configuration_backend_result);
*/
vsf_err_t vsf_adc_get_configuration(vsf_adc_t * adc_ptr, vsf_adc_cfg_t * cfg_ptr);

extern vsf_adc_t * vsf_adc_enable_expected_adc_ptr;
extern unsigned char vsf_adc_enable_observed;
extern fsm_rt_t vsf_adc_enable_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_enable_expected_adc_ptr;
    requires vsf_adc_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_enable_observed;
    ensures called_once: vsf_adc_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_enable_backend_result);
*/
extern fsm_rt_t vsf_adc_enable_proof_target(vsf_adc_t * adc_ptr);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->enable == &vsf_adc_enable_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_enable_expected_adc_ptr;
    requires vsf_adc_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_enable_observed;
    ensures called_once: vsf_adc_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_enable_backend_result);
*/
fsm_rt_t vsf_adc_enable(vsf_adc_t * adc_ptr);

extern vsf_adc_t * vsf_adc_disable_expected_adc_ptr;
extern unsigned char vsf_adc_disable_observed;
extern fsm_rt_t vsf_adc_disable_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_disable_expected_adc_ptr;
    requires vsf_adc_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_disable_observed;
    ensures called_once: vsf_adc_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_disable_backend_result);
*/
extern fsm_rt_t vsf_adc_disable_proof_target(vsf_adc_t * adc_ptr);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->disable == &vsf_adc_disable_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_disable_expected_adc_ptr;
    requires vsf_adc_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_disable_observed;
    ensures called_once: vsf_adc_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_disable_backend_result);
*/
fsm_rt_t vsf_adc_disable(vsf_adc_t * adc_ptr);

extern vsf_adc_t * vsf_adc_irq_enable_expected_adc_ptr;
extern vsf_adc_irq_mask_t vsf_adc_irq_enable_expected_irq_mask;
extern unsigned char vsf_adc_irq_enable_observed;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_irq_enable_expected_adc_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_adc_irq_enable_expected_irq_mask;
    requires vsf_adc_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_irq_enable_observed;
    ensures called_once: vsf_adc_irq_enable_observed == 1;
*/
extern void vsf_adc_irq_enable_proof_target(vsf_adc_t * adc_ptr, vsf_adc_irq_mask_t irq_mask);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->irq_enable == &vsf_adc_irq_enable_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_irq_enable_expected_adc_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_adc_irq_enable_expected_irq_mask;
    requires vsf_adc_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_irq_enable_observed;
    ensures called_once: vsf_adc_irq_enable_observed == 1;
*/
void vsf_adc_irq_enable(vsf_adc_t * adc_ptr, vsf_adc_irq_mask_t irq_mask);

extern vsf_adc_t * vsf_adc_irq_disable_expected_adc_ptr;
extern vsf_adc_irq_mask_t vsf_adc_irq_disable_expected_irq_mask;
extern unsigned char vsf_adc_irq_disable_observed;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_irq_disable_expected_adc_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_adc_irq_disable_expected_irq_mask;
    requires vsf_adc_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_irq_disable_observed;
    ensures called_once: vsf_adc_irq_disable_observed == 1;
*/
extern void vsf_adc_irq_disable_proof_target(vsf_adc_t * adc_ptr, vsf_adc_irq_mask_t irq_mask);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->irq_disable == &vsf_adc_irq_disable_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_irq_disable_expected_adc_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_adc_irq_disable_expected_irq_mask;
    requires vsf_adc_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_irq_disable_observed;
    ensures called_once: vsf_adc_irq_disable_observed == 1;
*/
void vsf_adc_irq_disable(vsf_adc_t * adc_ptr, vsf_adc_irq_mask_t irq_mask);

extern vsf_adc_t * vsf_adc_irq_clear_expected_adc_ptr;
extern vsf_adc_irq_mask_t vsf_adc_irq_clear_expected_irq_mask;
extern unsigned char vsf_adc_irq_clear_observed;
extern vsf_adc_irq_mask_t vsf_adc_irq_clear_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_irq_clear_expected_adc_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_adc_irq_clear_expected_irq_mask;
    requires vsf_adc_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_irq_clear_observed;
    ensures called_once: vsf_adc_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_irq_clear_backend_result);
*/
extern vsf_adc_irq_mask_t vsf_adc_irq_clear_proof_target(vsf_adc_t * adc_ptr, vsf_adc_irq_mask_t irq_mask);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->irq_clear == &vsf_adc_irq_clear_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_irq_clear_expected_adc_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_adc_irq_clear_expected_irq_mask;
    requires vsf_adc_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_irq_clear_observed;
    ensures called_once: vsf_adc_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_irq_clear_backend_result);
*/
vsf_adc_irq_mask_t vsf_adc_irq_clear(vsf_adc_t * adc_ptr, vsf_adc_irq_mask_t irq_mask);

extern vsf_adc_t * vsf_adc_status_expected_adc_ptr;
extern unsigned char vsf_adc_status_observed;
extern vsf_adc_status_t vsf_adc_status_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_status_expected_adc_ptr;
    requires vsf_adc_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_status_observed;
    ensures called_once: vsf_adc_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_status_backend_result);
*/
extern vsf_adc_status_t vsf_adc_status_proof_target(vsf_adc_t * adc_ptr);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->status == &vsf_adc_status_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_status_expected_adc_ptr;
    requires vsf_adc_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_status_observed;
    ensures called_once: vsf_adc_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_status_backend_result);
*/
vsf_adc_status_t vsf_adc_status(vsf_adc_t * adc_ptr);

extern vsf_adc_t * vsf_adc_capability_expected_adc_ptr;
extern unsigned char vsf_adc_capability_observed;
extern vsf_adc_capability_t vsf_adc_capability_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_capability_expected_adc_ptr;
    requires vsf_adc_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_capability_observed;
    ensures called_once: vsf_adc_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_capability_backend_result);
*/
extern vsf_adc_capability_t vsf_adc_capability_proof_target(vsf_adc_t * adc_ptr);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->capability == &vsf_adc_capability_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_capability_expected_adc_ptr;
    requires vsf_adc_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_capability_observed;
    ensures called_once: vsf_adc_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_capability_backend_result);
*/
vsf_adc_capability_t vsf_adc_capability(vsf_adc_t * adc_ptr);

extern vsf_adc_t * vsf_adc_channel_request_once_expected_adc_ptr;
extern vsf_adc_channel_cfg_t * vsf_adc_channel_request_once_expected_channel_cfg;
extern void * vsf_adc_channel_request_once_expected_buffer_ptr;
extern unsigned char vsf_adc_channel_request_once_observed;
extern vsf_err_t vsf_adc_channel_request_once_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_channel_request_once_expected_adc_ptr;
    requires forwarded_channel_cfg: channel_cfg == vsf_adc_channel_request_once_expected_channel_cfg;
    requires forwarded_buffer_ptr: buffer_ptr == vsf_adc_channel_request_once_expected_buffer_ptr;
    requires vsf_adc_channel_request_once_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_channel_request_once_observed;
    ensures called_once: vsf_adc_channel_request_once_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_channel_request_once_backend_result);
*/
extern vsf_err_t vsf_adc_channel_request_once_proof_target(vsf_adc_t * adc_ptr, vsf_adc_channel_cfg_t * channel_cfg, void * buffer_ptr);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->channel_request_once == &vsf_adc_channel_request_once_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_channel_request_once_expected_adc_ptr;
    requires forwarded_channel_cfg: channel_cfg == vsf_adc_channel_request_once_expected_channel_cfg;
    requires forwarded_buffer_ptr: buffer_ptr == vsf_adc_channel_request_once_expected_buffer_ptr;
    requires vsf_adc_channel_request_once_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_channel_request_once_observed;
    ensures called_once: vsf_adc_channel_request_once_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_channel_request_once_backend_result);
*/
vsf_err_t vsf_adc_channel_request_once(vsf_adc_t * adc_ptr, vsf_adc_channel_cfg_t * channel_cfg, void * buffer_ptr);

extern vsf_adc_t * vsf_adc_channel_config_expected_adc_ptr;
extern vsf_adc_channel_cfg_t * vsf_adc_channel_config_expected_channel_cfgs_ptr;
extern uint32_t vsf_adc_channel_config_expected_channel_cfgs_cnt;
extern unsigned char vsf_adc_channel_config_observed;
extern vsf_err_t vsf_adc_channel_config_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_channel_config_expected_adc_ptr;
    requires forwarded_channel_cfgs_ptr: channel_cfgs_ptr == vsf_adc_channel_config_expected_channel_cfgs_ptr;
    requires forwarded_channel_cfgs_cnt: channel_cfgs_cnt == vsf_adc_channel_config_expected_channel_cfgs_cnt;
    requires vsf_adc_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_channel_config_observed;
    ensures called_once: vsf_adc_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_channel_config_backend_result);
*/
extern vsf_err_t vsf_adc_channel_config_proof_target(vsf_adc_t * adc_ptr, vsf_adc_channel_cfg_t * channel_cfgs_ptr, uint32_t channel_cfgs_cnt);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->channel_config == &vsf_adc_channel_config_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_channel_config_expected_adc_ptr;
    requires forwarded_channel_cfgs_ptr: channel_cfgs_ptr == vsf_adc_channel_config_expected_channel_cfgs_ptr;
    requires forwarded_channel_cfgs_cnt: channel_cfgs_cnt == vsf_adc_channel_config_expected_channel_cfgs_cnt;
    requires vsf_adc_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_channel_config_observed;
    ensures called_once: vsf_adc_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_channel_config_backend_result);
*/
vsf_err_t vsf_adc_channel_config(vsf_adc_t * adc_ptr, vsf_adc_channel_cfg_t * channel_cfgs_ptr, uint32_t channel_cfgs_cnt);

extern vsf_adc_t * vsf_adc_channel_request_expected_adc_ptr;
extern void * vsf_adc_channel_request_expected_buffer_ptr;
extern uint_fast32_t vsf_adc_channel_request_expected_count;
extern unsigned char vsf_adc_channel_request_observed;
extern vsf_err_t vsf_adc_channel_request_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_channel_request_expected_adc_ptr;
    requires forwarded_buffer_ptr: buffer_ptr == vsf_adc_channel_request_expected_buffer_ptr;
    requires forwarded_count: count == vsf_adc_channel_request_expected_count;
    requires vsf_adc_channel_request_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_channel_request_observed;
    ensures called_once: vsf_adc_channel_request_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_channel_request_backend_result);
*/
extern vsf_err_t vsf_adc_channel_request_proof_target(vsf_adc_t * adc_ptr, void * buffer_ptr, uint_fast32_t count);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->channel_request == &vsf_adc_channel_request_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_channel_request_expected_adc_ptr;
    requires forwarded_buffer_ptr: buffer_ptr == vsf_adc_channel_request_expected_buffer_ptr;
    requires forwarded_count: count == vsf_adc_channel_request_expected_count;
    requires vsf_adc_channel_request_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_channel_request_observed;
    ensures called_once: vsf_adc_channel_request_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_channel_request_backend_result);
*/
vsf_err_t vsf_adc_channel_request(vsf_adc_t * adc_ptr, void * buffer_ptr, uint_fast32_t count);

extern vsf_adc_t * vsf_adc_ctrl_expected_adc_ptr;
extern vsf_adc_ctrl_t vsf_adc_ctrl_expected_ctrl;
extern void * vsf_adc_ctrl_expected_param;
extern unsigned char vsf_adc_ctrl_observed;
extern vsf_err_t vsf_adc_ctrl_backend_result;
/*@
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_ctrl_expected_adc_ptr;
    requires forwarded_ctrl: ctrl == vsf_adc_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_adc_ctrl_expected_param;
    requires vsf_adc_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_ctrl_observed;
    ensures called_once: vsf_adc_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_ctrl_backend_result);
*/
extern vsf_err_t vsf_adc_ctrl_proof_target(vsf_adc_t * adc_ptr, vsf_adc_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(adc_ptr);
    requires \valid_read(adc_ptr->op);
    requires adc_ptr->op->ctrl == &vsf_adc_ctrl_proof_target;
    requires forwarded_adc_ptr: adc_ptr == vsf_adc_ctrl_expected_adc_ptr;
    requires forwarded_ctrl: ctrl == vsf_adc_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_adc_ctrl_expected_param;
    requires vsf_adc_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_adc_ctrl_observed;
    ensures called_once: vsf_adc_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_adc_ctrl_backend_result);
*/
vsf_err_t vsf_adc_ctrl(vsf_adc_t * adc_ptr, vsf_adc_ctrl_t ctrl, void * param);

#include "hal/driver/common/adc/adc_common.c"
