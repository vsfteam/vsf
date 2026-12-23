#define VSF_I2C_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

/*@ ghost extern vsf_i2c_t * const bus_request_instance; */
/*@ ghost extern vsf_i2c_request_t * const bus_request_state; */
/*@ ghost extern const _Bool bus_request_from_irq; */
/*@ ghost extern const vsf_err_t bus_request_submit_result; */
/*@ ghost extern const uint32_t bus_request_event; */
/*@ ghost extern _Bool bus_request_sent; */
/*@ ghost extern _Bool bus_request_notified; */

/*@ assigns \nothing; */
extern vsf_gint_state_t (vsf_disable_interrupt)(void);

/*@ assigns \nothing; */
extern vsf_gint_state_t (vsf_set_interrupt)(vsf_gint_state_t level);

/*@ logic integer bus_i2c_data_cmd(integer cmd, integer idx, integer count) =
      idx == count ?
          (cmd & (uint32_t)~(VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART)) :
          (cmd & (uint32_t)~(VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART | VSF_I2C_CMD_STOP));

    logic integer bus_i2c_start_cmd(integer cmd, integer count) =
      count == 0 ? cmd : ((uint32_t)cmd & (uint32_t)~VSF_I2C_CMD_STOP);

    predicate bus_i2c_irq_nack(integer mask) = (mask & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT) != 0;
*/

/*@ requires i2c_ptr == bus_request_instance;
    requires \valid_read(bus_request_state);
    requires !bus_request_sent;
    requires bus_request_from_irq ==> 1 <= bus_request_state->idx <= bus_request_state->count;
    requires bus_request_from_irq ==>
        \valid_read(bus_request_state->buffer_ptr + (0 .. bus_request_state->count - 1));
    requires irq_command: bus_request_from_irq ==> command ==
        bus_i2c_data_cmd(bus_request_state->cmd, bus_request_state->idx, bus_request_state->count);
    requires irq_data: bus_request_from_irq ==>
        data == bus_request_state->buffer_ptr[bus_request_state->idx - 1];
    requires start_command: !bus_request_from_irq ==>
        command == bus_i2c_start_cmd(bus_request_state->cmd, bus_request_state->count);
    requires start_address: !bus_request_from_irq ==> data == bus_request_state->address;
    assigns bus_request_sent;
    ensures bus_request_sent;
    ensures \result == (bus_request_from_irq ? VSF_ERR_NONE : bus_request_submit_result);
*/
extern vsf_err_t bus_request_send(vsf_i2c_t *i2c_ptr, vsf_i2c_cmd_t command, uint16_t data);

/*@ requires bus_request_from_irq;
    requires i2c_ptr == bus_request_instance;
    requires \valid_read(bus_request_state);
    requires target == bus_request_state->cfg.isr.target_ptr;
    requires event_forwarded: mask == bus_request_event;
    requires !bus_request_notified;
    assigns bus_request_notified;
    ensures bus_request_notified;
*/
extern void bus_request_callback(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask);

/*@ requires \valid(i2c_request_ptr);
    requires \valid_read(i2c_ptr);
    requires i2c_request_ptr == bus_request_state && i2c_ptr == bus_request_instance;
    requires i2c_request_ptr->fn == &bus_request_send;
    requires \valid_read(i2c_request_ptr->buffer_ptr + (0 .. i2c_request_ptr->count - 1));
    requires \separated(i2c_request_ptr, i2c_ptr,
                         i2c_request_ptr->buffer_ptr + (0 .. i2c_request_ptr->count - 1));
    requires i2c_request_ptr->idx < 65535;
    requires i2c_request_ptr->cfg.isr.handler_fn == \null ||
             i2c_request_ptr->cfg.isr.handler_fn == &bus_request_callback;
    requires bus_request_from_irq && !bus_request_sent && !bus_request_notified;
    requires bus_request_event ==
             ((interrupt_mask & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT) != 0 ? VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT
                                             : VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    assigns i2c_request_ptr->idx, bus_request_sent, bus_request_notified;
    ensures nack_keeps_index: bus_i2c_irq_nack(interrupt_mask) ==>
        i2c_request_ptr->idx == \old(i2c_request_ptr->idx);
    ensures data_or_completion_advances_index: !bus_i2c_irq_nack(interrupt_mask) ==>
        i2c_request_ptr->idx == \old(i2c_request_ptr->idx) + 1;
    ensures sends_only_data_step: bus_request_sent <==>
        !bus_i2c_irq_nack(interrupt_mask) && \old(i2c_request_ptr->idx) < i2c_request_ptr->count;
    ensures notifies_terminal_event: bus_request_notified <==>
       (bus_i2c_irq_nack(interrupt_mask) || \old(i2c_request_ptr->idx) >= i2c_request_ptr->count) &&
       i2c_request_ptr->cfg.isr.handler_fn != \null;
*/
void vsf_i2c_request_irq_handler(vsf_i2c_t *i2c_ptr,
                                 vsf_i2c_request_t *i2c_request_ptr,
                                 uint32_t interrupt_mask,
                                 uint32_t param);

/*@ requires \valid(i2c_request_ptr);
    requires \valid_read(i2c_ptr);
    requires i2c_request_ptr == bus_request_state && i2c_ptr == bus_request_instance;
    requires i2c_request_ptr->fn == &bus_request_send;
    requires \valid_read(buffer_ptr + (0 .. count - 1));
    requires \separated(i2c_request_ptr, i2c_ptr, buffer_ptr + (0 .. count - 1));
    requires !bus_request_from_irq && !bus_request_sent;
    assigns i2c_request_ptr->address, i2c_request_ptr->cmd, i2c_request_ptr->count,
            i2c_request_ptr->idx, i2c_request_ptr->buffer_ptr, bus_request_sent;
    ensures address_saved: i2c_request_ptr->address == address;
    ensures command_saved: i2c_request_ptr->cmd == cmd;
    ensures count_saved: i2c_request_ptr->count == count;
    ensures index_reset: i2c_request_ptr->idx == 0;
    ensures buffer_saved: i2c_request_ptr->buffer_ptr == buffer_ptr;
    ensures address_phase_called: bus_request_sent;
    ensures backend_status_forwarded: \result == bus_request_submit_result;
*/
vsf_err_t vsf_i2c_request_master_request(vsf_i2c_t *i2c_ptr,
                                         vsf_i2c_request_t *i2c_request_ptr,
                                         uint16_t address,
                                         vsf_i2c_cmd_t cmd,
                                         uint16_t count,
                                         uint8_t *buffer_ptr);

#include "hal/driver/common/i2c/i2c_request.c"
