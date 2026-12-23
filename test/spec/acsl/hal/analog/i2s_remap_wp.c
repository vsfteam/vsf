#define VSF_I2S_CFG_FUNCTION_RENAME DISABLED
#define VSF_REMAPPED_I2S_CFG_FUNCTION_RENAME DISABLED
#define __VSF_REMAPPED_I2S_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"
#include "hal/utilities/remap/i2s/vsf_remapped_i2s.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_i2s_t * vsf_remapped_i2s_init_expected_i2s;
extern vsf_i2s_cfg_t * vsf_remapped_i2s_init_expected_i2s_cfg;
extern unsigned char vsf_remapped_i2s_init_observed;
extern vsf_err_t vsf_remapped_i2s_init_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_init_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_init_expected_i2s_cfg;
    requires vsf_remapped_i2s_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_init_observed;
    ensures called_once: vsf_remapped_i2s_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_init_backend_result);
*/
extern vsf_err_t (vsf_i2s_init)(vsf_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_init_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_init_expected_i2s_cfg;
    requires vsf_remapped_i2s_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_init_observed;
    ensures called_once: vsf_remapped_i2s_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_init_backend_result);
*/
vsf_err_t vsf_remapped_i2s_init(vsf_remapped_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

extern vsf_i2s_t * vsf_remapped_i2s_fini_expected_i2s;
extern unsigned char vsf_remapped_i2s_fini_observed;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_fini_expected_i2s;
    requires vsf_remapped_i2s_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_fini_observed;
    ensures called_once: vsf_remapped_i2s_fini_observed == 1;
*/
extern void (vsf_i2s_fini)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_fini_expected_i2s;
    requires vsf_remapped_i2s_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_fini_observed;
    ensures called_once: vsf_remapped_i2s_fini_observed == 1;
*/
void vsf_remapped_i2s_fini(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_get_configuration_expected_i2s;
extern vsf_i2s_cfg_t * vsf_remapped_i2s_get_configuration_expected_i2s_cfg;
extern unsigned char vsf_remapped_i2s_get_configuration_observed;
extern vsf_err_t vsf_remapped_i2s_get_configuration_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_get_configuration_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_get_configuration_expected_i2s_cfg;
    requires vsf_remapped_i2s_get_configuration_observed == 0;
    requires \valid(i2s_cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_get_configuration_observed, *i2s_cfg;
    ensures called_once: vsf_remapped_i2s_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_i2s_get_configuration)(vsf_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_get_configuration_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_get_configuration_expected_i2s_cfg;
    requires vsf_remapped_i2s_get_configuration_observed == 0;
    requires \valid(i2s_cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_get_configuration_observed, *i2s_cfg;
    ensures called_once: vsf_remapped_i2s_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_i2s_get_configuration(vsf_remapped_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

extern vsf_i2s_t * vsf_remapped_i2s_tx_init_expected_i2s;
extern vsf_i2s_cfg_t * vsf_remapped_i2s_tx_init_expected_i2s_cfg;
extern unsigned char vsf_remapped_i2s_tx_init_observed;
extern vsf_err_t vsf_remapped_i2s_tx_init_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_tx_init_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_tx_init_expected_i2s_cfg;
    requires vsf_remapped_i2s_tx_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_tx_init_observed;
    ensures called_once: vsf_remapped_i2s_tx_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_tx_init_backend_result);
*/
extern vsf_err_t (vsf_i2s_tx_init)(vsf_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_tx_init_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_tx_init_expected_i2s_cfg;
    requires vsf_remapped_i2s_tx_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_tx_init_observed;
    ensures called_once: vsf_remapped_i2s_tx_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_tx_init_backend_result);
*/
vsf_err_t vsf_remapped_i2s_tx_init(vsf_remapped_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

extern vsf_i2s_t * vsf_remapped_i2s_tx_fini_expected_i2s;
extern unsigned char vsf_remapped_i2s_tx_fini_observed;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_tx_fini_expected_i2s;
    requires vsf_remapped_i2s_tx_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_tx_fini_observed;
    ensures called_once: vsf_remapped_i2s_tx_fini_observed == 1;
*/
extern void (vsf_i2s_tx_fini)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_tx_fini_expected_i2s;
    requires vsf_remapped_i2s_tx_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_tx_fini_observed;
    ensures called_once: vsf_remapped_i2s_tx_fini_observed == 1;
*/
void vsf_remapped_i2s_tx_fini(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_tx_get_configuration_expected_i2s;
extern vsf_i2s_cfg_t * vsf_remapped_i2s_tx_get_configuration_expected_i2s_cfg;
extern unsigned char vsf_remapped_i2s_tx_get_configuration_observed;
extern vsf_err_t vsf_remapped_i2s_tx_get_configuration_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_tx_get_configuration_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_tx_get_configuration_expected_i2s_cfg;
    requires vsf_remapped_i2s_tx_get_configuration_observed == 0;
    requires \valid(i2s_cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_tx_get_configuration_observed, *i2s_cfg;
    ensures called_once: vsf_remapped_i2s_tx_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_tx_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_i2s_tx_get_configuration)(vsf_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_tx_get_configuration_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_tx_get_configuration_expected_i2s_cfg;
    requires vsf_remapped_i2s_tx_get_configuration_observed == 0;
    requires \valid(i2s_cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_tx_get_configuration_observed, *i2s_cfg;
    ensures called_once: vsf_remapped_i2s_tx_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_tx_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_i2s_tx_get_configuration(vsf_remapped_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

extern vsf_i2s_t * vsf_remapped_i2s_tx_start_expected_i2s;
extern unsigned char vsf_remapped_i2s_tx_start_observed;
extern vsf_err_t vsf_remapped_i2s_tx_start_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_tx_start_expected_i2s;
    requires vsf_remapped_i2s_tx_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_tx_start_observed;
    ensures called_once: vsf_remapped_i2s_tx_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_tx_start_backend_result);
*/
extern vsf_err_t (vsf_i2s_tx_start)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_tx_start_expected_i2s;
    requires vsf_remapped_i2s_tx_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_tx_start_observed;
    ensures called_once: vsf_remapped_i2s_tx_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_tx_start_backend_result);
*/
vsf_err_t vsf_remapped_i2s_tx_start(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_rx_init_expected_i2s;
extern vsf_i2s_cfg_t * vsf_remapped_i2s_rx_init_expected_i2s_cfg;
extern unsigned char vsf_remapped_i2s_rx_init_observed;
extern vsf_err_t vsf_remapped_i2s_rx_init_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_rx_init_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_rx_init_expected_i2s_cfg;
    requires vsf_remapped_i2s_rx_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_rx_init_observed;
    ensures called_once: vsf_remapped_i2s_rx_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_rx_init_backend_result);
*/
extern vsf_err_t (vsf_i2s_rx_init)(vsf_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_rx_init_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_rx_init_expected_i2s_cfg;
    requires vsf_remapped_i2s_rx_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_rx_init_observed;
    ensures called_once: vsf_remapped_i2s_rx_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_rx_init_backend_result);
*/
vsf_err_t vsf_remapped_i2s_rx_init(vsf_remapped_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

extern vsf_i2s_t * vsf_remapped_i2s_rx_fini_expected_i2s;
extern unsigned char vsf_remapped_i2s_rx_fini_observed;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_rx_fini_expected_i2s;
    requires vsf_remapped_i2s_rx_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_rx_fini_observed;
    ensures called_once: vsf_remapped_i2s_rx_fini_observed == 1;
*/
extern void (vsf_i2s_rx_fini)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_rx_fini_expected_i2s;
    requires vsf_remapped_i2s_rx_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_rx_fini_observed;
    ensures called_once: vsf_remapped_i2s_rx_fini_observed == 1;
*/
void vsf_remapped_i2s_rx_fini(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_rx_get_configuration_expected_i2s;
extern vsf_i2s_cfg_t * vsf_remapped_i2s_rx_get_configuration_expected_i2s_cfg;
extern unsigned char vsf_remapped_i2s_rx_get_configuration_observed;
extern vsf_err_t vsf_remapped_i2s_rx_get_configuration_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_rx_get_configuration_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_rx_get_configuration_expected_i2s_cfg;
    requires vsf_remapped_i2s_rx_get_configuration_observed == 0;
    requires \valid(i2s_cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_rx_get_configuration_observed, *i2s_cfg;
    ensures called_once: vsf_remapped_i2s_rx_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_rx_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_i2s_rx_get_configuration)(vsf_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_rx_get_configuration_expected_i2s;
    requires forwarded_i2s_cfg: i2s_cfg == vsf_remapped_i2s_rx_get_configuration_expected_i2s_cfg;
    requires vsf_remapped_i2s_rx_get_configuration_observed == 0;
    requires \valid(i2s_cfg);
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_rx_get_configuration_observed, *i2s_cfg;
    ensures called_once: vsf_remapped_i2s_rx_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_rx_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_i2s_rx_get_configuration(vsf_remapped_i2s_t * i2s, vsf_i2s_cfg_t * i2s_cfg);

extern vsf_i2s_t * vsf_remapped_i2s_rx_start_expected_i2s;
extern unsigned char vsf_remapped_i2s_rx_start_observed;
extern vsf_err_t vsf_remapped_i2s_rx_start_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_rx_start_expected_i2s;
    requires vsf_remapped_i2s_rx_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_rx_start_observed;
    ensures called_once: vsf_remapped_i2s_rx_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_rx_start_backend_result);
*/
extern vsf_err_t (vsf_i2s_rx_start)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_rx_start_expected_i2s;
    requires vsf_remapped_i2s_rx_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_rx_start_observed;
    ensures called_once: vsf_remapped_i2s_rx_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_rx_start_backend_result);
*/
vsf_err_t vsf_remapped_i2s_rx_start(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_enable_expected_i2s;
extern unsigned char vsf_remapped_i2s_enable_observed;
extern fsm_rt_t vsf_remapped_i2s_enable_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_enable_expected_i2s;
    requires vsf_remapped_i2s_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_enable_observed;
    ensures called_once: vsf_remapped_i2s_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_enable_backend_result);
*/
extern fsm_rt_t (vsf_i2s_enable)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_enable_expected_i2s;
    requires vsf_remapped_i2s_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_enable_observed;
    ensures called_once: vsf_remapped_i2s_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_enable_backend_result);
*/
fsm_rt_t vsf_remapped_i2s_enable(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_disable_expected_i2s;
extern unsigned char vsf_remapped_i2s_disable_observed;
extern fsm_rt_t vsf_remapped_i2s_disable_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_disable_expected_i2s;
    requires vsf_remapped_i2s_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_disable_observed;
    ensures called_once: vsf_remapped_i2s_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_disable_backend_result);
*/
extern fsm_rt_t (vsf_i2s_disable)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_disable_expected_i2s;
    requires vsf_remapped_i2s_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_disable_observed;
    ensures called_once: vsf_remapped_i2s_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_disable_backend_result);
*/
fsm_rt_t vsf_remapped_i2s_disable(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_status_expected_i2s;
extern unsigned char vsf_remapped_i2s_status_observed;
extern vsf_i2s_status_t vsf_remapped_i2s_status_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_status_expected_i2s;
    requires vsf_remapped_i2s_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_status_observed;
    ensures called_once: vsf_remapped_i2s_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_status_backend_result);
*/
extern vsf_i2s_status_t (vsf_i2s_status)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_status_expected_i2s;
    requires vsf_remapped_i2s_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_status_observed;
    ensures called_once: vsf_remapped_i2s_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_status_backend_result);
*/
vsf_i2s_status_t vsf_remapped_i2s_status(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_capability_expected_i2s;
extern unsigned char vsf_remapped_i2s_capability_observed;
extern vsf_i2s_capability_t vsf_remapped_i2s_capability_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_capability_expected_i2s;
    requires vsf_remapped_i2s_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_capability_observed;
    ensures called_once: vsf_remapped_i2s_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_capability_backend_result);
*/
extern vsf_i2s_capability_t (vsf_i2s_capability)(vsf_i2s_t * i2s);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_capability_expected_i2s;
    requires vsf_remapped_i2s_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_capability_observed;
    ensures called_once: vsf_remapped_i2s_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_capability_backend_result);
*/
vsf_i2s_capability_t vsf_remapped_i2s_capability(vsf_remapped_i2s_t * i2s);

extern vsf_i2s_t * vsf_remapped_i2s_ctrl_expected_i2s;
extern vsf_i2s_ctrl_t vsf_remapped_i2s_ctrl_expected_ctrl;
extern void * vsf_remapped_i2s_ctrl_expected_param;
extern unsigned char vsf_remapped_i2s_ctrl_observed;
extern vsf_err_t vsf_remapped_i2s_ctrl_backend_result;
/*@
    requires forwarded_i2s: i2s == vsf_remapped_i2s_ctrl_expected_i2s;
    requires forwarded_ctrl: ctrl == vsf_remapped_i2s_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_i2s_ctrl_expected_param;
    requires vsf_remapped_i2s_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_ctrl_observed;
    ensures called_once: vsf_remapped_i2s_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_ctrl_backend_result);
*/
extern vsf_err_t (vsf_i2s_ctrl)(vsf_i2s_t * i2s, vsf_i2s_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(i2s);
    requires \valid_read(i2s->target);
    requires i2s->target == vsf_remapped_i2s_ctrl_expected_i2s;
    requires forwarded_ctrl: ctrl == vsf_remapped_i2s_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_i2s_ctrl_expected_param;
    requires vsf_remapped_i2s_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_i2s_ctrl_observed;
    ensures called_once: vsf_remapped_i2s_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_i2s_ctrl_backend_result);
*/
vsf_err_t vsf_remapped_i2s_ctrl(vsf_remapped_i2s_t * i2s, vsf_i2s_ctrl_t ctrl, void * param);

#include "hal/utilities/remap/i2s/vsf_remapped_i2s.c"
