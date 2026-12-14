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
#include "hal/driver/vendor_driver.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_GPIO_CFG_MULTI_CLASS
#   define VSF_HW_GPIO_CFG_MULTI_CLASS          VSF_GPIO_CFG_MULTI_CLASS
#endif

#define VSF_GPIO_CFG_IMP_PREFIX                 vsf_hw
#define VSF_GPIO_CFG_IMP_UPCASE_PREFIX          VSF_HW

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) {
#if VSF_HW_GPIO_CFG_MULTI_CLASS == ENABLED
    vsf_gpio_t                  vsf_gpio;
#endif
    gpio_type                   *reg;
    vsf_gpio_pin_mask_t         pin_mask;
    uint8_t                     idx;
} VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_gpio_mode_t VSF_MCONNECT(__, VSF_GPIO_CFG_IMP_PREFIX, _afmodes)[] = {
    [__VSF_HW_AF_MODE_OUTPUT_PP]    = VSF_GPIO_AF_OUTPUT_PUSH_PULL,
    [__VSF_HW_AF_MODE_OUTPUT_PP_PU] = VSF_GPIO_AF_OUTPUT_PUSH_PULL | VSF_GPIO_PULL_UP,
    [__VSF_HW_AF_MODE_OUTPUT_PP_PD] = VSF_GPIO_AF_OUTPUT_PUSH_PULL | VSF_GPIO_PULL_DOWN,
    [__VSF_HW_AF_MODE_OUTPUT_OD]    = VSF_GPIO_AF_OUTPUT_OPEN_DRAIN,
    [__VSF_HW_AF_MODE_OUTPUT_OD_PU] = VSF_GPIO_AF_OUTPUT_OPEN_DRAIN | VSF_GPIO_PULL_UP,
    [__VSF_HW_AF_MODE_OUTPUT_OD_PD] = VSF_GPIO_AF_OUTPUT_OPEN_DRAIN | VSF_GPIO_PULL_DOWN,
    [__VSF_HW_AF_MODE_INPUT]        = VSF_GPIO_AF_INPUT,
    [__VSF_HW_AF_MODE_INPUT_PU]     = VSF_GPIO_AF_INPUT | VSF_GPIO_PULL_UP,
    [__VSF_HW_AF_MODE_INPUT_PD]     = VSF_GPIO_AF_INPUT | VSF_GPIO_PULL_DOWN,
};

/*============================ IMPLEMENTATION ================================*/

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_port_config_pins)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));

    vsf_hw_peripheral_enable(VSF_HW_CLKRST_REGION(0x0C, gpio_ptr->idx, 1));

    gpio_type *reg = gpio_ptr->reg;
    uint32_t mode = cfg_ptr->mode;

    if (!(mode & __VSF_GPIO_AF) && (cfg_ptr->alternate_function != 0)) {
        uint32_t af_mode = cfg_ptr->alternate_function >> VSF_HW_GPIO_AF_VALUE_BITS;
        if (af_mode < dimof(VSF_MCONNECT(__, VSF_GPIO_CFG_IMP_PREFIX, _afmodes))) {
            mode |= VSF_MCONNECT(__, VSF_GPIO_CFG_IMP_PREFIX, _afmodes)[af_mode];
        }
    }

    uint32_t cfgr = (mode >> 0) & 3;
    uint32_t omode = (mode >> 2) & 1;
    uint32_t pull = (mode >> 3) & 3;
    uint32_t odrvr = (mode >> 5) & 3;
    uint32_t hdrv = (mode >> 7) & 1;
    uint32_t exti = (mode >> 8) & 1;
    uint8_t af_value = cfg_ptr->alternate_function & ((1u << VSF_HW_GPIO_AF_VALUE_BITS) - 1u);
    uint32_t current_pin_mask, offset_len2, offset_len4;

    if (exti) {
        vsf_hw_peripheral_enable(VSF_HW_EN_SCFG);
    }

    for (int pin = 0; pin < VSF_HW_GPIO_PIN_COUNT; pin++) {
        current_pin_mask = 1u << pin;
        if (pin_mask & current_pin_mask) {
            offset_len2 = pin << 1;

            if (__VSF_GPIO_AF == cfgr) {
                if (pin < 8) {
                    offset_len4 = pin << 2;
                    vsf_atom32_op(&reg->muxl, (_ & ~(15u << offset_len4)) | ((uint32_t)af_value << offset_len4));
                } else {
                    offset_len4 = (pin - 8) << 2;
                    vsf_atom32_op(&reg->muxh, (_ & ~(15u << offset_len4)) | ((uint32_t)af_value << offset_len4));
                }
            } else if (exti) {
                uint32_t offset = ((pin & 3) << 2);
                vsf_atom32_op(&((&SCFG->exintc1)[pin >> 2]),
                    (_ & ~(0xFu << offset)) | ((uint32_t)gpio_ptr->idx << offset)
                );
            }
            vsf_atom32_op(&reg->pull, (_ & ~(3u << offset_len2)) | (pull << offset_len2));
            vsf_atom32_op(&reg->cfgr, (_ & ~(3u << offset_len2)) | (cfgr << offset_len2));
            vsf_atom32_op(&reg->omode, (_ & ~(1u << pin)) | (omode << pin));
            vsf_atom32_op(&reg->odrvr, (_ & ~(3u << offset_len2)) | (odrvr << offset_len2));
            vsf_atom32_op(&reg->hdrv, (_ & ~(1u << pin)) | (hdrv << pin));
        }
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_set_direction)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_pin_mask_t direction_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));

    vsf_hw_peripheral_enable(VSF_HW_CLKRST_REGION(0x0C, gpio_ptr->idx, 1));

    gpio_type *reg = gpio_ptr->reg;
    uint32_t offset_len2, cfgr, current_pin_mask;

    for (int i = 0; i < VSF_HW_GPIO_PIN_COUNT; i++) {
        current_pin_mask = 1u << i;
        if (pin_mask & current_pin_mask) {
            cfgr = (direction_mask >> i) & 1u;
            offset_len2 = i << 1;

            vsf_atom32_op(&reg->cfgr, (_ & ~(3u << offset_len2)) | (cfgr << offset_len2));
        }
    }
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_get_direction)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));

    uint32_t cfgr = gpio_ptr->reg->cfgr, current_pin_mask;
    vsf_gpio_pin_mask_t direction = 0;

    for (int i = 0; i < VSF_HW_GPIO_PIN_COUNT; i++, cfgr >>= 2) {
        current_pin_mask = 1u << i;
        if (pin_mask & current_pin_mask) {
            if ((cfgr & 3u) == 1u) {
                direction |= current_pin_mask;
            }
        }
    }
    return direction;
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_read)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    return (vsf_gpio_pin_mask_t)gpio_ptr->reg->idt;
}

vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_read_output_register)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    return (vsf_gpio_pin_mask_t)gpio_ptr->reg->odt;
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_write)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask,
    vsf_gpio_pin_mask_t value
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));
    gpio_ptr->reg->scr = ((uint32_t)(value & pin_mask)) | ((uint32_t)(~value & pin_mask) << 16);
}

void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_toggle)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
    VSF_HAL_ASSERT(!(pin_mask & ~gpio_ptr->pin_mask));

    vsf_protect_t orig = vsf_protect_int();
        uint32_t odt = gpio_ptr->reg->odt & pin_mask;
        gpio_ptr->reg->scr = ((~odt) & pin_mask) | (odt << 16);
    vsf_unprotect_int(orig);
}

vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_exti_irq_enable)(
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) *gpio_ptr,
    vsf_gpio_pin_mask_t pin_mask
) {
    VSF_HAL_ASSERT(NULL != gpio_ptr);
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

#define VSF_GPIO_CFG_REIMPLEMENT_API_READ_OUTPUT_REGISTER   ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_CAPABILITY             ENABLED
#define VSF_GPIO_CFG_CAPABILITY_SUPPORT_OUTPUT_AND_SET      ENABLED
#define VSF_GPIO_CFG_CAPABILITY_SUPPORT_OUTPUT_AND_CLEAR    ENABLED
#   define VSF_GPIO_CFG_CHANGE_DIR_FIRST                    DISABLED

#define VSF_GPIO_CFG_IMP_LV0(__IDX, __HAL_OP)                                   \
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t)                              \
    VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio, __IDX) = {                     \
        .reg = VSF_MCONNECT(VSF_GPIO_CFG_IMP_UPCASE_PREFIX, _GPIO_PORT, __IDX,  \
                            _REG),                                              \
        .pin_mask = VSF_MCONNECT(VSF_GPIO_CFG_IMP_UPCASE_PREFIX, _GPIO_PORT,    \
                                 __IDX, _MASK),                                 \
        .idx = __IDX,                                                           \
        __HAL_OP};

#include "hal/driver/common/gpio/gpio_template.inc"

#endif      // VSF_HAL_USE_GPIO
