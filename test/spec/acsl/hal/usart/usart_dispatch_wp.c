#define VSF_USART_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

/*@ ghost extern unsigned char * const bus_proof_region; */
/*@ ghost extern const size_t bus_proof_size; */
/*@ ghost extern unsigned bus_proof_calls; */

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_init_usart_ptr; */
/*@ ghost extern vsf_usart_cfg_t * const bus_proof_vsf_usart_init_cfg_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_usart_init_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_init_usart_ptr;
    requires cfg_ptr == bus_proof_vsf_usart_init_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_init_result);
*/
extern vsf_err_t bus_proof_backend_vsf_usart_init(vsf_usart_t * usart_ptr, vsf_usart_cfg_t * cfg_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->init == &bus_proof_backend_vsf_usart_init;
    requires usart_ptr == bus_proof_vsf_usart_init_usart_ptr;
    requires cfg_ptr == bus_proof_vsf_usart_init_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_init_result);
*/
vsf_err_t vsf_usart_init(vsf_usart_t * usart_ptr, vsf_usart_cfg_t * cfg_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_fini_usart_ptr; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_fini_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_usart_fini(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->fini == &bus_proof_backend_vsf_usart_fini;
    requires usart_ptr == bus_proof_vsf_usart_fini_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_usart_fini(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_get_configuration_usart_ptr; */
/*@ ghost extern vsf_usart_cfg_t * const bus_proof_vsf_usart_get_configuration_cfg_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_usart_get_configuration_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_get_configuration_usart_ptr;
    requires cfg_ptr == bus_proof_vsf_usart_get_configuration_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_get_configuration_result);
*/
extern vsf_err_t bus_proof_backend_vsf_usart_get_configuration(vsf_usart_t * usart_ptr, vsf_usart_cfg_t * cfg_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->get_configuration == &bus_proof_backend_vsf_usart_get_configuration;
    requires cfg_ptr != \null;
    requires usart_ptr == bus_proof_vsf_usart_get_configuration_usart_ptr;
    requires cfg_ptr == bus_proof_vsf_usart_get_configuration_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_get_configuration_result);
*/
vsf_err_t vsf_usart_get_configuration(vsf_usart_t * usart_ptr, vsf_usart_cfg_t * cfg_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_enable_usart_ptr; */
/*@ ghost extern const fsm_rt_t bus_proof_vsf_usart_enable_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_enable_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_enable_result);
*/
extern fsm_rt_t bus_proof_backend_vsf_usart_enable(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->enable == &bus_proof_backend_vsf_usart_enable;
    requires usart_ptr == bus_proof_vsf_usart_enable_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_enable_result);
*/
fsm_rt_t vsf_usart_enable(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_disable_usart_ptr; */
/*@ ghost extern const fsm_rt_t bus_proof_vsf_usart_disable_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_disable_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_disable_result);
*/
extern fsm_rt_t bus_proof_backend_vsf_usart_disable(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->disable == &bus_proof_backend_vsf_usart_disable;
    requires usart_ptr == bus_proof_vsf_usart_disable_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_disable_result);
*/
fsm_rt_t vsf_usart_disable(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_irq_enable_usart_ptr; */
/*@ ghost extern vsf_usart_irq_mask_t const bus_proof_vsf_usart_irq_enable_irq_mask; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_irq_enable_usart_ptr;
    requires irq_mask == bus_proof_vsf_usart_irq_enable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_usart_irq_enable(vsf_usart_t * usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->irq_enable == &bus_proof_backend_vsf_usart_irq_enable;
    requires usart_ptr == bus_proof_vsf_usart_irq_enable_usart_ptr;
    requires irq_mask == bus_proof_vsf_usart_irq_enable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_usart_irq_enable(vsf_usart_t * usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_irq_disable_usart_ptr; */
/*@ ghost extern vsf_usart_irq_mask_t const bus_proof_vsf_usart_irq_disable_irq_mask; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_irq_disable_usart_ptr;
    requires irq_mask == bus_proof_vsf_usart_irq_disable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_usart_irq_disable(vsf_usart_t * usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->irq_disable == &bus_proof_backend_vsf_usart_irq_disable;
    requires usart_ptr == bus_proof_vsf_usart_irq_disable_usart_ptr;
    requires irq_mask == bus_proof_vsf_usart_irq_disable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_usart_irq_disable(vsf_usart_t * usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_irq_clear_usart_ptr; */
/*@ ghost extern vsf_usart_irq_mask_t const bus_proof_vsf_usart_irq_clear_irq_mask; */
/*@ ghost extern const vsf_usart_irq_mask_t bus_proof_vsf_usart_irq_clear_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_irq_clear_usart_ptr;
    requires irq_mask == bus_proof_vsf_usart_irq_clear_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_irq_clear_result);
*/
extern vsf_usart_irq_mask_t bus_proof_backend_vsf_usart_irq_clear(vsf_usart_t * usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->irq_clear == &bus_proof_backend_vsf_usart_irq_clear;
    requires usart_ptr == bus_proof_vsf_usart_irq_clear_usart_ptr;
    requires irq_mask == bus_proof_vsf_usart_irq_clear_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_irq_clear_result);
*/
vsf_usart_irq_mask_t vsf_usart_irq_clear(vsf_usart_t * usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_status_usart_ptr; */
/*@ ghost extern const vsf_usart_status_t bus_proof_vsf_usart_status_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_status_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_status_result);
*/
extern vsf_usart_status_t bus_proof_backend_vsf_usart_status(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->status == &bus_proof_backend_vsf_usart_status;
    requires usart_ptr == bus_proof_vsf_usart_status_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_status_result);
*/
vsf_usart_status_t vsf_usart_status(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_capability_usart_ptr; */
/*@ ghost extern const vsf_usart_capability_t bus_proof_vsf_usart_capability_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_capability_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_capability_result);
*/
extern vsf_usart_capability_t bus_proof_backend_vsf_usart_capability(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->capability == &bus_proof_backend_vsf_usart_capability;
    requires usart_ptr == bus_proof_vsf_usart_capability_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_capability_result);
*/
vsf_usart_capability_t vsf_usart_capability(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_rxfifo_get_data_count_usart_ptr; */
/*@ ghost extern const uint_fast32_t bus_proof_vsf_usart_rxfifo_get_data_count_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_rxfifo_get_data_count_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_rxfifo_get_data_count_result);
*/
extern uint_fast32_t bus_proof_backend_vsf_usart_rxfifo_get_data_count(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->rxfifo_get_data_count == &bus_proof_backend_vsf_usart_rxfifo_get_data_count;
    requires usart_ptr == bus_proof_vsf_usart_rxfifo_get_data_count_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_rxfifo_get_data_count_result);
*/
uint_fast32_t vsf_usart_rxfifo_get_data_count(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_rxfifo_read_usart_ptr; */
/*@ ghost extern void * const bus_proof_vsf_usart_rxfifo_read_buffer_ptr; */
/*@ ghost extern uint_fast32_t const bus_proof_vsf_usart_rxfifo_read_count; */
/*@ ghost extern const uint_fast32_t bus_proof_vsf_usart_rxfifo_read_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_rxfifo_read_usart_ptr;
    requires buffer_ptr == bus_proof_vsf_usart_rxfifo_read_buffer_ptr;
    requires count == bus_proof_vsf_usart_rxfifo_read_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_rxfifo_read_result);
*/
extern uint_fast32_t bus_proof_backend_vsf_usart_rxfifo_read(vsf_usart_t * usart_ptr, void * buffer_ptr, uint_fast32_t count);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->rxfifo_read == &bus_proof_backend_vsf_usart_rxfifo_read;
    requires usart_ptr == bus_proof_vsf_usart_rxfifo_read_usart_ptr;
    requires buffer_ptr == bus_proof_vsf_usart_rxfifo_read_buffer_ptr;
    requires count == bus_proof_vsf_usart_rxfifo_read_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_rxfifo_read_result);
*/
uint_fast32_t vsf_usart_rxfifo_read(vsf_usart_t * usart_ptr, void * buffer_ptr, uint_fast32_t count);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_txfifo_get_free_count_usart_ptr; */
/*@ ghost extern const uint_fast32_t bus_proof_vsf_usart_txfifo_get_free_count_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_txfifo_get_free_count_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_txfifo_get_free_count_result);
*/
extern uint_fast32_t bus_proof_backend_vsf_usart_txfifo_get_free_count(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->txfifo_get_free_count == &bus_proof_backend_vsf_usart_txfifo_get_free_count;
    requires usart_ptr == bus_proof_vsf_usart_txfifo_get_free_count_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_txfifo_get_free_count_result);
*/
uint_fast32_t vsf_usart_txfifo_get_free_count(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_txfifo_write_usart_ptr; */
/*@ ghost extern void * const bus_proof_vsf_usart_txfifo_write_buffer_ptr; */
/*@ ghost extern uint_fast32_t const bus_proof_vsf_usart_txfifo_write_count; */
/*@ ghost extern const uint_fast32_t bus_proof_vsf_usart_txfifo_write_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_txfifo_write_usart_ptr;
    requires buffer_ptr == bus_proof_vsf_usart_txfifo_write_buffer_ptr;
    requires count == bus_proof_vsf_usart_txfifo_write_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_txfifo_write_result);
*/
extern uint_fast32_t bus_proof_backend_vsf_usart_txfifo_write(vsf_usart_t * usart_ptr, void * buffer_ptr, uint_fast32_t count);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->txfifo_write == &bus_proof_backend_vsf_usart_txfifo_write;
    requires usart_ptr == bus_proof_vsf_usart_txfifo_write_usart_ptr;
    requires buffer_ptr == bus_proof_vsf_usart_txfifo_write_buffer_ptr;
    requires count == bus_proof_vsf_usart_txfifo_write_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_txfifo_write_result);
*/
uint_fast32_t vsf_usart_txfifo_write(vsf_usart_t * usart_ptr, void * buffer_ptr, uint_fast32_t count);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_request_rx_usart_ptr; */
/*@ ghost extern void * const bus_proof_vsf_usart_request_rx_buffer_ptr; */
/*@ ghost extern uint_fast32_t const bus_proof_vsf_usart_request_rx_count; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_usart_request_rx_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_request_rx_usart_ptr;
    requires buffer_ptr == bus_proof_vsf_usart_request_rx_buffer_ptr;
    requires count == bus_proof_vsf_usart_request_rx_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_request_rx_result);
*/
extern vsf_err_t bus_proof_backend_vsf_usart_request_rx(vsf_usart_t * usart_ptr, void * buffer_ptr, uint_fast32_t count);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->request_rx == &bus_proof_backend_vsf_usart_request_rx;
    requires usart_ptr == bus_proof_vsf_usart_request_rx_usart_ptr;
    requires buffer_ptr == bus_proof_vsf_usart_request_rx_buffer_ptr;
    requires count == bus_proof_vsf_usart_request_rx_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_request_rx_result);
*/
vsf_err_t vsf_usart_request_rx(vsf_usart_t * usart_ptr, void * buffer_ptr, uint_fast32_t count);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_request_tx_usart_ptr; */
/*@ ghost extern void * const bus_proof_vsf_usart_request_tx_buffer_ptr; */
/*@ ghost extern uint_fast32_t const bus_proof_vsf_usart_request_tx_count; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_usart_request_tx_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_request_tx_usart_ptr;
    requires buffer_ptr == bus_proof_vsf_usart_request_tx_buffer_ptr;
    requires count == bus_proof_vsf_usart_request_tx_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_request_tx_result);
*/
extern vsf_err_t bus_proof_backend_vsf_usart_request_tx(vsf_usart_t * usart_ptr, void * buffer_ptr, uint_fast32_t count);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->request_tx == &bus_proof_backend_vsf_usart_request_tx;
    requires usart_ptr == bus_proof_vsf_usart_request_tx_usart_ptr;
    requires buffer_ptr == bus_proof_vsf_usart_request_tx_buffer_ptr;
    requires count == bus_proof_vsf_usart_request_tx_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_request_tx_result);
*/
vsf_err_t vsf_usart_request_tx(vsf_usart_t * usart_ptr, void * buffer_ptr, uint_fast32_t count);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_cancel_rx_usart_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_usart_cancel_rx_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_cancel_rx_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_cancel_rx_result);
*/
extern vsf_err_t bus_proof_backend_vsf_usart_cancel_rx(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->cancel_rx == &bus_proof_backend_vsf_usart_cancel_rx;
    requires usart_ptr == bus_proof_vsf_usart_cancel_rx_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_cancel_rx_result);
*/
vsf_err_t vsf_usart_cancel_rx(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_cancel_tx_usart_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_usart_cancel_tx_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_cancel_tx_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_cancel_tx_result);
*/
extern vsf_err_t bus_proof_backend_vsf_usart_cancel_tx(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->cancel_tx == &bus_proof_backend_vsf_usart_cancel_tx;
    requires usart_ptr == bus_proof_vsf_usart_cancel_tx_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_cancel_tx_result);
*/
vsf_err_t vsf_usart_cancel_tx(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_get_rx_count_usart_ptr; */
/*@ ghost extern const int_fast32_t bus_proof_vsf_usart_get_rx_count_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_get_rx_count_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_get_rx_count_result);
*/
extern int_fast32_t bus_proof_backend_vsf_usart_get_rx_count(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->get_rx_count == &bus_proof_backend_vsf_usart_get_rx_count;
    requires usart_ptr == bus_proof_vsf_usart_get_rx_count_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_get_rx_count_result);
*/
int_fast32_t vsf_usart_get_rx_count(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_get_tx_count_usart_ptr; */
/*@ ghost extern const int_fast32_t bus_proof_vsf_usart_get_tx_count_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_get_tx_count_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_get_tx_count_result);
*/
extern int_fast32_t bus_proof_backend_vsf_usart_get_tx_count(vsf_usart_t * usart_ptr);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->get_tx_count == &bus_proof_backend_vsf_usart_get_tx_count;
    requires usart_ptr == bus_proof_vsf_usart_get_tx_count_usart_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_get_tx_count_result);
*/
int_fast32_t vsf_usart_get_tx_count(vsf_usart_t * usart_ptr);

/*@ ghost extern vsf_usart_t * const bus_proof_vsf_usart_ctrl_usart_ptr; */
/*@ ghost extern vsf_usart_ctrl_t const bus_proof_vsf_usart_ctrl_ctrl; */
/*@ ghost extern void * const bus_proof_vsf_usart_ctrl_param; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_usart_ctrl_result; */
/*@
    requires usart_ptr == bus_proof_vsf_usart_ctrl_usart_ptr;
    requires ctrl == bus_proof_vsf_usart_ctrl_ctrl;
    requires param == bus_proof_vsf_usart_ctrl_param;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_ctrl_result);
*/
extern vsf_err_t bus_proof_backend_vsf_usart_ctrl(vsf_usart_t * usart_ptr, vsf_usart_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(usart_ptr);
    requires \valid_read(usart_ptr->op);
    requires usart_ptr->op->ctrl == &bus_proof_backend_vsf_usart_ctrl;
    requires usart_ptr == bus_proof_vsf_usart_ctrl_usart_ptr;
    requires ctrl == bus_proof_vsf_usart_ctrl_ctrl;
    requires param == bus_proof_vsf_usart_ctrl_param;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_usart_ctrl_result);
*/
vsf_err_t vsf_usart_ctrl(vsf_usart_t * usart_ptr, vsf_usart_ctrl_t ctrl, void * param);

#include "hal/driver/common/usart/usart_common.c"
