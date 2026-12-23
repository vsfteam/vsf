#define __VSF_HAL_USE_FIFO2REQ_USART_CLASS_IMPLEMENT ENABLED

#include "hal/driver/driver.h"
#include "hal/driver/common/usart/fifo2req_usart.h"

/*@ ghost extern vsf_fifo2req_usart_t * const vsf_acsl_fifo2req_usart_adapter; */
/*@ ghost extern unsigned int vsf_acsl_fifo2req_usart_hw_irq; */

/*@ requires \valid_read(vsf_acsl_fifo2req_usart_adapter);
    requires usart_ptr == vsf_acsl_fifo2req_usart_adapter->usart;
    requires vsf_acsl_eff_prio(vsf_acsl_cur_prio, vsf_acsl_mask_prio) > VSF_ACSL_PRIO_SCHED_MAX;
    assigns vsf_acsl_fifo2req_usart_hw_irq;
    ensures vsf_acsl_fifo2req_usart_hw_irq == (\old(vsf_acsl_fifo2req_usart_hw_irq) | irq_mask);
*/
extern void (vsf_usart_irq_enable)(vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask);

/*@ requires \valid_read(vsf_acsl_fifo2req_usart_adapter);
    requires usart_ptr == vsf_acsl_fifo2req_usart_adapter->usart;
    requires vsf_acsl_eff_prio(vsf_acsl_cur_prio, vsf_acsl_mask_prio) > VSF_ACSL_PRIO_SCHED_MAX;
    assigns vsf_acsl_fifo2req_usart_hw_irq;
    ensures vsf_acsl_fifo2req_usart_hw_irq == (\old(vsf_acsl_fifo2req_usart_hw_irq) & ~irq_mask);
*/
extern void (vsf_usart_irq_disable)(vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask);

#include "hal/driver/common/usart/fifo2req_usart.c"
