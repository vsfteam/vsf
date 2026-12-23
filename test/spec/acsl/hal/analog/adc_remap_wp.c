#define VSF_ADC_CFG_FUNCTION_RENAME DISABLED
#define VSF_REMAPPED_ADC_CFG_FUNCTION_RENAME DISABLED
#define __VSF_REMAPPED_ADC_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"
#include "hal/utilities/remap/adc/vsf_remapped_adc.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_adc_t * vsf_remapped_adc_init_expected_adc;
extern vsf_adc_cfg_t * vsf_remapped_adc_init_expected_cfg;
extern unsigned char vsf_remapped_adc_init_observed;
extern vsf_err_t vsf_remapped_adc_init_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_init_expected_adc;
    requires forwarded_cfg: cfg == vsf_remapped_adc_init_expected_cfg;
    requires vsf_remapped_adc_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_init_observed;
    ensures called_once: vsf_remapped_adc_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_init_backend_result);
*/
extern vsf_err_t (vsf_adc_init)(vsf_adc_t * adc, vsf_adc_cfg_t * cfg);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_init_expected_adc;
    requires forwarded_cfg: cfg == vsf_remapped_adc_init_expected_cfg;
    requires vsf_remapped_adc_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_init_observed;
    ensures called_once: vsf_remapped_adc_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_init_backend_result);
*/
vsf_err_t vsf_remapped_adc_init(vsf_remapped_adc_t * adc, vsf_adc_cfg_t * cfg);

extern vsf_adc_t * vsf_remapped_adc_fini_expected_adc;
extern unsigned char vsf_remapped_adc_fini_observed;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_fini_expected_adc;
    requires vsf_remapped_adc_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_fini_observed;
    ensures called_once: vsf_remapped_adc_fini_observed == 1;
*/
extern void (vsf_adc_fini)(vsf_adc_t * adc);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_fini_expected_adc;
    requires vsf_remapped_adc_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_fini_observed;
    ensures called_once: vsf_remapped_adc_fini_observed == 1;
*/
void vsf_remapped_adc_fini(vsf_remapped_adc_t * adc);

extern vsf_adc_t * vsf_remapped_adc_get_configuration_expected_adc;
extern vsf_adc_cfg_t * vsf_remapped_adc_get_configuration_expected_cfg;
extern unsigned char vsf_remapped_adc_get_configuration_observed;
extern vsf_err_t vsf_remapped_adc_get_configuration_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_get_configuration_expected_adc;
    requires forwarded_cfg: cfg == vsf_remapped_adc_get_configuration_expected_cfg;
    requires vsf_remapped_adc_get_configuration_observed == 0;
    requires \valid(cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_adc_get_configuration_observed, *cfg;
    ensures called_once: vsf_remapped_adc_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_adc_get_configuration)(vsf_adc_t * adc, vsf_adc_cfg_t * cfg);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_get_configuration_expected_adc;
    requires forwarded_cfg: cfg == vsf_remapped_adc_get_configuration_expected_cfg;
    requires vsf_remapped_adc_get_configuration_observed == 0;
    requires \valid(cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_adc_get_configuration_observed, *cfg;
    ensures called_once: vsf_remapped_adc_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_adc_get_configuration(vsf_remapped_adc_t * adc, vsf_adc_cfg_t * cfg);

extern vsf_adc_t * vsf_remapped_adc_status_expected_adc;
extern unsigned char vsf_remapped_adc_status_observed;
extern vsf_adc_status_t vsf_remapped_adc_status_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_status_expected_adc;
    requires vsf_remapped_adc_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_status_observed;
    ensures called_once: vsf_remapped_adc_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_status_backend_result);
*/
extern vsf_adc_status_t (vsf_adc_status)(vsf_adc_t * adc);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_status_expected_adc;
    requires vsf_remapped_adc_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_status_observed;
    ensures called_once: vsf_remapped_adc_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_status_backend_result);
*/
vsf_adc_status_t vsf_remapped_adc_status(vsf_remapped_adc_t * adc);

extern vsf_adc_t * vsf_remapped_adc_capability_expected_adc;
extern unsigned char vsf_remapped_adc_capability_observed;
extern vsf_adc_capability_t vsf_remapped_adc_capability_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_capability_expected_adc;
    requires vsf_remapped_adc_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_capability_observed;
    ensures called_once: vsf_remapped_adc_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_capability_backend_result);
*/
extern vsf_adc_capability_t (vsf_adc_capability)(vsf_adc_t * adc);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_capability_expected_adc;
    requires vsf_remapped_adc_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_capability_observed;
    ensures called_once: vsf_remapped_adc_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_capability_backend_result);
*/
vsf_adc_capability_t vsf_remapped_adc_capability(vsf_remapped_adc_t * adc);

extern vsf_adc_t * vsf_remapped_adc_enable_expected_adc;
extern unsigned char vsf_remapped_adc_enable_observed;
extern fsm_rt_t vsf_remapped_adc_enable_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_enable_expected_adc;
    requires vsf_remapped_adc_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_enable_observed;
    ensures called_once: vsf_remapped_adc_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_enable_backend_result);
*/
extern fsm_rt_t (vsf_adc_enable)(vsf_adc_t * adc);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_enable_expected_adc;
    requires vsf_remapped_adc_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_enable_observed;
    ensures called_once: vsf_remapped_adc_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_enable_backend_result);
*/
fsm_rt_t vsf_remapped_adc_enable(vsf_remapped_adc_t * adc);

extern vsf_adc_t * vsf_remapped_adc_disable_expected_adc;
extern unsigned char vsf_remapped_adc_disable_observed;
extern fsm_rt_t vsf_remapped_adc_disable_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_disable_expected_adc;
    requires vsf_remapped_adc_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_disable_observed;
    ensures called_once: vsf_remapped_adc_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_disable_backend_result);
*/
extern fsm_rt_t (vsf_adc_disable)(vsf_adc_t * adc);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_disable_expected_adc;
    requires vsf_remapped_adc_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_disable_observed;
    ensures called_once: vsf_remapped_adc_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_disable_backend_result);
*/
fsm_rt_t vsf_remapped_adc_disable(vsf_remapped_adc_t * adc);

extern vsf_adc_t * vsf_remapped_adc_irq_enable_expected_adc;
extern vsf_adc_irq_mask_t vsf_remapped_adc_irq_enable_expected_irq_mask;
extern unsigned char vsf_remapped_adc_irq_enable_observed;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_irq_enable_expected_adc;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_adc_irq_enable_expected_irq_mask;
    requires vsf_remapped_adc_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_irq_enable_observed;
    ensures called_once: vsf_remapped_adc_irq_enable_observed == 1;
*/
extern void (vsf_adc_irq_enable)(vsf_adc_t * adc, vsf_adc_irq_mask_t irq_mask);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_irq_enable_expected_adc;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_adc_irq_enable_expected_irq_mask;
    requires vsf_remapped_adc_irq_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_irq_enable_observed;
    ensures called_once: vsf_remapped_adc_irq_enable_observed == 1;
*/
void vsf_remapped_adc_irq_enable(vsf_remapped_adc_t * adc, vsf_adc_irq_mask_t irq_mask);

extern vsf_adc_t * vsf_remapped_adc_irq_disable_expected_adc;
extern vsf_adc_irq_mask_t vsf_remapped_adc_irq_disable_expected_irq_mask;
extern unsigned char vsf_remapped_adc_irq_disable_observed;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_irq_disable_expected_adc;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_adc_irq_disable_expected_irq_mask;
    requires vsf_remapped_adc_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_irq_disable_observed;
    ensures called_once: vsf_remapped_adc_irq_disable_observed == 1;
*/
extern void (vsf_adc_irq_disable)(vsf_adc_t * adc, vsf_adc_irq_mask_t irq_mask);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_irq_disable_expected_adc;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_adc_irq_disable_expected_irq_mask;
    requires vsf_remapped_adc_irq_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_irq_disable_observed;
    ensures called_once: vsf_remapped_adc_irq_disable_observed == 1;
*/
void vsf_remapped_adc_irq_disable(vsf_remapped_adc_t * adc, vsf_adc_irq_mask_t irq_mask);

extern vsf_adc_t * vsf_remapped_adc_irq_clear_expected_adc;
extern vsf_adc_irq_mask_t vsf_remapped_adc_irq_clear_expected_irq_mask;
extern unsigned char vsf_remapped_adc_irq_clear_observed;
extern vsf_adc_irq_mask_t vsf_remapped_adc_irq_clear_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_irq_clear_expected_adc;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_adc_irq_clear_expected_irq_mask;
    requires vsf_remapped_adc_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_irq_clear_observed;
    ensures called_once: vsf_remapped_adc_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_irq_clear_backend_result);
*/
extern vsf_adc_irq_mask_t (vsf_adc_irq_clear)(vsf_adc_t * adc, vsf_adc_irq_mask_t irq_mask);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_irq_clear_expected_adc;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_adc_irq_clear_expected_irq_mask;
    requires vsf_remapped_adc_irq_clear_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_irq_clear_observed;
    ensures called_once: vsf_remapped_adc_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_irq_clear_backend_result);
*/
vsf_adc_irq_mask_t vsf_remapped_adc_irq_clear(vsf_remapped_adc_t * adc, vsf_adc_irq_mask_t irq_mask);

extern vsf_adc_t * vsf_remapped_adc_channel_request_once_expected_adc;
extern vsf_adc_channel_cfg_t * vsf_remapped_adc_channel_request_once_expected_channel_cfg;
extern void * vsf_remapped_adc_channel_request_once_expected_buffer;
extern unsigned char vsf_remapped_adc_channel_request_once_observed;
extern vsf_err_t vsf_remapped_adc_channel_request_once_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_channel_request_once_expected_adc;
    requires forwarded_channel_cfg: channel_cfg == vsf_remapped_adc_channel_request_once_expected_channel_cfg;
    requires forwarded_buffer: buffer == vsf_remapped_adc_channel_request_once_expected_buffer;
    requires vsf_remapped_adc_channel_request_once_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_channel_request_once_observed;
    ensures called_once: vsf_remapped_adc_channel_request_once_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_channel_request_once_backend_result);
*/
extern vsf_err_t (vsf_adc_channel_request_once)(vsf_adc_t * adc, vsf_adc_channel_cfg_t * channel_cfg, void * buffer);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_channel_request_once_expected_adc;
    requires forwarded_channel_cfg: channel_cfg == vsf_remapped_adc_channel_request_once_expected_channel_cfg;
    requires forwarded_buffer: buffer == vsf_remapped_adc_channel_request_once_expected_buffer;
    requires vsf_remapped_adc_channel_request_once_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_channel_request_once_observed;
    ensures called_once: vsf_remapped_adc_channel_request_once_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_channel_request_once_backend_result);
*/
vsf_err_t vsf_remapped_adc_channel_request_once(vsf_remapped_adc_t * adc, vsf_adc_channel_cfg_t * channel_cfg, void * buffer);

extern vsf_adc_t * vsf_remapped_adc_channel_config_expected_adc;
extern vsf_adc_channel_cfg_t * vsf_remapped_adc_channel_config_expected_channel_cfgs;
extern uint32_t vsf_remapped_adc_channel_config_expected_channel_cfgs_cnt;
extern unsigned char vsf_remapped_adc_channel_config_observed;
extern vsf_err_t vsf_remapped_adc_channel_config_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_channel_config_expected_adc;
    requires forwarded_channel_cfgs: channel_cfgs == vsf_remapped_adc_channel_config_expected_channel_cfgs;
    requires forwarded_channel_cfgs_cnt: channel_cfgs_cnt == vsf_remapped_adc_channel_config_expected_channel_cfgs_cnt;
    requires vsf_remapped_adc_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_channel_config_observed;
    ensures called_once: vsf_remapped_adc_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_channel_config_backend_result);
*/
extern vsf_err_t (vsf_adc_channel_config)(vsf_adc_t * adc, vsf_adc_channel_cfg_t * channel_cfgs, uint32_t channel_cfgs_cnt);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_channel_config_expected_adc;
    requires forwarded_channel_cfgs: channel_cfgs == vsf_remapped_adc_channel_config_expected_channel_cfgs;
    requires forwarded_channel_cfgs_cnt: channel_cfgs_cnt == vsf_remapped_adc_channel_config_expected_channel_cfgs_cnt;
    requires vsf_remapped_adc_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_channel_config_observed;
    ensures called_once: vsf_remapped_adc_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_channel_config_backend_result);
*/
vsf_err_t vsf_remapped_adc_channel_config(vsf_remapped_adc_t * adc, vsf_adc_channel_cfg_t * channel_cfgs, uint32_t channel_cfgs_cnt);

extern vsf_adc_t * vsf_remapped_adc_channel_request_expected_adc;
extern void * vsf_remapped_adc_channel_request_expected_buffer;
extern uint_fast32_t vsf_remapped_adc_channel_request_expected_count;
extern unsigned char vsf_remapped_adc_channel_request_observed;
extern vsf_err_t vsf_remapped_adc_channel_request_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_channel_request_expected_adc;
    requires forwarded_buffer: buffer == vsf_remapped_adc_channel_request_expected_buffer;
    requires forwarded_count: count == vsf_remapped_adc_channel_request_expected_count;
    requires vsf_remapped_adc_channel_request_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_channel_request_observed;
    ensures called_once: vsf_remapped_adc_channel_request_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_channel_request_backend_result);
*/
extern vsf_err_t (vsf_adc_channel_request)(vsf_adc_t * adc, void * buffer, uint_fast32_t count);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_channel_request_expected_adc;
    requires forwarded_buffer: buffer == vsf_remapped_adc_channel_request_expected_buffer;
    requires forwarded_count: count == vsf_remapped_adc_channel_request_expected_count;
    requires vsf_remapped_adc_channel_request_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_channel_request_observed;
    ensures called_once: vsf_remapped_adc_channel_request_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_channel_request_backend_result);
*/
vsf_err_t vsf_remapped_adc_channel_request(vsf_remapped_adc_t * adc, void * buffer, uint_fast32_t count);

extern vsf_adc_t * vsf_remapped_adc_ctrl_expected_adc;
extern vsf_adc_ctrl_t vsf_remapped_adc_ctrl_expected_ctrl;
extern void * vsf_remapped_adc_ctrl_expected_param;
extern unsigned char vsf_remapped_adc_ctrl_observed;
extern vsf_err_t vsf_remapped_adc_ctrl_backend_result;
/*@
    requires forwarded_adc: adc == vsf_remapped_adc_ctrl_expected_adc;
    requires forwarded_ctrl: ctrl == vsf_remapped_adc_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_adc_ctrl_expected_param;
    requires vsf_remapped_adc_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_ctrl_observed;
    ensures called_once: vsf_remapped_adc_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_ctrl_backend_result);
*/
extern vsf_err_t (vsf_adc_ctrl)(vsf_adc_t * adc, vsf_adc_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(adc);
    requires \valid_read(adc->target);
    requires adc->target == vsf_remapped_adc_ctrl_expected_adc;
    requires forwarded_ctrl: ctrl == vsf_remapped_adc_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_adc_ctrl_expected_param;
    requires vsf_remapped_adc_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_adc_ctrl_observed;
    ensures called_once: vsf_remapped_adc_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_adc_ctrl_backend_result);
*/
vsf_err_t vsf_remapped_adc_ctrl(vsf_remapped_adc_t * adc, vsf_adc_ctrl_t ctrl, void * param);

#include "hal/utilities/remap/adc/vsf_remapped_adc.c"
