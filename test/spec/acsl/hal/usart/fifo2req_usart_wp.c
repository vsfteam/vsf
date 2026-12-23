#define __VSF_HAL_USE_FIFO2REQ_USART_CLASS_IMPLEMENT ENABLED

#include "hal/driver/driver.h"
#include "hal/driver/common/usart/fifo2req_usart.h"

/*@ ghost extern vsf_fifo2req_usart_t * const usart_proof_adapter; */
/*@ ghost extern unsigned int usart_proof_hw_irq; */
/*@ ghost extern unsigned int usart_proof_irq_on; */

/*@ assigns usart_proof_irq_on;
    ensures \result == (\old(usart_proof_irq_on) ? 1 : 0) && usart_proof_irq_on == 0;
*/
extern vsf_gint_state_t (vsf_disable_interrupt)(void);

/*@ assigns usart_proof_irq_on;
    ensures usart_proof_irq_on == (level ? 1 : 0);
    ensures \result == (\old(usart_proof_irq_on) ? 1 : 0);
*/
extern vsf_gint_state_t (vsf_set_interrupt)(vsf_gint_state_t level);

/*@ requires \valid_read(usart_proof_adapter);
    requires usart_ptr == usart_proof_adapter->usart;
    requires usart_proof_irq_on == 0;
    assigns usart_proof_hw_irq;
    ensures usart_proof_hw_irq == (\old(usart_proof_hw_irq) | irq_mask);
*/
extern void (vsf_usart_irq_enable)(vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@ requires \valid_read(usart_proof_adapter);
    requires usart_ptr == usart_proof_adapter->usart;
    requires usart_proof_irq_on == 0;
    assigns usart_proof_hw_irq;
    ensures usart_proof_hw_irq == (\old(usart_proof_hw_irq) & ~irq_mask);
*/
extern void (vsf_usart_irq_disable)(vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@ requires \valid(request_item_ptr);
    assigns request_item_ptr->buffer, request_item_ptr->max_count, request_item_ptr->count;
    ensures buffer_saved: request_item_ptr->buffer == buffer;
    ensures length_saved: request_item_ptr->max_count == (uint32_t)max_count;
    ensures count_reset: request_item_ptr->count == 0;
*/
static void __vsf_fifo2req_usart_isr_init(vsf_fifo2req_usart_item_t *request_item_ptr,
                                          void *buffer,
                                          uint_fast32_t max_count);

/*@ requires \valid(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires fifo2req_usart_ptr == usart_proof_adapter;
    requires usart_proof_irq_on == 0 || usart_proof_irq_on == 1;
    requires \valid(fifo2req_usart_ptr->usart);
    requires count > 0 && count <= 0xFFFFFFFFU && buffer_ptr != \null;
    requires \valid((char *)buffer_ptr + (0 .. count - 1));
    requires \separated(fifo2req_usart_ptr, fifo2req_usart_ptr->usart,
                        (char *)buffer_ptr + (0 .. count - 1));
    assigns fifo2req_usart_ptr->rx, fifo2req_usart_ptr->rx_active,
            usart_proof_hw_irq, usart_proof_irq_on;
    ensures accepted: \result == VSF_ERR_NONE;
    ensures rx_active: fifo2req_usart_ptr->rx_active;
    ensures rx_buffer_bound: fifo2req_usart_ptr->rx.buffer == buffer_ptr;
    ensures rx_length_bound: fifo2req_usart_ptr->rx.max_count == (uint32_t)count;
    ensures full_length_without_abi_restriction: fifo2req_usart_ptr->rx.max_count == count;
    ensures rx_count_reset: fifo2req_usart_ptr->rx.count == 0;
    ensures rx_irq_enabled: usart_proof_hw_irq ==
                            (\old(usart_proof_hw_irq) | VSF_USART_IRQ_MASK_RX);
    ensures irq_level_restored: usart_proof_irq_on == \old(usart_proof_irq_on);
*/
vsf_err_t vsf_fifo2req_usart_request_rx(vsf_fifo2req_usart_t *fifo2req_usart_ptr,
                                        void *buffer_ptr, uint_fast32_t count);

/*@ requires \valid(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires \initialized(&fifo2req_usart_ptr->rx.count);
    requires fifo2req_usart_ptr == usart_proof_adapter;
    requires usart_proof_irq_on == 0 || usart_proof_irq_on == 1;
    requires \valid(fifo2req_usart_ptr->usart);
    requires \separated(fifo2req_usart_ptr, fifo2req_usart_ptr->usart);
    assigns fifo2req_usart_ptr->rx.max_count, fifo2req_usart_ptr->rx_active,
            usart_proof_hw_irq, usart_proof_irq_on;
    ensures canceled: \result == VSF_ERR_NONE;
    ensures request_inactive: !fifo2req_usart_ptr->rx_active;
    ensures limit_is_progress: fifo2req_usart_ptr->rx.max_count ==
                                \old(fifo2req_usart_ptr->rx.count);
    ensures count_preserved: fifo2req_usart_ptr->rx.count ==
                             \old(fifo2req_usart_ptr->rx.count);
    ensures fifo_irq_disabled: usart_proof_hw_irq ==
                               (\old(usart_proof_hw_irq) & ~VSF_USART_IRQ_MASK_RX);
    ensures irq_level_restored: usart_proof_irq_on == \old(usart_proof_irq_on);
*/
vsf_err_t vsf_fifo2req_usart_cancel_rx(vsf_fifo2req_usart_t *fifo2req_usart_ptr);

/*@ requires \valid(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires \initialized(&fifo2req_usart_ptr->tx.count);
    requires fifo2req_usart_ptr == usart_proof_adapter;
    requires usart_proof_irq_on == 0 || usart_proof_irq_on == 1;
    requires \valid(fifo2req_usart_ptr->usart);
    requires \separated(fifo2req_usart_ptr, fifo2req_usart_ptr->usart);
    assigns fifo2req_usart_ptr->tx.max_count, fifo2req_usart_ptr->tx_active,
            usart_proof_hw_irq, usart_proof_irq_on;
    ensures canceled: \result == VSF_ERR_NONE;
    ensures request_inactive: !fifo2req_usart_ptr->tx_active;
    ensures limit_is_progress: fifo2req_usart_ptr->tx.max_count ==
                                \old(fifo2req_usart_ptr->tx.count);
    ensures count_preserved: fifo2req_usart_ptr->tx.count ==
                             \old(fifo2req_usart_ptr->tx.count);
    ensures fifo_irq_disabled: usart_proof_hw_irq ==
                               (\old(usart_proof_hw_irq) & ~VSF_USART_IRQ_MASK_TX);
    ensures irq_level_restored: usart_proof_irq_on == \old(usart_proof_irq_on);
*/
vsf_err_t vsf_fifo2req_usart_cancel_tx(vsf_fifo2req_usart_t *fifo2req_usart_ptr);

/*@ requires \valid_read(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires \initialized(&fifo2req_usart_ptr->rx.count);
    requires fifo2req_usart_ptr->usart != \null;
    assigns \nothing;
    ensures exact_count: \result == fifo2req_usart_ptr->rx.count;
*/
int_fast32_t vsf_fifo2req_usart_get_rx_count(vsf_fifo2req_usart_t *fifo2req_usart_ptr);

/*@ requires \valid_read(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires \initialized(&fifo2req_usart_ptr->tx.count);
    requires fifo2req_usart_ptr->usart != \null;
    assigns \nothing;
    ensures exact_count: \result == fifo2req_usart_ptr->tx.count;
*/
int_fast32_t vsf_fifo2req_usart_get_tx_count(vsf_fifo2req_usart_t *fifo2req_usart_ptr);

#include "hal/driver/common/usart/fifo2req_usart.c"
