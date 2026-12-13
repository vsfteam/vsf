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

#if VSF_HAL_USE_FLASH == ENABLED

#include "hal/vsf_hal.h"
#include "esp_partition.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_FLASH_CFG_MULTI_CLASS
#   define VSF_HW_FLASH_CFG_MULTI_CLASS         VSF_FLASH_CFG_MULTI_CLASS
#endif

#define VSF_FLASH_CFG_IMP_PREFIX                vsf_hw
#define VSF_FLASH_CFG_IMP_UPCASE_PREFIX         VSF_HW

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) {
#if VSF_HW_FLASH_CFG_MULTI_CLASS == ENABLED
    vsf_flash_t             vsf_flash;
#endif
    const char              *partition_label;
    const esp_partition_t   *partition;
    vsf_flash_cfg_t         cfg;
    vsf_flash_irq_mask_t    irq_mask;
    bool                    is_enabled;
    volatile bool           is_busy;
} VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_flash_notify(vsf_hw_flash_t *flash_ptr, vsf_flash_irq_mask_t evt)
{
    vsf_flash_irq_mask_t active = evt & flash_ptr->irq_mask;
    if ((active != 0) && (flash_ptr->cfg.isr.handler_fn != NULL)) {
        flash_ptr->cfg.isr.handler_fn(flash_ptr->cfg.isr.target_ptr,
                                      (vsf_flash_t *)flash_ptr, active);
    }
}

static bool __vsf_hw_flash_check_range(
    const esp_partition_t *part,
    vsf_flash_size_t offset,
    vsf_flash_size_t size
) {
    if ((part == NULL) || (size == 0) || (offset > part->size) || (size > (part->size - offset))) {
        return false;
    }
    return true;
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_init)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    const char *label = (flash_ptr->partition_label != NULL) ? flash_ptr->partition_label : VSF_HW_FLASH0_PARTITION_LABEL;
    const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, label);
    if (part == NULL) {
        return VSF_ERR_NOT_AVAILABLE;
    }

    flash_ptr->partition = part;
    flash_ptr->cfg = *cfg_ptr;
    flash_ptr->is_enabled = false;
    flash_ptr->is_busy = false;
    flash_ptr->irq_mask = 0;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_fini)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    flash_ptr->is_enabled = false;
    flash_ptr->is_busy = false;
    flash_ptr->irq_mask = 0;
    flash_ptr->partition = NULL;
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_get_configuration)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = flash_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_enable)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    if (flash_ptr->partition == NULL) {
        return fsm_rt_err;
    }
    flash_ptr->is_enabled = true;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_disable)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    flash_ptr->is_enabled = false;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_irq_enable)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    flash_ptr->irq_mask |= irq_mask;
}

void VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_irq_disable)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    flash_ptr->irq_mask &= ~irq_mask;
}

vsf_flash_irq_mask_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_irq_clear)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    VSF_UNUSED_PARAM(irq_mask);
    return 0;
}

vsf_flash_status_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_status)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    return (vsf_flash_status_t) {
        .is_busy = flash_ptr->is_busy ? 1U : 0U,
    };
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_erase_multi_sector)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_size_t offset_of_bytes,
    vsf_flash_size_t size_of_bytes
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    const esp_partition_t *part = flash_ptr->partition;
    if (!flash_ptr->is_enabled || !__vsf_hw_flash_check_range(part, offset_of_bytes, size_of_bytes)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (((offset_of_bytes % part->erase_size) != 0) || ((size_of_bytes % part->erase_size) != 0)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    flash_ptr->is_busy = true;
    esp_err_t err = esp_partition_erase_range(part, offset_of_bytes, size_of_bytes);
    flash_ptr->is_busy = false;
    __vsf_hw_flash_notify(flash_ptr, (err == ESP_OK) ? VSF_FLASH_IRQ_ERASE_MASK : VSF_FLASH_IRQ_ERASE_ERROR_MASK);
    return (err == ESP_OK) ? VSF_ERR_NONE : VSF_ERR_FAIL;
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_write_multi_sector)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_size_t offset_of_bytes,
    uint8_t *buffer,
    vsf_flash_size_t size_of_bytes
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    const esp_partition_t *part = flash_ptr->partition;
    if (!flash_ptr->is_enabled || (buffer == NULL)
        || !__vsf_hw_flash_check_range(part, offset_of_bytes, size_of_bytes)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    flash_ptr->is_busy = true;
    esp_err_t err = esp_partition_write(part, offset_of_bytes, buffer, size_of_bytes);
    flash_ptr->is_busy = false;
    __vsf_hw_flash_notify(flash_ptr, (err == ESP_OK) ? VSF_FLASH_IRQ_WRITE_MASK : VSF_FLASH_IRQ_WRITE_ERROR_MASK);
    return (err == ESP_OK) ? VSF_ERR_NONE : VSF_ERR_FAIL;
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_read_multi_sector)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_size_t offset_of_bytes,
    uint8_t *buffer,
    vsf_flash_size_t size_of_bytes
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    const esp_partition_t *part = flash_ptr->partition;
    if (!flash_ptr->is_enabled || (buffer == NULL)
        || !__vsf_hw_flash_check_range(part, offset_of_bytes, size_of_bytes)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    flash_ptr->is_busy = true;
    esp_err_t err = esp_partition_read(part, offset_of_bytes, buffer, size_of_bytes);
    flash_ptr->is_busy = false;
    __vsf_hw_flash_notify(flash_ptr, (err == ESP_OK) ? VSF_FLASH_IRQ_READ_MASK : VSF_FLASH_IRQ_READ_ERROR_MASK);
    return (err == ESP_OK) ? VSF_ERR_NONE : VSF_ERR_FAIL;
}

vsf_flash_capability_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_capability)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    const esp_partition_t *part = flash_ptr->partition;
    if (part == NULL) {
        const char *label = (flash_ptr->partition_label != NULL) ? flash_ptr->partition_label : VSF_HW_FLASH0_PARTITION_LABEL;
        part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, label);
    }
    return (vsf_flash_capability_t) {
        .irq_mask                   = VSF_FLASH_IRQ_ALL_BITS_MASK,
        .base_address               = (part != NULL) ? part->address : 0U,
        .max_size                   = (part != NULL) ? part->size : 0U,
        .erase_sector_size          = (part != NULL) ? part->erase_size : 4096U,
        .write_sector_size          = 4U,
        .none_sector_aligned_write  = 1U,
        .none_sector_aligned_read   = 1U,
    };
}

vsf_err_t VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_ctrl)(
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t) *flash_ptr,
    vsf_flash_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != flash_ptr);
    switch (ctrl) {
    case VSF_HW_FLASH_CTRL_SET_PARTITION:
        if ((param == NULL) || (flash_ptr->partition != NULL)) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        flash_ptr->partition_label = (const char *)param;
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_FLASH_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_FLASH_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_FLASH_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_FLASH_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_FLASH_CFG_ERASE_ALL_TEMPLATE                ENABLED
#define VSF_FLASH_CFG_ERASE_ONE_SECTOR_TEMPLATE         ENABLED
#define VSF_FLASH_CFG_WRITE_ONE_SECTOR_TEMPLATE         ENABLED
#define VSF_FLASH_CFG_READ_ONE_SECTOR_TEMPLATE          ENABLED

#define VSF_FLASH_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash_t)                            \
    VSF_MCONNECT(VSF_FLASH_CFG_IMP_PREFIX, _flash, __IDX) = {                   \
        .partition_label = VSF_MCONNECT(VSF_FLASH_CFG_IMP_UPCASE_PREFIX,        \
                                        _FLASH, __IDX, _PARTITION_LABEL),       \
        __HAL_OP};

#include "hal/driver/common/flash/flash_template.inc"

#endif      // VSF_HAL_USE_FLASH
