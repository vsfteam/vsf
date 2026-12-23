#define VSF_DAC_CFG_FUNCTION_RENAME DISABLED
#define VSF_REMAPPED_DAC_CFG_FUNCTION_RENAME DISABLED
#define __VSF_REMAPPED_DAC_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"
#include "hal/utilities/remap/dac/vsf_remapped_dac.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_dac_t * vsf_remapped_dac_init_expected_dac;
extern vsf_dac_cfg_t * vsf_remapped_dac_init_expected_cfg_ptr;
extern unsigned char vsf_remapped_dac_init_observed;
extern vsf_err_t vsf_remapped_dac_init_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_init_expected_dac;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dac_init_expected_cfg_ptr;
    requires vsf_remapped_dac_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_init_observed;
    ensures called_once: vsf_remapped_dac_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_init_backend_result);
*/
extern vsf_err_t (vsf_dac_init)(vsf_dac_t * dac, vsf_dac_cfg_t * cfg_ptr);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_init_expected_dac;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dac_init_expected_cfg_ptr;
    requires vsf_remapped_dac_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_init_observed;
    ensures called_once: vsf_remapped_dac_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_init_backend_result);
*/
vsf_err_t vsf_remapped_dac_init(vsf_remapped_dac_t * dac, vsf_dac_cfg_t * cfg_ptr);

extern vsf_dac_t * vsf_remapped_dac_fini_expected_dac;
extern unsigned char vsf_remapped_dac_fini_observed;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_fini_expected_dac;
    requires vsf_remapped_dac_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_fini_observed;
    ensures called_once: vsf_remapped_dac_fini_observed == 1;
*/
extern void (vsf_dac_fini)(vsf_dac_t * dac);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_fini_expected_dac;
    requires vsf_remapped_dac_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_fini_observed;
    ensures called_once: vsf_remapped_dac_fini_observed == 1;
*/
void vsf_remapped_dac_fini(vsf_remapped_dac_t * dac);

extern vsf_dac_t * vsf_remapped_dac_get_configuration_expected_dac;
extern vsf_dac_cfg_t * vsf_remapped_dac_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_remapped_dac_get_configuration_observed;
extern vsf_err_t vsf_remapped_dac_get_configuration_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_get_configuration_expected_dac;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dac_get_configuration_expected_cfg_ptr;
    requires vsf_remapped_dac_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_remapped_dac_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_remapped_dac_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_dac_get_configuration)(vsf_dac_t * dac, vsf_dac_cfg_t * cfg_ptr);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_get_configuration_expected_dac;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dac_get_configuration_expected_cfg_ptr;
    requires vsf_remapped_dac_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_remapped_dac_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_remapped_dac_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_dac_get_configuration(vsf_remapped_dac_t * dac, vsf_dac_cfg_t * cfg_ptr);

extern vsf_dac_t * vsf_remapped_dac_status_expected_dac;
extern unsigned char vsf_remapped_dac_status_observed;
extern vsf_dac_status_t vsf_remapped_dac_status_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_status_expected_dac;
    requires vsf_remapped_dac_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_status_observed;
    ensures called_once: vsf_remapped_dac_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_status_backend_result);
*/
extern vsf_dac_status_t (vsf_dac_status)(vsf_dac_t * dac);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_status_expected_dac;
    requires vsf_remapped_dac_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_status_observed;
    ensures called_once: vsf_remapped_dac_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_status_backend_result);
*/
vsf_dac_status_t vsf_remapped_dac_status(vsf_remapped_dac_t * dac);

extern vsf_dac_t * vsf_remapped_dac_capability_expected_dac;
extern unsigned char vsf_remapped_dac_capability_observed;
extern vsf_dac_capability_t vsf_remapped_dac_capability_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_capability_expected_dac;
    requires vsf_remapped_dac_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_capability_observed;
    ensures called_once: vsf_remapped_dac_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_capability_backend_result);
*/
extern vsf_dac_capability_t (vsf_dac_capability)(vsf_dac_t * dac);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_capability_expected_dac;
    requires vsf_remapped_dac_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_capability_observed;
    ensures called_once: vsf_remapped_dac_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_capability_backend_result);
*/
vsf_dac_capability_t vsf_remapped_dac_capability(vsf_remapped_dac_t * dac);

extern vsf_dac_t * vsf_remapped_dac_enable_expected_dac;
extern unsigned char vsf_remapped_dac_enable_observed;
extern fsm_rt_t vsf_remapped_dac_enable_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_enable_expected_dac;
    requires vsf_remapped_dac_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_enable_observed;
    ensures called_once: vsf_remapped_dac_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_enable_backend_result);
*/
extern fsm_rt_t (vsf_dac_enable)(vsf_dac_t * dac);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_enable_expected_dac;
    requires vsf_remapped_dac_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_enable_observed;
    ensures called_once: vsf_remapped_dac_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_enable_backend_result);
*/
fsm_rt_t vsf_remapped_dac_enable(vsf_remapped_dac_t * dac);

extern vsf_dac_t * vsf_remapped_dac_disable_expected_dac;
extern unsigned char vsf_remapped_dac_disable_observed;
extern fsm_rt_t vsf_remapped_dac_disable_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_disable_expected_dac;
    requires vsf_remapped_dac_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_disable_observed;
    ensures called_once: vsf_remapped_dac_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_disable_backend_result);
*/
extern fsm_rt_t (vsf_dac_disable)(vsf_dac_t * dac);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_disable_expected_dac;
    requires vsf_remapped_dac_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_disable_observed;
    ensures called_once: vsf_remapped_dac_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_disable_backend_result);
*/
fsm_rt_t vsf_remapped_dac_disable(vsf_remapped_dac_t * dac);

extern vsf_dac_t * vsf_remapped_dac_irq_enable_expected_dac;
extern vsf_dac_irq_mask_t vsf_remapped_dac_irq_enable_expected_irq_mask;
extern unsigned char vsf_remapped_dac_irq_enable_observed;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_irq_enable_expected_dac;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_dac_irq_enable_expected_irq_mask;
    requires vsf_remapped_dac_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_irq_enable_observed;
    ensures called_once: vsf_remapped_dac_irq_enable_observed == 1;
*/
extern void (vsf_dac_irq_enable)(vsf_dac_t * dac, vsf_dac_irq_mask_t irq_mask);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_irq_enable_expected_dac;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_dac_irq_enable_expected_irq_mask;
    requires vsf_remapped_dac_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_irq_enable_observed;
    ensures called_once: vsf_remapped_dac_irq_enable_observed == 1;
*/
void vsf_remapped_dac_irq_enable(vsf_remapped_dac_t * dac, vsf_dac_irq_mask_t irq_mask);

extern vsf_dac_t * vsf_remapped_dac_irq_disable_expected_dac;
extern vsf_dac_irq_mask_t vsf_remapped_dac_irq_disable_expected_irq_mask;
extern unsigned char vsf_remapped_dac_irq_disable_observed;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_irq_disable_expected_dac;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_dac_irq_disable_expected_irq_mask;
    requires vsf_remapped_dac_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_irq_disable_observed;
    ensures called_once: vsf_remapped_dac_irq_disable_observed == 1;
*/
extern void (vsf_dac_irq_disable)(vsf_dac_t * dac, vsf_dac_irq_mask_t irq_mask);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_irq_disable_expected_dac;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_dac_irq_disable_expected_irq_mask;
    requires vsf_remapped_dac_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_irq_disable_observed;
    ensures called_once: vsf_remapped_dac_irq_disable_observed == 1;
*/
void vsf_remapped_dac_irq_disable(vsf_remapped_dac_t * dac, vsf_dac_irq_mask_t irq_mask);

extern vsf_dac_t * vsf_remapped_dac_irq_clear_expected_dac;
extern vsf_dac_irq_mask_t vsf_remapped_dac_irq_clear_expected_irq_mask;
extern unsigned char vsf_remapped_dac_irq_clear_observed;
extern vsf_dac_irq_mask_t vsf_remapped_dac_irq_clear_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_irq_clear_expected_dac;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_dac_irq_clear_expected_irq_mask;
    requires vsf_remapped_dac_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_irq_clear_observed;
    ensures called_once: vsf_remapped_dac_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_irq_clear_backend_result);
*/
extern vsf_dac_irq_mask_t (vsf_dac_irq_clear)(vsf_dac_t * dac, vsf_dac_irq_mask_t irq_mask);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_irq_clear_expected_dac;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_dac_irq_clear_expected_irq_mask;
    requires vsf_remapped_dac_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_irq_clear_observed;
    ensures called_once: vsf_remapped_dac_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_irq_clear_backend_result);
*/
vsf_dac_irq_mask_t vsf_remapped_dac_irq_clear(vsf_remapped_dac_t * dac, vsf_dac_irq_mask_t irq_mask);

extern vsf_dac_t * vsf_remapped_dac_channel_request_once_expected_dac;
extern vsf_dac_channel_cfg_t * vsf_remapped_dac_channel_request_once_expected_channel_cfg;
extern uint_fast16_t vsf_remapped_dac_channel_request_once_expected_value;
extern unsigned char vsf_remapped_dac_channel_request_once_observed;
extern vsf_err_t vsf_remapped_dac_channel_request_once_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_channel_request_once_expected_dac;
    requires forwarded_channel_cfg: channel_cfg == vsf_remapped_dac_channel_request_once_expected_channel_cfg;
    requires forwarded_value: value == vsf_remapped_dac_channel_request_once_expected_value;
    requires vsf_remapped_dac_channel_request_once_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_channel_request_once_observed;
    ensures called_once: vsf_remapped_dac_channel_request_once_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_channel_request_once_backend_result);
*/
extern vsf_err_t (vsf_dac_channel_request_once)(vsf_dac_t * dac, vsf_dac_channel_cfg_t * channel_cfg, uint_fast16_t value);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_channel_request_once_expected_dac;
    requires forwarded_channel_cfg: channel_cfg == vsf_remapped_dac_channel_request_once_expected_channel_cfg;
    requires forwarded_value: value == vsf_remapped_dac_channel_request_once_expected_value;
    requires vsf_remapped_dac_channel_request_once_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_channel_request_once_observed;
    ensures called_once: vsf_remapped_dac_channel_request_once_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_channel_request_once_backend_result);
*/
vsf_err_t vsf_remapped_dac_channel_request_once(vsf_remapped_dac_t * dac, vsf_dac_channel_cfg_t * channel_cfg, uint_fast16_t value);

extern vsf_dac_t * vsf_remapped_dac_channel_config_expected_dac;
extern vsf_dac_channel_cfg_t * vsf_remapped_dac_channel_config_expected_channel_cfgs;
extern uint_fast8_t vsf_remapped_dac_channel_config_expected_channel_cfgs_cnt;
extern unsigned char vsf_remapped_dac_channel_config_observed;
extern vsf_err_t vsf_remapped_dac_channel_config_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_channel_config_expected_dac;
    requires forwarded_channel_cfgs: channel_cfgs == vsf_remapped_dac_channel_config_expected_channel_cfgs;
    requires forwarded_channel_cfgs_cnt: channel_cfgs_cnt == vsf_remapped_dac_channel_config_expected_channel_cfgs_cnt;
    requires vsf_remapped_dac_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_channel_config_observed;
    ensures called_once: vsf_remapped_dac_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_channel_config_backend_result);
*/
extern vsf_err_t (vsf_dac_channel_config)(vsf_dac_t * dac, vsf_dac_channel_cfg_t * channel_cfgs, uint_fast8_t channel_cfgs_cnt);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_channel_config_expected_dac;
    requires forwarded_channel_cfgs: channel_cfgs == vsf_remapped_dac_channel_config_expected_channel_cfgs;
    requires forwarded_channel_cfgs_cnt: channel_cfgs_cnt == vsf_remapped_dac_channel_config_expected_channel_cfgs_cnt;
    requires vsf_remapped_dac_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_channel_config_observed;
    ensures called_once: vsf_remapped_dac_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_channel_config_backend_result);
*/
vsf_err_t vsf_remapped_dac_channel_config(vsf_remapped_dac_t * dac, vsf_dac_channel_cfg_t * channel_cfgs, uint_fast8_t channel_cfgs_cnt);

extern vsf_dac_t * vsf_remapped_dac_channel_request_expected_dac;
extern void * vsf_remapped_dac_channel_request_expected_buffer;
extern uint_fast32_t vsf_remapped_dac_channel_request_expected_count;
extern unsigned char vsf_remapped_dac_channel_request_observed;
extern vsf_err_t vsf_remapped_dac_channel_request_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_channel_request_expected_dac;
    requires forwarded_buffer: buffer == vsf_remapped_dac_channel_request_expected_buffer;
    requires forwarded_count: count == vsf_remapped_dac_channel_request_expected_count;
    requires vsf_remapped_dac_channel_request_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_channel_request_observed;
    ensures called_once: vsf_remapped_dac_channel_request_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_channel_request_backend_result);
*/
extern vsf_err_t (vsf_dac_channel_request)(vsf_dac_t * dac, void * buffer, uint_fast32_t count);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_channel_request_expected_dac;
    requires forwarded_buffer: buffer == vsf_remapped_dac_channel_request_expected_buffer;
    requires forwarded_count: count == vsf_remapped_dac_channel_request_expected_count;
    requires vsf_remapped_dac_channel_request_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_channel_request_observed;
    ensures called_once: vsf_remapped_dac_channel_request_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_channel_request_backend_result);
*/
vsf_err_t vsf_remapped_dac_channel_request(vsf_remapped_dac_t * dac, void * buffer, uint_fast32_t count);

extern vsf_dac_t * vsf_remapped_dac_ctrl_expected_dac;
extern vsf_dac_ctrl_t vsf_remapped_dac_ctrl_expected_ctrl;
extern void * vsf_remapped_dac_ctrl_expected_param;
extern unsigned char vsf_remapped_dac_ctrl_observed;
extern vsf_err_t vsf_remapped_dac_ctrl_backend_result;
/*@
    requires forwarded_dac: dac == vsf_remapped_dac_ctrl_expected_dac;
    requires forwarded_ctrl: ctrl == vsf_remapped_dac_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_dac_ctrl_expected_param;
    requires vsf_remapped_dac_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_ctrl_observed;
    ensures called_once: vsf_remapped_dac_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_ctrl_backend_result);
*/
extern vsf_err_t (vsf_dac_ctrl)(vsf_dac_t * dac, vsf_dac_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(dac);
    requires \valid_read(dac->target);
    requires dac->target == vsf_remapped_dac_ctrl_expected_dac;
    requires forwarded_ctrl: ctrl == vsf_remapped_dac_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_dac_ctrl_expected_param;
    requires vsf_remapped_dac_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dac_ctrl_observed;
    ensures called_once: vsf_remapped_dac_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dac_ctrl_backend_result);
*/
vsf_err_t vsf_remapped_dac_ctrl(vsf_remapped_dac_t * dac, vsf_dac_ctrl_t ctrl, void * param);

#include "hal/utilities/remap/dac/vsf_remapped_dac.c"
