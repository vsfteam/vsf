/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#define __VSF_HAL_USE_FIFO2REQ_SPI_CLASS_IMPLEMENT  ENABLED
#include "hal/vsf_hal_cfg.h"

#if (VSF_HAL_USE_SPI == ENABLED) && (VSF_HAL_USE_FIFO2REQ_SPI == ENABLED)

#include "hal/driver/driver.h"
#include "./fifo2req_spi.h"

/*============================ MACROS ========================================*/

#ifdef VSF_FIFO2REQ_SPI_CFG_CALL_PREFIX
#   undef VSF_SPI_CFG_PREFIX
#   define VSF_SPI_CFG_PREFIX                       VSF_FIFO2REQ_SPI_CFG_CALL_PREFIX
#endif

#define VSF_SPI_IMP_DEC_EXTERN_OP                   ENABLED

#ifndef VSF_FIFO2REQ_SPI_PROTECT_LEVEL
#   define VSF_FIFO2REQ_SPI_PROTECT_LEVEL           interrupt
#endif

#define vsf_fifo2req_spi_protect                    vsf_protect(VSF_FIFO2REQ_SPI_PROTECT_LEVEL)
#define vsf_fifo2req_spi_unprotect                  vsf_unprotect(VSF_FIFO2REQ_SPI_PROTECT_LEVEL)

#ifndef VSF_FIFO2REQ_SPI_CFG_ISR_PROTECT_EN
#   define VSF_FIFO2REQ_SPI_CFG_ISR_PROTECT_EN      ENABLED
#endif
#if VSF_FIFO2REQ_SPI_CFG_ISR_PROTECT_EN == ENABLED
#   define vsf_fifo2req_spi_isr_protect             vsf_fifo2req_spi_protect
#   define vsf_fifo2req_spi_isr_unprotect           vsf_fifo2req_spi_unprotect
#else
#   define vsf_fifo2req_spi_isr_protect()           ((vsf_protect_t)0)
#   define vsf_fifo2req_spi_isr_unprotect(__state)  ((void)(__state))
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ INCLUDES ======================================*/
/*============================ IMPLEMENTATION ================================*/

/*@ ghost extern vsf_fifo2req_spi_t * const vsf_acsl_fifo2req_spi_adapter; */
/*@ ghost extern unsigned int vsf_acsl_fifo2req_spi_hw_irq; */

static void __vsf_fifo2req_spi_isr_handler(void * target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    vsf_fifo2req_spi_t * fifo2req_spi_ptr = (vsf_fifo2req_spi_t *)target_ptr;
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    vsf_spi_irq_mask_t current_irq_mask = (irq_mask & ~(VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX));
    vsf_spi_isr_t isr;

    vsf_protect_t state = vsf_fifo2req_spi_isr_protect();
        if (irq_mask & VSF_SPI_IRQ_MASK_RX) {
            irq_mask &= ~VSF_SPI_IRQ_MASK_RX;
            if (fifo2req_spi_ptr->in.cnt > 0) {
                if (fifo2req_spi_ptr->rx_discard_cnt > 0) {
                    uint_fast32_t discard_off = 0;
                    vsf_spi_fifo_transfer(fifo2req_spi_ptr->spi,
                                          NULL, NULL,
                                          NULL, &discard_off,
                                          fifo2req_spi_ptr->rx_discard_cnt);
                    fifo2req_spi_ptr->rx_discard_cnt -= discard_off;
                }
                if ((fifo2req_spi_ptr->rx_discard_cnt == 0) &&
                    (fifo2req_spi_ptr->in.offset < fifo2req_spi_ptr->in.cnt)) {
                    vsf_spi_fifo_transfer(fifo2req_spi_ptr->spi,
                                          NULL, NULL,
                                          fifo2req_spi_ptr->in.buffer_ptr, &fifo2req_spi_ptr->in.offset,
                                          fifo2req_spi_ptr->in.cnt);
                    fifo2req_spi_ptr->rx_transferred_count = fifo2req_spi_ptr->in.offset;
                }

                if (fifo2req_spi_ptr->in.offset >= fifo2req_spi_ptr->in.cnt) {
                    vsf_spi_irq_disable(fifo2req_spi_ptr->spi, VSF_SPI_IRQ_MASK_RX);
                    memset(&fifo2req_spi_ptr->in, 0, sizeof(fifo2req_spi_ptr->in));
                    current_irq_mask |= VSF_SPI_IRQ_MASK_CPL;
                }
            } else if (fifo2req_spi_ptr->irq_mask & VSF_SPI_IRQ_MASK_RX) {
                current_irq_mask |= VSF_SPI_IRQ_MASK_RX;
            }
        }

        if (irq_mask & VSF_SPI_IRQ_MASK_TX) {
            if (fifo2req_spi_ptr->out.cnt > 0) {
                if (fifo2req_spi_ptr->out.offset < fifo2req_spi_ptr->out.cnt) {
                    vsf_spi_fifo_transfer(fifo2req_spi_ptr->spi,
                                          fifo2req_spi_ptr->out.buffer_ptr, &fifo2req_spi_ptr->out.offset,
                                          NULL, NULL,
                                          fifo2req_spi_ptr->out.cnt);
                    fifo2req_spi_ptr->tx_transferred_count = fifo2req_spi_ptr->out.offset;
                }

                if (fifo2req_spi_ptr->out.offset >= fifo2req_spi_ptr->out.cnt) {
                    vsf_spi_irq_disable(fifo2req_spi_ptr->spi, VSF_SPI_IRQ_MASK_TX);
                    memset(&fifo2req_spi_ptr->out, 0, sizeof(fifo2req_spi_ptr->out));
                    current_irq_mask |= VSF_SPI_IRQ_MASK_TX_CPL;
                }
            } else if (fifo2req_spi_ptr->irq_mask & VSF_SPI_IRQ_MASK_TX) {
                current_irq_mask |= VSF_SPI_IRQ_MASK_TX;
            }
        }

        current_irq_mask &= fifo2req_spi_ptr->irq_mask;
        isr = fifo2req_spi_ptr->isr;
    vsf_fifo2req_spi_isr_unprotect(state);

    if (current_irq_mask & VSF_SPI_IRQ_ALL_BITS_MASK) {
        if (isr.handler_fn != NULL) {
            isr.handler_fn(isr.target_ptr, (void *)fifo2req_spi_ptr, current_irq_mask);
        }
    }
}

vsf_err_t vsf_fifo2req_spi_init(vsf_fifo2req_spi_t *fifo2req_spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    vsf_spi_cfg_t request_cfg = *cfg_ptr;
    vsf_spi_isr_t orig_isr = fifo2req_spi_ptr->isr;

    fifo2req_spi_ptr->isr = request_cfg.isr;
    request_cfg.isr.handler_fn = __vsf_fifo2req_spi_isr_handler;
    request_cfg.isr.target_ptr = (void *)fifo2req_spi_ptr;

    vsf_err_t err = vsf_spi_init(fifo2req_spi_ptr->spi, &request_cfg);
    if (err == VSF_ERR_NONE) {
        memset(&fifo2req_spi_ptr->in, 0, sizeof(fifo2req_spi_ptr->in));
        memset(&fifo2req_spi_ptr->out, 0, sizeof(fifo2req_spi_ptr->out));
        fifo2req_spi_ptr->irq_mask = 0;
        fifo2req_spi_ptr->tx_transferred_count = 0;
        fifo2req_spi_ptr->rx_transferred_count = 0;
        fifo2req_spi_ptr->rx_discard_cnt = 0;
    } else {
        fifo2req_spi_ptr->isr = orig_isr;
    }
    return err;
}

void vsf_fifo2req_spi_fini(vsf_fifo2req_spi_t *fifo2req_spi_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    vsf_protect_t state = vsf_fifo2req_spi_protect();
        memset(&fifo2req_spi_ptr->in, 0, sizeof(fifo2req_spi_ptr->in));
        memset(&fifo2req_spi_ptr->out, 0, sizeof(fifo2req_spi_ptr->out));
        fifo2req_spi_ptr->irq_mask = 0;
        fifo2req_spi_ptr->tx_transferred_count = 0;
        fifo2req_spi_ptr->rx_transferred_count = 0;
        fifo2req_spi_ptr->rx_discard_cnt = 0;
    vsf_fifo2req_spi_unprotect(state);

    vsf_spi_fini(fifo2req_spi_ptr->spi);
}

vsf_err_t vsf_fifo2req_spi_get_configuration(vsf_fifo2req_spi_t *fifo2req_spi_ptr,
                                             vsf_spi_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    vsf_err_t result = vsf_spi_get_configuration(fifo2req_spi_ptr->spi, cfg_ptr);

    // Restore the original ISR configuration that was saved during init
    if (result == VSF_ERR_NONE) {
        cfg_ptr->isr = fifo2req_spi_ptr->isr;
    }

    return result;
}

fsm_rt_t vsf_fifo2req_spi_enable(vsf_fifo2req_spi_t *fifo2req_spi_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    return vsf_spi_enable(fifo2req_spi_ptr->spi);
}

fsm_rt_t vsf_fifo2req_spi_disable(vsf_fifo2req_spi_t *fifo2req_spi_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    return vsf_spi_disable(fifo2req_spi_ptr->spi);
}

void vsf_fifo2req_spi_irq_enable(vsf_fifo2req_spi_t *fifo2req_spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);
    VSF_HAL_ASSERT((irq_mask & ~VSF_SPI_IRQ_ALL_BITS_MASK) == 0);

    vsf_spi_irq_mask_t others_irq_mask = irq_mask & ~(VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL);

    vsf_protect_t state = vsf_fifo2req_spi_protect();
        vsf_spi_irq_mask_t next_mask = fifo2req_spi_ptr->irq_mask | irq_mask;
        VSF_HAL_ASSERT(((next_mask & VSF_SPI_IRQ_MASK_RX) == 0) || ((next_mask & VSF_SPI_IRQ_MASK_CPL) == 0));
        VSF_HAL_ASSERT(((next_mask & VSF_SPI_IRQ_MASK_TX) == 0) || ((next_mask & VSF_SPI_IRQ_MASK_TX_CPL) == 0));

        fifo2req_spi_ptr->irq_mask = next_mask;
        if (others_irq_mask) {
            vsf_spi_irq_enable(fifo2req_spi_ptr->spi, others_irq_mask);
        }
    vsf_fifo2req_spi_unprotect(state);
}

void vsf_fifo2req_spi_irq_disable(vsf_fifo2req_spi_t *fifo2req_spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);
    VSF_HAL_ASSERT((irq_mask & ~VSF_SPI_IRQ_ALL_BITS_MASK) == 0);

    vsf_spi_irq_mask_t others_irq_mask = irq_mask & ~(VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL);

    vsf_protect_t state = vsf_fifo2req_spi_protect();
        fifo2req_spi_ptr->irq_mask &= ~irq_mask;
        if (fifo2req_spi_ptr->in.cnt > 0) {
            others_irq_mask &= ~VSF_SPI_IRQ_MASK_RX;
        }
        if (fifo2req_spi_ptr->out.cnt > 0) {
            others_irq_mask &= ~VSF_SPI_IRQ_MASK_TX;
        }
        if (others_irq_mask) {
            vsf_spi_irq_disable(fifo2req_spi_ptr->spi, others_irq_mask);
        }
    vsf_fifo2req_spi_unprotect(state);
}

vsf_spi_status_t vsf_fifo2req_spi_status(vsf_fifo2req_spi_t *fifo2req_spi_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    return vsf_spi_status(fifo2req_spi_ptr->spi);
}

vsf_err_t vsf_fifo2req_spi_cs_active(vsf_fifo2req_spi_t *fifo2req_spi_ptr, uint_fast8_t index)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    return vsf_spi_cs_active(fifo2req_spi_ptr->spi, index);
}

vsf_err_t vsf_fifo2req_spi_cs_inactive(vsf_fifo2req_spi_t *fifo2req_spi_ptr, uint_fast8_t index)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    return vsf_spi_cs_inactive(fifo2req_spi_ptr->spi, index);
}

void vsf_fifo2req_spi_fifo_transfer(vsf_fifo2req_spi_t *fifo2req_spi_ptr,
                                    void               *out_buffer_ptr,
                                    uint_fast32_t      *out_offset_ptr,
                                    void               *in_buffer_ptr,
                                    uint_fast32_t      *in_offset_ptr,
                                    uint_fast32_t       count)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    // TODO
    VSF_HAL_ASSERT(0);
}

uint_fast16_t vsf_fifo2req_spi_slave_fifo_transfer(vsf_fifo2req_spi_t *fifo2req_spi_ptr,
                                                   bool transmit_or_receive,
                                                   uint_fast16_t count,
                                                   uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    // TODO
    VSF_HAL_ASSERT(0);
    return 0;
}

vsf_err_t vsf_fifo2req_spi_request_transfer(vsf_fifo2req_spi_t *fifo2req_spi_ptr, void *out_buffer_ptr,
                                   void *in_buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);
    VSF_HAL_ASSERT(count != 0);

    vsf_spi_irq_mask_t cb_mask = 0;
    vsf_spi_isr_t isr;

    vsf_protect_t state = vsf_fifo2req_spi_protect();
        VSF_HAL_ASSERT(fifo2req_spi_ptr->in.cnt == 0);
        VSF_HAL_ASSERT(fifo2req_spi_ptr->out.cnt == 0);

        fifo2req_spi_ptr->in.cnt = count;
        fifo2req_spi_ptr->in.offset = 0;
        fifo2req_spi_ptr->in.buffer_ptr = in_buffer_ptr;
        fifo2req_spi_ptr->out.cnt = count;
        fifo2req_spi_ptr->out.offset = 0;
        fifo2req_spi_ptr->out.buffer_ptr = out_buffer_ptr;
        fifo2req_spi_ptr->tx_transferred_count = 0;
        fifo2req_spi_ptr->rx_transferred_count = 0;

        if (fifo2req_spi_ptr->rx_discard_cnt > 0) {
            uint_fast32_t discard_off = 0;
            vsf_spi_fifo_transfer(fifo2req_spi_ptr->spi,
                                  NULL, NULL,
                                  NULL, &discard_off,
                                  fifo2req_spi_ptr->rx_discard_cnt);
            fifo2req_spi_ptr->rx_discard_cnt -= discard_off;
        }

        vsf_spi_fifo_transfer(fifo2req_spi_ptr->spi,
                              fifo2req_spi_ptr->out.buffer_ptr, &fifo2req_spi_ptr->out.offset,
                              NULL, NULL,
                              fifo2req_spi_ptr->out.cnt);
        fifo2req_spi_ptr->tx_transferred_count = fifo2req_spi_ptr->out.offset;

        bool tx_done = (fifo2req_spi_ptr->out.offset >= fifo2req_spi_ptr->out.cnt);
        if (tx_done) {
            memset(&fifo2req_spi_ptr->out, 0, sizeof(fifo2req_spi_ptr->out));
            cb_mask = fifo2req_spi_ptr->irq_mask & VSF_SPI_IRQ_MASK_TX_CPL;
        }
        isr = fifo2req_spi_ptr->isr;

        vsf_spi_irq_mask_t en_mask = VSF_SPI_IRQ_MASK_RX | (tx_done ? 0 : VSF_SPI_IRQ_MASK_TX);
        vsf_spi_irq_enable(fifo2req_spi_ptr->spi, en_mask);
    vsf_fifo2req_spi_unprotect(state);

    if ((cb_mask != 0) && (isr.handler_fn != NULL)) {
        isr.handler_fn(isr.target_ptr, (void *)fifo2req_spi_ptr, cb_mask);
    }
    return VSF_ERR_NONE;
}

/*@ requires \valid(fifo2req_spi_ptr) && fifo2req_spi_ptr == vsf_acsl_fifo2req_spi_adapter;
    requires \valid(fifo2req_spi_ptr->spi);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns fifo2req_spi_ptr->in, fifo2req_spi_ptr->out,
            fifo2req_spi_ptr->tx_transferred_count, fifo2req_spi_ptr->rx_transferred_count,
            fifo2req_spi_ptr->rx_discard_cnt,
            vsf_acsl_fifo2req_spi_hw_irq, vsf_acsl_mask_prio;
    ensures success: \result == VSF_ERR_NONE;
    ensures rx_released: fifo2req_spi_ptr->in.cnt == 0 && fifo2req_spi_ptr->in.offset == 0
                      && fifo2req_spi_ptr->in.buffer_ptr == \null;
    ensures tx_released: fifo2req_spi_ptr->out.cnt == 0 && fifo2req_spi_ptr->out.offset == 0
                      && fifo2req_spi_ptr->out.buffer_ptr == \null;
    ensures tx_progress: fifo2req_spi_ptr->tx_transferred_count ==
        \old(fifo2req_spi_ptr->out.cnt > 0 ? fifo2req_spi_ptr->out.offset : fifo2req_spi_ptr->tx_transferred_count);
    ensures rx_progress: fifo2req_spi_ptr->rx_transferred_count ==
        \old(fifo2req_spi_ptr->in.cnt > 0 ? fifo2req_spi_ptr->in.offset : fifo2req_spi_ptr->rx_transferred_count);
    ensures fifo_irqs_disabled: vsf_acsl_fifo2req_spi_hw_irq ==
        (\old(vsf_acsl_fifo2req_spi_hw_irq) & ~(VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX));
    ensures irq_level_restored: vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
vsf_err_t vsf_fifo2req_spi_cancel_transfer(vsf_fifo2req_spi_t *fifo2req_spi_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    vsf_protect_t state = vsf_fifo2req_spi_protect();
        vsf_spi_irq_disable(fifo2req_spi_ptr->spi, VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX);
        bool was_active = (fifo2req_spi_ptr->in.cnt > 0);
        if (fifo2req_spi_ptr->out.cnt > 0) {
            fifo2req_spi_ptr->tx_transferred_count = fifo2req_spi_ptr->out.offset;
        }
        if (fifo2req_spi_ptr->in.cnt > 0) {
            fifo2req_spi_ptr->rx_transferred_count = fifo2req_spi_ptr->in.offset;
        }
        memset(&fifo2req_spi_ptr->in, 0, sizeof(fifo2req_spi_ptr->in));
        memset(&fifo2req_spi_ptr->out, 0, sizeof(fifo2req_spi_ptr->out));
        if (was_active && (fifo2req_spi_ptr->tx_transferred_count > fifo2req_spi_ptr->rx_transferred_count)) {
            fifo2req_spi_ptr->rx_discard_cnt +=
                fifo2req_spi_ptr->tx_transferred_count - fifo2req_spi_ptr->rx_transferred_count;
        }
    vsf_fifo2req_spi_unprotect(state);

    return VSF_ERR_NONE;
}

/*@ requires \valid(fifo2req_spi_ptr) && \valid(fifo2req_spi_ptr->spi);
    requires tx_count == \null || (\valid(tx_count) && \separated(tx_count, fifo2req_spi_ptr));
    requires rx_count == \null || (\valid(rx_count) && \separated(rx_count, fifo2req_spi_ptr));
    requires tx_count == \null || rx_count == \null || tx_count == rx_count || \separated(tx_count, rx_count);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns *tx_count, *rx_count, vsf_acsl_mask_prio;
    ensures tx_readback: tx_count != \null && tx_count != rx_count ==>
        *tx_count == \old(fifo2req_spi_ptr->tx_transferred_count);
    ensures rx_readback: rx_count != \null ==> *rx_count == \old(fifo2req_spi_ptr->rx_transferred_count);
    ensures irq_level_restored: vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
void vsf_fifo2req_spi_get_transferred_count(vsf_fifo2req_spi_t *fifo2req_spi_ptr, uint_fast32_t * tx_count, uint_fast32_t *rx_count)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    vsf_protect_t state = vsf_fifo2req_spi_protect();
        if (tx_count != NULL) {
            *tx_count = fifo2req_spi_ptr->tx_transferred_count;
        }

        if (rx_count != NULL) {
            *rx_count = fifo2req_spi_ptr->rx_transferred_count;
        }
    vsf_fifo2req_spi_unprotect(state);
}

vsf_err_t vsf_fifo2req_spi_ctrl(vsf_fifo2req_spi_t *fifo2req_spi_ptr, vsf_spi_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    return vsf_spi_ctrl(fifo2req_spi_ptr->spi, ctrl, param);
}

vsf_spi_capability_t vsf_fifo2req_spi_capability(vsf_fifo2req_spi_t *fifo2req_spi_ptr)
{
    VSF_HAL_ASSERT(fifo2req_spi_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_spi_ptr->spi != NULL);

    vsf_spi_capability_t cap = vsf_spi_capability(fifo2req_spi_ptr->spi);
    cap.irq_mask |= VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL;
    return cap;
}

/*============================ LOCAL VARIABLES ===============================*/

#define VSF_SPI_CFG_IMP_PREFIX                      vsf_fifo2req
#define VSF_SPI_CFG_IMP_UPCASE_PREFIX               VSF_FIFO2REQ
#define VSF_SPI_CFG_IMP_EXTERN_OP                   ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_CTRL                ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_GET_CONFIGURATION   ENABLED
#include "hal/driver/common/spi/spi_template.inc"


#endif      // VSF_SPI_CFG_FIFO_TO_REQUEST && VSF_HAL_USE_SPI
