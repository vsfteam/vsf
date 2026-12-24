/* @acsl-json {"unit": "bus_i2c_request", "description": "Per-byte I2C request helper and IRQ handler WP/RTE", "mode": "wp", "wp_args": ["-acsl-import", "test/spec/acsl/hal/driver/common/i2c/i2c_request_calls.acsl", "-wp-rte", "-wp-no-volatile", "-rte-no-pointer-call", "-wp-split", "-wp-model", "Typed"], "functions": ["vsf_i2c_request_irq_handler", "vsf_i2c_request_master_request"], "provers": "qed,alt-ergo,z3", "timeout": 10} */
#define VSF_I2C_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

/*@ ghost extern vsf_i2c_t * const vsf_acsl_i2c_req_instance; */
/*@ ghost extern vsf_i2c_request_t * const vsf_acsl_i2c_req_state; */
/*@ ghost extern const _Bool vsf_acsl_i2c_req_from_irq; */
/*@ ghost extern const vsf_err_t vsf_acsl_i2c_req_submit_result; */
/*@ ghost extern const uint32_t vsf_acsl_i2c_req_event; */
/*@ ghost extern _Bool vsf_acsl_i2c_req_sent; */
/*@ ghost extern _Bool vsf_acsl_i2c_req_notified; */

/*@
    logic integer vsf_i2c_req_data_cmd(integer cmd, integer idx, integer count) =
      idx == count ?
          (cmd & (uint32_t)~(VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART)) :
          (cmd & (uint32_t)~(VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART | VSF_I2C_CMD_STOP));

    logic integer vsf_i2c_req_start_cmd(integer cmd, integer count) =
      count == 0 ? cmd : ((uint32_t)cmd & (uint32_t)~VSF_I2C_CMD_STOP);
*/

/*@ requires i2c_ptr == vsf_acsl_i2c_req_instance;
    requires \valid_read(vsf_acsl_i2c_req_state);
    requires !vsf_acsl_i2c_req_sent;
    requires vsf_acsl_i2c_req_from_irq ||
             vsf_acsl_eff_prio(vsf_acsl_cur_prio, vsf_acsl_mask_prio) > VSF_ACSL_PRIO_SCHED_MAX;
    requires vsf_acsl_i2c_req_from_irq ==> 1 <= vsf_acsl_i2c_req_state->idx <= vsf_acsl_i2c_req_state->count;
    requires vsf_acsl_i2c_req_from_irq ==>
        \valid_read(vsf_acsl_i2c_req_state->buffer_ptr + (0 .. vsf_acsl_i2c_req_state->count - 1));
    requires irq_command: vsf_acsl_i2c_req_from_irq ==> command ==
        vsf_i2c_req_data_cmd(vsf_acsl_i2c_req_state->cmd, vsf_acsl_i2c_req_state->idx, vsf_acsl_i2c_req_state->count);
    requires irq_data: vsf_acsl_i2c_req_from_irq ==>
        data == vsf_acsl_i2c_req_state->buffer_ptr[vsf_acsl_i2c_req_state->idx - 1];
    requires start_command: !vsf_acsl_i2c_req_from_irq ==>
        command == vsf_i2c_req_start_cmd(vsf_acsl_i2c_req_state->cmd, vsf_acsl_i2c_req_state->count);
    requires start_address: !vsf_acsl_i2c_req_from_irq ==> data == vsf_acsl_i2c_req_state->address;
    assigns vsf_acsl_i2c_req_sent;
    ensures vsf_acsl_i2c_req_sent;
    ensures \result == (vsf_acsl_i2c_req_from_irq ? VSF_ERR_NONE : vsf_acsl_i2c_req_submit_result);
*/
extern vsf_err_t bus_request_send(vsf_i2c_t *i2c_ptr, vsf_i2c_cmd_t command, uint16_t data);

/*@ requires vsf_acsl_i2c_req_from_irq;
    requires i2c_ptr == vsf_acsl_i2c_req_instance;
    requires \valid_read(vsf_acsl_i2c_req_state);
    requires target == vsf_acsl_i2c_req_state->cfg.isr.target_ptr;
    requires event_forwarded: mask == vsf_acsl_i2c_req_event;
    requires !vsf_acsl_i2c_req_notified;
    assigns vsf_acsl_i2c_req_notified;
    ensures vsf_acsl_i2c_req_notified;
*/
extern void bus_request_callback(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask);

/*@ requires i2c_request_ptr->fn == &bus_request_send;
    requires i2c_request_ptr->cfg.isr.handler_fn == \null ||
             i2c_request_ptr->cfg.isr.handler_fn == &bus_request_callback;
*/
void vsf_i2c_request_irq_handler(vsf_i2c_t *i2c_ptr,
                                 vsf_i2c_request_t *i2c_request_ptr,
                                 uint32_t interrupt_mask,
                                 uint32_t param);

/*@ requires i2c_request_ptr->fn == &bus_request_send; */
vsf_err_t vsf_i2c_request_master_request(vsf_i2c_t *i2c_ptr,
                                         vsf_i2c_request_t *i2c_request_ptr,
                                         uint16_t address,
                                         vsf_i2c_cmd_t cmd,
                                         uint16_t count,
                                         uint8_t *buffer_ptr);

#include "hal/driver/common/i2c/i2c_request.c"
