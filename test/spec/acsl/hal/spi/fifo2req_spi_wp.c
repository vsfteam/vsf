#define __VSF_HAL_USE_FIFO2REQ_SPI_CLASS_IMPLEMENT ENABLED

#include "hal/driver/driver.h"
#include "hal/driver/common/spi/fifo2req_spi.h"

/*@ ghost extern vsf_fifo2req_spi_t * const spi_proof_adapter; */
/*@ ghost extern unsigned int spi_proof_hw_irq; */
/*@ ghost extern _Bool spi_proof_irq_on; */

/*@ assigns spi_proof_irq_on;
    ensures \result == \old(spi_proof_irq_on) && !spi_proof_irq_on;
*/
extern _Bool (vsf_disable_interrupt)(void);

/*@ assigns spi_proof_irq_on;
    ensures spi_proof_irq_on == level && \result == \old(spi_proof_irq_on);
*/
extern _Bool (vsf_set_interrupt)(_Bool level);

/*@ requires spi_ptr == spi_proof_adapter->spi;
    assigns spi_proof_hw_irq;
    ensures spi_proof_hw_irq == (\old(spi_proof_hw_irq) & ~irq_mask);
*/
extern void (vsf_spi_irq_disable)(vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*@ requires \valid(fifo2req_spi_ptr) && fifo2req_spi_ptr == spi_proof_adapter;
    requires \valid(fifo2req_spi_ptr->spi);
    assigns fifo2req_spi_ptr->in, fifo2req_spi_ptr->out,
            fifo2req_spi_ptr->tx_transferred_count, fifo2req_spi_ptr->rx_transferred_count,
            spi_proof_hw_irq, spi_proof_irq_on;
    ensures success: \result == VSF_ERR_NONE;
    ensures rx_released: fifo2req_spi_ptr->in.cnt == 0 && fifo2req_spi_ptr->in.offset == 0
                      && fifo2req_spi_ptr->in.buffer_ptr == \null;
    ensures tx_released: fifo2req_spi_ptr->out.cnt == 0 && fifo2req_spi_ptr->out.offset == 0
                      && fifo2req_spi_ptr->out.buffer_ptr == \null;
    ensures tx_progress: fifo2req_spi_ptr->tx_transferred_count ==
        \old(fifo2req_spi_ptr->out.cnt > 0 ? fifo2req_spi_ptr->out.offset : fifo2req_spi_ptr->tx_transferred_count);
    ensures rx_progress: fifo2req_spi_ptr->rx_transferred_count ==
        \old(fifo2req_spi_ptr->in.cnt > 0 ? fifo2req_spi_ptr->in.offset : fifo2req_spi_ptr->rx_transferred_count);
    ensures fifo_irqs_disabled: spi_proof_hw_irq ==
        (\old(spi_proof_hw_irq) & ~(VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX));
    ensures irq_level_restored: spi_proof_irq_on == \old(spi_proof_irq_on);
*/
vsf_err_t vsf_fifo2req_spi_cancel_transfer(vsf_fifo2req_spi_t *fifo2req_spi_ptr);

/*@ requires \valid(fifo2req_spi_ptr) && \valid(fifo2req_spi_ptr->spi);
    requires tx_count == \null || (\valid(tx_count) && \separated(tx_count, fifo2req_spi_ptr));
    requires rx_count == \null || (\valid(rx_count) && \separated(rx_count, fifo2req_spi_ptr));
    requires tx_count == \null || rx_count == \null || tx_count == rx_count || \separated(tx_count, rx_count);
    assigns *tx_count, *rx_count, spi_proof_irq_on;
    ensures tx_readback: tx_count != \null && tx_count != rx_count ==>
        *tx_count == \old(fifo2req_spi_ptr->tx_transferred_count);
    ensures rx_readback: rx_count != \null ==> *rx_count == \old(fifo2req_spi_ptr->rx_transferred_count);
    ensures irq_level_restored: spi_proof_irq_on == \old(spi_proof_irq_on);
*/
void vsf_fifo2req_spi_get_transferred_count(vsf_fifo2req_spi_t *fifo2req_spi_ptr,
                                            uint_fast32_t *tx_count,
                                            uint_fast32_t *rx_count);

#include "hal/driver/common/spi/fifo2req_spi.c"
