#define __VSF_HAL_USE_FIFO2REQ_SPI_CLASS_IMPLEMENT ENABLED

#include "hal/driver/driver.h"
#include "hal/driver/common/spi/fifo2req_spi.h"

/*@ ghost extern vsf_fifo2req_spi_t * const vsf_acsl_fifo2req_spi_adapter; */
/*@ ghost extern unsigned int vsf_acsl_fifo2req_spi_hw_irq; */

/*@ requires \valid_read(vsf_acsl_fifo2req_spi_adapter);
    requires spi_ptr == vsf_acsl_fifo2req_spi_adapter->spi;
    requires vsf_acsl_eff_prio(vsf_acsl_cur_prio, vsf_acsl_mask_prio) > VSF_ACSL_PRIO_SCHED_MAX;
    assigns vsf_acsl_fifo2req_spi_hw_irq;
    ensures vsf_acsl_fifo2req_spi_hw_irq == (\old(vsf_acsl_fifo2req_spi_hw_irq) & ~irq_mask);
*/
extern void (vsf_spi_irq_disable)(vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask);

#include "hal/driver/common/spi/fifo2req_spi.c"
