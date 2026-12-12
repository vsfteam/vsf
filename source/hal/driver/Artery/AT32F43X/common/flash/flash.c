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

/*
 * Implemented capabilities (AT32F43X internal dual-bank Flash):
 * - init/fini, enable/disable, status, capability, irq_enable/disable/clear
 * - erase_one_sector / erase_multi_sector (2 KiB or 4 KiB sector based on flash size)
 * - write_one_sector / write_multi_sector (256-byte sector alignment, word programming)
 * - read_one_sector / read_multi_sector (memory-mapped XIP read with READ completion callback)
 * - Dual-bank dispatch (Bank 1 <= 2048 KiB or 512 KiB, Bank 2 above)
 *
 * Unimplemented / not supported:
 * - erase_all (delegated to flash_template.inc sector loop)
 * - ctrl commands (VSF_ERR_NOT_SUPPORT via flash_template.inc)
 */

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_FLASH == ENABLED

#include "hal/vsf_hal.h"

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_FLASH_CFG_MULTI_CLASS
#   define VSF_HW_FLASH_CFG_MULTI_CLASS         VSF_FLASH_CFG_MULTI_CLASS
#endif

#define VSF_FLASH_CFG_IMP_PREFIX                vsf_hw
#define VSF_FLASH_CFG_IMP_UPCASE_PREFIX         VSF_HW

/* AT32F43X FLASH_CTRL register bits */
#define __VSF_HW_FLASH_CTRL_FPRGM_BIT           (1UL << 0)  /* Flash program enable */
#define __VSF_HW_FLASH_CTRL_SECERS_BIT          (1UL << 1)  /* Sector erase enable */
#define __VSF_HW_FLASH_CTRL_ERSTR_BIT           (1UL << 6)  /* Erase start */
#define __VSF_HW_FLASH_CTRL_OPLK_BIT            (1UL << 7)  /* Operation lock */
#define __VSF_HW_FLASH_CTRL_ERRIE_BIT           (1UL << 10) /* Error interrupt enable */
#define __VSF_HW_FLASH_CTRL_ODFIE_BIT           (1UL << 12) /* Operation done interrupt enable */
#define __VSF_HW_FLASH_CTRL_OP_MASK             (__VSF_HW_FLASH_CTRL_FPRGM_BIT | __VSF_HW_FLASH_CTRL_SECERS_BIT)
#define __VSF_HW_FLASH_CTRL_IE_MASK             (__VSF_HW_FLASH_CTRL_ODFIE_BIT | __VSF_HW_FLASH_CTRL_ERRIE_BIT)

/* AT32F43X FLASH_STS register bits */
#define __VSF_HW_FLASH_STS_OBF_BIT              (1UL << 0)  /* Operation busy flag */
#define __VSF_HW_FLASH_STS_ODF_BIT              (1UL << 5)  /* Operation done flag */
#define __VSF_HW_FLASH_STS_ERR_MASK             (FLASH_PRGMERR_FLAG | FLASH_EPPERR_FLAG)
#define __VSF_HW_FLASH_STS_ALL_MASK             (FLASH_ODF_FLAG | __VSF_HW_FLASH_STS_ERR_MASK)

/* Geometry and alignment constants */
#define __VSF_HW_FLASH_WRITE_SECTOR_SIZE        256U
#define __VSF_HW_FLASH_WRITE_ALIGN_MASK         (__VSF_HW_FLASH_WRITE_SECTOR_SIZE - 1U)
#define __VSF_HW_FLASH_WORD_SIZE                4U
#define __VSF_HW_FLASH_SECTOR_2K                2048U
#define __VSF_HW_FLASH_SECTOR_4K                4096U
#define __VSF_HW_FLASH_SIZE_1M                  (1024U * 1024U)
#define __VSF_HW_FLASH_BANK1_512K               (512U * 1024U)
#define __VSF_HW_FLASH_BANK1_2M                 (2048U * 1024U)
#define __VSF_HW_FLASH_IRQ_WRITE_SHIFT          1U

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) {
#if VSF_HW_FLASH_CFG_MULTI_CLASS == ENABLED
    vsf_flash_t                                 vsf_flash;
#endif
    struct {
        flash_type                              *reg;
        uint32_t                                addr;
        vsf_flash_size_t                        size;
        uint8_t                                 irqn;
    } hw;
    struct {
        vsf_flash_isr_t                         isr;
        vsf_flash_irq_mask_t                    mask;
    } irq;
    struct {
        uint8_t                                 *cur_buffer;
        vsf_flash_size_t                        cur_addr;
        vsf_flash_size_t                        cur_size;
        uint8_t                                 erase0_write1;
        uint8_t                                 active_bank;
    } op;
} VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static uint32_t __vsf_hw_flash_sector_size(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    return (flash_ptr->hw.size > __VSF_HW_FLASH_SIZE_1M)
               ? __VSF_HW_FLASH_SECTOR_4K
               : __VSF_HW_FLASH_SECTOR_2K;
}

static uint32_t __vsf_hw_flash_bank1_size(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    if (flash_ptr->hw.size > __VSF_HW_FLASH_BANK1_2M) {
        return __VSF_HW_FLASH_BANK1_2M;
    }
    if (flash_ptr->hw.size > __VSF_HW_FLASH_BANK1_512K) {
        return __VSF_HW_FLASH_BANK1_512K;
    }
    return flash_ptr->hw.size;
}

static bool __vsf_hw_flash_is_range_valid(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_size_t offset,
    vsf_flash_size_t size
) {
    return (offset < flash_ptr->hw.size) && (size <= (flash_ptr->hw.size - offset));
}

static void __vsf_hw_flash_bank_select(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_size_t offset,
    volatile uint32_t **unlock_reg,
    volatile uint32_t **sts_reg,
    volatile uint32_t **ctrl_reg,
    volatile uint32_t **addr_reg,
    uint8_t *bank_idx
) {
    flash_type *reg = flash_ptr->hw.reg;
    uint32_t bank1_size = __vsf_hw_flash_bank1_size(flash_ptr);
    if (offset < bank1_size) {
        *unlock_reg = &reg->unlock;
        *sts_reg    = &reg->sts;
        *ctrl_reg   = &reg->ctrl;
        *addr_reg   = &reg->addr;
        *bank_idx   = 1U;
    } else {
        *unlock_reg = &reg->unlock2;
        *sts_reg    = &reg->sts2;
        *ctrl_reg   = &reg->ctrl2;
        *addr_reg   = &reg->addr2;
        *bank_idx   = 2U;
    }
}

static void __vsf_hw_flash_unlock_bank(volatile uint32_t *unlock_reg)
{
    *unlock_reg = FLASH_UNLOCK_KEY1;
    *unlock_reg = FLASH_UNLOCK_KEY2;
}

static void __vsf_hw_flash_lock_bank(volatile uint32_t *ctrl_reg)
{
    *ctrl_reg |= __VSF_HW_FLASH_CTRL_OPLK_BIT;
}

static bool __vsf_hw_flash_wait_bank(volatile uint32_t *sts_reg, uint32_t timeout)
{
    // Spin-wait: bounded by hardware erase/program timeout (~ms for sector erase, ~50 us for word write)
    while (((*sts_reg & __VSF_HW_FLASH_STS_OBF_BIT) != 0U) && (timeout > 0U)) {
        timeout--;
    }
    return (*sts_reg & __VSF_HW_FLASH_STS_OBF_BIT) == 0U;
}

static void __vsf_hw_flash_notify(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_irq_mask_t irq_mask
) {
    vsf_flash_irq_mask_t notify_mask = irq_mask & flash_ptr->irq.mask;
    if ((notify_mask != 0) && (flash_ptr->irq.isr.handler_fn != NULL)) {
        flash_ptr->irq.isr.handler_fn(
            flash_ptr->irq.isr.target_ptr,
            (vsf_flash_t *)flash_ptr,
            notify_mask
        );
    }
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_init)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_cfg_t *cfg_ptr
) {
    // no clock gate/reset: AT32F43X internal Flash controller is always clocked on AHB
    VSF_HAL_ASSERT(flash_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    flash_ptr->irq.isr = cfg_ptr->isr;
    flash_ptr->op.active_bank = 0U;
    flash_ptr->op.cur_size = 0U;
    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(flash_ptr->hw.irqn, (uint32_t)flash_ptr->irq.isr.prio);
        NVIC_EnableIRQ(flash_ptr->hw.irqn);
    } else {
        NVIC_DisableIRQ(flash_ptr->hw.irqn);
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_fini)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    NVIC_DisableIRQ(flash_ptr->hw.irqn);
    flash_ptr->irq.mask = 0;
    flash_ptr->op.cur_size = 0U;
    flash_ptr->op.active_bank = 0U;
}

fsm_rt_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_enable)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_disable)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_irq_enable)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    flash_ptr->irq.mask |= irq_mask;
}

void VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_irq_disable)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    flash_ptr->irq.mask &= ~irq_mask;
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_erase_multi_sector)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_size_t offset,
    vsf_flash_size_t size
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);

    uint32_t sector_size = __vsf_hw_flash_sector_size(flash_ptr);
    if ((size == 0U) || ((offset & (sector_size - 1U)) != 0U) || ((size & (sector_size - 1U)) != 0U)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!__vsf_hw_flash_is_range_valid(flash_ptr, offset, size)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    flash_type *reg = flash_ptr->hw.reg;
    if ((reg->sts_bit.obf != 0U) || (reg->sts2_bit.obf != 0U)) {
        return VSF_ERR_BUSY;
    }

    if (flash_ptr->irq.isr.handler_fn == NULL) {
        vsf_flash_size_t cur = offset;
        vsf_flash_size_t rem = size;
        vsf_err_t result = VSF_ERR_NONE;
        while (rem > 0U) {
            volatile uint32_t *unlock_reg, *sts_reg, *ctrl_reg, *addr_reg;
            uint8_t bank;
            __vsf_hw_flash_bank_select(flash_ptr, cur, &unlock_reg, &sts_reg, &ctrl_reg, &addr_reg, &bank);
            *sts_reg = __VSF_HW_FLASH_STS_ALL_MASK;
            __vsf_hw_flash_unlock_bank(unlock_reg);
            *ctrl_reg |= __VSF_HW_FLASH_CTRL_SECERS_BIT;
            *addr_reg = flash_ptr->hw.addr + cur;
            *ctrl_reg |= __VSF_HW_FLASH_CTRL_ERSTR_BIT;
            bool ok = __vsf_hw_flash_wait_bank(sts_reg, ERASE_TIMEOUT);
            uint32_t sts_val = *sts_reg;
            *sts_reg = __VSF_HW_FLASH_STS_ALL_MASK;
            *ctrl_reg &= ~__VSF_HW_FLASH_CTRL_SECERS_BIT;
            __vsf_hw_flash_lock_bank(ctrl_reg);
            if (!ok || ((sts_val & __VSF_HW_FLASH_STS_ERR_MASK) != 0U)) {
                result = VSF_ERR_FAIL;
                break;
            }
            cur += sector_size;
            rem -= sector_size;
        }
        return result;
    }

    volatile uint32_t *unlock_reg, *sts_reg, *ctrl_reg, *addr_reg;
    uint8_t bank;
    __vsf_hw_flash_bank_select(flash_ptr, offset, &unlock_reg, &sts_reg, &ctrl_reg, &addr_reg, &bank);

    flash_ptr->op.cur_size = size;
    flash_ptr->op.cur_addr = offset;
    flash_ptr->op.erase0_write1 = 0U;
    flash_ptr->op.active_bank = bank;

    *sts_reg = __VSF_HW_FLASH_STS_ALL_MASK;
    __vsf_hw_flash_unlock_bank(unlock_reg);
    *ctrl_reg |= __VSF_HW_FLASH_CTRL_IE_MASK | __VSF_HW_FLASH_CTRL_SECERS_BIT;
    *addr_reg = flash_ptr->hw.addr + flash_ptr->op.cur_addr;
    *ctrl_reg |= __VSF_HW_FLASH_CTRL_ERSTR_BIT;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_write_multi_sector)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_size_t offset,
    uint8_t *buffer,
    vsf_flash_size_t size
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    if ((buffer == NULL) || (size == 0U) ||
        ((offset & __VSF_HW_FLASH_WRITE_ALIGN_MASK) != 0U) ||
        ((size & __VSF_HW_FLASH_WRITE_ALIGN_MASK) != 0U)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!__vsf_hw_flash_is_range_valid(flash_ptr, offset, size)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    flash_type *reg = flash_ptr->hw.reg;
    if ((reg->sts_bit.obf != 0U) || (reg->sts2_bit.obf != 0U)) {
        return VSF_ERR_BUSY;
    }

    if (flash_ptr->irq.isr.handler_fn == NULL) {
        vsf_flash_size_t cur = offset;
        vsf_flash_size_t rem = size;
        uint8_t *buf = buffer;
        vsf_err_t result = VSF_ERR_NONE;
        while (rem > 0U) {
            volatile uint32_t *unlock_reg, *sts_reg, *ctrl_reg, *addr_reg;
            uint8_t bank;
            __vsf_hw_flash_bank_select(flash_ptr, cur, &unlock_reg, &sts_reg, &ctrl_reg, &addr_reg, &bank);
            *sts_reg = __VSF_HW_FLASH_STS_ALL_MASK;
            __vsf_hw_flash_unlock_bank(unlock_reg);
            *ctrl_reg |= __VSF_HW_FLASH_CTRL_FPRGM_BIT;
            *(volatile uint32_t *)(flash_ptr->hw.addr + cur) = get_unaligned_le32(buf);
            bool ok = __vsf_hw_flash_wait_bank(sts_reg, PROGRAMMING_TIMEOUT);
            uint32_t sts_val = *sts_reg;
            *sts_reg = __VSF_HW_FLASH_STS_ALL_MASK;
            *ctrl_reg &= ~__VSF_HW_FLASH_CTRL_FPRGM_BIT;
            __vsf_hw_flash_lock_bank(ctrl_reg);
            if (!ok || ((sts_val & __VSF_HW_FLASH_STS_ERR_MASK) != 0U)) {
                result = VSF_ERR_FAIL;
                break;
            }
            cur += __VSF_HW_FLASH_WORD_SIZE;
            buf += __VSF_HW_FLASH_WORD_SIZE;
            rem -= __VSF_HW_FLASH_WORD_SIZE;
        }
        return result;
    }

    volatile uint32_t *unlock_reg, *sts_reg, *ctrl_reg, *addr_reg;
    uint8_t bank;
    __vsf_hw_flash_bank_select(flash_ptr, offset, &unlock_reg, &sts_reg, &ctrl_reg, &addr_reg, &bank);

    flash_ptr->op.cur_size = size;
    flash_ptr->op.cur_addr = offset;
    flash_ptr->op.cur_buffer = buffer;
    flash_ptr->op.erase0_write1 = 1U;
    flash_ptr->op.active_bank = bank;

    *sts_reg = __VSF_HW_FLASH_STS_ALL_MASK;
    __vsf_hw_flash_unlock_bank(unlock_reg);
    *ctrl_reg |= __VSF_HW_FLASH_CTRL_IE_MASK | __VSF_HW_FLASH_CTRL_FPRGM_BIT;
    *(volatile uint32_t *)(flash_ptr->hw.addr + flash_ptr->op.cur_addr) =
        get_unaligned_le32(flash_ptr->op.cur_buffer);
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_read_multi_sector)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_size_t offset,
    uint8_t *buffer,
    vsf_flash_size_t size
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    if ((buffer == NULL) || !__vsf_hw_flash_is_range_valid(flash_ptr, offset, size)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    memcpy(buffer, (const void *)(flash_ptr->hw.addr + offset), size);
    __vsf_hw_flash_notify(flash_ptr, VSF_FLASH_IRQ_READ_MASK);
    return VSF_ERR_NONE;
}

vsf_flash_status_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_status)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    flash_type *reg = flash_ptr->hw.reg;
    return (vsf_flash_status_t) {
        .is_busy = !!((reg->sts_bit.obf != 0U) || (reg->sts2_bit.obf != 0U) || (flash_ptr->op.cur_size > 0U)),
    };
}

vsf_flash_irq_mask_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_irq_clear)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);

    flash_type *reg = flash_ptr->hw.reg;
    uint32_t sts1 = reg->sts & __VSF_HW_FLASH_STS_ALL_MASK;
    uint32_t sts2 = reg->sts2 & __VSF_HW_FLASH_STS_ALL_MASK;
    if (sts1 != 0U) {
        reg->sts = sts1;
    }
    if (sts2 != 0U) {
        reg->sts2 = sts2;
    }

    uint32_t irq_mask_out = sts1 | sts2;
    if ((irq_mask_out & __VSF_HW_FLASH_STS_ODF_BIT) != 0U) {
        irq_mask_out |= 1UL << ((flash_ptr->op.erase0_write1 << __VSF_HW_FLASH_IRQ_WRITE_SHIFT) + 1U);
    }
    irq_mask_out &= (uint32_t)irq_mask;
    return (vsf_flash_irq_mask_t)irq_mask_out;
}

static void VSF_MCONNECT(__, VSF_FLASH_CFG_IMP_PREFIX, _flash_irqhandler)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);

    vsf_flash_irq_mask_t irq_mask = VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_irq_clear)(
        flash_ptr, VSF_FLASH_IRQ_ALL_BITS_MASK
    );

    volatile uint32_t *unlock_reg, *sts_reg, *ctrl_reg, *addr_reg;
    uint8_t cur_bank;
    __vsf_hw_flash_bank_select(flash_ptr, flash_ptr->op.cur_addr, &unlock_reg, &sts_reg, &ctrl_reg, &addr_reg, &cur_bank);
    *ctrl_reg &= ~__VSF_HW_FLASH_CTRL_OP_MASK;

    if ((irq_mask & (VSF_FLASH_IRQ_ERASE_ERROR_MASK | VSF_FLASH_IRQ_WRITE_ERROR_MASK)) != 0) {
        flash_ptr->op.cur_size = 0U;
    } else if ((irq_mask & VSF_FLASH_IRQ_WRITE_MASK) != 0) {
        if (flash_ptr->op.cur_size >= __VSF_HW_FLASH_WORD_SIZE) {
            flash_ptr->op.cur_size -= __VSF_HW_FLASH_WORD_SIZE;
            flash_ptr->op.cur_addr += __VSF_HW_FLASH_WORD_SIZE;
            flash_ptr->op.cur_buffer += __VSF_HW_FLASH_WORD_SIZE;
        } else {
            flash_ptr->op.cur_size = 0U;
        }
        if (flash_ptr->op.cur_size > 0U) {
            uint8_t next_bank;
            __vsf_hw_flash_bank_select(flash_ptr, flash_ptr->op.cur_addr, &unlock_reg, &sts_reg, &ctrl_reg, &addr_reg, &next_bank);
            if (next_bank != flash_ptr->op.active_bank) {
                volatile uint32_t *prev_ctrl = (flash_ptr->op.active_bank == 1U)
                                                   ? &flash_ptr->hw.reg->ctrl
                                                   : &flash_ptr->hw.reg->ctrl2;
                *prev_ctrl &= ~__VSF_HW_FLASH_CTRL_IE_MASK;
                __vsf_hw_flash_lock_bank(prev_ctrl);
                __vsf_hw_flash_unlock_bank(unlock_reg);
                *ctrl_reg |= __VSF_HW_FLASH_CTRL_IE_MASK;
                flash_ptr->op.active_bank = next_bank;
            }
            *ctrl_reg |= __VSF_HW_FLASH_CTRL_FPRGM_BIT;
            *(volatile uint32_t *)(flash_ptr->hw.addr + flash_ptr->op.cur_addr) =
                get_unaligned_le32(flash_ptr->op.cur_buffer);
            return;
        }
    } else if ((irq_mask & VSF_FLASH_IRQ_ERASE_MASK) != 0) {
        vsf_flash_size_t sector_size = __vsf_hw_flash_sector_size(flash_ptr);
        if (flash_ptr->op.cur_size >= sector_size) {
            flash_ptr->op.cur_size -= sector_size;
            flash_ptr->op.cur_addr += sector_size;
        } else {
            flash_ptr->op.cur_size = 0U;
        }
        if (flash_ptr->op.cur_size > 0U) {
            uint8_t next_bank;
            __vsf_hw_flash_bank_select(flash_ptr, flash_ptr->op.cur_addr, &unlock_reg, &sts_reg, &ctrl_reg, &addr_reg, &next_bank);
            if (next_bank != flash_ptr->op.active_bank) {
                volatile uint32_t *prev_ctrl = (flash_ptr->op.active_bank == 1U)
                                                   ? &flash_ptr->hw.reg->ctrl
                                                   : &flash_ptr->hw.reg->ctrl2;
                *prev_ctrl &= ~__VSF_HW_FLASH_CTRL_IE_MASK;
                __vsf_hw_flash_lock_bank(prev_ctrl);
                __vsf_hw_flash_unlock_bank(unlock_reg);
                *ctrl_reg |= __VSF_HW_FLASH_CTRL_IE_MASK;
                flash_ptr->op.active_bank = next_bank;
            }
            *ctrl_reg |= __VSF_HW_FLASH_CTRL_SECERS_BIT;
            *addr_reg = flash_ptr->hw.addr + flash_ptr->op.cur_addr;
            *ctrl_reg |= __VSF_HW_FLASH_CTRL_ERSTR_BIT;
            return;
        }
    }

    *ctrl_reg &= ~__VSF_HW_FLASH_CTRL_IE_MASK;
    __vsf_hw_flash_lock_bank(ctrl_reg);
    flash_ptr->op.active_bank = 0U;

    __vsf_hw_flash_notify(flash_ptr, irq_mask);
}

vsf_flash_capability_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_capability)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(flash_ptr != NULL);
    return (vsf_flash_capability_t) {
        .irq_mask                   = VSF_FLASH_IRQ_ERASE_MASK
                                    | VSF_FLASH_IRQ_WRITE_MASK
                                    | VSF_FLASH_IRQ_READ_MASK
                                    | VSF_FLASH_IRQ_ERASE_ERROR_MASK
                                    | VSF_FLASH_IRQ_WRITE_ERROR_MASK,
        .base_address               = flash_ptr->hw.addr,
        .max_size                   = flash_ptr->hw.size,
        .erase_sector_size          = __vsf_hw_flash_sector_size(flash_ptr),
        .write_sector_size          = __VSF_HW_FLASH_WRITE_SECTOR_SIZE,
        .none_sector_aligned_write  = 0,
        .none_sector_aligned_read   = 1,
    };
}

/*============================ INCLUDES ======================================*/

#define VSF_FLASH_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_FLASH_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_FLASH_CFG_ERASE_ALL_TEMPLATE                ENABLED
#define VSF_FLASH_CFG_ERASE_ONE_SECTOR_TEMPLATE         ENABLED
#define VSF_FLASH_CFG_WRITE_ONE_SECTOR_TEMPLATE         ENABLED
#define VSF_FLASH_CFG_READ_ONE_SECTOR_TEMPLATE          ENABLED

#define VSF_FLASH_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t)                            \
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash##__IDX) = {                   \
        .hw = {                                                                 \
            .reg  = VSF_MCONNECT(VSF_FLASH_CFG_IMP_UPCASE_PREFIX, _FLASH, __IDX,\
                                 _REG),                                         \
            .addr = VSF_MCONNECT(VSF_FLASH_CFG_IMP_UPCASE_PREFIX, _FLASH, __IDX,\
                                 _ADDR),                                        \
            .size = VSF_MCONNECT(VSF_FLASH_CFG_IMP_UPCASE_PREFIX, _FLASH, __IDX,\
                                 _SIZE),                                        \
            .irqn = VSF_MCONNECT(VSF_FLASH_CFG_IMP_UPCASE_PREFIX, _FLASH, __IDX,\
                                 _IRQN),                                        \
        },                                                                      \
        __HAL_OP};                                                              \
    void VSF_MCONNECT(VSF_HW_INTERRUPT,                                         \
                      VSF_MCONNECT(VSF_FLASH_CFG_IMP_UPCASE_PREFIX, _FLASH,     \
                                   __IDX, _IRQN))(void) {                       \
        uintptr_t irq_state = vsf_hal_irq_enter();                              \
        VSF_MCONNECT(__, VSF_FLASH_CFG_IMP_PREFIX, _flash_irqhandler)(          \
            &VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash, __IDX));            \
        vsf_hal_irq_leave(irq_state);                                           \
    }
#include "hal/driver/common/flash/flash_template.inc"

#endif      // VSF_HAL_USE_FLASH
/* EOF */
