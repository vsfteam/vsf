#define VSF_DAC_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_dac_t * vsf_dac_init_expected_dac_ptr;
extern vsf_dac_cfg_t * vsf_dac_init_expected_cfg_ptr;
extern unsigned char vsf_dac_init_observed;
extern vsf_err_t vsf_dac_init_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_init_expected_dac_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_dac_init_expected_cfg_ptr;
    requires vsf_dac_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_init_observed;
    ensures called_once: vsf_dac_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_init_backend_result);
*/
extern vsf_err_t vsf_dac_init_proof_target(vsf_dac_t * dac_ptr, vsf_dac_cfg_t * cfg_ptr);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->init == &vsf_dac_init_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_init_expected_dac_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_dac_init_expected_cfg_ptr;
    requires vsf_dac_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_init_observed;
    ensures called_once: vsf_dac_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_init_backend_result);
*/
vsf_err_t vsf_dac_init(vsf_dac_t * dac_ptr, vsf_dac_cfg_t * cfg_ptr);

extern vsf_dac_t * vsf_dac_fini_expected_dac_ptr;
extern unsigned char vsf_dac_fini_observed;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_fini_expected_dac_ptr;
    requires vsf_dac_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_fini_observed;
    ensures called_once: vsf_dac_fini_observed == 1;
*/
extern void vsf_dac_fini_proof_target(vsf_dac_t * dac_ptr);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->fini == &vsf_dac_fini_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_fini_expected_dac_ptr;
    requires vsf_dac_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_fini_observed;
    ensures called_once: vsf_dac_fini_observed == 1;
*/
void vsf_dac_fini(vsf_dac_t * dac_ptr);

extern vsf_dac_t * vsf_dac_get_configuration_expected_dac_ptr;
extern vsf_dac_cfg_t * vsf_dac_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_dac_get_configuration_observed;
extern vsf_err_t vsf_dac_get_configuration_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_get_configuration_expected_dac_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_dac_get_configuration_expected_cfg_ptr;
    requires vsf_dac_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_dac_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_dac_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_get_configuration_backend_result);
*/
extern vsf_err_t vsf_dac_get_configuration_proof_target(vsf_dac_t * dac_ptr, vsf_dac_cfg_t * cfg_ptr);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->get_configuration == &vsf_dac_get_configuration_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_get_configuration_expected_dac_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_dac_get_configuration_expected_cfg_ptr;
    requires vsf_dac_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_dac_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_dac_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_get_configuration_backend_result);
*/
vsf_err_t vsf_dac_get_configuration(vsf_dac_t * dac_ptr, vsf_dac_cfg_t * cfg_ptr);

extern vsf_dac_t * vsf_dac_enable_expected_dac_ptr;
extern unsigned char vsf_dac_enable_observed;
extern fsm_rt_t vsf_dac_enable_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_enable_expected_dac_ptr;
    requires vsf_dac_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_enable_observed;
    ensures called_once: vsf_dac_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_enable_backend_result);
*/
extern fsm_rt_t vsf_dac_enable_proof_target(vsf_dac_t * dac_ptr);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->enable == &vsf_dac_enable_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_enable_expected_dac_ptr;
    requires vsf_dac_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_enable_observed;
    ensures called_once: vsf_dac_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_enable_backend_result);
*/
fsm_rt_t vsf_dac_enable(vsf_dac_t * dac_ptr);

extern vsf_dac_t * vsf_dac_disable_expected_dac_ptr;
extern unsigned char vsf_dac_disable_observed;
extern fsm_rt_t vsf_dac_disable_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_disable_expected_dac_ptr;
    requires vsf_dac_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_disable_observed;
    ensures called_once: vsf_dac_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_disable_backend_result);
*/
extern fsm_rt_t vsf_dac_disable_proof_target(vsf_dac_t * dac_ptr);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->disable == &vsf_dac_disable_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_disable_expected_dac_ptr;
    requires vsf_dac_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_disable_observed;
    ensures called_once: vsf_dac_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_disable_backend_result);
*/
fsm_rt_t vsf_dac_disable(vsf_dac_t * dac_ptr);

extern vsf_dac_t * vsf_dac_irq_enable_expected_dac_ptr;
extern vsf_dac_irq_mask_t vsf_dac_irq_enable_expected_irq_mask;
extern unsigned char vsf_dac_irq_enable_observed;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_irq_enable_expected_dac_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_dac_irq_enable_expected_irq_mask;
    requires vsf_dac_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_irq_enable_observed;
    ensures called_once: vsf_dac_irq_enable_observed == 1;
*/
extern void vsf_dac_irq_enable_proof_target(vsf_dac_t * dac_ptr, vsf_dac_irq_mask_t irq_mask);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->irq_enable == &vsf_dac_irq_enable_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_irq_enable_expected_dac_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_dac_irq_enable_expected_irq_mask;
    requires vsf_dac_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_irq_enable_observed;
    ensures called_once: vsf_dac_irq_enable_observed == 1;
*/
void vsf_dac_irq_enable(vsf_dac_t * dac_ptr, vsf_dac_irq_mask_t irq_mask);

extern vsf_dac_t * vsf_dac_irq_disable_expected_dac_ptr;
extern vsf_dac_irq_mask_t vsf_dac_irq_disable_expected_irq_mask;
extern unsigned char vsf_dac_irq_disable_observed;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_irq_disable_expected_dac_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_dac_irq_disable_expected_irq_mask;
    requires vsf_dac_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_irq_disable_observed;
    ensures called_once: vsf_dac_irq_disable_observed == 1;
*/
extern void vsf_dac_irq_disable_proof_target(vsf_dac_t * dac_ptr, vsf_dac_irq_mask_t irq_mask);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->irq_disable == &vsf_dac_irq_disable_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_irq_disable_expected_dac_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_dac_irq_disable_expected_irq_mask;
    requires vsf_dac_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_irq_disable_observed;
    ensures called_once: vsf_dac_irq_disable_observed == 1;
*/
void vsf_dac_irq_disable(vsf_dac_t * dac_ptr, vsf_dac_irq_mask_t irq_mask);

extern vsf_dac_t * vsf_dac_irq_clear_expected_dac_ptr;
extern vsf_dac_irq_mask_t vsf_dac_irq_clear_expected_irq_mask;
extern unsigned char vsf_dac_irq_clear_observed;
extern vsf_dac_irq_mask_t vsf_dac_irq_clear_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_irq_clear_expected_dac_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_dac_irq_clear_expected_irq_mask;
    requires vsf_dac_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_irq_clear_observed;
    ensures called_once: vsf_dac_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_irq_clear_backend_result);
*/
extern vsf_dac_irq_mask_t vsf_dac_irq_clear_proof_target(vsf_dac_t * dac_ptr, vsf_dac_irq_mask_t irq_mask);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->irq_clear == &vsf_dac_irq_clear_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_irq_clear_expected_dac_ptr;
    requires forwarded_irq_mask: irq_mask == vsf_dac_irq_clear_expected_irq_mask;
    requires vsf_dac_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_irq_clear_observed;
    ensures called_once: vsf_dac_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_irq_clear_backend_result);
*/
vsf_dac_irq_mask_t vsf_dac_irq_clear(vsf_dac_t * dac_ptr, vsf_dac_irq_mask_t irq_mask);

extern vsf_dac_t * vsf_dac_status_expected_dac_ptr;
extern unsigned char vsf_dac_status_observed;
extern vsf_dac_status_t vsf_dac_status_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_status_expected_dac_ptr;
    requires vsf_dac_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_status_observed;
    ensures called_once: vsf_dac_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_status_backend_result);
*/
extern vsf_dac_status_t vsf_dac_status_proof_target(vsf_dac_t * dac_ptr);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->status == &vsf_dac_status_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_status_expected_dac_ptr;
    requires vsf_dac_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_status_observed;
    ensures called_once: vsf_dac_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_status_backend_result);
*/
vsf_dac_status_t vsf_dac_status(vsf_dac_t * dac_ptr);

extern vsf_dac_t * vsf_dac_capability_expected_dac_ptr;
extern unsigned char vsf_dac_capability_observed;
extern vsf_dac_capability_t vsf_dac_capability_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_capability_expected_dac_ptr;
    requires vsf_dac_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_capability_observed;
    ensures called_once: vsf_dac_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_capability_backend_result);
*/
extern vsf_dac_capability_t vsf_dac_capability_proof_target(vsf_dac_t * dac_ptr);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->capability == &vsf_dac_capability_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_capability_expected_dac_ptr;
    requires vsf_dac_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_capability_observed;
    ensures called_once: vsf_dac_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_capability_backend_result);
*/
vsf_dac_capability_t vsf_dac_capability(vsf_dac_t * dac_ptr);

extern vsf_dac_t * vsf_dac_channel_request_once_expected_dac_ptr;
extern vsf_dac_channel_cfg_t * vsf_dac_channel_request_once_expected_channel_cfg;
extern uint_fast16_t vsf_dac_channel_request_once_expected_value;
extern unsigned char vsf_dac_channel_request_once_observed;
extern vsf_err_t vsf_dac_channel_request_once_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_channel_request_once_expected_dac_ptr;
    requires forwarded_channel_cfg: channel_cfg == vsf_dac_channel_request_once_expected_channel_cfg;
    requires forwarded_value: value == vsf_dac_channel_request_once_expected_value;
    requires vsf_dac_channel_request_once_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_channel_request_once_observed;
    ensures called_once: vsf_dac_channel_request_once_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_channel_request_once_backend_result);
*/
extern vsf_err_t vsf_dac_channel_request_once_proof_target(vsf_dac_t * dac_ptr, vsf_dac_channel_cfg_t * channel_cfg, uint_fast16_t value);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->channel_request_once == &vsf_dac_channel_request_once_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_channel_request_once_expected_dac_ptr;
    requires forwarded_channel_cfg: channel_cfg == vsf_dac_channel_request_once_expected_channel_cfg;
    requires forwarded_value: value == vsf_dac_channel_request_once_expected_value;
    requires vsf_dac_channel_request_once_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_channel_request_once_observed;
    ensures called_once: vsf_dac_channel_request_once_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_channel_request_once_backend_result);
*/
vsf_err_t vsf_dac_channel_request_once(vsf_dac_t * dac_ptr, vsf_dac_channel_cfg_t * channel_cfg, uint_fast16_t value);

extern vsf_dac_t * vsf_dac_channel_config_expected_dac_ptr;
extern vsf_dac_channel_cfg_t * vsf_dac_channel_config_expected_channel_cfgs_ptr;
extern uint_fast8_t vsf_dac_channel_config_expected_channel_cfgs_cnt;
extern unsigned char vsf_dac_channel_config_observed;
extern vsf_err_t vsf_dac_channel_config_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_channel_config_expected_dac_ptr;
    requires forwarded_channel_cfgs_ptr: channel_cfgs_ptr == vsf_dac_channel_config_expected_channel_cfgs_ptr;
    requires forwarded_channel_cfgs_cnt: channel_cfgs_cnt == vsf_dac_channel_config_expected_channel_cfgs_cnt;
    requires vsf_dac_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_channel_config_observed;
    ensures called_once: vsf_dac_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_channel_config_backend_result);
*/
extern vsf_err_t vsf_dac_channel_config_proof_target(vsf_dac_t * dac_ptr, vsf_dac_channel_cfg_t * channel_cfgs_ptr, uint_fast8_t channel_cfgs_cnt);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->channel_config == &vsf_dac_channel_config_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_channel_config_expected_dac_ptr;
    requires forwarded_channel_cfgs_ptr: channel_cfgs_ptr == vsf_dac_channel_config_expected_channel_cfgs_ptr;
    requires forwarded_channel_cfgs_cnt: channel_cfgs_cnt == vsf_dac_channel_config_expected_channel_cfgs_cnt;
    requires vsf_dac_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_channel_config_observed;
    ensures called_once: vsf_dac_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_channel_config_backend_result);
*/
vsf_err_t vsf_dac_channel_config(vsf_dac_t * dac_ptr, vsf_dac_channel_cfg_t * channel_cfgs_ptr, uint_fast8_t channel_cfgs_cnt);

extern vsf_dac_t * vsf_dac_channel_request_expected_dac_ptr;
extern void * vsf_dac_channel_request_expected_buffer_ptr;
extern uint_fast32_t vsf_dac_channel_request_expected_count;
extern unsigned char vsf_dac_channel_request_observed;
extern vsf_err_t vsf_dac_channel_request_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_channel_request_expected_dac_ptr;
    requires forwarded_buffer_ptr: buffer_ptr == vsf_dac_channel_request_expected_buffer_ptr;
    requires forwarded_count: count == vsf_dac_channel_request_expected_count;
    requires vsf_dac_channel_request_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_channel_request_observed;
    ensures called_once: vsf_dac_channel_request_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_channel_request_backend_result);
*/
extern vsf_err_t vsf_dac_channel_request_proof_target(vsf_dac_t * dac_ptr, void * buffer_ptr, uint_fast32_t count);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->channel_request == &vsf_dac_channel_request_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_channel_request_expected_dac_ptr;
    requires forwarded_buffer_ptr: buffer_ptr == vsf_dac_channel_request_expected_buffer_ptr;
    requires forwarded_count: count == vsf_dac_channel_request_expected_count;
    requires vsf_dac_channel_request_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_channel_request_observed;
    ensures called_once: vsf_dac_channel_request_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_channel_request_backend_result);
*/
vsf_err_t vsf_dac_channel_request(vsf_dac_t * dac_ptr, void * buffer_ptr, uint_fast32_t count);

extern vsf_dac_t * vsf_dac_ctrl_expected_dac_ptr;
extern vsf_dac_ctrl_t vsf_dac_ctrl_expected_ctrl;
extern void * vsf_dac_ctrl_expected_param;
extern unsigned char vsf_dac_ctrl_observed;
extern vsf_err_t vsf_dac_ctrl_backend_result;
/*@
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_ctrl_expected_dac_ptr;
    requires forwarded_ctrl: ctrl == vsf_dac_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_dac_ctrl_expected_param;
    requires vsf_dac_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_ctrl_observed;
    ensures called_once: vsf_dac_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_ctrl_backend_result);
*/
extern vsf_err_t vsf_dac_ctrl_proof_target(vsf_dac_t * dac_ptr, vsf_dac_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(dac_ptr);
    requires \valid_read(dac_ptr->op);
    requires dac_ptr->op->ctrl == &vsf_dac_ctrl_proof_target;
    requires forwarded_dac_ptr: dac_ptr == vsf_dac_ctrl_expected_dac_ptr;
    requires forwarded_ctrl: ctrl == vsf_dac_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_dac_ctrl_expected_param;
    requires vsf_dac_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_dac_ctrl_observed;
    ensures called_once: vsf_dac_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_dac_ctrl_backend_result);
*/
vsf_err_t vsf_dac_ctrl(vsf_dac_t * dac_ptr, vsf_dac_ctrl_t ctrl, void * param);

#include "hal/driver/common/dac/dac_common.c"
