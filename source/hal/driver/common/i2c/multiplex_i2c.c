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

#define __VSF_I2C_MULTIPLEX_CLASS_IMPLEMENT
#include "hal/vsf_hal_cfg.h"

#if (VSF_HAL_USE_I2C == ENABLED) && (VSF_HAL_USE_MULTIPLEX_I2C == ENABLED)

#include "hal/driver/driver.h"

/*============================ MACROS ========================================*/

#ifdef VSF_MULTIPLEXER_I2C_CFG_CALL_PREFIX
#   undef VSF_I2C_CFG_PREFIX
#   define VSF_I2C_CFG_PREFIX                   VSF_MULTIPLEXER_I2C_CFG_CALL_PREFIX
#endif

#ifndef VSF_MULTIPLEX_I2C_PROTECT_LEVEL
#   define VSF_MULTIPLEX_I2C_PROTECT_LEVEL      interrupt
#endif

#define VSF_I2C_CFG_IMP_EXTERN_OP               ENABLED

#define vsf_multiplex_i2c_protect               vsf_protect(VSF_MULTIPLEX_I2C_PROTECT_LEVEL)
#define vsf_multiplex_i2c_unprotect             vsf_unprotect(VSF_MULTIPLEX_I2C_PROTECT_LEVEL)

// Irqs the multiplexer itself needs on the shared i2c to detect request
// completion and errors (including NAK). They are always enabled regardless
// of the current holder's irq_mask: hardware drivers only report events that
// have been enabled, so without these a NAK would never release the holder
// and the multiplexer would stall.
#define VSF_I2C_MULTIPLEX_INTERNAL_IRQ_MASK     (VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE    \
                                              |   VSF_I2C_IRQ_MASK_MASTER_ERR)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

static void __i2c_isr_handler(void *target_ptr, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask);

/*============================ IMPLEMENTATION ================================*/


static vsf_err_t __m_i2c_init(vsf_multiplex_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    vsf_i2c_cfg_t cfg = m_i2c_ptr->cfg;
    cfg.isr.handler_fn = __i2c_isr_handler;
    cfg.isr.target_ptr = multiplexer;
    vsf_err_t result = vsf_i2c_init(multiplexer->i2c_ptr, &cfg);

    if (result != VSF_ERR_NONE) {
        VSF_HAL_ASSERT(0);
        return result;
    }

    vsf_protect_t state = vsf_multiplex_i2c_protect();
    multiplexer->inited_m_i2c = m_i2c_ptr;
    vsf_multiplex_i2c_unprotect(state);

    return result;
}

static vsf_err_t __m_i2c_reconfig_and_request(vsf_multiplex_i2c_t *m_i2c_ptr, bool is_init, bool is_req)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    vsf_err_t result = VSF_ERR_NONE;

    vsf_protect_t state = vsf_multiplex_i2c_protect();
    vsf_multiplex_i2c_t *current = multiplexer->inited_m_i2c;
    if (is_init && (current != NULL) && (current != m_i2c_ptr)
    &&  (current->cfg.clock_hz == m_i2c_ptr->cfg.clock_hz)
    &&  (current->cfg.mode == m_i2c_ptr->cfg.mode)
    &&  (current->cfg.isr.prio == m_i2c_ptr->cfg.isr.prio)) {
        multiplexer->inited_m_i2c = m_i2c_ptr;
        is_init = false;
    }
    vsf_multiplex_i2c_unprotect(state);

    if (is_init) {
        if (multiplexer->irq_mask != 0) {
            vsf_i2c_irq_mask_t dis = multiplexer->irq_mask & ~VSF_I2C_MULTIPLEX_INTERNAL_IRQ_MASK;
            if (dis != 0) {
                vsf_i2c_irq_disable(multiplexer->i2c_ptr, dis);
            }
            multiplexer->irq_mask = 0;
        }

        // Turn it off when reinitializing
        VSF_HAL_ASSERT(multiplexer->en_mask != 0);
        while (fsm_rt_cpl != vsf_i2c_disable(multiplexer->i2c_ptr));

        result = __m_i2c_init(m_i2c_ptr);

        if (result != VSF_ERR_NONE) {
            VSF_HAL_ASSERT(0);
            return result;
        }

        while (fsm_rt_cpl != vsf_i2c_enable(multiplexer->i2c_ptr));

        if (m_i2c_ptr->irq_mask != 0) {
            vsf_i2c_irq_enable(multiplexer->i2c_ptr, m_i2c_ptr->irq_mask);
        }
        multiplexer->irq_mask = m_i2c_ptr->irq_mask;
    } else {
        if (multiplexer->irq_mask != m_i2c_ptr->irq_mask) {
            if (multiplexer->irq_mask != 0) {
                vsf_i2c_irq_mask_t dis = multiplexer->irq_mask & ~VSF_I2C_MULTIPLEX_INTERNAL_IRQ_MASK;
                if (dis != 0) {
                    vsf_i2c_irq_disable(multiplexer->i2c_ptr, dis);
                }
            }
            if (m_i2c_ptr->irq_mask != 0) {
                vsf_i2c_irq_enable(multiplexer->i2c_ptr, m_i2c_ptr->irq_mask);
            }
            multiplexer->irq_mask = m_i2c_ptr->irq_mask;
        }
    }

    if (is_req) {
        vsf_i2c_irq_enable(multiplexer->i2c_ptr, VSF_I2C_MULTIPLEX_INTERNAL_IRQ_MASK);
        result = vsf_i2c_master_request(multiplexer->i2c_ptr,
                                        m_i2c_ptr->request.address,
                                        m_i2c_ptr->request.cmd,
                                        m_i2c_ptr->request.count,
                                        m_i2c_ptr->request.buffer_ptr);
    }

    return result;
}

static void __i2c_isr_handler(void *target_ptr, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    vsf_multiplexer_i2c_t * const multiplexer = (vsf_multiplexer_i2c_t *)target_ptr;
    VSF_HAL_ASSERT(NULL != multiplexer);

    vsf_protect_t state = vsf_multiplex_i2c_protect();
    vsf_multiplex_i2c_t *m_i2c_ptr = multiplexer->req_m_i2c;
    vsf_multiplex_i2c_unprotect(state);
    if (NULL == m_i2c_ptr) {
        return;
    }

    // UM10204 p10:
    //   When SDA remains HIGH during this ninth clock pulse, this is defined as the Not
    //   Acknowledge signal. The master can then generate either a STOP condition to abort the
    //   transfer, or a repeated START condition to start a new transfer.
    //
    // A request can end without a STOP condition on the bus in two cases:
    //  - a master error (NAK and the like) aborted the transaction, so even a requested
    //    STOP may not have been generated;
    //  - VSF_I2C_CMD_STOP was not set and the transaction is intentionally left open.
    // In the first case the holder is always released, because the aborted request will
    // never complete. In the second case the holder keeps the bus and is only released
    // after a completed request that ends with a STOP. In both cases the next request
    // must set VSF_I2C_CMD_START (see the template contract in vsf_template_i2c.h).
    vsf_i2c_irq_mask_t err_irq_mask = VSF_I2C_IRQ_MASK_MASTER_ERR;
    vsf_i2c_irq_mask_t cpl_irq_mask = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;

    if ((irq_mask & (err_irq_mask | cpl_irq_mask)) != 0) {
        m_i2c_ptr->transferred_count = vsf_i2c_master_get_transferred_count(multiplexer->i2c_ptr);
    }

    if (((irq_mask & err_irq_mask) != 0)
     || (((irq_mask & cpl_irq_mask) != 0) && (m_i2c_ptr->request.cmd & VSF_I2C_CMD_STOP))) {
        vsf_multiplex_i2c_t *new_m_i2c_ptr;

        state = vsf_multiplex_i2c_protect();
            vsf_slist_queue_dequeue(vsf_multiplex_i2c_t, slist_node, &multiplexer->waiting_queue, multiplexer->req_m_i2c);
            new_m_i2c_ptr = multiplexer->req_m_i2c;
            if (new_m_i2c_ptr != NULL) {
                VSF_HAL_ASSERT(multiplexer->en_mask & (1 << new_m_i2c_ptr->id));
            }
        vsf_multiplex_i2c_unprotect(state);

        if (new_m_i2c_ptr != NULL) {
            vsf_err_t result = __m_i2c_reconfig_and_request(new_m_i2c_ptr, true, true);
            (void) result;
            VSF_ASSERT(result == VSF_ERR_NONE);
        }
    }

    vsf_i2c_isr_t *isr_ptr = &m_i2c_ptr->cfg.isr;
    vsf_i2c_irq_mask_t real_irq_mask = irq_mask & m_i2c_ptr->irq_mask;
    if ((real_irq_mask != 0) && (isr_ptr->handler_fn != NULL)) {
        isr_ptr->handler_fn(isr_ptr->target_ptr, (vsf_i2c_t *)m_i2c_ptr, real_irq_mask);
    }
}

vsf_err_t vsf_multiplex_i2c_init(vsf_multiplex_i2c_t *m_i2c_ptr, vsf_i2c_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    m_i2c_ptr->cfg = *cfg_ptr;

    vsf_err_t result = VSF_ERR_NONE;
    bool need = false;
    vsf_protect_t state;
    state = vsf_multiplex_i2c_protect();
        if (multiplexer->init_mask == 0) {                          // first init
            vsf_slist_queue_init(&multiplexer->waiting_queue);
            need = true;
        } else if (multiplexer->inited_m_i2c == m_i2c_ptr) {        // re-init
            need = true;
        }

        if (!m_i2c_ptr->is_inited) {
            int_fast8_t id = vsf_ffz32(multiplexer->init_mask);
            if ((id < 0) || (id >= (int_fast8_t)(sizeof(vsf_i2c_multiplex_mask_t) * 8))) {
                vsf_multiplex_i2c_unprotect(state);
                return VSF_ERR_NOT_ENOUGH_RESOURCES;
            }

            multiplexer->init_mask |= (1 << id);
            m_i2c_ptr->id = id;
            m_i2c_ptr->is_inited = true;
        }
        m_i2c_ptr->transferred_count = 0;
    vsf_multiplex_i2c_unprotect(state);

    if (need) {
        result = __m_i2c_init(m_i2c_ptr);
    }

    return result;
}

void vsf_multiplex_i2c_fini(vsf_multiplex_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);
    VSF_HAL_ASSERT(multiplexer->init_mask & (1 << m_i2c_ptr->id));

    bool need = false;
    vsf_multiplex_i2c_t *next_m_i2c_ptr = NULL;
    vsf_protect_t state = vsf_multiplex_i2c_protect();
        bool was_enabled = (multiplexer->en_mask != 0);
        multiplexer->init_mask &= ~(1 << m_i2c_ptr->id);
        m_i2c_ptr->is_inited = false;
        multiplexer->en_mask   &= ~(1 << m_i2c_ptr->id);
        if (multiplexer->req_m_i2c == m_i2c_ptr) {
            vsf_slist_queue_dequeue(vsf_multiplex_i2c_t, slist_node, &multiplexer->waiting_queue, multiplexer->req_m_i2c);
            next_m_i2c_ptr = multiplexer->req_m_i2c;
        }
        if (multiplexer->inited_m_i2c == m_i2c_ptr) {
            multiplexer->inited_m_i2c = NULL;
        }
        if (vsf_slist_queue_is_in(vsf_multiplex_i2c_t, slist_node,
                                  &multiplexer->waiting_queue, m_i2c_ptr)) {
            vsf_slist_queue_t requeue;
            vsf_multiplex_i2c_t *item;
            vsf_slist_queue_init(&requeue);
            while (!vsf_slist_queue_is_empty(&multiplexer->waiting_queue)) {
                vsf_slist_queue_dequeue(vsf_multiplex_i2c_t, slist_node,
                                        &multiplexer->waiting_queue, item);
                if (item != m_i2c_ptr) {
                    vsf_slist_queue_enqueue(vsf_multiplex_i2c_t, slist_node,
                                            &requeue, item);
                }
            }
            while (!vsf_slist_queue_is_empty(&requeue)) {
                vsf_slist_queue_dequeue(vsf_multiplex_i2c_t, slist_node,
                                        &requeue, item);
                vsf_slist_queue_enqueue(vsf_multiplex_i2c_t, slist_node,
                                        &multiplexer->waiting_queue, item);
            }
        }
        need = (multiplexer->init_mask == 0);
        if (was_enabled && (multiplexer->en_mask == 0)) {
            while (fsm_rt_cpl != vsf_i2c_disable(multiplexer->i2c_ptr));
        }
    vsf_multiplex_i2c_unprotect(state);

    if (need) {
        vsf_i2c_fini(m_i2c_ptr->multiplexer->i2c_ptr);
    } else if (next_m_i2c_ptr != NULL) {
        __m_i2c_reconfig_and_request(next_m_i2c_ptr, true, true);
    }
}

vsf_err_t vsf_multiplex_i2c_get_configuration(vsf_multiplex_i2c_t *m_i2c_ptr,
                                              vsf_i2c_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    // Return the stored configuration for this multiplexed instance
    *cfg_ptr = m_i2c_ptr->cfg;

    return VSF_ERR_NONE;
}

fsm_rt_t vsf_multiplex_i2c_enable(vsf_multiplex_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    VSF_HAL_ASSERT(multiplexer->init_mask & (1 << m_i2c_ptr->id));

    vsf_protect_t state = vsf_multiplex_i2c_protect();
        if (multiplexer->en_mask == 0) {
            while (fsm_rt_cpl != vsf_i2c_enable(multiplexer->i2c_ptr));
        }
        multiplexer->en_mask |= (1 << m_i2c_ptr->id);
    vsf_multiplex_i2c_unprotect(state);

    return fsm_rt_cpl;
}

fsm_rt_t vsf_multiplex_i2c_disable(vsf_multiplex_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    VSF_HAL_ASSERT(multiplexer->init_mask & (1 << m_i2c_ptr->id));
    VSF_HAL_ASSERT(multiplexer->en_mask & (1 << m_i2c_ptr->id));

    vsf_multiplex_i2c_t *next_m_i2c_ptr = NULL;
    vsf_protect_t state = vsf_multiplex_i2c_protect();
        if (multiplexer->req_m_i2c == m_i2c_ptr) {
            vsf_slist_queue_dequeue(vsf_multiplex_i2c_t, slist_node, &multiplexer->waiting_queue, multiplexer->req_m_i2c);
            next_m_i2c_ptr = multiplexer->req_m_i2c;
        }
        multiplexer->en_mask &= ~(1 << m_i2c_ptr->id);
        if (multiplexer->en_mask == 0) {
            while (fsm_rt_cpl != vsf_i2c_disable(multiplexer->i2c_ptr));
        }
    vsf_multiplex_i2c_unprotect(state);

    if (next_m_i2c_ptr != NULL) {
        __m_i2c_reconfig_and_request(next_m_i2c_ptr, true, true);
    }

    return fsm_rt_cpl;
}

void vsf_multiplex_i2c_irq_enable(vsf_multiplex_i2c_t *m_i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    VSF_HAL_ASSERT(multiplexer->init_mask & (1 << m_i2c_ptr->id));

    m_i2c_ptr->irq_mask |= irq_mask;
}

void vsf_multiplex_i2c_irq_disable(vsf_multiplex_i2c_t *m_i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    VSF_HAL_ASSERT(multiplexer->init_mask & (1 << m_i2c_ptr->id));

    m_i2c_ptr->irq_mask &= ~irq_mask;
}

vsf_i2c_status_t vsf_multiplex_i2c_status(vsf_multiplex_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    VSF_HAL_ASSERT(multiplexer->init_mask & (1 << m_i2c_ptr->id));

    vsf_i2c_status_t status = {0};
    vsf_protect_t state = vsf_multiplex_i2c_protect();
        if (multiplexer->req_m_i2c == m_i2c_ptr) {
            status = vsf_i2c_status(multiplexer->i2c_ptr);
        } else if (vsf_slist_queue_is_in(vsf_multiplex_i2c_t, slist_node, &multiplexer->waiting_queue, m_i2c_ptr)) {
            status.use_as__vsf_peripheral_status_t.is_busy = 1;
        }
    vsf_multiplex_i2c_unprotect(state);

    return status;
}

void vsf_multiplex_i2c_master_fifof_transfer(vsf_multiplex_i2c_t *m_i2c_ptr,
                                           uint16_t address,
                                           vsf_i2c_cmd_t cmd,
                                           uint_fast16_t count,
                                           uint8_t *buffer,
                                           vsf_i2c_cmd_t *cur_cmd_ptr,
                                           uint_fast16_t *offset_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);
    VSF_HAL_ASSERT(multiplexer->en_mask & (1 << m_i2c_ptr->id));

    VSF_HAL_ASSERT(0);
}

fsm_rt_t vsf_multiplex_i2c_master_fifo_transfer(vsf_multiplex_i2c_t *m_i2c_ptr,
                                                uint16_t address,
                                                vsf_i2c_cmd_t cmd,
                                                uint_fast16_t count,
                                                uint8_t *buffer,
                                                vsf_i2c_cmd_t *cur_cmd_ptr,
                                                uint_fast16_t *offset_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);
    VSF_HAL_ASSERT(multiplexer->en_mask & (1 << m_i2c_ptr->id));

    VSF_HAL_ASSERT(0);
    return fsm_rt_err;
}

uint_fast16_t vsf_multiplex_i2c_slave_fifo_transfer(vsf_multiplex_i2c_t *m_i2c_ptr,
                                                    bool transmit_or_receive,
                                                    uint_fast16_t count,
                                                    uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);
    VSF_HAL_ASSERT(multiplexer->en_mask & (1 << m_i2c_ptr->id));

    VSF_HAL_ASSERT(0);
    return 0;
}

vsf_err_t vsf_multiplex_i2c_master_request(vsf_multiplex_i2c_t *m_i2c_ptr,
                                           uint16_t address,
                                           vsf_i2c_cmd_t cmd,
                                           uint_fast16_t count,
                                           uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);
    VSF_HAL_ASSERT(multiplexer->en_mask & (1 << m_i2c_ptr->id));

    vsf_err_t result = VSF_ERR_NONE;
    bool need_reconf = false;
    bool need_req = false;
    bool claimed_idle = false;
    vsf_protect_t state = vsf_multiplex_i2c_protect();
        if (vsf_slist_queue_is_in(vsf_multiplex_i2c_t, slist_node, &multiplexer->waiting_queue, m_i2c_ptr)) {
            vsf_multiplex_i2c_unprotect(state);
            VSF_HAL_ASSERT(0);
            return VSF_ERR_FAIL;
        }

        if (multiplexer->req_m_i2c == NULL) {
            if ((cmd & VSF_I2C_CMD_START) == 0) {
                result = VSF_ERR_FAIL;
            } else {
                m_i2c_ptr->request.cmd = cmd;
                m_i2c_ptr->request.address = address;
                m_i2c_ptr->request.count = count;
                m_i2c_ptr->request.buffer_ptr = buffer_ptr;
                m_i2c_ptr->transferred_count = 0;
                need_req = true;
                claimed_idle = true;
                multiplexer->req_m_i2c = m_i2c_ptr;
            }
        } else if (multiplexer->req_m_i2c == m_i2c_ptr) {
            m_i2c_ptr->request.cmd = cmd;
            m_i2c_ptr->request.address = address;
            m_i2c_ptr->request.count = count;
            m_i2c_ptr->request.buffer_ptr = buffer_ptr;
            m_i2c_ptr->transferred_count = 0;
            need_req = true;
        } else {
            if ((cmd & VSF_I2C_CMD_START) == 0) {
                result = VSF_ERR_FAIL;
            } else {
                m_i2c_ptr->request.cmd = cmd;
                m_i2c_ptr->request.address = address;
                m_i2c_ptr->request.count = count;
                m_i2c_ptr->request.buffer_ptr = buffer_ptr;
                m_i2c_ptr->transferred_count = 0;
                vsf_slist_queue_enqueue(vsf_multiplex_i2c_t, slist_node, &multiplexer->waiting_queue, m_i2c_ptr);
            }
        }

        need_reconf = (multiplexer->req_m_i2c != multiplexer->inited_m_i2c);
    vsf_multiplex_i2c_unprotect(state);

    if (need_req) {
        result = __m_i2c_reconfig_and_request(m_i2c_ptr, need_reconf, need_req);
        if ((result != VSF_ERR_NONE) && claimed_idle) {
            vsf_multiplex_i2c_t *next_m_i2c_ptr = NULL;
            state = vsf_multiplex_i2c_protect();
                if (multiplexer->req_m_i2c == m_i2c_ptr) {
                    vsf_slist_queue_dequeue(vsf_multiplex_i2c_t, slist_node, &multiplexer->waiting_queue, multiplexer->req_m_i2c);
                    next_m_i2c_ptr = multiplexer->req_m_i2c;
                }
            vsf_multiplex_i2c_unprotect(state);
            if (next_m_i2c_ptr != NULL) {
                __m_i2c_reconfig_and_request(next_m_i2c_ptr, true, true);
            }
        }
    }

    return result;
}

vsf_err_t vsf_multiplex_i2c_slave_request(vsf_multiplex_i2c_t *m_i2c_ptr,
                                         bool transmit_or_receive,
                                         uint_fast16_t count,
                                         uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(0);
    return VSF_ERR_NOT_SUPPORT;
}

uint_fast16_t vsf_multiplex_i2c_master_get_transferred_count(vsf_multiplex_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);


    uint_fast16_t count = 0;
    vsf_protect_t state = vsf_multiplex_i2c_protect();
        if (multiplexer->req_m_i2c == m_i2c_ptr) {
            count = vsf_i2c_master_get_transferred_count(multiplexer->i2c_ptr);
        } else {
            count = m_i2c_ptr->transferred_count;
        }
    vsf_multiplex_i2c_unprotect(state);

    return count;
}

uint_fast16_t vsf_multiplex_i2c_slave_get_transferred_count(vsf_multiplex_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    VSF_HAL_ASSERT(0);
    return 0;
}

vsf_err_t vsf_multiplex_i2c_ctrl(vsf_multiplex_i2c_t *m_i2c_ptr, vsf_i2c_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    return vsf_i2c_ctrl(multiplexer->i2c_ptr, ctrl, param);
}

vsf_i2c_irq_mask_t vsf_multiplex_i2c_irq_clear(vsf_multiplex_i2c_t *m_i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    vsf_protect_t state = vsf_multiplex_i2c_protect();
        bool is_owner_or_idle = (multiplexer->req_m_i2c == NULL)
                             || (multiplexer->req_m_i2c == m_i2c_ptr);
    vsf_multiplex_i2c_unprotect(state);
    if (!is_owner_or_idle) {
        return 0;
    }

    return vsf_i2c_irq_clear(multiplexer->i2c_ptr, irq_mask);
}

vsf_i2c_capability_t vsf_multiplex_i2c_capability(vsf_multiplex_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_multiplexer_i2c_t * const multiplexer = m_i2c_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    return vsf_i2c_capability(multiplexer->i2c_ptr);
}

/*============================ GLOBAL VARIABLES ==============================*/

#define VSF_I2C_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_CTRL                ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_IRQ_CLEAR           ENABLED
#define VSF_I2C_CFG_IMP_PREFIX                          vsf_multiplex
#define VSF_I2C_CFG_IMP_UPCASE_PREFIX                   VSF_MULTIPLEX
#define VSF_I2C_CFG_IMP_EXTERN_OP                       ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_GET_CONFIGURATION   ENABLED
#include "hal/driver/common/i2c/i2c_template.inc"

#endif //!VSF_HAL_I2C_IMP_MULTIPLEX_I2C
