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

/*============================ MACROS ========================================*/

#ifndef VSF_HW_GPIO_CFG_PROTECT_LEVEL
#   ifndef VSF_HW_CFG_PROTECT_LEVEL
#       define VSF_HW_GPIO_CFG_PROTECT_LEVEL    interrupt
#   else
#       define VSF_HW_GPIO_CFG_PROTECT_LEVEL    VSF_HW_CFG_PROTECT_LEVEL
#   endif
#endif

#define vsf_hw_gpio_protect                     vsf_protect(VSF_HW_GPIO_CFG_PROTECT_LEVEL)
#define vsf_hw_gpio_unprotect                   vsf_unprotect(VSF_HW_GPIO_CFG_PROTECT_LEVEL)

#ifndef VSF_HW_GPIO_CFG_MULTI_CLASS
#   define VSF_HW_GPIO_CFG_MULTI_CLASS          VSF_GPIO_CFG_MULTI_CLASS
#endif

#define VSF_GPIO_CFG_IMP_PREFIX                 vsf_hw
#define VSF_GPIO_CFG_IMP_UPCASE_PREFIX          VSF_HW

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) {
#if VSF_HW_GPIO_CFG_MULTI_CLASS == ENABLED
    vsf_gpio_t                  vsf_gpio;
#endif
    GPIO_T                      *reg;
    vsf_gpio_pin_mask_t         pin_mask;
    uint32_t                    output_mode;
    vsf_gpio_exti_irq_cfg_t     exti_irq_cfg;
    IRQn_Type                   irqn;
    uint8_t                     idx;
} VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_gpio_config_pin_mfp(uint8_t port_idx, uint8_t pin, uint32_t mfp_val)
{
    volatile uint32_t *mfp_reg = &SYS->GPA_MFPL + (port_idx * 2u) + (pin >> 3);
    uint32_t shift = (pin & 0x07u) << 2;
    bool rlock = m480_reg_unlock();
    *mfp_reg = (*mfp_reg & ~(0x0Ful << shift)) | ((mfp_val & 0x0Ful) << shift);
    m480_reg_lock(rlock);
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_port_config_pins)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));
    if ((NULL == gpio_ptr) || (NULL == cfg_ptr) || (pin_mask & ~gpio_ptr->pin_mask)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    GPIO_T *reg = gpio_ptr->reg;
    uint32_t feature = (uint32_t)cfg_ptr->mode;
    uint_fast8_t mode_setting = feature & 0x03u;
    uint_fast8_t pull_setting = (feature >> 4) & 0x03u;
    uint32_t mode = 0, pull = 0, mask = 0;

    if (pull_setting > 2u) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_INVALID_PARAMETER;
    }

    for (uint8_t pin = 0; pin < VSF_HW_GPIO_PIN_COUNT; pin++) {
        if (pin_mask & (1ul << pin)) {
            uint32_t offset2 = (uint32_t)pin << 1;
            mode |= (uint32_t)mode_setting << offset2;
            pull |= (uint32_t)pull_setting << offset2;
            mask |= 0x03ul << offset2;

            uint32_t mfp_val = (feature & VSF_GPIO_AF) ? (cfg_ptr->alternate_function & 0x0Ful) : 0u;
            __vsf_hw_gpio_config_pin_mfp(gpio_ptr->idx, pin, mfp_val);
        }
    }

    if (mode_setting > 0u) {
        gpio_ptr->output_mode = (gpio_ptr->output_mode & ~mask) | mode;
    }

    vsf_protect_t state = vsf_hw_gpio_protect();
        reg->MODE  = (reg->MODE & ~mask) | mode;
        reg->PUSEL = (reg->PUSEL & ~mask) | pull;
        if (feature & VSF_GPIO_DISABLE_INPUT) {
            reg->DINOFF |= (pin_mask << 16);
        } else {
            reg->DINOFF &= ~(pin_mask << 16);
        }
    vsf_hw_gpio_unprotect(state);

    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_get_pin_configuration)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    uint16_t pin_index,
    vsf_gpio_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    VSF_HAL_ASSERT((pin_index < VSF_HW_GPIO_PIN_COUNT) && (gpio_ptr->pin_mask & (1ul << pin_index)));
    if ((NULL == gpio_ptr) || (NULL == cfg_ptr) || (pin_index >= VSF_HW_GPIO_PIN_COUNT) ||
        !(gpio_ptr->pin_mask & (1ul << pin_index))) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    GPIO_T *reg = gpio_ptr->reg;
    uint32_t offset2 = (uint32_t)pin_index << 1;
    uint32_t mode_bits = (reg->MODE >> offset2) & 0x03u;
    uint32_t pull_bits = (reg->PUSEL >> offset2) & 0x03u;
    uint32_t dinoff = (reg->DINOFF >> (16u + pin_index)) & 0x01u;

    volatile uint32_t *mfp_reg = &SYS->GPA_MFPL + (gpio_ptr->idx * 2u) + (pin_index >> 3);
    uint32_t mfp_val = (*mfp_reg >> ((pin_index & 0x07u) << 2)) & 0x0Ful;

    uint32_t mode = mode_bits | (pull_bits << 4);
    if (dinoff) {
        mode |= VSF_GPIO_DISABLE_INPUT;
    }
    if (mfp_val != 0u) {
        mode |= VSF_GPIO_AF;
    }

    cfg_ptr->mode = (vsf_gpio_mode_t)mode;
    cfg_ptr->alternate_function = (uint16_t)mfp_val;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_set_direction)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_pin_mask_t direction_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));

    GPIO_T *reg = gpio_ptr->reg;
    uint32_t mode = 0, mask = 0;

    for (uint8_t pin = 0; pin < VSF_HW_GPIO_PIN_COUNT; pin++) {
        vsf_gpio_pin_mask_t cur_bit = 1ul << pin;
        if (pin_mask & cur_bit) {
            uint32_t offset2 = (uint32_t)pin << 1;
            if (direction_mask & cur_bit) {
                uint32_t saved = gpio_ptr->output_mode & (0x03ul << offset2);
                mode |= (saved != 0u) ? saved : ((uint32_t)VSF_GPIO_OUTPUT_PUSH_PULL << offset2);
            }
            mask |= 0x03ul << offset2;
        }
    }

    vsf_protect_t state = vsf_hw_gpio_protect();
        reg->MODE = (reg->MODE & ~mask) | mode;
    vsf_hw_gpio_unprotect(state);
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_get_direction)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));

    uint32_t reg_mode = gpio_ptr->reg->MODE;
    vsf_gpio_pin_mask_t direction = 0;

    for (uint8_t pin = 0; pin < VSF_HW_GPIO_PIN_COUNT; pin++) {
        vsf_gpio_pin_mask_t cur_bit = 1ul << pin;
        if (pin_mask & cur_bit) {
            if ((reg_mode >> ((uint32_t)pin << 1)) & 0x03u) {
                direction |= cur_bit;
            }
        }
    }
    return direction;
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_read)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    return (vsf_gpio_pin_mask_t)(gpio_ptr->reg->PIN & gpio_ptr->pin_mask);
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_read_output_register)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    return (vsf_gpio_pin_mask_t)(gpio_ptr->reg->DOUT & gpio_ptr->pin_mask);
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_write)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_pin_mask_t value
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));

    GPIO_T *reg = gpio_ptr->reg;
    vsf_protect_t state = vsf_hw_gpio_protect();
        uint32_t orig_mask = reg->DATMSK;
        reg->DATMSK = ~pin_mask;
        reg->DOUT = value;
        reg->DATMSK = orig_mask;
    vsf_hw_gpio_unprotect(state);
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_set)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_write)(gpio_ptr, pin_mask, pin_mask);
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_clear)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_write)(gpio_ptr, pin_mask, 0);
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_toggle)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));

    GPIO_T *reg = gpio_ptr->reg;
    vsf_protect_t state = vsf_hw_gpio_protect();
        uint32_t orig_mask = reg->DATMSK;
        reg->DATMSK = ~pin_mask;
        reg->DOUT ^= pin_mask;
        reg->DATMSK = orig_mask;
    vsf_hw_gpio_unprotect(state);
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_enable)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_disable)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_config)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_exti_irq_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    return VSF_ERR_NOT_SUPPORT;
}

vsf_gpio_capability_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_capability)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    return (vsf_gpio_capability_t){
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

#define VSF_GPIO_CFG_REIMPLEMENT_API_SET                    ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_CLEAR                  ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_GET_PIN_CONFIGURATION  ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_READ_OUTPUT_REGISTER   ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_CAPABILITY             ENABLED
#define VSF_GPIO_CFG_CAPABILITY_SUPPORT_OUTPUT_AND_SET      1
#define VSF_GPIO_CFG_CAPABILITY_SUPPORT_OUTPUT_AND_CLEAR    1

#define VSF_GPIO_CFG_IMP_LV0(__IDX, __HAL_OP)                                   \
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t)                              \
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio, __IDX) = {                     \
        .reg = VSF_MCONNECT(VSF_GPIO_CFG_IMP_UPCASE_PREFIX, _GPIO_PORT, __IDX,  \
                            _REG),                                              \
        .pin_mask = VSF_MCONNECT(VSF_GPIO_CFG_IMP_UPCASE_PREFIX, _GPIO_PORT,    \
                                 __IDX, _MASK),                                 \
        .irqn = VSF_MCONNECT(VSF_GPIO_CFG_IMP_UPCASE_PREFIX, _GPIO_PORT,        \
                             __IDX, _IRQN),                                     \
        .idx = __IDX,                                                           \
        __HAL_OP};

#include "hal/driver/common/gpio/gpio_template.inc"

#endif /* VSF_HAL_USE_GPIO == ENABLED */
/* EOF */
