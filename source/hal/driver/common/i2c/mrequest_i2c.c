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

#define __VSF_I2C_MERGER_REQUEST_CLASS_IMPLEMENT

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if (VSF_HAL_USE_I2C == ENABLED) && (VSF_HAL_USE_MERGER_REQUEST_I2C == ENABLED)

#include "hal/driver/driver.h"

/*============================ MACROS ========================================*/
#ifndef VSF_MREQUEST_I2C_CFG_PROTECT_LEVEL
#   define VSF_MREQUEST_I2C_CFG_PROTECT_LEVEL       interrupt
#endif
#define __vsf_mrequest_i2c_protect                  vsf_protect(VSF_MREQUEST_I2C_CFG_PROTECT_LEVEL)
#define __vsf_mrequest_i2c_unprotect                vsf_unprotect(VSF_MREQUEST_I2C_CFG_PROTECT_LEVEL)

#ifndef VSF_MREQUEST_I2C_CFG_ISR_PROTECT_EN
#   define VSF_MREQUEST_I2C_CFG_ISR_PROTECT_EN      ENABLED
#endif
#if VSF_MREQUEST_I2C_CFG_ISR_PROTECT_EN == ENABLED
#   define __vsf_mrequest_i2c_isr_protect           __vsf_mrequest_i2c_protect
#   define __vsf_mrequest_i2c_isr_unprotect         __vsf_mrequest_i2c_unprotect
#else
#   define __vsf_mrequest_i2c_isr_protect()         ((vsf_protect_t)0)
#   define __vsf_mrequest_i2c_isr_unprotect(__orig) ((void)(__orig))
#endif

#ifdef VSF_MREQUEST_I2C_CFG_CALL_PREFIX
#   undef VSF_I2C_CFG_IMP_PREFIX
#   define VSF_I2C_CFG_IMP_PREFIX                   VSF_MREQUEST_I2C_CFG_CALL_PREFIX
#endif

#define VSF_I2C_CFG_IMP_EXTERN_OP                   ENABLED

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static void __i2c_cpl_isr_handler(void *target_ptr, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    vsf_mrequest_i2c_t *m_i2c_ptr = (vsf_mrequest_i2c_t *)target_ptr;
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);

    vsf_i2c_isr_t *isr_ptr = &m_i2c_ptr->cfg.isr;
    vsf_protect_t orig = __vsf_mrequest_i2c_isr_protect();
        vsf_i2c_irq_mask_t real_irq_mask = irq_mask & m_i2c_ptr->irq_mask;
    __vsf_mrequest_i2c_isr_unprotect(orig);
    if ((real_irq_mask != 0) && (isr_ptr->handler_fn != NULL)) {
        isr_ptr->handler_fn(isr_ptr->target_ptr, (vsf_i2c_t *)m_i2c_ptr, real_irq_mask);
    }
}

static void __i2c_next_handler(void *target_ptr, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    vsf_mrequest_i2c_t *m_i2c_ptr = (vsf_mrequest_i2c_t *)target_ptr;
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);

    bool has_next = false;
    bool is_err = false;
    vsf_i2c_cmd_t next_cmd = (vsf_i2c_cmd_t)0;
    uint8_t *next_buf = NULL;
    uint16_t next_addr = 0;
    uint16_t next_count = 0;

    vsf_protect_t orig = __vsf_mrequest_i2c_isr_protect();
        if (m_i2c_ptr->request.count != 0) {
            has_next = true;
            is_err = ((irq_mask & ~(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_TX)) != 0);
            next_cmd = m_i2c_ptr->request.cmd;
            next_buf = m_i2c_ptr->request.buffer_ptr;
            next_addr = m_i2c_ptr->request.address;
            next_count = m_i2c_ptr->request.count;
            memset(&m_i2c_ptr->request, 0, sizeof(m_i2c_ptr->request));
            if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TX)) {
                vsf_i2c_irq_disable(m_i2c_ptr->i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TX);
            }
            if (is_err) {
                m_i2c_ptr->is_busy = false;
                if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
                    vsf_i2c_irq_disable(m_i2c_ptr->i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
                }
            }
        } else {
            m_i2c_ptr->is_busy = false;
            if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
                vsf_i2c_irq_disable(m_i2c_ptr->i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
            }
        }
    __vsf_mrequest_i2c_isr_unprotect(orig);

    if (has_next) {
        if (is_err) {
            __i2c_cpl_isr_handler(target_ptr, i2c_ptr, irq_mask);
            return;
        }

        vsf_err_t result = vsf_i2c_master_request(m_i2c_ptr->i2c_ptr,
                                                  next_addr,
                                                  next_cmd,
                                                  next_count,
                                                  next_buf);
        if (result != VSF_ERR_NONE) {
            orig = __vsf_mrequest_i2c_isr_protect();
                m_i2c_ptr->is_busy = false;
                if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
                    vsf_i2c_irq_disable(m_i2c_ptr->i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
                }
            __vsf_mrequest_i2c_isr_unprotect(orig);
            __i2c_cpl_isr_handler(target_ptr, i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_ERR);
        }
    } else {
        __i2c_cpl_isr_handler(target_ptr, i2c_ptr, irq_mask);
    }
}

vsf_err_t vsf_mrequest_i2c_init(vsf_mrequest_i2c_t *m_i2c_ptr, vsf_i2c_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    vsf_i2c_cfg_t orig_cfg = m_i2c_ptr->cfg;
    m_i2c_ptr->cfg = *cfg_ptr;

    vsf_i2c_cfg_t cfg = *cfg_ptr;
    cfg.isr.handler_fn = __i2c_next_handler;
    cfg.isr.target_ptr = m_i2c_ptr;

    vsf_err_t err = vsf_i2c_init(real_i2c_ptr, &cfg);
    if (err == VSF_ERR_NONE) {
        vsf_protect_t orig = __vsf_mrequest_i2c_protect();
            m_i2c_ptr->is_busy = false;
            m_i2c_ptr->irq_mask = 0;
            memset(&m_i2c_ptr->request, 0, sizeof(m_i2c_ptr->request));
        __vsf_mrequest_i2c_unprotect(orig);
    } else {
        m_i2c_ptr->cfg = orig_cfg;
    }
    return err;
}

void vsf_mrequest_i2c_fini(vsf_mrequest_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    vsf_protect_t orig = __vsf_mrequest_i2c_protect();
        m_i2c_ptr->is_busy = false;
        m_i2c_ptr->irq_mask = 0;
        memset(&m_i2c_ptr->request, 0, sizeof(m_i2c_ptr->request));
    __vsf_mrequest_i2c_unprotect(orig);
    vsf_i2c_fini(real_i2c_ptr);
}

vsf_err_t vsf_mrequest_i2c_get_configuration(vsf_mrequest_i2c_t *m_i2c_ptr,
                                             vsf_i2c_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    VSF_HAL_ASSERT(NULL != m_i2c_ptr->i2c_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    vsf_err_t result = vsf_i2c_get_configuration(m_i2c_ptr->i2c_ptr, cfg_ptr);

    // Override with the wrapper's configuration if successful
    if (result == VSF_ERR_NONE) {
        cfg_ptr->isr = m_i2c_ptr->cfg.isr;
    }

    return result;
}

fsm_rt_t vsf_mrequest_i2c_enable(vsf_mrequest_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    return fsm_rt_cpl != vsf_i2c_enable(real_i2c_ptr);
}

fsm_rt_t vsf_mrequest_i2c_disable(vsf_mrequest_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    fsm_rt_t rt = vsf_i2c_disable(real_i2c_ptr);
    if (fsm_rt_cpl == rt) {
        vsf_protect_t orig = __vsf_mrequest_i2c_protect();
            m_i2c_ptr->is_busy = false;
            memset(&m_i2c_ptr->request, 0, sizeof(m_i2c_ptr->request));
            if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TX)) {
                vsf_i2c_irq_disable(real_i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TX);
            }
            if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
                vsf_i2c_irq_disable(real_i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
            }
        __vsf_mrequest_i2c_unprotect(orig);
    }
    return fsm_rt_cpl != rt;
}

void vsf_mrequest_i2c_irq_enable(vsf_mrequest_i2c_t *m_i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    vsf_protect_t orig = __vsf_mrequest_i2c_protect();
        m_i2c_ptr->irq_mask |= irq_mask;
        vsf_i2c_irq_enable(real_i2c_ptr, irq_mask);
    __vsf_mrequest_i2c_unprotect(orig);
}

void vsf_mrequest_i2c_irq_disable(vsf_mrequest_i2c_t *m_i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    vsf_protect_t orig = __vsf_mrequest_i2c_protect();
        m_i2c_ptr->irq_mask &= ~irq_mask;
        vsf_i2c_irq_mask_t hw_dis_mask = irq_mask;
        if (m_i2c_ptr->is_busy) {
            hw_dis_mask &= ~VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
            if ((m_i2c_ptr->request.count != 0) &&
                ((m_i2c_ptr->request.cmd & VSF_I2C_CMD_RW_MASK) != VSF_I2C_CMD_READ)) {
                hw_dis_mask &= ~VSF_I2C_IRQ_MASK_MASTER_TX;
            }
        }
        if (hw_dis_mask != 0) {
            vsf_i2c_irq_disable(real_i2c_ptr, hw_dis_mask);
        }
    __vsf_mrequest_i2c_unprotect(orig);
}

vsf_i2c_status_t vsf_mrequest_i2c_status(vsf_mrequest_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    return vsf_i2c_status(real_i2c_ptr);
}

fsm_rt_t vsf_mrequest_i2c_master_fifo_transfer(vsf_mrequest_i2c_t *m_i2c_ptr,
                                                uint16_t address,
                                                vsf_i2c_cmd_t cmd,
                                                uint_fast16_t count,
                                                uint8_t *buffer,
                                                vsf_i2c_cmd_t *cur_cmd_ptr,
                                                uint_fast16_t *offset_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    return vsf_i2c_master_fifo_transfer(real_i2c_ptr, address, cmd, count, buffer, cur_cmd_ptr, offset_ptr);
}

vsf_err_t vsf_mrequest_i2c_master_request(vsf_mrequest_i2c_t *m_i2c_ptr,
                                          uint16_t address,
                                          vsf_i2c_cmd_t cmd,
                                          uint_fast16_t count,
                                          uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);
    VSF_HAL_ASSERT(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);

    bool is_start = cmd & VSF_I2C_CMD_START;
    bool is_stop = cmd & VSF_I2C_CMD_STOP;
    bool is_read = (cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ;

    vsf_protect_t orig = __vsf_mrequest_i2c_protect();
    if (m_i2c_ptr->is_busy || vsf_i2c_status(real_i2c_ptr).use_as__vsf_peripheral_status_t.is_busy) {
        __vsf_mrequest_i2c_unprotect(orig);
        return VSF_ERR_BUSY;
    }

    if (m_i2c_ptr->request.count == 0) {
        if ((is_start && is_stop) || (is_start && (count == 0))) {
            m_i2c_ptr->is_busy = true;
            __vsf_mrequest_i2c_unprotect(orig);
            vsf_err_t result = vsf_i2c_master_request(real_i2c_ptr, address, cmd, count, buffer_ptr);
            if (result != VSF_ERR_NONE) {
                orig = __vsf_mrequest_i2c_protect();
                    m_i2c_ptr->is_busy = false;
                    if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
                        vsf_i2c_irq_disable(real_i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
                    }
                __vsf_mrequest_i2c_unprotect(orig);
            }
            return result;
        } else if (is_start && (count > 0) && (count <= dimof(m_i2c_ptr->buffer))) {
            memcpy(m_i2c_ptr->buffer, buffer_ptr, count);
            m_i2c_ptr->request.cmd = cmd;
            m_i2c_ptr->request.count = count;
            m_i2c_ptr->request.address = address;
            m_i2c_ptr->request.buffer_ptr = m_i2c_ptr->buffer;
            __vsf_mrequest_i2c_unprotect(orig);

            __i2c_cpl_isr_handler((void *)m_i2c_ptr, real_i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
            return VSF_ERR_NONE;
        }
    } else {
        if ((count > 0) && ((!is_read && is_stop) || (is_read && is_start && is_stop))) {
            vsf_i2c_cmd_t first_cmd = m_i2c_ptr->request.cmd;
            uint8_t first_count = m_i2c_ptr->request.count;
            uint8_t* first_buffer_ptr = m_i2c_ptr->request.buffer_ptr;
            uint16_t first_addr = m_i2c_ptr->request.address;

            m_i2c_ptr->request.cmd = cmd;
            m_i2c_ptr->request.count = count;
            m_i2c_ptr->request.address = address;
            m_i2c_ptr->request.buffer_ptr = buffer_ptr;
            m_i2c_ptr->is_busy = true;
            if (!is_read) {
                vsf_i2c_irq_enable(real_i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TX);
            }
            __vsf_mrequest_i2c_unprotect(orig);

            VSF_HAL_ASSERT(address == first_addr);
            (void)first_addr;

            vsf_err_t result = vsf_i2c_master_request(real_i2c_ptr, address, first_cmd, first_count, first_buffer_ptr);
            if (result != VSF_ERR_NONE) {
                orig = __vsf_mrequest_i2c_protect();
                    m_i2c_ptr->is_busy = false;
                    memset(&m_i2c_ptr->request, 0, sizeof(m_i2c_ptr->request));
                    if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TX)) {
                        vsf_i2c_irq_disable(real_i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TX);
                    }
                    if (!(m_i2c_ptr->irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
                        vsf_i2c_irq_disable(real_i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
                    }
                __vsf_mrequest_i2c_unprotect(orig);
                return result;
            }

            return result;
        }
    }

    __vsf_mrequest_i2c_unprotect(orig);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t vsf_mrequest_i2c_slave_request(vsf_mrequest_i2c_t *m_i2c_ptr,
                                         bool transmit_or_receive,
                                         uint_fast16_t count,
                                         uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    return vsf_i2c_slave_request(real_i2c_ptr, transmit_or_receive, count, buffer_ptr);
}

uint_fast16_t vsf_mrequest_i2c_master_get_transferred_count(vsf_mrequest_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(i2c_ptr->op != NULL);
    VSF_HAL_ASSERT(i2c_ptr->op->master_get_transferred_count!= NULL);

	// TODO
    VSF_HAL_ASSERT(0);
    return 0;
}

uint_fast16_t vsf_mrequest_i2c_slave_get_transferred_count(vsf_mrequest_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(i2c_ptr->op != NULL);
    VSF_HAL_ASSERT(i2c_ptr->op->slave_get_transferred_count != NULL);

    // TODO
    VSF_HAL_ASSERT(0);
    return 0;
}

uint_fast16_t vsf_mrequest_i2c_slave_fifo_transfer(vsf_mrequest_i2c_t *i2c_ptr,
                                                   bool transmit_or_receive,
                                                   uint_fast16_t count,
                                                   uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(i2c_ptr->op != NULL);
    VSF_HAL_ASSERT(i2c_ptr->op->slave_fifo_transfer != NULL);

    // TODO
    VSF_HAL_ASSERT(0);
    return 0;
}

vsf_err_t vsf_mrequest_i2c_ctrl(vsf_mrequest_i2c_t *i2c_ptr, vsf_i2c_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(i2c_ptr->op != NULL);
    VSF_HAL_ASSERT(i2c_ptr->op->ctrl != NULL);

    // TODO
    VSF_HAL_ASSERT(0);
    return 0;
}

vsf_i2c_capability_t vsf_mrequest_i2c_capability(vsf_mrequest_i2c_t *m_i2c_ptr)
{
    VSF_HAL_ASSERT(NULL != m_i2c_ptr);
    vsf_i2c_t * real_i2c_ptr = m_i2c_ptr->i2c_ptr;
    VSF_HAL_ASSERT(NULL != real_i2c_ptr);

    vsf_i2c_capability_t i2c_capability = vsf_i2c_capability(real_i2c_ptr);
    i2c_capability.support_no_stop = 1;
    return i2c_capability;
}

/*============================ GLOBAL VARIABLES ==============================*/

#define VSF_I2C_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_CTRL                ENABLED
#define VSF_I2C_CFG_IMP_PREFIX                          vsf_mrequest
#define VSF_I2C_CFG_IMP_UPCASE_PREFIX                   VSF_MREQUEST
#define VSF_I2C_CFG_REIMPLEMENT_API_GET_CONFIGURATION   ENABLED
#include "hal/driver/common/i2c/i2c_template.inc"

#endif //!VSF_HAL_I2C_IMP_MULTIPLEX_I2C
