/* @acsl-json {"unit": "fifo2req_spi", "description": "FIFO-to-request SPI cancel and transferred-count WP/RTE + mutant", "mode": "wp", "cpp_args": ["-Isource/hal/driver/common/spi"], "wp_args": ["-instantiate", "-instantiate-fct", "vsf_fifo2req_spi_cancel_transfer", "-wp-rte", "-wp-no-volatile", "-wp-model", "Bytes"], "functions": ["vsf_fifo2req_spi_cancel_transfer", "vsf_fifo2req_spi_get_transferred_count"], "provers": "qed,alt-ergo,z3", "timeout": 60, "mutants": [{"name": "omit_rx_reset", "file": "source/hal/driver/common/spi/fifo2req_spi.c", "old": "        if (fifo2req_spi_ptr->in.cnt > 0) {\n            fifo2req_spi_ptr->rx_transferred_count = fifo2req_spi_ptr->in.offset;\n        }\n        memset(&fifo2req_spi_ptr->in, 0, sizeof(fifo2req_spi_ptr->in));\n", "new": "        if (fifo2req_spi_ptr->in.cnt > 0) {\n            fifo2req_spi_ptr->rx_transferred_count = fifo2req_spi_ptr->in.offset;\n        }\n"}]} */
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
