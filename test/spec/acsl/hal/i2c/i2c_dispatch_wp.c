#define VSF_I2C_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

/*@ ghost extern unsigned char * const bus_proof_region; */
/*@ ghost extern const size_t bus_proof_size; */
/*@ ghost extern unsigned bus_proof_calls; */

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_init_i2c_ptr; */
/*@ ghost extern vsf_i2c_cfg_t * const bus_proof_vsf_i2c_init_cfg_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_i2c_init_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_init_i2c_ptr;
    requires cfg_ptr == bus_proof_vsf_i2c_init_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_init_result);
*/
extern vsf_err_t bus_proof_backend_vsf_i2c_init(vsf_i2c_t * i2c_ptr, vsf_i2c_cfg_t * cfg_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->init == &bus_proof_backend_vsf_i2c_init;
    requires i2c_ptr == bus_proof_vsf_i2c_init_i2c_ptr;
    requires cfg_ptr == bus_proof_vsf_i2c_init_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_init_result);
*/
vsf_err_t vsf_i2c_init(vsf_i2c_t * i2c_ptr, vsf_i2c_cfg_t * cfg_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_fini_i2c_ptr; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_fini_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_i2c_fini(vsf_i2c_t * i2c_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->fini == &bus_proof_backend_vsf_i2c_fini;
    requires i2c_ptr == bus_proof_vsf_i2c_fini_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_i2c_fini(vsf_i2c_t * i2c_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_get_configuration_i2c_ptr; */
/*@ ghost extern vsf_i2c_cfg_t * const bus_proof_vsf_i2c_get_configuration_cfg_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_i2c_get_configuration_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_get_configuration_i2c_ptr;
    requires cfg_ptr == bus_proof_vsf_i2c_get_configuration_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_get_configuration_result);
*/
extern vsf_err_t bus_proof_backend_vsf_i2c_get_configuration(vsf_i2c_t * i2c_ptr, vsf_i2c_cfg_t * cfg_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->get_configuration == &bus_proof_backend_vsf_i2c_get_configuration;
    requires cfg_ptr != \null;
    requires i2c_ptr == bus_proof_vsf_i2c_get_configuration_i2c_ptr;
    requires cfg_ptr == bus_proof_vsf_i2c_get_configuration_cfg_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_get_configuration_result);
*/
vsf_err_t vsf_i2c_get_configuration(vsf_i2c_t * i2c_ptr, vsf_i2c_cfg_t * cfg_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_enable_i2c_ptr; */
/*@ ghost extern const fsm_rt_t bus_proof_vsf_i2c_enable_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_enable_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_enable_result);
*/
extern fsm_rt_t bus_proof_backend_vsf_i2c_enable(vsf_i2c_t * i2c_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->enable == &bus_proof_backend_vsf_i2c_enable;
    requires i2c_ptr == bus_proof_vsf_i2c_enable_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_enable_result);
*/
fsm_rt_t vsf_i2c_enable(vsf_i2c_t * i2c_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_disable_i2c_ptr; */
/*@ ghost extern const fsm_rt_t bus_proof_vsf_i2c_disable_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_disable_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_disable_result);
*/
extern fsm_rt_t bus_proof_backend_vsf_i2c_disable(vsf_i2c_t * i2c_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->disable == &bus_proof_backend_vsf_i2c_disable;
    requires i2c_ptr == bus_proof_vsf_i2c_disable_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_disable_result);
*/
fsm_rt_t vsf_i2c_disable(vsf_i2c_t * i2c_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_irq_enable_i2c_ptr; */
/*@ ghost extern vsf_i2c_irq_mask_t const bus_proof_vsf_i2c_irq_enable_irq_mask; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_irq_enable_i2c_ptr;
    requires irq_mask == bus_proof_vsf_i2c_irq_enable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_i2c_irq_enable(vsf_i2c_t * i2c_ptr, vsf_i2c_irq_mask_t irq_mask);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->irq_enable == &bus_proof_backend_vsf_i2c_irq_enable;
    requires i2c_ptr == bus_proof_vsf_i2c_irq_enable_i2c_ptr;
    requires irq_mask == bus_proof_vsf_i2c_irq_enable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_i2c_irq_enable(vsf_i2c_t * i2c_ptr, vsf_i2c_irq_mask_t irq_mask);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_irq_disable_i2c_ptr; */
/*@ ghost extern vsf_i2c_irq_mask_t const bus_proof_vsf_i2c_irq_disable_irq_mask; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_irq_disable_i2c_ptr;
    requires irq_mask == bus_proof_vsf_i2c_irq_disable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
extern void bus_proof_backend_vsf_i2c_irq_disable(vsf_i2c_t * i2c_ptr, vsf_i2c_irq_mask_t irq_mask);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->irq_disable == &bus_proof_backend_vsf_i2c_irq_disable;
    requires i2c_ptr == bus_proof_vsf_i2c_irq_disable_i2c_ptr;
    requires irq_mask == bus_proof_vsf_i2c_irq_disable_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
*/
void vsf_i2c_irq_disable(vsf_i2c_t * i2c_ptr, vsf_i2c_irq_mask_t irq_mask);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_irq_clear_i2c_ptr; */
/*@ ghost extern vsf_i2c_irq_mask_t const bus_proof_vsf_i2c_irq_clear_irq_mask; */
/*@ ghost extern const vsf_i2c_irq_mask_t bus_proof_vsf_i2c_irq_clear_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_irq_clear_i2c_ptr;
    requires irq_mask == bus_proof_vsf_i2c_irq_clear_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_irq_clear_result);
*/
extern vsf_i2c_irq_mask_t bus_proof_backend_vsf_i2c_irq_clear(vsf_i2c_t * i2c_ptr, vsf_i2c_irq_mask_t irq_mask);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->irq_clear == &bus_proof_backend_vsf_i2c_irq_clear;
    requires i2c_ptr == bus_proof_vsf_i2c_irq_clear_i2c_ptr;
    requires irq_mask == bus_proof_vsf_i2c_irq_clear_irq_mask;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_irq_clear_result);
*/
vsf_i2c_irq_mask_t vsf_i2c_irq_clear(vsf_i2c_t * i2c_ptr, vsf_i2c_irq_mask_t irq_mask);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_status_i2c_ptr; */
/*@ ghost extern const vsf_i2c_status_t bus_proof_vsf_i2c_status_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_status_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_status_result);
*/
extern vsf_i2c_status_t bus_proof_backend_vsf_i2c_status(vsf_i2c_t * i2c_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->status == &bus_proof_backend_vsf_i2c_status;
    requires i2c_ptr == bus_proof_vsf_i2c_status_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_status_result);
*/
vsf_i2c_status_t vsf_i2c_status(vsf_i2c_t * i2c_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_capability_i2c_ptr; */
/*@ ghost extern const vsf_i2c_capability_t bus_proof_vsf_i2c_capability_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_capability_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_capability_result);
*/
extern vsf_i2c_capability_t bus_proof_backend_vsf_i2c_capability(vsf_i2c_t * i2c_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->capability == &bus_proof_backend_vsf_i2c_capability;
    requires i2c_ptr == bus_proof_vsf_i2c_capability_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_capability_result);
*/
vsf_i2c_capability_t vsf_i2c_capability(vsf_i2c_t * i2c_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_master_fifo_transfer_i2c_ptr; */
/*@ ghost extern uint16_t const bus_proof_vsf_i2c_master_fifo_transfer_address; */
/*@ ghost extern vsf_i2c_cmd_t const bus_proof_vsf_i2c_master_fifo_transfer_cmd; */
/*@ ghost extern uint_fast16_t const bus_proof_vsf_i2c_master_fifo_transfer_count; */
/*@ ghost extern uint8_t * const bus_proof_vsf_i2c_master_fifo_transfer_buffer_ptr; */
/*@ ghost extern vsf_i2c_cmd_t * const bus_proof_vsf_i2c_master_fifo_transfer_cur_cmd_ptr; */
/*@ ghost extern uint_fast16_t * const bus_proof_vsf_i2c_master_fifo_transfer_offset_ptr; */
/*@ ghost extern const fsm_rt_t bus_proof_vsf_i2c_master_fifo_transfer_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_master_fifo_transfer_i2c_ptr;
    requires address == bus_proof_vsf_i2c_master_fifo_transfer_address;
    requires cmd == bus_proof_vsf_i2c_master_fifo_transfer_cmd;
    requires count == bus_proof_vsf_i2c_master_fifo_transfer_count;
    requires buffer_ptr == bus_proof_vsf_i2c_master_fifo_transfer_buffer_ptr;
    requires cur_cmd_ptr == bus_proof_vsf_i2c_master_fifo_transfer_cur_cmd_ptr;
    requires offset_ptr == bus_proof_vsf_i2c_master_fifo_transfer_offset_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_master_fifo_transfer_result);
*/
extern fsm_rt_t bus_proof_backend_vsf_i2c_master_fifo_transfer(vsf_i2c_t * i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd, uint_fast16_t count, uint8_t * buffer_ptr, vsf_i2c_cmd_t * cur_cmd_ptr, uint_fast16_t * offset_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->master_fifo_transfer == &bus_proof_backend_vsf_i2c_master_fifo_transfer;
    requires i2c_ptr == bus_proof_vsf_i2c_master_fifo_transfer_i2c_ptr;
    requires address == bus_proof_vsf_i2c_master_fifo_transfer_address;
    requires cmd == bus_proof_vsf_i2c_master_fifo_transfer_cmd;
    requires count == bus_proof_vsf_i2c_master_fifo_transfer_count;
    requires buffer_ptr == bus_proof_vsf_i2c_master_fifo_transfer_buffer_ptr;
    requires cur_cmd_ptr == bus_proof_vsf_i2c_master_fifo_transfer_cur_cmd_ptr;
    requires offset_ptr == bus_proof_vsf_i2c_master_fifo_transfer_offset_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_master_fifo_transfer_result);
*/
fsm_rt_t vsf_i2c_master_fifo_transfer(vsf_i2c_t * i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd, uint_fast16_t count, uint8_t * buffer_ptr, vsf_i2c_cmd_t * cur_cmd_ptr, uint_fast16_t * offset_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_slave_fifo_transfer_i2c_ptr; */
/*@ ghost extern bool const bus_proof_vsf_i2c_slave_fifo_transfer_transmit_or_receive; */
/*@ ghost extern uint_fast16_t const bus_proof_vsf_i2c_slave_fifo_transfer_count; */
/*@ ghost extern uint8_t * const bus_proof_vsf_i2c_slave_fifo_transfer_buffer_ptr; */
/*@ ghost extern const uint_fast16_t bus_proof_vsf_i2c_slave_fifo_transfer_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_slave_fifo_transfer_i2c_ptr;
    requires transmit_or_receive == bus_proof_vsf_i2c_slave_fifo_transfer_transmit_or_receive;
    requires count == bus_proof_vsf_i2c_slave_fifo_transfer_count;
    requires buffer_ptr == bus_proof_vsf_i2c_slave_fifo_transfer_buffer_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_slave_fifo_transfer_result);
*/
extern uint_fast16_t bus_proof_backend_vsf_i2c_slave_fifo_transfer(vsf_i2c_t * i2c_ptr, bool transmit_or_receive, uint_fast16_t count, uint8_t * buffer_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->slave_fifo_transfer == &bus_proof_backend_vsf_i2c_slave_fifo_transfer;
    requires i2c_ptr == bus_proof_vsf_i2c_slave_fifo_transfer_i2c_ptr;
    requires transmit_or_receive == bus_proof_vsf_i2c_slave_fifo_transfer_transmit_or_receive;
    requires count == bus_proof_vsf_i2c_slave_fifo_transfer_count;
    requires buffer_ptr == bus_proof_vsf_i2c_slave_fifo_transfer_buffer_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_slave_fifo_transfer_result);
*/
uint_fast16_t vsf_i2c_slave_fifo_transfer(vsf_i2c_t * i2c_ptr, bool transmit_or_receive, uint_fast16_t count, uint8_t * buffer_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_master_request_i2c_ptr; */
/*@ ghost extern uint16_t const bus_proof_vsf_i2c_master_request_address; */
/*@ ghost extern vsf_i2c_cmd_t const bus_proof_vsf_i2c_master_request_cmd; */
/*@ ghost extern uint_fast16_t const bus_proof_vsf_i2c_master_request_count; */
/*@ ghost extern uint8_t * const bus_proof_vsf_i2c_master_request_buffer_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_i2c_master_request_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_master_request_i2c_ptr;
    requires address == bus_proof_vsf_i2c_master_request_address;
    requires cmd == bus_proof_vsf_i2c_master_request_cmd;
    requires count == bus_proof_vsf_i2c_master_request_count;
    requires buffer_ptr == bus_proof_vsf_i2c_master_request_buffer_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_master_request_result);
*/
extern vsf_err_t bus_proof_backend_vsf_i2c_master_request(vsf_i2c_t * i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd, uint_fast16_t count, uint8_t * buffer_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->master_request == &bus_proof_backend_vsf_i2c_master_request;
    requires i2c_ptr == bus_proof_vsf_i2c_master_request_i2c_ptr;
    requires address == bus_proof_vsf_i2c_master_request_address;
    requires cmd == bus_proof_vsf_i2c_master_request_cmd;
    requires count == bus_proof_vsf_i2c_master_request_count;
    requires buffer_ptr == bus_proof_vsf_i2c_master_request_buffer_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_master_request_result);
*/
vsf_err_t vsf_i2c_master_request(vsf_i2c_t * i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd, uint_fast16_t count, uint8_t * buffer_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_slave_request_i2c_ptr; */
/*@ ghost extern bool const bus_proof_vsf_i2c_slave_request_transmit_or_receive; */
/*@ ghost extern uint_fast16_t const bus_proof_vsf_i2c_slave_request_count; */
/*@ ghost extern uint8_t * const bus_proof_vsf_i2c_slave_request_buffer_ptr; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_i2c_slave_request_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_slave_request_i2c_ptr;
    requires transmit_or_receive == bus_proof_vsf_i2c_slave_request_transmit_or_receive;
    requires count == bus_proof_vsf_i2c_slave_request_count;
    requires buffer_ptr == bus_proof_vsf_i2c_slave_request_buffer_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_slave_request_result);
*/
extern vsf_err_t bus_proof_backend_vsf_i2c_slave_request(vsf_i2c_t * i2c_ptr, bool transmit_or_receive, uint_fast16_t count, uint8_t * buffer_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->slave_request == &bus_proof_backend_vsf_i2c_slave_request;
    requires i2c_ptr == bus_proof_vsf_i2c_slave_request_i2c_ptr;
    requires transmit_or_receive == bus_proof_vsf_i2c_slave_request_transmit_or_receive;
    requires count == bus_proof_vsf_i2c_slave_request_count;
    requires buffer_ptr == bus_proof_vsf_i2c_slave_request_buffer_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_slave_request_result);
*/
vsf_err_t vsf_i2c_slave_request(vsf_i2c_t * i2c_ptr, bool transmit_or_receive, uint_fast16_t count, uint8_t * buffer_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_master_get_transferred_count_i2c_ptr; */
/*@ ghost extern const uint_fast16_t bus_proof_vsf_i2c_master_get_transferred_count_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_master_get_transferred_count_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_master_get_transferred_count_result);
*/
extern uint_fast16_t bus_proof_backend_vsf_i2c_master_get_transferred_count(vsf_i2c_t * i2c_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->master_get_transferred_count == &bus_proof_backend_vsf_i2c_master_get_transferred_count;
    requires i2c_ptr == bus_proof_vsf_i2c_master_get_transferred_count_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_master_get_transferred_count_result);
*/
uint_fast16_t vsf_i2c_master_get_transferred_count(vsf_i2c_t * i2c_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_slave_get_transferred_count_i2c_ptr; */
/*@ ghost extern const uint_fast16_t bus_proof_vsf_i2c_slave_get_transferred_count_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_slave_get_transferred_count_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_slave_get_transferred_count_result);
*/
extern uint_fast16_t bus_proof_backend_vsf_i2c_slave_get_transferred_count(vsf_i2c_t * i2c_ptr);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->slave_get_transferred_count == &bus_proof_backend_vsf_i2c_slave_get_transferred_count;
    requires i2c_ptr == bus_proof_vsf_i2c_slave_get_transferred_count_i2c_ptr;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_slave_get_transferred_count_result);
*/
uint_fast16_t vsf_i2c_slave_get_transferred_count(vsf_i2c_t * i2c_ptr);

/*@ ghost extern vsf_i2c_t * const bus_proof_vsf_i2c_ctrl_i2c_ptr; */
/*@ ghost extern vsf_i2c_ctrl_t const bus_proof_vsf_i2c_ctrl_ctrl; */
/*@ ghost extern void * const bus_proof_vsf_i2c_ctrl_param; */
/*@ ghost extern const vsf_err_t bus_proof_vsf_i2c_ctrl_result; */
/*@
    requires i2c_ptr == bus_proof_vsf_i2c_ctrl_i2c_ptr;
    requires ctrl == bus_proof_vsf_i2c_ctrl_ctrl;
    requires param == bus_proof_vsf_i2c_ctrl_param;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_ctrl_result);
*/
extern vsf_err_t bus_proof_backend_vsf_i2c_ctrl(vsf_i2c_t * i2c_ptr, vsf_i2c_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(i2c_ptr);
    requires \valid_read(i2c_ptr->op);
    requires i2c_ptr->op->ctrl == &bus_proof_backend_vsf_i2c_ctrl;
    requires i2c_ptr == bus_proof_vsf_i2c_ctrl_i2c_ptr;
    requires ctrl == bus_proof_vsf_i2c_ctrl_ctrl;
    requires param == bus_proof_vsf_i2c_ctrl_param;
    requires bus_proof_calls == 0;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures dispatched_once: bus_proof_calls == 1;
    ensures return_forwarded: \result == \old(bus_proof_vsf_i2c_ctrl_result);
*/
vsf_err_t vsf_i2c_ctrl(vsf_i2c_t * i2c_ptr, vsf_i2c_ctrl_t ctrl, void * param);

#include "hal/driver/common/i2c/i2c_common.c"
