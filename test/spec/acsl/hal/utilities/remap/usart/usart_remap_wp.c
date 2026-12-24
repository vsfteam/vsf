/* @acsl-json {"unit": "bus_remap_usart", "description": "Remapped USART forwarding including ctrl delegation WP/RTE + ctrl_self_recurse mutant", "mode": "wp", "cpp_args": ["-Isource/hal/utilities/remap/usart"], "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["vsf_remapped_usart_init", "vsf_remapped_usart_fini", "vsf_remapped_usart_get_configuration", "vsf_remapped_usart_enable", "vsf_remapped_usart_disable", "vsf_remapped_usart_irq_enable", "vsf_remapped_usart_irq_disable", "vsf_remapped_usart_irq_clear", "vsf_remapped_usart_status", "vsf_remapped_usart_capability", "vsf_remapped_usart_rxfifo_get_data_count", "vsf_remapped_usart_rxfifo_read", "vsf_remapped_usart_txfifo_get_free_count", "vsf_remapped_usart_txfifo_write", "vsf_remapped_usart_request_rx", "vsf_remapped_usart_request_tx", "vsf_remapped_usart_cancel_rx", "vsf_remapped_usart_cancel_tx", "vsf_remapped_usart_get_rx_count", "vsf_remapped_usart_get_tx_count", "vsf_remapped_usart_ctrl"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "ctrl_self_recurse", "file": "source/hal/utilities/remap/usart/vsf_remapped_usart.c", "old": "    return vsf_usart_ctrl(usart_ptr->target, ctrl, param);", "new": "    return vsf_usart_ctrl(&usart_ptr->use_as__vsf_usart_t, ctrl, param);"}]} */
#define VSF_USART_CFG_FUNCTION_RENAME DISABLED
#define VSF_REMAPPED_USART_CFG_FUNCTION_RENAME DISABLED
#define __VSF_REMAPPED_USART_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"
#include "hal/utilities/remap/usart/vsf_remapped_usart.h"

extern unsigned char bus_dispatch_backend_state;

extern vsf_usart_t * vsf_remapped_usart_init_expected_usart;
extern vsf_usart_cfg_t * vsf_remapped_usart_init_expected_cfg;
extern unsigned char vsf_remapped_usart_init_observed;
extern vsf_err_t vsf_remapped_usart_init_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_init_expected_usart;
    requires forwarded_cfg: cfg == vsf_remapped_usart_init_expected_cfg;
    requires vsf_remapped_usart_init_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_init_observed;
    ensures called_once: vsf_remapped_usart_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_init_backend_result);
*/
extern vsf_err_t (vsf_usart_init)(vsf_usart_t * usart, vsf_usart_cfg_t * cfg);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_init_expected_usart;
    requires forwarded_cfg: cfg == vsf_remapped_usart_init_expected_cfg;
    requires vsf_remapped_usart_init_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_init_observed;
    ensures called_once: vsf_remapped_usart_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_init_backend_result);
*/
vsf_err_t vsf_remapped_usart_init(vsf_remapped_usart_t * usart, vsf_usart_cfg_t * cfg);

extern vsf_usart_t * vsf_remapped_usart_fini_expected_usart;
extern unsigned char vsf_remapped_usart_fini_observed;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_fini_expected_usart;
    requires vsf_remapped_usart_fini_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_fini_observed;
    ensures called_once: vsf_remapped_usart_fini_observed == 1;
*/
extern void (vsf_usart_fini)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_fini_expected_usart;
    requires vsf_remapped_usart_fini_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_fini_observed;
    ensures called_once: vsf_remapped_usart_fini_observed == 1;
*/
void vsf_remapped_usart_fini(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_get_configuration_expected_usart;
extern vsf_usart_cfg_t * vsf_remapped_usart_get_configuration_expected_cfg;
extern unsigned char vsf_remapped_usart_get_configuration_observed;
extern vsf_err_t vsf_remapped_usart_get_configuration_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_get_configuration_expected_usart;
    requires forwarded_cfg: cfg == vsf_remapped_usart_get_configuration_expected_cfg;
    requires vsf_remapped_usart_get_configuration_observed == 0;
    requires \valid(cfg);
    assigns bus_dispatch_backend_state, vsf_remapped_usart_get_configuration_observed, *cfg;
    ensures called_once: vsf_remapped_usart_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_usart_get_configuration)(vsf_usart_t * usart, vsf_usart_cfg_t * cfg);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_get_configuration_expected_usart;
    requires forwarded_cfg: cfg == vsf_remapped_usart_get_configuration_expected_cfg;
    requires vsf_remapped_usart_get_configuration_observed == 0;
    requires \valid(cfg);
    assigns bus_dispatch_backend_state, vsf_remapped_usart_get_configuration_observed, *cfg;
    ensures called_once: vsf_remapped_usart_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_usart_get_configuration(vsf_remapped_usart_t * usart, vsf_usart_cfg_t * cfg);

extern vsf_usart_t * vsf_remapped_usart_enable_expected_usart;
extern unsigned char vsf_remapped_usart_enable_observed;
extern fsm_rt_t vsf_remapped_usart_enable_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_enable_expected_usart;
    requires vsf_remapped_usart_enable_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_enable_observed;
    ensures called_once: vsf_remapped_usart_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_enable_backend_result);
*/
extern fsm_rt_t (vsf_usart_enable)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_enable_expected_usart;
    requires vsf_remapped_usart_enable_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_enable_observed;
    ensures called_once: vsf_remapped_usart_enable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_enable_backend_result);
*/
fsm_rt_t vsf_remapped_usart_enable(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_disable_expected_usart;
extern unsigned char vsf_remapped_usart_disable_observed;
extern fsm_rt_t vsf_remapped_usart_disable_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_disable_expected_usart;
    requires vsf_remapped_usart_disable_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_disable_observed;
    ensures called_once: vsf_remapped_usart_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_disable_backend_result);
*/
extern fsm_rt_t (vsf_usart_disable)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_disable_expected_usart;
    requires vsf_remapped_usart_disable_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_disable_observed;
    ensures called_once: vsf_remapped_usart_disable_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_disable_backend_result);
*/
fsm_rt_t vsf_remapped_usart_disable(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_irq_enable_expected_usart;
extern vsf_usart_irq_mask_t vsf_remapped_usart_irq_enable_expected_irq_mask;
extern unsigned char vsf_remapped_usart_irq_enable_observed;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_irq_enable_expected_usart;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_usart_irq_enable_expected_irq_mask;
    requires vsf_remapped_usart_irq_enable_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_irq_enable_observed;
    ensures called_once: vsf_remapped_usart_irq_enable_observed == 1;
*/
extern void (vsf_usart_irq_enable)(vsf_usart_t * usart, vsf_usart_irq_mask_t irq_mask);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_irq_enable_expected_usart;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_usart_irq_enable_expected_irq_mask;
    requires vsf_remapped_usart_irq_enable_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_irq_enable_observed;
    ensures called_once: vsf_remapped_usart_irq_enable_observed == 1;
*/
void vsf_remapped_usart_irq_enable(vsf_remapped_usart_t * usart, vsf_usart_irq_mask_t irq_mask);

extern vsf_usart_t * vsf_remapped_usart_irq_disable_expected_usart;
extern vsf_usart_irq_mask_t vsf_remapped_usart_irq_disable_expected_irq_mask;
extern unsigned char vsf_remapped_usart_irq_disable_observed;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_irq_disable_expected_usart;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_usart_irq_disable_expected_irq_mask;
    requires vsf_remapped_usart_irq_disable_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_irq_disable_observed;
    ensures called_once: vsf_remapped_usart_irq_disable_observed == 1;
*/
extern void (vsf_usart_irq_disable)(vsf_usart_t * usart, vsf_usart_irq_mask_t irq_mask);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_irq_disable_expected_usart;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_usart_irq_disable_expected_irq_mask;
    requires vsf_remapped_usart_irq_disable_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_irq_disable_observed;
    ensures called_once: vsf_remapped_usart_irq_disable_observed == 1;
*/
void vsf_remapped_usart_irq_disable(vsf_remapped_usart_t * usart, vsf_usart_irq_mask_t irq_mask);

extern vsf_usart_t * vsf_remapped_usart_irq_clear_expected_usart;
extern vsf_usart_irq_mask_t vsf_remapped_usart_irq_clear_expected_irq_mask;
extern unsigned char vsf_remapped_usart_irq_clear_observed;
extern vsf_usart_irq_mask_t vsf_remapped_usart_irq_clear_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_irq_clear_expected_usart;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_usart_irq_clear_expected_irq_mask;
    requires vsf_remapped_usart_irq_clear_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_irq_clear_observed;
    ensures called_once: vsf_remapped_usart_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_irq_clear_backend_result);
*/
extern vsf_usart_irq_mask_t (vsf_usart_irq_clear)(vsf_usart_t * usart, vsf_usart_irq_mask_t irq_mask);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_irq_clear_expected_usart;
    requires forwarded_irq_mask: irq_mask == vsf_remapped_usart_irq_clear_expected_irq_mask;
    requires vsf_remapped_usart_irq_clear_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_irq_clear_observed;
    ensures called_once: vsf_remapped_usart_irq_clear_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_irq_clear_backend_result);
*/
vsf_usart_irq_mask_t vsf_remapped_usart_irq_clear(vsf_remapped_usart_t * usart, vsf_usart_irq_mask_t irq_mask);

extern vsf_usart_t * vsf_remapped_usart_status_expected_usart;
extern unsigned char vsf_remapped_usart_status_observed;
extern vsf_usart_status_t vsf_remapped_usart_status_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_status_expected_usart;
    requires vsf_remapped_usart_status_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_status_observed;
    ensures called_once: vsf_remapped_usart_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_status_backend_result);
*/
extern vsf_usart_status_t (vsf_usart_status)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_status_expected_usart;
    requires vsf_remapped_usart_status_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_status_observed;
    ensures called_once: vsf_remapped_usart_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_status_backend_result);
*/
vsf_usart_status_t vsf_remapped_usart_status(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_capability_expected_usart;
extern unsigned char vsf_remapped_usart_capability_observed;
extern vsf_usart_capability_t vsf_remapped_usart_capability_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_capability_expected_usart;
    requires vsf_remapped_usart_capability_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_capability_observed;
    ensures called_once: vsf_remapped_usart_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_capability_backend_result);
*/
extern vsf_usart_capability_t (vsf_usart_capability)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_capability_expected_usart;
    requires vsf_remapped_usart_capability_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_capability_observed;
    ensures called_once: vsf_remapped_usart_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_capability_backend_result);
*/
vsf_usart_capability_t vsf_remapped_usart_capability(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_rxfifo_get_data_count_expected_usart;
extern unsigned char vsf_remapped_usart_rxfifo_get_data_count_observed;
extern uint_fast32_t vsf_remapped_usart_rxfifo_get_data_count_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_rxfifo_get_data_count_expected_usart;
    requires vsf_remapped_usart_rxfifo_get_data_count_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_rxfifo_get_data_count_observed;
    ensures called_once: vsf_remapped_usart_rxfifo_get_data_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_rxfifo_get_data_count_backend_result);
*/
extern uint_fast32_t (vsf_usart_rxfifo_get_data_count)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_rxfifo_get_data_count_expected_usart;
    requires vsf_remapped_usart_rxfifo_get_data_count_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_rxfifo_get_data_count_observed;
    ensures called_once: vsf_remapped_usart_rxfifo_get_data_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_rxfifo_get_data_count_backend_result);
*/
uint_fast32_t vsf_remapped_usart_rxfifo_get_data_count(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_rxfifo_read_expected_usart;
extern void * vsf_remapped_usart_rxfifo_read_expected_buffer;
extern uint_fast32_t vsf_remapped_usart_rxfifo_read_expected_count;
extern unsigned char vsf_remapped_usart_rxfifo_read_observed;
extern uint_fast32_t vsf_remapped_usart_rxfifo_read_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_rxfifo_read_expected_usart;
    requires forwarded_buffer: buffer == vsf_remapped_usart_rxfifo_read_expected_buffer;
    requires forwarded_count: count == vsf_remapped_usart_rxfifo_read_expected_count;
    requires vsf_remapped_usart_rxfifo_read_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_rxfifo_read_observed;
    ensures called_once: vsf_remapped_usart_rxfifo_read_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_rxfifo_read_backend_result);
*/
extern uint_fast32_t (vsf_usart_rxfifo_read)(vsf_usart_t * usart, void * buffer, uint_fast32_t count);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_rxfifo_read_expected_usart;
    requires forwarded_buffer: buffer == vsf_remapped_usart_rxfifo_read_expected_buffer;
    requires forwarded_count: count == vsf_remapped_usart_rxfifo_read_expected_count;
    requires vsf_remapped_usart_rxfifo_read_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_rxfifo_read_observed;
    ensures called_once: vsf_remapped_usart_rxfifo_read_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_rxfifo_read_backend_result);
*/
uint_fast32_t vsf_remapped_usart_rxfifo_read(vsf_remapped_usart_t * usart, void * buffer, uint_fast32_t count);

extern vsf_usart_t * vsf_remapped_usart_txfifo_get_free_count_expected_usart;
extern unsigned char vsf_remapped_usart_txfifo_get_free_count_observed;
extern uint_fast32_t vsf_remapped_usart_txfifo_get_free_count_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_txfifo_get_free_count_expected_usart;
    requires vsf_remapped_usart_txfifo_get_free_count_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_txfifo_get_free_count_observed;
    ensures called_once: vsf_remapped_usart_txfifo_get_free_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_txfifo_get_free_count_backend_result);
*/
extern uint_fast32_t (vsf_usart_txfifo_get_free_count)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_txfifo_get_free_count_expected_usart;
    requires vsf_remapped_usart_txfifo_get_free_count_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_txfifo_get_free_count_observed;
    ensures called_once: vsf_remapped_usart_txfifo_get_free_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_txfifo_get_free_count_backend_result);
*/
uint_fast32_t vsf_remapped_usart_txfifo_get_free_count(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_txfifo_write_expected_usart;
extern void * vsf_remapped_usart_txfifo_write_expected_buffer;
extern uint_fast32_t vsf_remapped_usart_txfifo_write_expected_count;
extern unsigned char vsf_remapped_usart_txfifo_write_observed;
extern uint_fast32_t vsf_remapped_usart_txfifo_write_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_txfifo_write_expected_usart;
    requires forwarded_buffer: buffer == vsf_remapped_usart_txfifo_write_expected_buffer;
    requires forwarded_count: count == vsf_remapped_usart_txfifo_write_expected_count;
    requires vsf_remapped_usart_txfifo_write_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_txfifo_write_observed;
    ensures called_once: vsf_remapped_usart_txfifo_write_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_txfifo_write_backend_result);
*/
extern uint_fast32_t (vsf_usart_txfifo_write)(vsf_usart_t * usart, void * buffer, uint_fast32_t count);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_txfifo_write_expected_usart;
    requires forwarded_buffer: buffer == vsf_remapped_usart_txfifo_write_expected_buffer;
    requires forwarded_count: count == vsf_remapped_usart_txfifo_write_expected_count;
    requires vsf_remapped_usart_txfifo_write_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_txfifo_write_observed;
    ensures called_once: vsf_remapped_usart_txfifo_write_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_txfifo_write_backend_result);
*/
uint_fast32_t vsf_remapped_usart_txfifo_write(vsf_remapped_usart_t * usart, void * buffer, uint_fast32_t count);

extern vsf_usart_t * vsf_remapped_usart_request_rx_expected_usart;
extern void * vsf_remapped_usart_request_rx_expected_buffer;
extern uint_fast32_t vsf_remapped_usart_request_rx_expected_count;
extern unsigned char vsf_remapped_usart_request_rx_observed;
extern vsf_err_t vsf_remapped_usart_request_rx_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_request_rx_expected_usart;
    requires forwarded_buffer: buffer == vsf_remapped_usart_request_rx_expected_buffer;
    requires forwarded_count: count == vsf_remapped_usart_request_rx_expected_count;
    requires vsf_remapped_usart_request_rx_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_request_rx_observed;
    ensures called_once: vsf_remapped_usart_request_rx_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_request_rx_backend_result);
*/
extern vsf_err_t (vsf_usart_request_rx)(vsf_usart_t * usart, void * buffer, uint_fast32_t count);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_request_rx_expected_usart;
    requires forwarded_buffer: buffer == vsf_remapped_usart_request_rx_expected_buffer;
    requires forwarded_count: count == vsf_remapped_usart_request_rx_expected_count;
    requires vsf_remapped_usart_request_rx_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_request_rx_observed;
    ensures called_once: vsf_remapped_usart_request_rx_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_request_rx_backend_result);
*/
vsf_err_t vsf_remapped_usart_request_rx(vsf_remapped_usart_t * usart, void * buffer, uint_fast32_t count);

extern vsf_usart_t * vsf_remapped_usart_request_tx_expected_usart;
extern void * vsf_remapped_usart_request_tx_expected_buffer;
extern uint_fast32_t vsf_remapped_usart_request_tx_expected_count;
extern unsigned char vsf_remapped_usart_request_tx_observed;
extern vsf_err_t vsf_remapped_usart_request_tx_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_request_tx_expected_usart;
    requires forwarded_buffer: buffer == vsf_remapped_usart_request_tx_expected_buffer;
    requires forwarded_count: count == vsf_remapped_usart_request_tx_expected_count;
    requires vsf_remapped_usart_request_tx_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_request_tx_observed;
    ensures called_once: vsf_remapped_usart_request_tx_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_request_tx_backend_result);
*/
extern vsf_err_t (vsf_usart_request_tx)(vsf_usart_t * usart, void * buffer, uint_fast32_t count);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_request_tx_expected_usart;
    requires forwarded_buffer: buffer == vsf_remapped_usart_request_tx_expected_buffer;
    requires forwarded_count: count == vsf_remapped_usart_request_tx_expected_count;
    requires vsf_remapped_usart_request_tx_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_request_tx_observed;
    ensures called_once: vsf_remapped_usart_request_tx_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_request_tx_backend_result);
*/
vsf_err_t vsf_remapped_usart_request_tx(vsf_remapped_usart_t * usart, void * buffer, uint_fast32_t count);

extern vsf_usart_t * vsf_remapped_usart_cancel_rx_expected_usart;
extern unsigned char vsf_remapped_usart_cancel_rx_observed;
extern vsf_err_t vsf_remapped_usart_cancel_rx_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_cancel_rx_expected_usart;
    requires vsf_remapped_usart_cancel_rx_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_cancel_rx_observed;
    ensures called_once: vsf_remapped_usart_cancel_rx_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_cancel_rx_backend_result);
*/
extern vsf_err_t (vsf_usart_cancel_rx)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_cancel_rx_expected_usart;
    requires vsf_remapped_usart_cancel_rx_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_cancel_rx_observed;
    ensures called_once: vsf_remapped_usart_cancel_rx_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_cancel_rx_backend_result);
*/
vsf_err_t vsf_remapped_usart_cancel_rx(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_cancel_tx_expected_usart;
extern unsigned char vsf_remapped_usart_cancel_tx_observed;
extern vsf_err_t vsf_remapped_usart_cancel_tx_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_cancel_tx_expected_usart;
    requires vsf_remapped_usart_cancel_tx_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_cancel_tx_observed;
    ensures called_once: vsf_remapped_usart_cancel_tx_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_cancel_tx_backend_result);
*/
extern vsf_err_t (vsf_usart_cancel_tx)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_cancel_tx_expected_usart;
    requires vsf_remapped_usart_cancel_tx_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_cancel_tx_observed;
    ensures called_once: vsf_remapped_usart_cancel_tx_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_cancel_tx_backend_result);
*/
vsf_err_t vsf_remapped_usart_cancel_tx(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_get_rx_count_expected_usart;
extern unsigned char vsf_remapped_usart_get_rx_count_observed;
extern int_fast32_t vsf_remapped_usart_get_rx_count_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_get_rx_count_expected_usart;
    requires vsf_remapped_usart_get_rx_count_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_get_rx_count_observed;
    ensures called_once: vsf_remapped_usart_get_rx_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_get_rx_count_backend_result);
*/
extern int_fast32_t (vsf_usart_get_rx_count)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_get_rx_count_expected_usart;
    requires vsf_remapped_usart_get_rx_count_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_get_rx_count_observed;
    ensures called_once: vsf_remapped_usart_get_rx_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_get_rx_count_backend_result);
*/
int_fast32_t vsf_remapped_usart_get_rx_count(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_get_tx_count_expected_usart;
extern unsigned char vsf_remapped_usart_get_tx_count_observed;
extern int_fast32_t vsf_remapped_usart_get_tx_count_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_get_tx_count_expected_usart;
    requires vsf_remapped_usart_get_tx_count_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_get_tx_count_observed;
    ensures called_once: vsf_remapped_usart_get_tx_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_get_tx_count_backend_result);
*/
extern int_fast32_t (vsf_usart_get_tx_count)(vsf_usart_t * usart);

/*@
    requires \valid_read(usart);
    requires usart->target != \null;
    requires usart->target == vsf_remapped_usart_get_tx_count_expected_usart;
    requires vsf_remapped_usart_get_tx_count_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_get_tx_count_observed;
    ensures called_once: vsf_remapped_usart_get_tx_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_get_tx_count_backend_result);
*/
int_fast32_t vsf_remapped_usart_get_tx_count(vsf_remapped_usart_t * usart);

extern vsf_usart_t * vsf_remapped_usart_ctrl_expected_usart;
extern vsf_usart_ctrl_t vsf_remapped_usart_ctrl_expected_ctrl;
extern void * vsf_remapped_usart_ctrl_expected_param;
extern unsigned char vsf_remapped_usart_ctrl_observed;
extern vsf_err_t vsf_remapped_usart_ctrl_backend_result;
/*@
    requires forwarded_usart: usart == vsf_remapped_usart_ctrl_expected_usart;
    requires forwarded_ctrl: ctrl == vsf_remapped_usart_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_usart_ctrl_expected_param;
    requires vsf_remapped_usart_ctrl_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_ctrl_observed;
    ensures called_once: vsf_remapped_usart_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_ctrl_backend_result);
*/
extern vsf_err_t (vsf_usart_ctrl)(vsf_usart_t * usart, vsf_usart_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(usart_ptr);
    requires usart_ptr->target != \null;
    requires (void *)usart_ptr != (void *)usart_ptr->target;
    requires usart_ptr->target == vsf_remapped_usart_ctrl_expected_usart;
    requires forwarded_ctrl: ctrl == vsf_remapped_usart_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_usart_ctrl_expected_param;
    requires vsf_remapped_usart_ctrl_observed == 0;
    assigns bus_dispatch_backend_state, vsf_remapped_usart_ctrl_observed;
    ensures called_once: vsf_remapped_usart_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_usart_ctrl_backend_result);
*/
vsf_err_t vsf_remapped_usart_ctrl(vsf_remapped_usart_t * usart_ptr, vsf_usart_ctrl_t ctrl, void * param);

#include "hal/utilities/remap/usart/vsf_remapped_usart.c"
