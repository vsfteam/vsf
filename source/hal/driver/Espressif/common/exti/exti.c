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

#if VSF_HAL_USE_EXTI == ENABLED

#include "hal/vsf_hal.h"
#include "esp_attr.h"
#include "driver/gpio.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_EXTI_CFG_MULTI_CLASS
#   define VSF_HW_EXTI_CFG_MULTI_CLASS          VSF_EXTI_CFG_MULTI_CLASS
#endif

#define VSF_EXTI_CFG_IMP_PREFIX                 vsf_hw
#define VSF_EXTI_CFG_IMP_UPCASE_PREFIX          VSF_HW

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ PROTOTYPES ====================================*/
/*============================ TYPES =========================================*/

typedef struct vsf_hw_exti_channel_t {
    vsf_exti_isr_handler_t      *handler_fn;
    void                        *target_ptr;
    vsf_exti_mode_t             mode;
} vsf_hw_exti_channel_t;

typedef struct VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) {
#if VSF_HW_EXTI_CFG_MULTI_CLASS == ENABLED
    vsf_exti_t                  vsf_exti;
#endif
    vsf_exti_channel_mask_t     enable_mask;
    vsf_exti_channel_mask_t     status_mask;
    bool                        isr_service_installed;
    vsf_hw_exti_channel_t       channels[VSF_HW_EXTI_CHANNEL_COUNT];
} VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_hw_exti_t vsf_hw_exti0;

/*============================ IMPLEMENTATION ================================*/

static gpio_int_type_t __vsf_hw_exti_mode_to_idf(vsf_exti_mode_t mode)
{
    switch (mode) {
    case VSF_EXTI_MODE_RISING:          return GPIO_INTR_POSEDGE;
    case VSF_EXTI_MODE_FALLING:         return GPIO_INTR_NEGEDGE;
    case VSF_EXTI_MODE_RISING_FALLING:  return GPIO_INTR_ANYEDGE;
    case VSF_EXTI_MODE_LOW_LEVEL:       return GPIO_INTR_LOW_LEVEL;
    case VSF_EXTI_MODE_HIGH_LEVEL:      return GPIO_INTR_HIGH_LEVEL;
    case VSF_EXTI_MODE_NONE:
    default:                            return GPIO_INTR_DISABLE;
    }
}

static void IRAM_ATTR __vsf_hw_exti_gpio_isr(void *arg)
{
    uint32_t pin = (uint32_t)(uintptr_t)arg;
    vsf_hw_exti_t *exti_ptr = &vsf_hw_exti0;
    vsf_exti_channel_mask_t bit = 1ULL << pin;

    if (pin >= VSF_HW_EXTI_CHANNEL_COUNT) {
        return;
    }

    uintptr_t ctx = vsf_hal_irq_enter();
        exti_ptr->status_mask |= bit;
        vsf_hw_exti_channel_t *ch = &exti_ptr->channels[pin];
        if ((exti_ptr->enable_mask & bit) && (ch->handler_fn != NULL)) {
            ch->handler_fn(ch->target_ptr, (vsf_exti_t *)exti_ptr, bit);
        }
    vsf_hal_irq_leave(ctx);
}

vsf_err_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_init)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);

    if (!exti_ptr->isr_service_installed) {
        esp_err_t err = gpio_install_isr_service(0);
        if ((err != ESP_OK) && (err != ESP_ERR_INVALID_STATE)) {
            return VSF_ERR_FAIL;
        }
        exti_ptr->isr_service_installed = true;
    }
    exti_ptr->status_mask = 0;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_fini)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);

    for (uint32_t pin = 0; pin < VSF_HW_EXTI_CHANNEL_COUNT; pin++) {
        uint64_t bit = 1ULL << pin;
        if (exti_ptr->channels[pin].handler_fn != NULL) {
            (void)gpio_intr_disable((gpio_num_t)pin);
            (void)gpio_isr_handler_remove((gpio_num_t)pin);
            exti_ptr->channels[pin].handler_fn = NULL;
            exti_ptr->channels[pin].target_ptr = NULL;
            exti_ptr->channels[pin].mode = VSF_EXTI_MODE_NONE;
        }
        exti_ptr->enable_mask &= ~bit;
    }
    exti_ptr->status_mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_config_channels)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr,
    vsf_exti_channel_mask_t channel_mask,
    vsf_exti_channel_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if ((channel_mask == 0ULL) || (channel_mask & ~VSF_HW_EXTI_CHANNEL_MASK)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    if (!exti_ptr->isr_service_installed) {
        if (vsf_hw_exti_init(exti_ptr) != VSF_ERR_NONE) {
            return VSF_ERR_FAIL;
        }
    }

    gpio_int_type_t idf_type = __vsf_hw_exti_mode_to_idf(cfg_ptr->mode);

    for (uint32_t pin = 0; pin < VSF_HW_EXTI_CHANNEL_COUNT; pin++) {
        uint64_t bit = 1ULL << pin;
        if (channel_mask & bit) {
            vsf_hw_exti_channel_t *ch = &exti_ptr->channels[pin];
            ch->mode = cfg_ptr->mode;
            ch->handler_fn = cfg_ptr->handler_fn;
            ch->target_ptr = cfg_ptr->target_ptr;

            (void)gpio_set_intr_type((gpio_num_t)pin, idf_type);
            if ((cfg_ptr->handler_fn != NULL) && (idf_type != GPIO_INTR_DISABLE)) {
                (void)gpio_isr_handler_add((gpio_num_t)pin, __vsf_hw_exti_gpio_isr, (void *)(uintptr_t)pin);
                if (exti_ptr->enable_mask & bit) {
                    (void)gpio_intr_enable((gpio_num_t)pin);
                } else {
                    (void)gpio_intr_disable((gpio_num_t)pin);
                }
            } else {
                (void)gpio_intr_disable((gpio_num_t)pin);
                (void)gpio_isr_handler_remove((gpio_num_t)pin);
            }
        }
    }

    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_irq_enable)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr,
    vsf_exti_channel_mask_t channel_mask
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);
    if (channel_mask & ~VSF_HW_EXTI_CHANNEL_MASK) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    vsf_protect_t orig = vsf_protect_int();
        exti_ptr->enable_mask |= channel_mask;
    vsf_unprotect_int(orig);

    for (uint32_t pin = 0; pin < VSF_HW_EXTI_CHANNEL_COUNT; pin++) {
        if ((channel_mask & (1ULL << pin)) && (exti_ptr->channels[pin].handler_fn != NULL)) {
            (void)gpio_intr_enable((gpio_num_t)pin);
        }
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_irq_disable)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr,
    vsf_exti_channel_mask_t channel_mask
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);
    if (channel_mask & ~VSF_HW_EXTI_CHANNEL_MASK) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    for (uint32_t pin = 0; pin < VSF_HW_EXTI_CHANNEL_COUNT; pin++) {
        if (channel_mask & (1ULL << pin)) {
            (void)gpio_intr_disable((gpio_num_t)pin);
        }
    }

    vsf_protect_t orig = vsf_protect_int();
        exti_ptr->enable_mask &= ~channel_mask;
    vsf_unprotect_int(orig);
    return VSF_ERR_NONE;
}

vsf_exti_channel_mask_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_irq_clear)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr,
    vsf_exti_channel_mask_t channel_mask
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);

    vsf_protect_t orig = vsf_protect_int();
        vsf_exti_channel_mask_t status = exti_ptr->status_mask & channel_mask;
        exti_ptr->status_mask &= ~status;
    vsf_unprotect_int(orig);
    return status;
}

vsf_err_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_trigger)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr,
    vsf_exti_channel_mask_t channel_mask
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);
    if ((channel_mask == 0ULL) || (channel_mask & ~VSF_HW_EXTI_CHANNEL_MASK)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    for (uint32_t pin = 0; pin < VSF_HW_EXTI_CHANNEL_COUNT; pin++) {
        uint64_t bit = 1ULL << pin;
        if ((channel_mask & bit) && (exti_ptr->enable_mask & bit)) {
            vsf_hw_exti_channel_t *ch = &exti_ptr->channels[pin];
            exti_ptr->status_mask |= bit;
            if (ch->handler_fn != NULL) {
                ch->handler_fn(ch->target_ptr, (vsf_exti_t *)exti_ptr, bit);
            }
        }
    }
    return VSF_ERR_NONE;
}

vsf_exti_status_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_status)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);
    return (vsf_exti_status_t) {
        .enable_mask = exti_ptr->enable_mask,
        .status_mask = exti_ptr->status_mask,
    };
}

vsf_err_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_ctrl)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr,
    vsf_exti_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_exti_capability_t VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_capability)(
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t) *exti_ptr
) {
    VSF_HAL_ASSERT(NULL != exti_ptr);
    return (vsf_exti_capability_t) {
        .support_level_trigger  = true,
        .support_edge_trigger   = true,
        .support_sw_trigger     = true,
        .irq_num                = 0,
        .channel_mask           = VSF_HW_EXTI_CHANNEL_MASK,
    };
}

/*============================ INCLUDES ======================================*/

#define VSF_EXTI_CFG_REIMPLEMENT_API_IRQ_CLEAR  ENABLED
#define VSF_EXTI_CFG_REIMPLEMENT_API_CTRL       ENABLED

#define VSF_EXTI_CFG_IMP_LV0(__IDX, __HAL_OP)                                   \
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti_t)                              \
    VSF_MCONNECT(VSF_EXTI_CFG_IMP_PREFIX, _exti, __IDX) = {__HAL_OP};

#include "hal/driver/common/exti/exti_template.inc"

#endif      // VSF_HAL_USE_EXTI
