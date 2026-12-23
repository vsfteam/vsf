#define VSF_USART_CFG_FUNCTION_RENAME DISABLED
#define VSF_USART_CFG_MULTI_CLASS     DISABLED

#include "hal/driver/driver.h"

/*@ ghost extern vsf_usart_t * const bus_break_instance; */
/*@ ghost extern const vsf_usart_capability_t bus_break_capability; */
/*@ ghost extern const vsf_usart_ctrl_t bus_break_command; */
/*@ ghost extern const vsf_err_t bus_break_result; */
/*@ ghost extern unsigned char * const bus_proof_region; */
/*@ ghost extern const size_t bus_proof_size; */
/*@ ghost extern unsigned bus_proof_calls; */

/*@ requires usart_ptr == bus_break_instance;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    requires bus_proof_calls == 0;
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures bus_proof_calls == 1;
    ensures \result == \old(bus_break_capability);
*/
extern vsf_usart_capability_t vsf_usart_capability(vsf_usart_t *usart_ptr);

/*@ requires usart_ptr == bus_break_instance;
    requires ctrl == bus_break_command;
    requires param == \null;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    requires bus_proof_calls == 1;
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures bus_proof_calls == 2;
    ensures \result == \old(bus_break_result);
*/
extern vsf_err_t vsf_usart_ctrl(vsf_usart_t *usart_ptr, vsf_usart_ctrl_t ctrl, void *param);

/*@ assigns \nothing;
    ensures width: \result == (
        (mode & VSF_USART_BIT_LENGTH_MASK) == VSF_USART_5_BIT_LENGTH ? 5 :
        (mode & VSF_USART_BIT_LENGTH_MASK) == VSF_USART_6_BIT_LENGTH ? 6 :
        (mode & VSF_USART_BIT_LENGTH_MASK) == VSF_USART_7_BIT_LENGTH ? 7 :
        (mode & VSF_USART_BIT_LENGTH_MASK) == VSF_USART_8_BIT_LENGTH ? 8 :
        (mode & VSF_USART_BIT_LENGTH_MASK) == VSF_USART_9_BIT_LENGTH ? 9 :
        (mode & VSF_USART_BIT_LENGTH_MASK) == VSF_USART_10_BIT_LENGTH ? 10 : 0);
*/
static inline uint8_t vsf_usart_mode_to_data_bits(vsf_usart_mode_t mode);

/*@ requires usart_ptr == bus_break_instance;
    requires bus_break_capability.support_send_break;
    requires bus_break_command == VSF_USART_CTRL_SEND_BREAK;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    requires bus_proof_calls == 0;
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures capability_and_control_called: bus_proof_calls == 2;
    ensures return_forwarded: \result == \old(bus_break_result);
*/
static inline vsf_err_t vsf_usart_send_break(vsf_usart_t *usart_ptr);

/*@ requires usart_ptr == bus_break_instance;
    requires bus_break_capability.support_set_and_clear_break;
    requires bus_break_command == VSF_USART_CTRL_SET_BREAK;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    requires bus_proof_calls == 0;
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures capability_and_control_called: bus_proof_calls == 2;
    ensures return_forwarded: \result == \old(bus_break_result);
*/
static inline vsf_err_t vsf_usart_set_break(vsf_usart_t *usart_ptr);

/*@ requires usart_ptr == bus_break_instance;
    requires bus_break_capability.support_set_and_clear_break;
    requires bus_break_command == VSF_USART_CTRL_CLEAR_BREAK;
    requires \valid(bus_proof_region + (0 .. bus_proof_size - 1));
    requires bus_proof_calls == 0;
    assigns bus_proof_calls, bus_proof_region[0 .. bus_proof_size - 1];
    ensures capability_and_control_called: bus_proof_calls == 2;
    ensures return_forwarded: \result == \old(bus_break_result);
*/
static inline vsf_err_t vsf_usart_clear_break(vsf_usart_t *usart_ptr);
