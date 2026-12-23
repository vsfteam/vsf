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

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_I2C == ENABLED

#include "hal/driver/driver.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/

#ifndef VSF_I2C_REQUEST_CFG_PROTECT_LEVEL
#   define VSF_I2C_REQUEST_CFG_PROTECT_LEVEL    interrupt
#endif

#define __vsf_i2c_protect                       vsf_protect(VSF_I2C_REQUEST_CFG_PROTECT_LEVEL)
#define __vsf_i2c_unprotect                     vsf_unprotect(VSF_I2C_REQUEST_CFG_PROTECT_LEVEL)

/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

/*@ ghost extern vsf_i2c_t * const vsf_acsl_i2c_req_instance; */
/*@ ghost extern vsf_i2c_request_t * const vsf_acsl_i2c_req_state; */
/*@ ghost extern const _Bool vsf_acsl_i2c_req_from_irq; */
/*@ ghost extern const vsf_err_t vsf_acsl_i2c_req_submit_result; */
/*@ ghost extern const uint32_t vsf_acsl_i2c_req_event; */
/*@ ghost extern _Bool vsf_acsl_i2c_req_sent; */
/*@ ghost extern _Bool vsf_acsl_i2c_req_notified; */

/*@
    predicate vsf_i2c_req_irq_nack(integer mask) =
      (mask & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT) != 0;
*/

/**
 * \~chinese
 * @brief i2c 低级函数，I2C 主机中断回调函数
 *            配合模板快速实现 I2C 驱动
 *
 * @param[in] i2c_ptr: 结构体 vsf_i2c_t 的指针，参考 @ref vsf_i2c_t
 * @param[in] vsf_i2c_request_t: 结构体 vsf_i2c_request_t 的指针，参考 @ref vsf_i2c_request_t
 * @param[in] interrupt_mask : 一个或者多个中断的组合
 * @return none
 */
/*@ requires \valid(i2c_request_ptr);
    requires \valid_read(i2c_ptr);
    requires i2c_request_ptr == vsf_acsl_i2c_req_state && i2c_ptr == vsf_acsl_i2c_req_instance;
    requires i2c_request_ptr->fn != \null;
    requires \valid_read(i2c_request_ptr->buffer_ptr + (0 .. i2c_request_ptr->count - 1));
    requires \separated(i2c_request_ptr, i2c_ptr,
                        i2c_request_ptr->buffer_ptr + (0 .. i2c_request_ptr->count - 1));
    requires i2c_request_ptr->idx < 65535;
    requires vsf_acsl_i2c_req_from_irq && !vsf_acsl_i2c_req_sent && !vsf_acsl_i2c_req_notified;
    requires vsf_acsl_i2c_req_event ==
             ((interrupt_mask & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT) != 0 ? VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT
                                                                              : VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    assigns i2c_request_ptr->idx, vsf_acsl_i2c_req_sent, vsf_acsl_i2c_req_notified;
    ensures nack_keeps_index: vsf_i2c_req_irq_nack(interrupt_mask) ==>
        i2c_request_ptr->idx == \old(i2c_request_ptr->idx);
    ensures data_or_completion_advances_index: !vsf_i2c_req_irq_nack(interrupt_mask) ==>
        i2c_request_ptr->idx == \old(i2c_request_ptr->idx) + 1;
    ensures sends_only_data_step: vsf_acsl_i2c_req_sent <==>
        !vsf_i2c_req_irq_nack(interrupt_mask) && \old(i2c_request_ptr->idx) < i2c_request_ptr->count;
    ensures notifies_terminal_event: vsf_acsl_i2c_req_notified <==>
        (vsf_i2c_req_irq_nack(interrupt_mask) || \old(i2c_request_ptr->idx) >= i2c_request_ptr->count) &&
        i2c_request_ptr->cfg.isr.handler_fn != \null;
*/
void vsf_i2c_request_irq_handler(vsf_i2c_t *i2c_ptr,
                                 vsf_i2c_request_t *i2c_request_ptr,
                                 uint32_t interrupt_mask,
                                 uint32_t param)
{
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT(NULL != i2c_request_ptr);

    vsf_i2c_cfg_t *cfg = &i2c_request_ptr->cfg;
    uint32_t cur_interrupt_mask = 0;

    if (interrupt_mask & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT) {
        cur_interrupt_mask |= VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
    } else {
        if (++i2c_request_ptr->idx <= i2c_request_ptr->count) {
            vsf_i2c_cmd_t temp_cmd = i2c_request_ptr->cmd & ~(VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART);
            if (i2c_request_ptr->idx != i2c_request_ptr->count) {
                temp_cmd &= ~VSF_I2C_CMD_STOP;
            }
            uint16_t data = i2c_request_ptr->buffer_ptr[i2c_request_ptr->idx - 1];
            vsf_err_t ret = i2c_request_ptr->fn(i2c_ptr, temp_cmd, data);
            VSF_HAL_ASSERT(ret == VSF_ERR_NONE);
        } else {
            cur_interrupt_mask = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
        }
    }

    if (cur_interrupt_mask) {
        if (NULL != cfg->isr.handler_fn) {
            cfg->isr.handler_fn(cfg->isr.target_ptr, i2c_ptr, cur_interrupt_mask);
        }
    }
}

/*@ requires \valid(i2c_request_ptr);
    requires \valid_read(i2c_ptr);
    requires i2c_request_ptr == vsf_acsl_i2c_req_state && i2c_ptr == vsf_acsl_i2c_req_instance;
    requires i2c_request_ptr->fn != \null;
    requires \valid_read(buffer_ptr + (0 .. count - 1));
    requires \separated(i2c_request_ptr, i2c_ptr, buffer_ptr + (0 .. count - 1));
    requires !vsf_acsl_i2c_req_from_irq && !vsf_acsl_i2c_req_sent;
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns i2c_request_ptr->address, i2c_request_ptr->cmd, i2c_request_ptr->count,
            i2c_request_ptr->idx, i2c_request_ptr->buffer_ptr, vsf_acsl_i2c_req_sent,
            vsf_acsl_mask_prio;
    ensures address_saved: i2c_request_ptr->address == address;
    ensures command_saved: i2c_request_ptr->cmd == cmd;
    ensures count_saved: i2c_request_ptr->count == count;
    ensures index_reset: i2c_request_ptr->idx == 0;
    ensures buffer_saved: i2c_request_ptr->buffer_ptr == buffer_ptr;
    ensures address_phase_called: vsf_acsl_i2c_req_sent;
    ensures backend_status_forwarded: \result == vsf_acsl_i2c_req_submit_result;
    ensures irq_level_restored: vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
vsf_err_t vsf_i2c_request_master_request(vsf_i2c_t *i2c_ptr,
                                         vsf_i2c_request_t *i2c_request_ptr,
                                         uint16_t address,
                                         vsf_i2c_cmd_t cmd,
                                         uint16_t count,
                                         uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT(NULL != i2c_request_ptr);
    VSF_HAL_ASSERT(NULL != i2c_request_ptr->fn);

    i2c_request_ptr->address = address;
    i2c_request_ptr->cmd = cmd;
    i2c_request_ptr->count = count;
    i2c_request_ptr->idx = 0;
    i2c_request_ptr->buffer_ptr = buffer_ptr;

    if (count > 0) {
        cmd = cmd & ~VSF_I2C_CMD_STOP;
    }

    vsf_protect_t orig = __vsf_i2c_protect();
    vsf_err_t ret = i2c_request_ptr->fn(i2c_ptr, cmd, address);
    __vsf_i2c_unprotect(orig);

    return ret;
}

#endif // VSF_HAL_USE_I2C == ENABLED

