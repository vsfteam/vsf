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

#define __VSF_HAL_USE_FIFO2REQ_USART_CLASS_IMPLEMENT  ENABLED
#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_USART == ENABLED

#include "hal/driver/driver.h"
#include "fifo2req_usart.h"

/*============================ MACROS ========================================*/

#ifdef VSF_FIFO2REQ_USART_CFG_CALL_PREFIX
#   undef VSF_USART_CFG_IMP_PREFIX
#   define VSF_USART_CFG_IMP_PREFIX     VSF_FIFO2REQ_USART_CFG_CALL_PREFIX
#endif

#define VSF_USART_IMP_DEC_EXTERN_OP     ENABLED

#ifndef VSF_FIFO2REQ_USART_PROTECT_LEVEL
#   define VSF_FIFO2REQ_USART_PROTECT_LEVEL     interrupt
#endif

#define vsf_fifo2req_usart_protect      vsf_protect(VSF_FIFO2REQ_USART_PROTECT_LEVEL)
#define vsf_fifo2req_usart_unprotect    vsf_unprotect(VSF_FIFO2REQ_USART_PROTECT_LEVEL)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef uint_fast32_t vsf_fifo2req_usart_fifo_fn_t(vsf_usart_t *usart_ptr,
                                                   void *buffer_ptr,
                                                   uint_fast32_t count);

/*============================ PROTOTYPES ====================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ INCLUDES ======================================*/
/*============================ IMPLEMENTATION ================================*/

/*@ ghost extern vsf_fifo2req_usart_t * const vsf_acsl_fifo2req_usart_adapter; */
/*@ ghost extern unsigned int vsf_acsl_fifo2req_usart_hw_irq; */

static bool __vsf_fifo2req_usart_process(vsf_fifo2req_usart_item_t *item, vsf_usart_t *usart_ptr, vsf_fifo2req_usart_fifo_fn_t *fifo_fn)
{
    if (item->count < item->max_count) {
        uint8_t *buffer = (uint8_t *)item->buffer;
        buffer += item->count;  // TODO: add usart more than 8-bits support

        VSF_HAL_ASSERT(fifo_fn != NULL);
        item->count += fifo_fn(usart_ptr, buffer, item->max_count - item->count);
    }

    return item->count >= item->max_count;
}

static void __vsf_fifo2req_usart_isr_handler(void * target_ptr,
                                             vsf_usart_t *usart_ptr,
                                             vsf_usart_irq_mask_t irq_mask)
{
    vsf_fifo2req_usart_t * fifo2req_ptr = (vsf_fifo2req_usart_t *)target_ptr;
    VSF_HAL_ASSERT(fifo2req_ptr != NULL);
    VSF_HAL_ASSERT(usart_ptr != NULL);

    vsf_usart_irq_mask_t current_irq_mask = irq_mask & ~(VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX);
    vsf_usart_isr_t isr;

    vsf_protect_t state = vsf_fifo2req_usart_protect();
        current_irq_mask &= fifo2req_ptr->irq_mask;
        if (irq_mask & VSF_USART_IRQ_MASK_RX) {
            if (fifo2req_ptr->rx_active) {
                if (__vsf_fifo2req_usart_process(&fifo2req_ptr->rx, usart_ptr, vsf_usart_rxfifo_read)) {
                    vsf_usart_irq_disable(usart_ptr, VSF_USART_IRQ_MASK_RX);
                    fifo2req_ptr->rx_active = false;
                    if (fifo2req_ptr->irq_mask & VSF_USART_IRQ_MASK_RX_CPL) {
                        current_irq_mask |= VSF_USART_IRQ_MASK_RX_CPL;
                    }
                }
            } else if (fifo2req_ptr->irq_mask & VSF_USART_IRQ_MASK_RX) {
                current_irq_mask |= VSF_USART_IRQ_MASK_RX;
            }
        }

        if (irq_mask & VSF_USART_IRQ_MASK_TX) {
            if (fifo2req_ptr->tx_active) {
                if (__vsf_fifo2req_usart_process(&fifo2req_ptr->tx, usart_ptr, vsf_usart_txfifo_write)) {
                    vsf_usart_irq_disable(usart_ptr, VSF_USART_IRQ_MASK_TX);
                    fifo2req_ptr->tx_active = false;
                    if (fifo2req_ptr->irq_mask & VSF_USART_IRQ_MASK_TX_CPL) {
                        current_irq_mask |= VSF_USART_IRQ_MASK_TX_CPL;
                    }
                }
            } else if (fifo2req_ptr->irq_mask & VSF_USART_IRQ_MASK_TX) {
                current_irq_mask |= VSF_USART_IRQ_MASK_TX;
            }
        }

        isr = fifo2req_ptr->isr;
    vsf_fifo2req_usart_unprotect(state);

    if (current_irq_mask & VSF_USART_IRQ_ALL_BITS_MASK) {
        if (isr.handler_fn != NULL) {
            isr.handler_fn(isr.target_ptr, (vsf_usart_t *)fifo2req_ptr, current_irq_mask);
        }
    }
}

/*@ requires \valid(request_item_ptr);
    assigns request_item_ptr->buffer, request_item_ptr->max_count, request_item_ptr->count;
    ensures buffer_saved: request_item_ptr->buffer == buffer;
    ensures length_saved: request_item_ptr->max_count == (uint32_t)max_count;
    ensures count_reset: request_item_ptr->count == 0;
*/
static void __vsf_fifo2req_usart_isr_init(vsf_fifo2req_usart_item_t *request_item_ptr,
                                          void * buffer,
                                          uint_fast32_t max_count)
{
    VSF_HAL_ASSERT(request_item_ptr != NULL);

    request_item_ptr->buffer    = buffer;
    request_item_ptr->max_count = max_count;
    request_item_ptr->count     = 0;
}

vsf_err_t vsf_fifo2req_usart_init(vsf_fifo2req_usart_t * fifo2req_usart_ptr,
                                  vsf_usart_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    vsf_usart_cfg_t request_cfg = *cfg_ptr;
    vsf_usart_isr_t orig_isr = fifo2req_usart_ptr->isr;

    fifo2req_usart_ptr->isr = request_cfg.isr;
    request_cfg.isr.handler_fn = __vsf_fifo2req_usart_isr_handler;
    request_cfg.isr.target_ptr = (void *)fifo2req_usart_ptr;

    vsf_err_t err = vsf_usart_init(fifo2req_usart_ptr->usart, &request_cfg);
    if (err == VSF_ERR_NONE) {
        vsf_usart_capability_t capability = vsf_usart_capability(fifo2req_usart_ptr->usart);
        vsf_usart_irq_mask_t irq_mask = capability.irq_mask & (VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX);
        if (irq_mask != (VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX)) {
            vsf_usart_fini(fifo2req_usart_ptr->usart);
            fifo2req_usart_ptr->isr = orig_isr;
            return VSF_ERR_NOT_SUPPORT;
        }
        memset(&fifo2req_usart_ptr->rx, 0, sizeof(fifo2req_usart_ptr->rx));
        memset(&fifo2req_usart_ptr->tx, 0, sizeof(fifo2req_usart_ptr->tx));
        fifo2req_usart_ptr->rx_active = false;
        fifo2req_usart_ptr->tx_active = false;
        fifo2req_usart_ptr->irq_mask = 0;
    } else {
        fifo2req_usart_ptr->isr = orig_isr;
    }
    return err;
}

void vsf_fifo2req_usart_fini(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    vsf_protect_t state = vsf_fifo2req_usart_protect();
        fifo2req_usart_ptr->rx_active = false;
        fifo2req_usart_ptr->tx_active = false;
        fifo2req_usart_ptr->irq_mask = 0;
        memset(&fifo2req_usart_ptr->rx, 0, sizeof(fifo2req_usart_ptr->rx));
        memset(&fifo2req_usart_ptr->tx, 0, sizeof(fifo2req_usart_ptr->tx));
    vsf_fifo2req_usart_unprotect(state);

    vsf_usart_fini(fifo2req_usart_ptr->usart);
}

vsf_err_t vsf_fifo2req_usart_get_configuration(vsf_fifo2req_usart_t *fifo2req_usart_ptr,
                                               vsf_usart_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    vsf_err_t result = vsf_usart_get_configuration(fifo2req_usart_ptr->usart, cfg_ptr);

    // Restore the original ISR configuration that was saved during init
    if (result == VSF_ERR_NONE) {
        cfg_ptr->isr = fifo2req_usart_ptr->isr;
    }

    return result;
}

fsm_rt_t vsf_fifo2req_usart_enable(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return vsf_usart_enable(fifo2req_usart_ptr->usart);
}


fsm_rt_t vsf_fifo2req_usart_disable(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return vsf_usart_disable(fifo2req_usart_ptr->usart);
}

void vsf_fifo2req_usart_irq_enable(vsf_fifo2req_usart_t *fifo2req_usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    VSF_HAL_ASSERT((irq_mask & ~VSF_USART_IRQ_ALL_BITS_MASK) == 0);

    vsf_usart_irq_mask_t others_irq_mask = irq_mask & ~(VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL);

    vsf_protect_t state = vsf_fifo2req_usart_protect();
        vsf_usart_irq_mask_t next_mask = fifo2req_usart_ptr->irq_mask | irq_mask;
        VSF_HAL_ASSERT(((next_mask & VSF_USART_IRQ_MASK_RX) == 0) || ((next_mask & VSF_USART_IRQ_MASK_RX_CPL) == 0));
        VSF_HAL_ASSERT(((next_mask & VSF_USART_IRQ_MASK_TX) == 0) || ((next_mask & VSF_USART_IRQ_MASK_TX_CPL) == 0));

        fifo2req_usart_ptr->irq_mask = next_mask;
        if (others_irq_mask) {
            vsf_usart_irq_enable(fifo2req_usart_ptr->usart, others_irq_mask);
        }
    vsf_fifo2req_usart_unprotect(state);
}

void vsf_fifo2req_usart_irq_disable(vsf_fifo2req_usart_t *fifo2req_usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    VSF_HAL_ASSERT((irq_mask & ~VSF_USART_IRQ_ALL_BITS_MASK) == 0);

    vsf_usart_irq_mask_t others_irq_mask = irq_mask & ~(VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL);

    vsf_protect_t state = vsf_fifo2req_usart_protect();
        fifo2req_usart_ptr->irq_mask &= ~irq_mask;
        if (fifo2req_usart_ptr->rx_active) {
            others_irq_mask &= ~VSF_USART_IRQ_MASK_RX;
        }
        if (fifo2req_usart_ptr->tx_active) {
            others_irq_mask &= ~VSF_USART_IRQ_MASK_TX;
        }
        if (others_irq_mask) {
            vsf_usart_irq_disable(fifo2req_usart_ptr->usart, others_irq_mask);
        }
    vsf_fifo2req_usart_unprotect(state);
}

vsf_usart_status_t vsf_fifo2req_usart_status(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return vsf_usart_status(fifo2req_usart_ptr->usart);
}

vsf_usart_capability_t vsf_fifo2req_usart_capability(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    vsf_usart_capability_t capability = vsf_usart_capability(fifo2req_usart_ptr->usart);

    capability.irq_mask |= (VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL);

    return capability;
}

uint_fast32_t vsf_fifo2req_usart_rxfifo_get_data_count(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return vsf_usart_rxfifo_get_data_count(fifo2req_usart_ptr->usart);
}

uint_fast32_t vsf_fifo2req_usart_rxfifo_read(vsf_fifo2req_usart_t *fifo2req_usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return vsf_usart_rxfifo_read(fifo2req_usart_ptr->usart, buffer_ptr, count);
}

uint_fast32_t vsf_fifo2req_usart_txfifo_get_free_count(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return vsf_usart_txfifo_get_free_count(fifo2req_usart_ptr->usart);
}

uint_fast32_t vsf_fifo2req_usart_txfifo_write(vsf_fifo2req_usart_t *fifo2req_usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return vsf_usart_txfifo_write(fifo2req_usart_ptr->usart, buffer_ptr, count);
}

/*@ requires \valid(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires fifo2req_usart_ptr == vsf_acsl_fifo2req_usart_adapter;
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    requires \valid(fifo2req_usart_ptr->usart);
    requires count > 0 && count <= 0xFFFFFFFFU && buffer_ptr != \null;
    requires \valid((char *)buffer_ptr + (0 .. count - 1));
    requires \separated(fifo2req_usart_ptr, fifo2req_usart_ptr->usart,
                        (char *)buffer_ptr + (0 .. count - 1));
    assigns fifo2req_usart_ptr->rx, fifo2req_usart_ptr->rx_active,
            vsf_acsl_fifo2req_usart_hw_irq, vsf_acsl_mask_prio;
    ensures accepted: \result == VSF_ERR_NONE;
    ensures rx_active: fifo2req_usart_ptr->rx_active;
    ensures rx_buffer_bound: fifo2req_usart_ptr->rx.buffer == buffer_ptr;
    ensures rx_length_bound: fifo2req_usart_ptr->rx.max_count == (uint32_t)count;
    ensures full_length_without_abi_restriction: fifo2req_usart_ptr->rx.max_count == count;
    ensures rx_count_reset: fifo2req_usart_ptr->rx.count == 0;
    ensures rx_irq_enabled: vsf_acsl_fifo2req_usart_hw_irq ==
                            (\old(vsf_acsl_fifo2req_usart_hw_irq) | VSF_USART_IRQ_MASK_RX);
    ensures irq_level_restored: vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
vsf_err_t vsf_fifo2req_usart_request_rx(vsf_fifo2req_usart_t *fifo2req_usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);
    VSF_HAL_ASSERT(count > 0);

    vsf_protect_t state = vsf_fifo2req_usart_protect();
        __vsf_fifo2req_usart_isr_init(&fifo2req_usart_ptr->rx, buffer_ptr, count);
        fifo2req_usart_ptr->rx_active = true;
        vsf_usart_irq_enable(fifo2req_usart_ptr->usart, VSF_USART_IRQ_MASK_RX);
    vsf_fifo2req_usart_unprotect(state);

    return VSF_ERR_NONE;
}

vsf_err_t vsf_fifo2req_usart_request_tx(vsf_fifo2req_usart_t *fifo2req_usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);
    VSF_HAL_ASSERT(count > 0);

    vsf_usart_irq_mask_t cb_mask = 0;
    vsf_usart_isr_t isr;

    vsf_protect_t state = vsf_fifo2req_usart_protect();
        __vsf_fifo2req_usart_isr_init(&fifo2req_usart_ptr->tx, buffer_ptr, count);
        fifo2req_usart_ptr->tx_active = true;
        if (__vsf_fifo2req_usart_process(&fifo2req_usart_ptr->tx, fifo2req_usart_ptr->usart, vsf_usart_txfifo_write)) {
            fifo2req_usart_ptr->tx_active = false;
            cb_mask = fifo2req_usart_ptr->irq_mask & VSF_USART_IRQ_MASK_TX_CPL;
        } else {
            vsf_usart_irq_enable(fifo2req_usart_ptr->usart, VSF_USART_IRQ_MASK_TX);
        }
        isr = fifo2req_usart_ptr->isr;
    vsf_fifo2req_usart_unprotect(state);

    if ((cb_mask != 0) && (isr.handler_fn != NULL)) {
        isr.handler_fn(isr.target_ptr, (vsf_usart_t *)fifo2req_usart_ptr, cb_mask);
    }

    return VSF_ERR_NONE;
}

/*@ requires \valid(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires \initialized(&fifo2req_usart_ptr->rx.count);
    requires fifo2req_usart_ptr == vsf_acsl_fifo2req_usart_adapter;
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    requires \valid(fifo2req_usart_ptr->usart);
    requires \separated(fifo2req_usart_ptr, fifo2req_usart_ptr->usart);
    assigns fifo2req_usart_ptr->rx.max_count, fifo2req_usart_ptr->rx_active,
            vsf_acsl_fifo2req_usart_hw_irq, vsf_acsl_mask_prio;
    ensures canceled: \result == VSF_ERR_NONE;
    ensures request_inactive: !fifo2req_usart_ptr->rx_active;
    ensures limit_is_progress: fifo2req_usart_ptr->rx.max_count ==
                                \old(fifo2req_usart_ptr->rx.count);
    ensures count_preserved: fifo2req_usart_ptr->rx.count ==
                             \old(fifo2req_usart_ptr->rx.count);
    ensures fifo_irq_disabled: vsf_acsl_fifo2req_usart_hw_irq ==
                               (\old(vsf_acsl_fifo2req_usart_hw_irq) & ~VSF_USART_IRQ_MASK_RX);
    ensures irq_level_restored: vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
vsf_err_t vsf_fifo2req_usart_cancel_rx(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    vsf_protect_t state = vsf_fifo2req_usart_protect();
        vsf_usart_irq_disable(fifo2req_usart_ptr->usart, VSF_USART_IRQ_MASK_RX);
        fifo2req_usart_ptr->rx_active = false;
        fifo2req_usart_ptr->rx.max_count = fifo2req_usart_ptr->rx.count;
    vsf_fifo2req_usart_unprotect(state);
    return VSF_ERR_NONE;
}

/*@ requires \valid(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires \initialized(&fifo2req_usart_ptr->tx.count);
    requires fifo2req_usart_ptr == vsf_acsl_fifo2req_usart_adapter;
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    requires \valid(fifo2req_usart_ptr->usart);
    requires \separated(fifo2req_usart_ptr, fifo2req_usart_ptr->usart);
    assigns fifo2req_usart_ptr->tx.max_count, fifo2req_usart_ptr->tx_active,
            vsf_acsl_fifo2req_usart_hw_irq, vsf_acsl_mask_prio;
    ensures canceled: \result == VSF_ERR_NONE;
    ensures request_inactive: !fifo2req_usart_ptr->tx_active;
    ensures limit_is_progress: fifo2req_usart_ptr->tx.max_count ==
                                \old(fifo2req_usart_ptr->tx.count);
    ensures count_preserved: fifo2req_usart_ptr->tx.count ==
                             \old(fifo2req_usart_ptr->tx.count);
    ensures fifo_irq_disabled: vsf_acsl_fifo2req_usart_hw_irq ==
                               (\old(vsf_acsl_fifo2req_usart_hw_irq) & ~VSF_USART_IRQ_MASK_TX);
    ensures irq_level_restored: vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
vsf_err_t vsf_fifo2req_usart_cancel_tx(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    vsf_protect_t state = vsf_fifo2req_usart_protect();
        vsf_usart_irq_disable(fifo2req_usart_ptr->usart, VSF_USART_IRQ_MASK_TX);
        fifo2req_usart_ptr->tx_active = false;
        fifo2req_usart_ptr->tx.max_count = fifo2req_usart_ptr->tx.count;
    vsf_fifo2req_usart_unprotect(state);
    return VSF_ERR_NONE;
}

/*@ requires \valid_read(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires \initialized(&fifo2req_usart_ptr->rx.count);
    requires fifo2req_usart_ptr->usart != \null;
    assigns \nothing;
    ensures exact_count: \result == fifo2req_usart_ptr->rx.count;
*/
int_fast32_t vsf_fifo2req_usart_get_rx_count(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return fifo2req_usart_ptr->rx.count;
}

/*@ requires \valid_read(fifo2req_usart_ptr);
    requires \initialized(&fifo2req_usart_ptr->usart);
    requires \initialized(&fifo2req_usart_ptr->tx.count);
    requires fifo2req_usart_ptr->usart != \null;
    assigns \nothing;
    ensures exact_count: \result == fifo2req_usart_ptr->tx.count;
*/
int_fast32_t vsf_fifo2req_usart_get_tx_count(vsf_fifo2req_usart_t *fifo2req_usart_ptr)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return fifo2req_usart_ptr->tx.count;
}

vsf_err_t vsf_fifo2req_usart_ctrl(vsf_fifo2req_usart_t *fifo2req_usart_ptr, vsf_usart_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(fifo2req_usart_ptr != NULL);
    VSF_HAL_ASSERT(fifo2req_usart_ptr->usart != NULL);

    return vsf_usart_ctrl(fifo2req_usart_ptr->usart, ctrl, param);
}

/*============================ LOCAL VARIABLES ===============================*/

#define VSF_USART_CFG_IMP_PREFIX                        vsf_fifo2req
#define VSF_USART_CFG_IMP_UPCASE_PREFIX                 VSF_FIFO2REQ
#define VSF_USART_CFG_IMP_EXTERN_OP                     ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_REQUEST           ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#include "hal/driver/common/usart/usart_template.inc"

#endif      // VSF_HAL_USE_USART
