#define VSF_I2S_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_i2s_t * vsf_i2s_init_expected_i2s_ptr;
extern vsf_i2s_cfg_t * vsf_i2s_init_expected_cfg_ptr;
extern unsigned char vsf_i2s_init_observed;
extern vsf_err_t vsf_i2s_init_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_init_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_init_expected_cfg_ptr;
    requires vsf_i2s_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_init_observed;
    ensures called_once: vsf_i2s_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_init_backend_result);
*/
extern vsf_err_t vsf_i2s_init_proof_target(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->init == &vsf_i2s_init_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_init_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_init_expected_cfg_ptr;
    requires vsf_i2s_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_init_observed;
    ensures called_once: vsf_i2s_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_init_backend_result);
*/
vsf_err_t vsf_i2s_init(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

extern vsf_i2s_t * vsf_i2s_fini_expected_i2s_ptr;
extern unsigned char vsf_i2s_fini_observed;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_fini_expected_i2s_ptr;
    requires vsf_i2s_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_fini_observed;
    ensures called_once: vsf_i2s_fini_observed == 1;
*/
extern void vsf_i2s_fini_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->fini == &vsf_i2s_fini_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_fini_expected_i2s_ptr;
    requires vsf_i2s_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_fini_observed;
    ensures called_once: vsf_i2s_fini_observed == 1;
*/
void vsf_i2s_fini(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_tx_init_expected_i2s_ptr;
extern vsf_i2s_cfg_t * vsf_i2s_tx_init_expected_cfg_ptr;
extern unsigned char vsf_i2s_tx_init_observed;
extern vsf_err_t vsf_i2s_tx_init_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_tx_init_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_tx_init_expected_cfg_ptr;
    requires vsf_i2s_tx_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_tx_init_observed;
    ensures called_once: vsf_i2s_tx_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_tx_init_backend_result);
*/
extern vsf_err_t vsf_i2s_tx_init_proof_target(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->tx_init == &vsf_i2s_tx_init_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_tx_init_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_tx_init_expected_cfg_ptr;
    requires vsf_i2s_tx_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_tx_init_observed;
    ensures called_once: vsf_i2s_tx_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_tx_init_backend_result);
*/
vsf_err_t vsf_i2s_tx_init(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

extern vsf_i2s_t * vsf_i2s_tx_fini_expected_i2s_ptr;
extern unsigned char vsf_i2s_tx_fini_observed;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_tx_fini_expected_i2s_ptr;
    requires vsf_i2s_tx_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_tx_fini_observed;
    ensures called_once: vsf_i2s_tx_fini_observed == 1;
*/
extern void vsf_i2s_tx_fini_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->tx_fini == &vsf_i2s_tx_fini_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_tx_fini_expected_i2s_ptr;
    requires vsf_i2s_tx_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_tx_fini_observed;
    ensures called_once: vsf_i2s_tx_fini_observed == 1;
*/
void vsf_i2s_tx_fini(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_tx_get_configuration_expected_i2s_ptr;
extern vsf_i2s_cfg_t * vsf_i2s_tx_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_i2s_tx_get_configuration_observed;
extern vsf_err_t vsf_i2s_tx_get_configuration_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_tx_get_configuration_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_tx_get_configuration_expected_cfg_ptr;
    requires vsf_i2s_tx_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_i2s_tx_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_i2s_tx_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_tx_get_configuration_backend_result);
*/
extern vsf_err_t vsf_i2s_tx_get_configuration_proof_target(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->tx_get_configuration == &vsf_i2s_tx_get_configuration_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_tx_get_configuration_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_tx_get_configuration_expected_cfg_ptr;
    requires vsf_i2s_tx_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_i2s_tx_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_i2s_tx_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_tx_get_configuration_backend_result);
*/
vsf_err_t vsf_i2s_tx_get_configuration(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

extern vsf_i2s_t * vsf_i2s_tx_start_expected_i2s_ptr;
extern unsigned char vsf_i2s_tx_start_observed;
extern vsf_err_t vsf_i2s_tx_start_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_tx_start_expected_i2s_ptr;
    requires vsf_i2s_tx_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_tx_start_observed;
    ensures called_once: vsf_i2s_tx_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_tx_start_backend_result);
*/
extern vsf_err_t vsf_i2s_tx_start_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->tx_start == &vsf_i2s_tx_start_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_tx_start_expected_i2s_ptr;
    requires vsf_i2s_tx_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_tx_start_observed;
    ensures called_once: vsf_i2s_tx_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_tx_start_backend_result);
*/
vsf_err_t vsf_i2s_tx_start(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_rx_init_expected_i2s_ptr;
extern vsf_i2s_cfg_t * vsf_i2s_rx_init_expected_cfg_ptr;
extern unsigned char vsf_i2s_rx_init_observed;
extern vsf_err_t vsf_i2s_rx_init_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_rx_init_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_rx_init_expected_cfg_ptr;
    requires vsf_i2s_rx_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_rx_init_observed;
    ensures called_once: vsf_i2s_rx_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_rx_init_backend_result);
*/
extern vsf_err_t vsf_i2s_rx_init_proof_target(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->rx_init == &vsf_i2s_rx_init_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_rx_init_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_rx_init_expected_cfg_ptr;
    requires vsf_i2s_rx_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_rx_init_observed;
    ensures called_once: vsf_i2s_rx_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_rx_init_backend_result);
*/
vsf_err_t vsf_i2s_rx_init(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

extern vsf_i2s_t * vsf_i2s_rx_fini_expected_i2s_ptr;
extern unsigned char vsf_i2s_rx_fini_observed;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_rx_fini_expected_i2s_ptr;
    requires vsf_i2s_rx_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_rx_fini_observed;
    ensures called_once: vsf_i2s_rx_fini_observed == 1;
*/
extern void vsf_i2s_rx_fini_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->rx_fini == &vsf_i2s_rx_fini_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_rx_fini_expected_i2s_ptr;
    requires vsf_i2s_rx_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_rx_fini_observed;
    ensures called_once: vsf_i2s_rx_fini_observed == 1;
*/
void vsf_i2s_rx_fini(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_rx_get_configuration_expected_i2s_ptr;
extern vsf_i2s_cfg_t * vsf_i2s_rx_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_i2s_rx_get_configuration_observed;
extern vsf_err_t vsf_i2s_rx_get_configuration_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_rx_get_configuration_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_rx_get_configuration_expected_cfg_ptr;
    requires vsf_i2s_rx_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_i2s_rx_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_i2s_rx_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_rx_get_configuration_backend_result);
*/
extern vsf_err_t vsf_i2s_rx_get_configuration_proof_target(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->rx_get_configuration == &vsf_i2s_rx_get_configuration_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_rx_get_configuration_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_rx_get_configuration_expected_cfg_ptr;
    requires vsf_i2s_rx_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_i2s_rx_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_i2s_rx_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_rx_get_configuration_backend_result);
*/
vsf_err_t vsf_i2s_rx_get_configuration(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

extern vsf_i2s_t * vsf_i2s_rx_start_expected_i2s_ptr;
extern unsigned char vsf_i2s_rx_start_observed;
extern vsf_err_t vsf_i2s_rx_start_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_rx_start_expected_i2s_ptr;
    requires vsf_i2s_rx_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_rx_start_observed;
    ensures called_once: vsf_i2s_rx_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_rx_start_backend_result);
*/
extern vsf_err_t vsf_i2s_rx_start_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->rx_start == &vsf_i2s_rx_start_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_rx_start_expected_i2s_ptr;
    requires vsf_i2s_rx_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_rx_start_observed;
    ensures called_once: vsf_i2s_rx_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_rx_start_backend_result);
*/
vsf_err_t vsf_i2s_rx_start(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_enable_expected_i2s_ptr;
extern unsigned char vsf_i2s_enable_observed;
extern fsm_rt_t vsf_i2s_enable_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_enable_expected_i2s_ptr;
    requires vsf_i2s_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_enable_observed;
    ensures called_once: vsf_i2s_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_enable_backend_result);
*/
extern fsm_rt_t vsf_i2s_enable_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->enable == &vsf_i2s_enable_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_enable_expected_i2s_ptr;
    requires vsf_i2s_enable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_enable_observed;
    ensures called_once: vsf_i2s_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_enable_backend_result);
*/
fsm_rt_t vsf_i2s_enable(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_disable_expected_i2s_ptr;
extern unsigned char vsf_i2s_disable_observed;
extern fsm_rt_t vsf_i2s_disable_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_disable_expected_i2s_ptr;
    requires vsf_i2s_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_disable_observed;
    ensures called_once: vsf_i2s_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_disable_backend_result);
*/
extern fsm_rt_t vsf_i2s_disable_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->disable == &vsf_i2s_disable_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_disable_expected_i2s_ptr;
    requires vsf_i2s_disable_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_disable_observed;
    ensures called_once: vsf_i2s_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_disable_backend_result);
*/
fsm_rt_t vsf_i2s_disable(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_status_expected_i2s_ptr;
extern unsigned char vsf_i2s_status_observed;
extern vsf_i2s_status_t vsf_i2s_status_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_status_expected_i2s_ptr;
    requires vsf_i2s_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_status_observed;
    ensures called_once: vsf_i2s_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_status_backend_result);
*/
extern vsf_i2s_status_t vsf_i2s_status_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->status == &vsf_i2s_status_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_status_expected_i2s_ptr;
    requires vsf_i2s_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_status_observed;
    ensures called_once: vsf_i2s_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_status_backend_result);
*/
vsf_i2s_status_t vsf_i2s_status(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_capability_expected_i2s_ptr;
extern unsigned char vsf_i2s_capability_observed;
extern vsf_i2s_capability_t vsf_i2s_capability_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_capability_expected_i2s_ptr;
    requires vsf_i2s_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_capability_observed;
    ensures called_once: vsf_i2s_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_capability_backend_result);
*/
extern vsf_i2s_capability_t vsf_i2s_capability_proof_target(vsf_i2s_t * i2s_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->capability == &vsf_i2s_capability_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_capability_expected_i2s_ptr;
    requires vsf_i2s_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_capability_observed;
    ensures called_once: vsf_i2s_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_capability_backend_result);
*/
vsf_i2s_capability_t vsf_i2s_capability(vsf_i2s_t * i2s_ptr);

extern vsf_i2s_t * vsf_i2s_get_configuration_expected_i2s_ptr;
extern vsf_i2s_cfg_t * vsf_i2s_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_i2s_get_configuration_observed;
extern vsf_err_t vsf_i2s_get_configuration_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_get_configuration_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_get_configuration_expected_cfg_ptr;
    requires vsf_i2s_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_i2s_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_i2s_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_get_configuration_backend_result);
*/
extern vsf_err_t vsf_i2s_get_configuration_proof_target(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->get_configuration == &vsf_i2s_get_configuration_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_get_configuration_expected_i2s_ptr;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_i2s_get_configuration_expected_cfg_ptr;
    requires vsf_i2s_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_i2s_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_i2s_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_get_configuration_backend_result);
*/
vsf_err_t vsf_i2s_get_configuration(vsf_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

extern vsf_i2s_t * vsf_i2s_ctrl_expected_i2s_ptr;
extern vsf_i2s_ctrl_t vsf_i2s_ctrl_expected_ctrl;
extern void * vsf_i2s_ctrl_expected_param;
extern unsigned char vsf_i2s_ctrl_observed;
extern vsf_err_t vsf_i2s_ctrl_backend_result;
/*@
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_ctrl_expected_i2s_ptr;
    requires forwarded_ctrl: ctrl == vsf_i2s_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_i2s_ctrl_expected_param;
    requires vsf_i2s_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_ctrl_observed;
    ensures called_once: vsf_i2s_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_ctrl_backend_result);
*/
extern vsf_err_t vsf_i2s_ctrl_proof_target(vsf_i2s_t * i2s_ptr, vsf_i2s_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(i2s_ptr);
    requires \valid_read(i2s_ptr->op);
    requires i2s_ptr->op->ctrl == &vsf_i2s_ctrl_proof_target;
    requires forwarded_i2s_ptr: i2s_ptr == vsf_i2s_ctrl_expected_i2s_ptr;
    requires forwarded_ctrl: ctrl == vsf_i2s_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_i2s_ctrl_expected_param;
    requires vsf_i2s_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_i2s_ctrl_observed;
    ensures called_once: vsf_i2s_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_i2s_ctrl_backend_result);
*/
vsf_err_t vsf_i2s_ctrl(vsf_i2s_t * i2s_ptr, vsf_i2s_ctrl_t ctrl, void * param);

#include "hal/driver/common/i2s/i2s_common.c"
