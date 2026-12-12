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

#if VSF_HAL_USE_GPIO == ENABLED

#include "hal/vsf_hal.h"
#include "service/vsf_service.h"

#include "driver/gpio.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_GPIO_CFG_MULTI_CLASS
#   define VSF_HW_GPIO_CFG_MULTI_CLASS          VSF_GPIO_CFG_MULTI_CLASS
#endif

#define VSF_GPIO_CFG_IMP_PREFIX                 vsf_hw
#define VSF_GPIO_CFG_IMP_UPCASE_PREFIX          VSF_HW

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ PROTOTYPES ====================================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) {
#if VSF_HW_GPIO_CFG_MULTI_CLASS == ENABLED
    vsf_gpio_t                  vsf_gpio;
#endif
    vsf_gpio_pin_mask_t         pin_mask;
    uint64_t                    output_dir_mask;
    uint64_t                    output_val_mask;
    uint64_t                    configured_mask;
    vsf_gpio_mode_t             pin_modes[VSF_HW_GPIO_PIN_COUNT];
    bool                        protect_strapping;
} VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ IMPLEMENTATION ================================*/

static bool __vsf_hw_gpio_check_pins(
    vsf_hw_gpio_t *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    bool require_output
) {
    if ((pin_mask == 0ULL) || (pin_mask & ~gpio_ptr->pin_mask)) {
        return false;
    }
    if (require_output && (pin_mask & VSF_HW_GPIO_INPUT_ONLY_PIN_MASK)) {
        return false;
    }
    if (gpio_ptr->protect_strapping && (pin_mask & VSF_HW_GPIO_STRAPPING_PIN_MASK)) {
        return false;
    }
    return true;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_port_config_pins)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    uint32_t mode = cfg_ptr->mode;
    uint32_t io_mode = mode & 0x0FUL;
    uint32_t pull_mode = mode & (VSF_GPIO_PULL_UP | VSF_GPIO_PULL_DOWN);
    bool is_output = (io_mode == VSF_GPIO_OUTPUT_PUSH_PULL) || (io_mode == VSF_GPIO_OUTPUT_OPEN_DRAIN);

    if (!__vsf_hw_gpio_check_pins(gpio_ptr, pin_mask, is_output)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    // GPIO34..39 have no internal pull-up or pull-down hardware
    if ((pin_mask & VSF_HW_GPIO_INPUT_ONLY_PIN_MASK) && (pull_mode != 0)) {
        return VSF_ERR_NOT_SUPPORT;
    }

#if VSF_USE_TRACE == ENABLED
    if (pin_mask & VSF_HW_GPIO_STRAPPING_PIN_MASK) {
        vsf_trace_warning("vsf_hw_gpio: configuring ESP32 strapping pin mask 0x%llx\n",
                          (unsigned long long)(pin_mask & VSF_HW_GPIO_STRAPPING_PIN_MASK));
    }
#endif

    gpio_config_t idf_cfg = {
        .pin_bit_mask   = pin_mask,
        .pull_up_en     = (pull_mode & VSF_GPIO_PULL_UP) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en   = (pull_mode & VSF_GPIO_PULL_DOWN) ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE,
        .intr_type      = GPIO_INTR_DISABLE,
    };

    switch (io_mode) {
    case VSF_GPIO_INPUT:
    case VSF_GPIO_EXTI:
        idf_cfg.mode = GPIO_MODE_INPUT;
        break;
    case VSF_GPIO_ANALOG:
        idf_cfg.mode = GPIO_MODE_DISABLE;
        break;
    case VSF_GPIO_OUTPUT_PUSH_PULL:
        // Enable input buffer alongside output so gpio_read() observes pad state
        idf_cfg.mode = GPIO_MODE_INPUT_OUTPUT;
        break;
    case VSF_GPIO_OUTPUT_OPEN_DRAIN:
        idf_cfg.mode = GPIO_MODE_INPUT_OUTPUT_OD;
        break;
    default:
        return VSF_ERR_INVALID_PARAMETER;
    }

    gpio_pull_mode_t idf_pull = GPIO_FLOATING;
    if ((pull_mode & VSF_GPIO_PULL_UP) && (pull_mode & VSF_GPIO_PULL_DOWN)) {
        idf_pull = GPIO_PULLUP_PULLDOWN;
    } else if (pull_mode & VSF_GPIO_PULL_UP) {
        idf_pull = GPIO_PULLUP_ONLY;
    } else if (pull_mode & VSF_GPIO_PULL_DOWN) {
        idf_pull = GPIO_PULLDOWN_ONLY;
    }

    uint64_t new_mask = (io_mode == VSF_GPIO_ANALOG) ? pin_mask : (pin_mask & ~gpio_ptr->configured_mask);
    uint64_t reconf_mask = pin_mask & ~new_mask;

    if (new_mask != 0ULL) {
        idf_cfg.pin_bit_mask = new_mask;
        esp_err_t err = gpio_config(&idf_cfg);
        if (err != ESP_OK) {
            return VSF_ERR_FAIL;
        }
    }

    for (int pin = 0; (reconf_mask != 0ULL) && (pin < VSF_HW_GPIO_PIN_COUNT); pin++) {
        if (reconf_mask & (1ULL << pin)) {
            if ((gpio_set_direction((gpio_num_t)pin, idf_cfg.mode) != ESP_OK) ||
                (gpio_set_pull_mode((gpio_num_t)pin, idf_pull) != ESP_OK)) {
                return VSF_ERR_FAIL;
            }
        }
    }

    vsf_protect_t orig = vsf_protect_int();
        if (io_mode == VSF_GPIO_ANALOG) {
            gpio_ptr->configured_mask &= ~pin_mask;
        } else {
            gpio_ptr->configured_mask |= new_mask;
        }
        if (is_output) {
            gpio_ptr->output_dir_mask |= pin_mask;
        } else {
            gpio_ptr->output_dir_mask &= ~pin_mask;
        }
        for (int pin = 0; pin < VSF_HW_GPIO_PIN_COUNT; pin++) {
            if (pin_mask & (1ULL << pin)) {
                gpio_ptr->pin_modes[pin] = (vsf_gpio_mode_t)mode;
            }
        }
    vsf_unprotect_int(orig);

    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_get_pin_configuration)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    uint16_t pin_index,
    vsf_gpio_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if ((pin_index >= VSF_HW_GPIO_PIN_COUNT) || !(gpio_ptr->pin_mask & (1ULL << pin_index))) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    cfg_ptr->mode = gpio_ptr->pin_modes[pin_index];
    cfg_ptr->alternate_function = 0;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_set_direction)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_pin_mask_t direction_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);

    vsf_gpio_pin_mask_t out_pins = pin_mask & direction_mask;
    if (!__vsf_hw_gpio_check_pins(gpio_ptr, pin_mask, out_pins != 0ULL)) {
        return;
    }

    for (int pin = 0; pin < VSF_HW_GPIO_PIN_COUNT; pin++) {
        uint64_t bit = 1ULL << pin;
        if (pin_mask & bit) {
            bool is_out = (direction_mask & bit) != 0ULL;
            (void)gpio_set_direction((gpio_num_t)pin, is_out ? GPIO_MODE_INPUT_OUTPUT : GPIO_MODE_INPUT);
        }
    }

    vsf_protect_t orig = vsf_protect_int();
        gpio_ptr->output_dir_mask = (gpio_ptr->output_dir_mask & ~pin_mask) | out_pins;
    vsf_unprotect_int(orig);
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_get_direction)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));
    return gpio_ptr->output_dir_mask & pin_mask;
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_read)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);

    vsf_gpio_pin_mask_t value = 0;
    for (int pin = 0; pin < VSF_HW_GPIO_PIN_COUNT; pin++) {
        uint64_t bit = 1ULL << pin;
        if (gpio_ptr->pin_mask & bit) {
            if (gpio_get_level((gpio_num_t)pin)) {
                value |= bit;
            }
        }
    }
    return value;
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_read_output_register)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    return gpio_ptr->output_val_mask;
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_write)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_pin_mask_t value
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);

    if (!__vsf_hw_gpio_check_pins(gpio_ptr, pin_mask, true)) {
        return;
    }

    for (int pin = 0; pin < VSF_HW_GPIO_PIN_COUNT; pin++) {
        uint64_t bit = 1ULL << pin;
        if (pin_mask & bit) {
            (void)gpio_set_level((gpio_num_t)pin, (value & bit) ? 1U : 0U);
        }
    }

    vsf_protect_t orig = vsf_protect_int();
        gpio_ptr->output_val_mask = (gpio_ptr->output_val_mask & ~pin_mask) | (value & pin_mask);
    vsf_unprotect_int(orig);
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_toggle)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);

    vsf_gpio_pin_mask_t next_val;
    vsf_protect_t orig = vsf_protect_int();
        next_val = (gpio_ptr->output_val_mask ^ pin_mask) & pin_mask;
    vsf_unprotect_int(orig);

    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_write)(gpio_ptr, pin_mask, next_val);
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_config)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_exti_irq_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_get_configuration)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_exti_irq_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_enable)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_UNUSED_PARAM(pin_mask);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_disable)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_UNUSED_PARAM(pin_mask);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_clear)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_UNUSED_PARAM(pin_mask);
    return 0;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_ctrl)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);

    switch (ctrl) {
    case VSF_HW_GPIO_CTRL_SET_STRAPPING_PROTECT:
        gpio_ptr->protect_strapping = (param != NULL) && (*(bool *)param);
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

vsf_gpio_capability_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_capability)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    return (vsf_gpio_capability_t) {
        .is_async                       = false,
        .support_output_and_set         = true,
        .support_output_and_clear       = true,
        .support_interrupt              = false,
        .can_read_in_gpio_output_mode   = true,
        .can_read_in_alternate_mode     = true,
        .pin_count                      = VSF_HW_GPIO_PIN_COUNT,
        .pin_mask                       = gpio_ptr->pin_mask,
    };
}

/*============================ INCLUDES ======================================*/

#define VSF_GPIO_CFG_REIMPLEMENT_API_GET_PIN_CONFIGURATION      ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_READ_OUTPUT_REGISTER       ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_EXTI_IRQ_GET_CONFIGURATION ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_EXTI_IRQ_CLEAR             ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_CAPABILITY                 ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_CTRL                       ENABLED
#define VSF_GPIO_CFG_CAPABILITY_SUPPORT_OUTPUT_AND_SET          1
#define VSF_GPIO_CFG_CAPABILITY_SUPPORT_OUTPUT_AND_CLEAR        1
#define VSF_GPIO_CFG_CHANGE_DIR_FIRST                           DISABLED

#define VSF_GPIO_CFG_IMP_LV0(__IDX, __HAL_OP)                                   \
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t)                              \
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio, __IDX) = {                     \
        .pin_mask = VSF_MCONNECT(VSF_GPIO_CFG_IMP_UPCASE_PREFIX, _GPIO_PORT,    \
                                 __IDX, _MASK),                                 \
        .protect_strapping = (VSF_HW_GPIO_PROTECT_STRAPPING == ENABLED),        \
        __HAL_OP};

#include "hal/driver/common/gpio/gpio_template.inc"

#endif      // VSF_HAL_USE_GPIO
