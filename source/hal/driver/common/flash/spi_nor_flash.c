/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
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

#if (VSF_HAL_USE_FLASH == ENABLED) && (VSF_HAL_USE_SPI == ENABLED)               \
        && (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_SPI_NOR == ENABLED)

#include "hal/driver/driver.h"
#include "hal/driver/common/flash/spi_nor_flash.h"

/*============================ MACROS ========================================*/

// JEDEC-standard command set, shared by GD25Q / W25Q and compatible SPI NOR
#define __SPI_NOR_CMD_WREN                              0x06u
#define __SPI_NOR_CMD_RDSR                              0x05u
#define __SPI_NOR_CMD_READ                              0x03u
#define __SPI_NOR_CMD_PAGE_PROGRAM                      0x02u
#define __SPI_NOR_CMD_SECTOR_ERASE                      0x20u
#define __SPI_NOR_CMD_READ_JEDEC_ID                     0x9Fu

#define __SPI_NOR_SR_BUSY_MASK                          0x01u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_spi_nor_flash_on_spi(void *target_ptr, vsf_spi_t *spi_ptr,
        vsf_spi_irq_mask_t irq_mask);
static void __vsf_spi_nor_flash_on_timer(vsf_callback_timer_t *timer);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_spi_nor_flash_cs_active(vsf_spi_nor_flash_t *flash_ptr)
{
    vsf_gpio_clear(flash_ptr->cs_port, flash_ptr->cs_pin_mask);
}

static void __vsf_spi_nor_flash_cs_inactive(vsf_spi_nor_flash_t *flash_ptr)
{
    vsf_gpio_set(flash_ptr->cs_port, flash_ptr->cs_pin_mask);
}

static vsf_flash_irq_mask_t __vsf_spi_nor_flash_mask_of(vsf_spi_nor_flash_op_t op,
        bool is_error)
{
    switch (op) {
    case VSF_SPI_NOR_FLASH_OP_ERASE:
        return is_error ? VSF_FLASH_IRQ_ERASE_ERROR_MASK : VSF_FLASH_IRQ_ERASE_MASK;
    case VSF_SPI_NOR_FLASH_OP_WRITE:
        return is_error ? VSF_FLASH_IRQ_WRITE_ERROR_MASK : VSF_FLASH_IRQ_WRITE_MASK;
    case VSF_SPI_NOR_FLASH_OP_READ:
        return is_error ? VSF_FLASH_IRQ_READ_ERROR_MASK : VSF_FLASH_IRQ_READ_MASK;
    default:
        return (vsf_flash_irq_mask_t)0;
    }
}

static void __vsf_spi_nor_flash_finish(vsf_spi_nor_flash_t *flash_ptr, bool is_error)
{
    vsf_protect_t orig = vsf_protect_int();
    vsf_flash_irq_mask_t mask = __vsf_spi_nor_flash_mask_of(flash_ptr->op, is_error)
                              & flash_ptr->irq_mask;
    vsf_flash_isr_t isr = flash_ptr->isr;
    bool notify = flash_ptr->enabled && mask && (isr.handler_fn != NULL);
    if (notify) {
        flash_ptr->callbacks++;
    }
    flash_ptr->op = VSF_SPI_NOR_FLASH_OP_NONE;
    flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_IDLE;
    vsf_unprotect_int(orig);

    if (notify) {
        isr.handler_fn(isr.target_ptr, (vsf_flash_t *)flash_ptr, mask);
        orig = vsf_protect_int();
        flash_ptr->callbacks--;
        vsf_unprotect_int(orig);
    }
}

static vsf_err_t __vsf_spi_nor_flash_command(vsf_spi_nor_flash_t *flash_ptr,
        vsf_spi_nor_flash_fsm_t fsm, uint8_t command, uint_fast8_t count)
{
    flash_ptr->fsm = fsm;
    flash_ptr->cmd[0] = command;
    if (count == 4) {
        flash_ptr->cmd[1] = (uint8_t)(flash_ptr->addr >> 16);
        flash_ptr->cmd[2] = (uint8_t)(flash_ptr->addr >> 8);
        flash_ptr->cmd[3] = (uint8_t)flash_ptr->addr;
    }
    __vsf_spi_nor_flash_cs_active(flash_ptr);
    return vsf_spi_request_transfer(flash_ptr->spi, flash_ptr->cmd, NULL, count);
}

static vsf_err_t __vsf_spi_nor_flash_read_status(vsf_spi_nor_flash_t *flash_ptr)
{
    return __vsf_spi_nor_flash_command(flash_ptr, VSF_SPI_NOR_FLASH_FSM_RDSR_CMD,
                                       __SPI_NOR_CMD_RDSR, 1);
}

static void __vsf_spi_nor_flash_fail(vsf_spi_nor_flash_t *flash_ptr)
{
    __vsf_spi_nor_flash_cs_inactive(flash_ptr);
    __vsf_spi_nor_flash_finish(flash_ptr, true);
}

static void __vsf_spi_nor_flash_on_cpl(vsf_spi_nor_flash_t *flash_ptr)
{
    vsf_err_t err;
    switch (flash_ptr->fsm) {
    case VSF_SPI_NOR_FLASH_FSM_JEDEC_CMD:
        flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_JEDEC_DATA;
        err = vsf_spi_request_transfer(flash_ptr->spi, NULL, flash_ptr->jedec_id, 3);
        break;
    case VSF_SPI_NOR_FLASH_FSM_JEDEC_DATA:
        __vsf_spi_nor_flash_cs_inactive(flash_ptr);
        flash_ptr->jedec_valid = true;
        __vsf_spi_nor_flash_finish(flash_ptr, false);
        return;

    case VSF_SPI_NOR_FLASH_FSM_WREN:
        __vsf_spi_nor_flash_cs_inactive(flash_ptr);
        if (!flash_ptr->enabled) {
            __vsf_spi_nor_flash_finish(flash_ptr, false);
            return;
        }
        if (flash_ptr->op == VSF_SPI_NOR_FLASH_OP_WRITE) {
            vsf_flash_size_t left = flash_ptr->page_size - flash_ptr->addr % flash_ptr->page_size;
            flash_ptr->chunk = vsf_min(flash_ptr->remain, left);
            err = __vsf_spi_nor_flash_command(flash_ptr, VSF_SPI_NOR_FLASH_FSM_PP_CMD,
                                              __SPI_NOR_CMD_PAGE_PROGRAM, 4);
        } else {
            flash_ptr->chunk = flash_ptr->sector_size;
            err = __vsf_spi_nor_flash_command(flash_ptr, VSF_SPI_NOR_FLASH_FSM_SE_CMD,
                                              __SPI_NOR_CMD_SECTOR_ERASE, 4);
        }
        break;
    case VSF_SPI_NOR_FLASH_FSM_PP_CMD:
        if (!flash_ptr->enabled) {
            __vsf_spi_nor_flash_cs_inactive(flash_ptr);
            __vsf_spi_nor_flash_finish(flash_ptr, false);
            return;
        }
        flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_PP_DATA;
        err = vsf_spi_request_transfer(flash_ptr->spi, flash_ptr->buffer, NULL, flash_ptr->chunk);
        break;
    case VSF_SPI_NOR_FLASH_FSM_PP_DATA:
        flash_ptr->buffer += flash_ptr->chunk;
        // fall through
    case VSF_SPI_NOR_FLASH_FSM_SE_CMD:
        __vsf_spi_nor_flash_cs_inactive(flash_ptr);
        flash_ptr->addr += flash_ptr->chunk;
        flash_ptr->remain -= flash_ptr->chunk;
        flash_ptr->busy_start_ms = vsf_systimer_get_ms();
        err = __vsf_spi_nor_flash_read_status(flash_ptr);
        break;
    case VSF_SPI_NOR_FLASH_FSM_RDSR_CMD:
        flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_RDSR_DATA;
        err = vsf_spi_request_transfer(flash_ptr->spi, NULL, &flash_ptr->sr, 1);
        break;
    case VSF_SPI_NOR_FLASH_FSM_RDSR_DATA:
        __vsf_spi_nor_flash_cs_inactive(flash_ptr);
        if (flash_ptr->sr & __SPI_NOR_SR_BUSY_MASK) {
            uint32_t elapsed = (uint32_t)vsf_systimer_get_ms() - flash_ptr->busy_start_ms;
            if (elapsed >= VSF_SPI_NOR_FLASH_CFG_BUSY_TIMEOUT_MS) {
                __vsf_spi_nor_flash_finish(flash_ptr, true);
                return;
            }
            flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_WAIT_BUSY;
#if VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR == ENABLED
            err = vsf_callback_timer_add_isr(&flash_ptr->timer,
                        vsf_systimer_ms_to_tick(VSF_SPI_NOR_FLASH_CFG_BUSY_POLL_MS));
#else
            err = vsf_callback_timer_add_ms(&flash_ptr->timer, VSF_SPI_NOR_FLASH_CFG_BUSY_POLL_MS);
#endif
            if (err != VSF_ERR_NONE) {
                __vsf_spi_nor_flash_finish(flash_ptr, true);
            }
            return;
        }
        if (flash_ptr->enabled && flash_ptr->remain) {
            err = __vsf_spi_nor_flash_command(flash_ptr, VSF_SPI_NOR_FLASH_FSM_WREN,
                                              __SPI_NOR_CMD_WREN, 1);
            break;
        }
        __vsf_spi_nor_flash_finish(flash_ptr, false);
        return;

    case VSF_SPI_NOR_FLASH_FSM_READ_CMD:
        if (!flash_ptr->enabled) {
            __vsf_spi_nor_flash_cs_inactive(flash_ptr);
            __vsf_spi_nor_flash_finish(flash_ptr, false);
            return;
        }
        flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_READ_DATA;
        err = vsf_spi_request_transfer(flash_ptr->spi, NULL, flash_ptr->buffer, flash_ptr->remain);
        break;
    case VSF_SPI_NOR_FLASH_FSM_READ_DATA:
        __vsf_spi_nor_flash_cs_inactive(flash_ptr);
        __vsf_spi_nor_flash_finish(flash_ptr, false);
        return;
    default:
        return;
    }
    if (err != VSF_ERR_NONE) {
        __vsf_spi_nor_flash_fail(flash_ptr);
    }
}

static void __vsf_spi_nor_flash_on_spi(void *target_ptr, vsf_spi_t *spi_ptr,
        vsf_spi_irq_mask_t irq_mask)
{
    vsf_spi_nor_flash_t *flash_ptr = target_ptr;
    if (flash_ptr->op == VSF_SPI_NOR_FLASH_OP_NONE || flash_ptr->fsm == VSF_SPI_NOR_FLASH_FSM_WAIT_BUSY) {
        return;
    }
    if (irq_mask & VSF_SPI_IRQ_MASK_ERR) {
        __vsf_spi_nor_flash_fail(flash_ptr);
    } else if (irq_mask & VSF_SPI_IRQ_MASK_CPL) {
        __vsf_spi_nor_flash_on_cpl(flash_ptr);
    }
}

static void __vsf_spi_nor_flash_on_timer(vsf_callback_timer_t *timer)
{
    vsf_spi_nor_flash_t *flash_ptr = vsf_container_of(timer, vsf_spi_nor_flash_t, timer);
    if (__vsf_spi_nor_flash_read_status(flash_ptr) != VSF_ERR_NONE) {
        __vsf_spi_nor_flash_fail(flash_ptr);
    }
}

vsf_err_t vsf_spi_nor_flash_init(vsf_spi_nor_flash_t *flash_ptr,
        vsf_flash_cfg_t *cfg_ptr)
{
    vsf_spi_cfg_t spi_cfg = { 0 };
    vsf_err_t err;

    VSF_HAL_ASSERT(flash_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    VSF_HAL_ASSERT(flash_ptr->spi != NULL);
    VSF_HAL_ASSERT(flash_ptr->cs_port != NULL);
    if (!flash_ptr->capacity || flash_ptr->capacity > (1ul << 24)
    ||  flash_ptr->sector_size != 4096 || flash_ptr->capacity % flash_ptr->sector_size
    ||  !flash_ptr->page_size || flash_ptr->sector_size % flash_ptr->page_size) {
        return VSF_ERR_INVALID_RANGE;
    }

    flash_ptr->callbacks = 0;
    flash_ptr->isr = cfg_ptr->isr;
    flash_ptr->irq_mask = 0;
    flash_ptr->op = VSF_SPI_NOR_FLASH_OP_NONE;
    flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_IDLE;
    flash_ptr->enabled = false;
    flash_ptr->jedec_valid = false;

    vsf_gpio_set_direction(flash_ptr->cs_port, flash_ptr->cs_pin_mask,
            flash_ptr->cs_pin_mask);
    __vsf_spi_nor_flash_cs_inactive(flash_ptr);

    spi_cfg.mode = VSF_SPI_MASTER | VSF_SPI_MODE_3 | VSF_SPI_MSB_FIRST
            | VSF_SPI_DATASIZE_8 | VSF_SPI_CS_SOFTWARE_MODE;
    spi_cfg.clock_hz = flash_ptr->clock_hz;
    spi_cfg.isr.handler_fn = __vsf_spi_nor_flash_on_spi;
    spi_cfg.isr.target_ptr = flash_ptr;
    spi_cfg.isr.prio = cfg_ptr->isr.prio;
    err = vsf_spi_init(flash_ptr->spi, &spi_cfg);
    if (err != VSF_ERR_NONE) {
        return err;
    }
    vsf_callback_timer_init(&flash_ptr->timer);
    flash_ptr->timer.on_timer = __vsf_spi_nor_flash_on_timer;
    return VSF_ERR_NONE;
}

void vsf_spi_nor_flash_fini(vsf_spi_nor_flash_t *flash_ptr)
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    VSF_HAL_ASSERT(flash_ptr->spi != NULL);

    VSF_HAL_ASSERT(flash_ptr->op == VSF_SPI_NOR_FLASH_OP_NONE && !flash_ptr->callbacks);
    vsf_callback_timer_remove(&flash_ptr->timer);
    vsf_spi_irq_disable(flash_ptr->spi,
            VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_ERR);
    vsf_spi_fini(flash_ptr->spi);
    flash_ptr->irq_mask = 0;
    flash_ptr->op = VSF_SPI_NOR_FLASH_OP_NONE;
    flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_IDLE;
    flash_ptr->enabled = false;
    flash_ptr->jedec_valid = false;
}

fsm_rt_t vsf_spi_nor_flash_enable(vsf_spi_nor_flash_t *flash_ptr)
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    if (flash_ptr->enabled) {
        return fsm_rt_cpl;
    }
    fsm_rt_t rt = vsf_spi_enable(flash_ptr->spi);
    if (rt == fsm_rt_cpl) {
        vsf_spi_irq_enable(flash_ptr->spi, VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_ERR);
        flash_ptr->enabled = true;
    }
    return rt;
}

fsm_rt_t vsf_spi_nor_flash_disable(vsf_spi_nor_flash_t *flash_ptr)
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    vsf_protect_t orig = vsf_protect_int();
    flash_ptr->enabled = false;
    bool busy = flash_ptr->op != VSF_SPI_NOR_FLASH_OP_NONE || flash_ptr->callbacks;
    vsf_unprotect_int(orig);
    if (busy) {
        return fsm_rt_on_going;
    }
    vsf_spi_irq_disable(flash_ptr->spi, VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_ERR);
    return vsf_spi_disable(flash_ptr->spi);
}

void vsf_spi_nor_flash_irq_enable(vsf_spi_nor_flash_t *flash_ptr,
        vsf_flash_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    flash_ptr->irq_mask |= irq_mask;
}

void vsf_spi_nor_flash_irq_disable(vsf_spi_nor_flash_t *flash_ptr,
        vsf_flash_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    flash_ptr->irq_mask &= ~irq_mask;
}

vsf_flash_status_t vsf_spi_nor_flash_status(vsf_spi_nor_flash_t *flash_ptr)
{
    vsf_flash_status_t status = { 0 };

    VSF_HAL_ASSERT(flash_ptr != NULL);
    status.is_busy = flash_ptr->op != VSF_SPI_NOR_FLASH_OP_NONE;
    return status;
}

vsf_flash_capability_t vsf_spi_nor_flash_capability(vsf_spi_nor_flash_t *flash_ptr)
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    return (vsf_flash_capability_t) {
        .irq_mask                  = VSF_FLASH_IRQ_ALL_BITS_MASK,
        .base_address              = 0,
        .max_size                  = flash_ptr->capacity,
        .erase_sector_size         = flash_ptr->sector_size,
        .write_sector_size         = flash_ptr->page_size,
        .none_sector_aligned_write = true,
        .none_sector_aligned_read  = true,
    };
}

bool vsf_spi_nor_flash_get_jedec_id(vsf_spi_nor_flash_t *flash_ptr,
        uint8_t jedec_id[3])
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    VSF_HAL_ASSERT(jedec_id != NULL);

    vsf_protect_t orig = vsf_protect_int();
    if (flash_ptr->jedec_valid) {
        memcpy(jedec_id, flash_ptr->jedec_id, sizeof(flash_ptr->jedec_id));
        vsf_unprotect_int(orig);
        return true;
    }
    bool probe = flash_ptr->enabled && flash_ptr->op == VSF_SPI_NOR_FLASH_OP_NONE;
    if (probe) {
        flash_ptr->op = VSF_SPI_NOR_FLASH_OP_JEDEC;
    }
    vsf_unprotect_int(orig);
    if (probe && __vsf_spi_nor_flash_command(flash_ptr, VSF_SPI_NOR_FLASH_FSM_JEDEC_CMD,
                                             __SPI_NOR_CMD_READ_JEDEC_ID, 1) != VSF_ERR_NONE) {
        __vsf_spi_nor_flash_fail(flash_ptr);
    }
    return false;
}

static vsf_err_t __vsf_spi_nor_flash_submit(vsf_spi_nor_flash_t *flash_ptr,
        vsf_spi_nor_flash_op_t op, vsf_flash_size_t offset, uint8_t *buffer, vsf_flash_size_t size)
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    if (!size || offset >= flash_ptr->capacity || size > flash_ptr->capacity - offset) {
        return VSF_ERR_INVALID_RANGE;
    }
    if (op == VSF_SPI_NOR_FLASH_OP_ERASE) {
        if ((offset % flash_ptr->sector_size) || (size % flash_ptr->sector_size)) {
            return VSF_ERR_INVALID_RANGE;
        }
    } else if (buffer == NULL) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    vsf_protect_t orig = vsf_protect_int();
    if (!flash_ptr->enabled || flash_ptr->op != VSF_SPI_NOR_FLASH_OP_NONE) {
        vsf_unprotect_int(orig);
        return VSF_ERR_NOT_READY;
    }
    flash_ptr->op = op;
    vsf_unprotect_int(orig);
    flash_ptr->addr = offset;
    flash_ptr->buffer = buffer;
    flash_ptr->remain = size;
    vsf_err_t err;
    if (op == VSF_SPI_NOR_FLASH_OP_READ) {
        err = __vsf_spi_nor_flash_command(flash_ptr, VSF_SPI_NOR_FLASH_FSM_READ_CMD,
                                          __SPI_NOR_CMD_READ, 4);
    } else {
        err = __vsf_spi_nor_flash_command(flash_ptr, VSF_SPI_NOR_FLASH_FSM_WREN,
                                          __SPI_NOR_CMD_WREN, 1);
    }
    if (err != VSF_ERR_NONE) {
        __vsf_spi_nor_flash_cs_inactive(flash_ptr);
        flash_ptr->fsm = VSF_SPI_NOR_FLASH_FSM_IDLE;
        flash_ptr->op = VSF_SPI_NOR_FLASH_OP_NONE;
    }
    return err;
}

vsf_err_t vsf_spi_nor_flash_erase_multi_sector(vsf_spi_nor_flash_t *flash_ptr,
        vsf_flash_size_t offset, vsf_flash_size_t size)
{
    return __vsf_spi_nor_flash_submit(flash_ptr, VSF_SPI_NOR_FLASH_OP_ERASE, offset, NULL, size);
}

vsf_err_t vsf_spi_nor_flash_write_multi_sector(vsf_spi_nor_flash_t *flash_ptr,
        vsf_flash_size_t offset, uint8_t *buffer, vsf_flash_size_t size)
{
    return __vsf_spi_nor_flash_submit(flash_ptr, VSF_SPI_NOR_FLASH_OP_WRITE, offset, buffer, size);
}

vsf_err_t vsf_spi_nor_flash_read_multi_sector(vsf_spi_nor_flash_t *flash_ptr,
        vsf_flash_size_t offset, uint8_t *buffer, vsf_flash_size_t size)
{
    return __vsf_spi_nor_flash_submit(flash_ptr, VSF_SPI_NOR_FLASH_OP_READ, offset, buffer, size);
}

vsf_err_t vsf_spi_nor_flash_ctrl(vsf_spi_nor_flash_t *flash_ptr,
        vsf_flash_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(flash_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_FLASH_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_FLASH_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_FLASH_CFG_ERASE_ALL_TEMPLATE                ENABLED
#define VSF_FLASH_CFG_ERASE_ONE_SECTOR_TEMPLATE         ENABLED
#define VSF_FLASH_CFG_WRITE_ONE_SECTOR_TEMPLATE         ENABLED
#define VSF_FLASH_CFG_READ_ONE_SECTOR_TEMPLATE          ENABLED

#define VSF_FLASH_CFG_IMP_PREFIX                        vsf_spi_nor
#define VSF_FLASH_CFG_IMP_UPCASE_PREFIX                 VSF_SPI_NOR

#define VSF_FLASH_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    vsf_spi_nor_flash_t vsf_spi_nor_flash ## __IDX = {                          \
        __HAL_OP                                                                \
    };
#include "hal/driver/common/flash/flash_template.inc"

#endif      // VSF_HAL_USE_FLASH && VSF_HAL_USE_SPI && VSF_HAL_USE_GPIO && VSF_HAL_USE_SPI_NOR
