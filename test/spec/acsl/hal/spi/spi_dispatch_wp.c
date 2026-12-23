#define VSF_SPI_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

/*@ ghost extern unsigned char * const bus_proof_region; */
/*@ ghost extern const size_t bus_proof_size; */
/*@ ghost extern unsigned bus_proof_calls; */

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_init_spi_ptr; */
/*@ ghost extern vsf_spi_cfg_t * const bus_proof_vsf_spi_init_cfg_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_spi_init_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_init_spi_ptr;
    requires cfg_ptr == bus_proof_vsf_spi_init_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_init_result);
*/
extern vsf_err_t bus_proof_backend_vsf_spi_init(vsf_spi_t * spi_ptr, vsf_spi_cfg_t * cfg_ptr);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->init == &bus_proof_backend_vsf_spi_init;
    requires spi_ptr == bus_proof_vsf_spi_init_spi_ptr;
    requires cfg_ptr == bus_proof_vsf_spi_init_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_init_result);
*/
vsf_err_t vsf_spi_init(vsf_spi_t * spi_ptr, vsf_spi_cfg_t * cfg_ptr);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_fini_spi_ptr; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_fini_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_spi_fini(vsf_spi_t * spi_ptr);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->fini == &bus_proof_backend_vsf_spi_fini;
    requires spi_ptr == bus_proof_vsf_spi_fini_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_spi_fini(vsf_spi_t * spi_ptr);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_get_configuration_spi_ptr; */
/*@ ghost extern vsf_spi_cfg_t * const bus_proof_vsf_spi_get_configuration_cfg_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_spi_get_configuration_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_get_configuration_spi_ptr;
    requires cfg_ptr == bus_proof_vsf_spi_get_configuration_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_get_configuration_result);
*/
extern vsf_err_t bus_proof_backend_vsf_spi_get_configuration(vsf_spi_t * spi_ptr, vsf_spi_cfg_t * cfg_ptr);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->get_configuration == &bus_proof_backend_vsf_spi_get_configuration;
    requires cfg_ptr != \null;
    requires spi_ptr == bus_proof_vsf_spi_get_configuration_spi_ptr;
    requires cfg_ptr == bus_proof_vsf_spi_get_configuration_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_get_configuration_result);
*/
vsf_err_t vsf_spi_get_configuration(vsf_spi_t * spi_ptr, vsf_spi_cfg_t * cfg_ptr);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_enable_spi_ptr; */
/*@ ghost extern const fsm_rt_t bus_proof_vsf_spi_enable_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_enable_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_enable_result);
*/
extern fsm_rt_t bus_proof_backend_vsf_spi_enable(vsf_spi_t * spi_ptr);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->enable == &bus_proof_backend_vsf_spi_enable;
    requires spi_ptr == bus_proof_vsf_spi_enable_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_enable_result);
*/
fsm_rt_t vsf_spi_enable(vsf_spi_t * spi_ptr);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_disable_spi_ptr; */
/*@ ghost extern const fsm_rt_t bus_proof_vsf_spi_disable_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_disable_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_disable_result);
*/
extern fsm_rt_t bus_proof_backend_vsf_spi_disable(vsf_spi_t * spi_ptr);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->disable == &bus_proof_backend_vsf_spi_disable;
    requires spi_ptr == bus_proof_vsf_spi_disable_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_disable_result);
*/
fsm_rt_t vsf_spi_disable(vsf_spi_t * spi_ptr);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_irq_enable_spi_ptr; */
/*@ ghost extern vsf_spi_irq_mask_t const bus_proof_vsf_spi_irq_enable_irq_mask; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_irq_enable_spi_ptr;
    requires irq_mask == bus_proof_vsf_spi_irq_enable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_spi_irq_enable(vsf_spi_t * spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->irq_enable == &bus_proof_backend_vsf_spi_irq_enable;
    requires spi_ptr == bus_proof_vsf_spi_irq_enable_spi_ptr;
    requires irq_mask == bus_proof_vsf_spi_irq_enable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_spi_irq_enable(vsf_spi_t * spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_irq_disable_spi_ptr; */
/*@ ghost extern vsf_spi_irq_mask_t const bus_proof_vsf_spi_irq_disable_irq_mask; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_irq_disable_spi_ptr;
    requires irq_mask == bus_proof_vsf_spi_irq_disable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_spi_irq_disable(vsf_spi_t * spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->irq_disable == &bus_proof_backend_vsf_spi_irq_disable;
    requires spi_ptr == bus_proof_vsf_spi_irq_disable_spi_ptr;
    requires irq_mask == bus_proof_vsf_spi_irq_disable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_spi_irq_disable(vsf_spi_t * spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_irq_clear_spi_ptr; */
/*@ ghost extern vsf_spi_irq_mask_t const bus_proof_vsf_spi_irq_clear_irq_mask; */
/*@ ghost extern const vsf_spi_irq_mask_t bus_proof_vsf_spi_irq_clear_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_irq_clear_spi_ptr;
    requires irq_mask == bus_proof_vsf_spi_irq_clear_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_irq_clear_result);
*/
extern vsf_spi_irq_mask_t bus_proof_backend_vsf_spi_irq_clear(vsf_spi_t * spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->irq_clear == &bus_proof_backend_vsf_spi_irq_clear;
    requires spi_ptr == bus_proof_vsf_spi_irq_clear_spi_ptr;
    requires irq_mask == bus_proof_vsf_spi_irq_clear_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_irq_clear_result);
*/
vsf_spi_irq_mask_t vsf_spi_irq_clear(vsf_spi_t * spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_status_spi_ptr; */
/*@ ghost extern const vsf_spi_status_t bus_proof_vsf_spi_status_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_status_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_status_result);
*/
extern vsf_spi_status_t bus_proof_backend_vsf_spi_status(vsf_spi_t * spi_ptr);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->status == &bus_proof_backend_vsf_spi_status;
    requires spi_ptr == bus_proof_vsf_spi_status_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_status_result);
*/
vsf_spi_status_t vsf_spi_status(vsf_spi_t * spi_ptr);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_cs_active_spi_ptr; */
/*@ ghost extern uint_fast8_t const bus_proof_vsf_spi_cs_active_index; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_spi_cs_active_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_cs_active_spi_ptr;
    requires index == bus_proof_vsf_spi_cs_active_index;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_cs_active_result);
*/
extern vsf_err_t bus_proof_backend_vsf_spi_cs_active(vsf_spi_t * spi_ptr, uint_fast8_t index);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->cs_active == &bus_proof_backend_vsf_spi_cs_active;
    requires spi_ptr == bus_proof_vsf_spi_cs_active_spi_ptr;
    requires index == bus_proof_vsf_spi_cs_active_index;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_cs_active_result);
*/
vsf_err_t vsf_spi_cs_active(vsf_spi_t * spi_ptr, uint_fast8_t index);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_cs_inactive_spi_ptr; */
/*@ ghost extern uint_fast8_t const bus_proof_vsf_spi_cs_inactive_index; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_spi_cs_inactive_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_cs_inactive_spi_ptr;
    requires index == bus_proof_vsf_spi_cs_inactive_index;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_cs_inactive_result);
*/
extern vsf_err_t bus_proof_backend_vsf_spi_cs_inactive(vsf_spi_t * spi_ptr, uint_fast8_t index);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->cs_inactive == &bus_proof_backend_vsf_spi_cs_inactive;
    requires spi_ptr == bus_proof_vsf_spi_cs_inactive_spi_ptr;
    requires index == bus_proof_vsf_spi_cs_inactive_index;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_cs_inactive_result);
*/
vsf_err_t vsf_spi_cs_inactive(vsf_spi_t * spi_ptr, uint_fast8_t index);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_fifo_transfer_spi_ptr; */
/*@ ghost extern void * const bus_proof_vsf_spi_fifo_transfer_out_buffer_ptr; */
/*@ ghost extern uint_fast32_t * const bus_proof_vsf_spi_fifo_transfer_out_offset_ptr; */
/*@ ghost extern void * const bus_proof_vsf_spi_fifo_transfer_in_buffer_ptr; */
/*@ ghost extern uint_fast32_t * const bus_proof_vsf_spi_fifo_transfer_in_offset_ptr; */
/*@ ghost extern uint_fast32_t const bus_proof_vsf_spi_fifo_transfer_cnt; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_fifo_transfer_spi_ptr;
    requires out_buffer_ptr == bus_proof_vsf_spi_fifo_transfer_out_buffer_ptr;
    requires out_offset_ptr == bus_proof_vsf_spi_fifo_transfer_out_offset_ptr;
    requires in_buffer_ptr == bus_proof_vsf_spi_fifo_transfer_in_buffer_ptr;
    requires in_offset_ptr == bus_proof_vsf_spi_fifo_transfer_in_offset_ptr;
    requires cnt == bus_proof_vsf_spi_fifo_transfer_cnt;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_spi_fifo_transfer(vsf_spi_t * spi_ptr, void * out_buffer_ptr, uint_fast32_t * out_offset_ptr, void * in_buffer_ptr, uint_fast32_t * in_offset_ptr, uint_fast32_t cnt);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->fifo_transfer == &bus_proof_backend_vsf_spi_fifo_transfer;
    requires spi_ptr == bus_proof_vsf_spi_fifo_transfer_spi_ptr;
    requires out_buffer_ptr == bus_proof_vsf_spi_fifo_transfer_out_buffer_ptr;
    requires out_offset_ptr == bus_proof_vsf_spi_fifo_transfer_out_offset_ptr;
    requires in_buffer_ptr == bus_proof_vsf_spi_fifo_transfer_in_buffer_ptr;
    requires in_offset_ptr == bus_proof_vsf_spi_fifo_transfer_in_offset_ptr;
    requires cnt == bus_proof_vsf_spi_fifo_transfer_cnt;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_spi_fifo_transfer(vsf_spi_t * spi_ptr, void * out_buffer_ptr, uint_fast32_t * out_offset_ptr, void * in_buffer_ptr, uint_fast32_t * in_offset_ptr, uint_fast32_t cnt);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_request_transfer_spi_ptr; */
/*@ ghost extern void * const bus_proof_vsf_spi_request_transfer_out_buffer_ptr; */
/*@ ghost extern void * const bus_proof_vsf_spi_request_transfer_in_buffer_ptr; */
/*@ ghost extern uint_fast32_t const bus_proof_vsf_spi_request_transfer_count; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_spi_request_transfer_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_request_transfer_spi_ptr;
    requires out_buffer_ptr == bus_proof_vsf_spi_request_transfer_out_buffer_ptr;
    requires in_buffer_ptr == bus_proof_vsf_spi_request_transfer_in_buffer_ptr;
    requires count == bus_proof_vsf_spi_request_transfer_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_request_transfer_result);
*/
extern vsf_err_t bus_proof_backend_vsf_spi_request_transfer(vsf_spi_t * spi_ptr, void * out_buffer_ptr, void * in_buffer_ptr, uint_fast32_t count);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->request_transfer == &bus_proof_backend_vsf_spi_request_transfer;
    requires spi_ptr == bus_proof_vsf_spi_request_transfer_spi_ptr;
    requires out_buffer_ptr == bus_proof_vsf_spi_request_transfer_out_buffer_ptr;
    requires in_buffer_ptr == bus_proof_vsf_spi_request_transfer_in_buffer_ptr;
    requires count == bus_proof_vsf_spi_request_transfer_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_request_transfer_result);
*/
vsf_err_t vsf_spi_request_transfer(vsf_spi_t * spi_ptr, void * out_buffer_ptr, void * in_buffer_ptr, uint_fast32_t count);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_cancel_transfer_spi_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_spi_cancel_transfer_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_cancel_transfer_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_cancel_transfer_result);
*/
extern vsf_err_t bus_proof_backend_vsf_spi_cancel_transfer(vsf_spi_t * spi_ptr);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->cancel_transfer == &bus_proof_backend_vsf_spi_cancel_transfer;
    requires spi_ptr == bus_proof_vsf_spi_cancel_transfer_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_cancel_transfer_result);
*/
vsf_err_t vsf_spi_cancel_transfer(vsf_spi_t * spi_ptr);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_get_transferred_count_spi_ptr; */
/*@ ghost extern uint_fast32_t * const bus_proof_vsf_spi_get_transferred_count_tx_count; */
/*@ ghost extern uint_fast32_t * const bus_proof_vsf_spi_get_transferred_count_rx_count; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_get_transferred_count_spi_ptr;
    requires tx_count == bus_proof_vsf_spi_get_transferred_count_tx_count;
    requires rx_count == bus_proof_vsf_spi_get_transferred_count_rx_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_spi_get_transferred_count(vsf_spi_t * spi_ptr, uint_fast32_t * tx_count, uint_fast32_t * rx_count);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->get_transferred_count == &bus_proof_backend_vsf_spi_get_transferred_count;
    requires spi_ptr == bus_proof_vsf_spi_get_transferred_count_spi_ptr;
    requires tx_count == bus_proof_vsf_spi_get_transferred_count_tx_count;
    requires rx_count == bus_proof_vsf_spi_get_transferred_count_rx_count;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_spi_get_transferred_count(vsf_spi_t * spi_ptr, uint_fast32_t * tx_count, uint_fast32_t * rx_count);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_capability_spi_ptr; */
/*@ ghost extern const vsf_spi_capability_t bus_proof_vsf_spi_capability_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_capability_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_capability_result);
*/
extern vsf_spi_capability_t bus_proof_backend_vsf_spi_capability(vsf_spi_t * spi_ptr);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->capability == &bus_proof_backend_vsf_spi_capability;
    requires spi_ptr == bus_proof_vsf_spi_capability_spi_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_capability_result);
*/
vsf_spi_capability_t vsf_spi_capability(vsf_spi_t * spi_ptr);

/*@ ghost extern vsf_spi_t * const bus_proof_vsf_spi_ctrl_spi_ptr; */
/*@ ghost extern vsf_spi_ctrl_t const bus_proof_vsf_spi_ctrl_ctrl; */
/*@ ghost extern void * const bus_proof_vsf_spi_ctrl_param; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_spi_ctrl_result; */
/*@
    requires spi_ptr == bus_proof_vsf_spi_ctrl_spi_ptr;
    requires ctrl == bus_proof_vsf_spi_ctrl_ctrl;
    requires param == bus_proof_vsf_spi_ctrl_param;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_ctrl_result);
*/
extern vsf_err_t bus_proof_backend_vsf_spi_ctrl(vsf_spi_t * spi_ptr, vsf_spi_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(spi_ptr);
    requires \valid_read(spi_ptr->op);
    requires spi_ptr->op->ctrl == &bus_proof_backend_vsf_spi_ctrl;
    requires spi_ptr == bus_proof_vsf_spi_ctrl_spi_ptr;
    requires ctrl == bus_proof_vsf_spi_ctrl_ctrl;
    requires param == bus_proof_vsf_spi_ctrl_param;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_spi_ctrl_result);
*/
vsf_err_t vsf_spi_ctrl(vsf_spi_t * spi_ptr, vsf_spi_ctrl_t ctrl, void * param);

#include "hal/driver/common/spi/spi_common.c"
