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

#define __VSF_HAL_USE_GPIO_EXTI_CLASS_IMPLEMENT
#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_GPIO == ENABLED

#include "hal/driver/driver.h"
#include "exti_gpio.h"

/*============================ MACROS ========================================*/
#ifndef VSF_EXTI_GPIO_CFG_PROTECT_LEVEL
#   define VSF_EXTI_GPIO_CFG_PROTECT_LEVEL          interrupt
#endif
#define __vsf_exti_gpio_protect                     vsf_protect(VSF_EXTI_GPIO_CFG_PROTECT_LEVEL)
#define __vsf_exti_gpio_unprotect                   vsf_unprotect(VSF_EXTI_GPIO_CFG_PROTECT_LEVEL)

#ifndef VSF_EXTI_GPIO_CFG_ISR_PROTECT_EN
#   define VSF_EXTI_GPIO_CFG_ISR_PROTECT_EN         ENABLED
#endif
#if VSF_EXTI_GPIO_CFG_ISR_PROTECT_EN == ENABLED
#   define __vsf_exti_gpio_isr_protect              __vsf_exti_gpio_protect
#   define __vsf_exti_gpio_isr_unprotect            __vsf_exti_gpio_unprotect
#else
#   define __vsf_exti_gpio_isr_protect()            ((vsf_protect_t)0)
#   define __vsf_exti_gpio_isr_unprotect(__orig)    ((void)(__orig))
#endif

#ifdef VSF_GPIO_EXTI_GPIO_EXTI_CFG_CALL_PREFIX
#   undef VSF_GPIO_EXTI_CFG_IMP_PREFIX
#   define VSF_GPIO_EXTI_CFG_IMP_PREFIX         VSF_GPIO_EXTI_CFG_CALL_PREFIX
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ PROTOTYPES ====================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ IMPLEMENTATION ================================*/

static int_fast8_t __vsf_gpio_irq_get_next_pin(vsf_gpio_pin_mask_t *pin_mask_ptr)
{
    VSF_HAL_ASSERT(pin_mask_ptr != NULL);
    vsf_gpio_pin_mask_t mask = *pin_mask_ptr;
    if (0 == mask) {
        return -1;
    }
    *pin_mask_ptr = (vsf_gpio_pin_mask_t)(mask & (mask - 1));
    int_fast8_t pin = 0;
    uint64_t m64 = (uint64_t)mask;
#if defined(__GNUC__) || defined(__clang__)
    uint32_t lo = (uint32_t)m64;
    if (0 != lo) {
        // vsf-qa: allow-extern-prototype-in-c (Clang AST synthesizes implicit FunctionDecl for compiler builtin __builtin_ctz)
        pin = (int_fast8_t)__builtin_ctz((unsigned int)lo);
    } else {
        pin = (int_fast8_t)(32 + __builtin_ctz((unsigned int)(m64 >> 32)));
    }
#else
    if (0 == (uint32_t)m64) {
        m64 >>= 32;
        pin += 32;
    }
    uint32_t m32 = (uint32_t)m64;
    if (0 == (m32 & 0xFFFFu)) { m32 >>= 16; pin += 16; }
    if (0 == (m32 & 0x00FFu)) { m32 >>= 8;  pin += 8;  }
    if (0 == (m32 & 0x000Fu)) { m32 >>= 4;  pin += 4;  }
    if (0 == (m32 & 0x0003u)) { m32 >>= 2;  pin += 2;  }
    if (0 == (m32 & 0x0001u)) {             pin += 1;  }
#endif
    return pin;
}

static void __gpio_irq_distributor_handler(void *target_ptr, vsf_gpio_t *gpio_ptr,
                                           vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    VSF_HAL_ASSERT(pin_mask != 0);

    vsf_gpio_irq_distributor_t *gpio_irq_distributor_ptr = (vsf_gpio_irq_distributor_t *)target_ptr;
    VSF_HAL_ASSERT(gpio_irq_distributor_ptr != NULL);
    VSF_HAL_ASSERT(gpio_irq_distributor_ptr->gpio != NULL);
    VSF_HAL_ASSERT(gpio_irq_distributor_ptr->exti_irq != NULL);

    vsf_gpio_pin_mask_t pending_pin_mask = pin_mask;
    while (pending_pin_mask != 0) {
        int_fast8_t pin = __vsf_gpio_irq_get_next_pin(&pending_pin_mask);
        if (pin < 0) {
            break;
        }
        vsf_protect_t orig = __vsf_exti_gpio_protect();
            vsf_gpio_exti_isr_handler_t *handler_fn = gpio_irq_distributor_ptr->exti_irq[pin].handler_fn;
            void *handler_target = gpio_irq_distributor_ptr->exti_irq[pin].target_ptr;
        __vsf_exti_gpio_unprotect(orig);
        if (handler_fn != NULL) {
            handler_fn(
                handler_target,
                (vsf_gpio_t *)gpio_irq_distributor_ptr->gpio,
                (vsf_gpio_pin_mask_t)1 << pin);
        }
    }
}

vsf_err_t vsf_gpio_irq_distributor_pin_config(vsf_gpio_irq_distributor_t *gpio_irq_distributor_ptr,
                                              vsf_gpio_pin_mask_t pin_mask,
                                              vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr)
{
    VSF_HAL_ASSERT(gpio_irq_distributor_ptr != NULL);
    VSF_HAL_ASSERT(gpio_irq_distributor_ptr->gpio != NULL);
    VSF_HAL_ASSERT(gpio_irq_distributor_ptr->exti_irq != NULL);
    VSF_HAL_ASSERT(pin_mask != 0);
    VSF_HAL_ASSERT(irq_cfg_ptr != NULL);

    vsf_protect_t orig = __vsf_exti_gpio_protect();
        if ((gpio_irq_distributor_ptr->prio != vsf_arch_prio_invalid)
         && (gpio_irq_distributor_ptr->prio != irq_cfg_ptr->prio)) {
            __vsf_exti_gpio_unprotect(orig);
            return VSF_ERR_INVALID_PARAMETER;
        }

        if (gpio_irq_distributor_ptr->prio == vsf_arch_prio_invalid) {
            vsf_gpio_exti_irq_cfg_t exti_irq_cfg = {
                .handler_fn = __gpio_irq_distributor_handler,
                .target_ptr = gpio_irq_distributor_ptr,
                .prio = irq_cfg_ptr->prio,
            };
            vsf_err_t err = vsf_gpio_exti_irq_config(gpio_irq_distributor_ptr->gpio, &exti_irq_cfg);
            if (err != VSF_ERR_NONE) {
                __vsf_exti_gpio_unprotect(orig);
                return err;
            }
            gpio_irq_distributor_ptr->prio = irq_cfg_ptr->prio;
        }

        vsf_gpio_pin_mask_t pending_pin_mask = pin_mask;
        while (pending_pin_mask != 0) {
            int_fast8_t pin = __vsf_gpio_irq_get_next_pin(&pending_pin_mask);
            if (pin < 0) {
                break;
            }
            gpio_irq_distributor_ptr->exti_irq[pin].handler_fn = irq_cfg_ptr->handler_fn;
            gpio_irq_distributor_ptr->exti_irq[pin].target_ptr = irq_cfg_ptr->target_ptr;
        }
    __vsf_exti_gpio_unprotect(orig);

    return VSF_ERR_NONE;
}

vsf_err_t vsf_exti_gpio_config_pin(vsf_exti_gpio_t *exti_gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                   vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_irq_distributor_pin_config(&exti_gpio_ptr->distributor, pin_mask, irq_cfg_ptr);
}

// GPIO API wrapper functions
vsf_gpio_capability_t vsf_exti_gpio_capability(vsf_exti_gpio_t *exti_gpio_ptr)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_capability(exti_gpio_ptr->distributor.gpio);
}

vsf_err_t vsf_exti_gpio_port_config_pins(vsf_exti_gpio_t *exti_gpio_ptr,
                                         vsf_gpio_pin_mask_t pin_mask,
                                         vsf_gpio_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_port_config_pins(exti_gpio_ptr->distributor.gpio, pin_mask, cfg_ptr);
}

vsf_err_t vsf_exti_gpio_get_pin_configuration(vsf_exti_gpio_t *exti_gpio_ptr,
                                              uint16_t pin_index,
                                              vsf_gpio_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_get_pin_configuration(exti_gpio_ptr->distributor.gpio, pin_index, cfg_ptr);
}

void vsf_exti_gpio_set_direction(vsf_exti_gpio_t *exti_gpio_ptr,
                                vsf_gpio_pin_mask_t pin_mask,
                                vsf_gpio_pin_mask_t direction_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_set_direction(exti_gpio_ptr->distributor.gpio, pin_mask, direction_mask);
}

vsf_gpio_pin_mask_t vsf_exti_gpio_get_direction(vsf_exti_gpio_t *exti_gpio_ptr,
                                               vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_get_direction(exti_gpio_ptr->distributor.gpio, pin_mask);
}

void vsf_exti_gpio_set_input(vsf_exti_gpio_t *exti_gpio_ptr,
                            vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_set_input(exti_gpio_ptr->distributor.gpio, pin_mask);
}

void vsf_exti_gpio_set_output(vsf_exti_gpio_t *exti_gpio_ptr,
                             vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_set_output(exti_gpio_ptr->distributor.gpio, pin_mask);
}

void vsf_exti_gpio_switch_direction(vsf_exti_gpio_t *exti_gpio_ptr,
                                   vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_switch_direction(exti_gpio_ptr->distributor.gpio, pin_mask);
}

vsf_gpio_pin_mask_t vsf_exti_gpio_read(vsf_exti_gpio_t *exti_gpio_ptr)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_read(exti_gpio_ptr->distributor.gpio);
}

vsf_gpio_pin_mask_t vsf_exti_gpio_read_output_register(vsf_exti_gpio_t *exti_gpio_ptr)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_read_output_register(exti_gpio_ptr->distributor.gpio);
}

void vsf_exti_gpio_write(vsf_exti_gpio_t *exti_gpio_ptr,
                        vsf_gpio_pin_mask_t pin_mask,
                        vsf_gpio_pin_mask_t value)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_write(exti_gpio_ptr->distributor.gpio, pin_mask, value);
}

void vsf_exti_gpio_set(vsf_exti_gpio_t *exti_gpio_ptr,
                      vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_set(exti_gpio_ptr->distributor.gpio, pin_mask);
}

void vsf_exti_gpio_clear(vsf_exti_gpio_t *exti_gpio_ptr,
                        vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_clear(exti_gpio_ptr->distributor.gpio, pin_mask);
}

void vsf_exti_gpio_toggle(vsf_exti_gpio_t *exti_gpio_ptr,
                         vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_toggle(exti_gpio_ptr->distributor.gpio, pin_mask);
}

void vsf_exti_gpio_output_and_set(vsf_exti_gpio_t *exti_gpio_ptr,
                                 vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_output_and_set(exti_gpio_ptr->distributor.gpio, pin_mask);
}

void vsf_exti_gpio_output_and_clear(vsf_exti_gpio_t *exti_gpio_ptr,
                                   vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_output_and_clear(exti_gpio_ptr->distributor.gpio, pin_mask);
}

vsf_err_t vsf_exti_gpio_exti_irq_config(vsf_exti_gpio_t *exti_gpio_ptr,
                                        vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_exti_irq_config(exti_gpio_ptr->distributor.gpio, irq_cfg_ptr);
}

vsf_err_t vsf_exti_gpio_exti_irq_enable(vsf_exti_gpio_t *exti_gpio_ptr,
                                        vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_exti_irq_enable(exti_gpio_ptr->distributor.gpio, pin_mask);
}

vsf_err_t vsf_exti_gpio_exti_irq_disable(vsf_exti_gpio_t *exti_gpio_ptr,
                                         vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_exti_irq_disable(exti_gpio_ptr->distributor.gpio, pin_mask);
}

vsf_err_t vsf_exti_gpio_config_mode(vsf_exti_gpio_t *exti_gpio_ptr,
                                    vsf_gpio_pin_mask_t pin_mask,
                                    vsf_gpio_mode_t mode)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    vsf_gpio_t *gpio_ptr = exti_gpio_ptr->distributor.gpio;
    vsf_gpio_mode_t new_exti_mode = mode & VSF_GPIO_EXTI_MODE_MASK;

    vsf_gpio_pin_mask_t pending_pin_mask = pin_mask;
    while (pending_pin_mask != 0) {
        int_fast8_t pin = __vsf_gpio_irq_get_next_pin(&pending_pin_mask);
        if (pin < 0) {
            break;
        }
        vsf_gpio_cfg_t cfg;
        vsf_protect_t orig = __vsf_exti_gpio_protect();
            vsf_err_t err = vsf_gpio_get_pin_configuration(gpio_ptr, (uint16_t)pin, &cfg);
            if (err == VSF_ERR_NONE) {
                cfg.mode = (cfg.mode & ~(vsf_gpio_mode_t)VSF_GPIO_EXTI_MODE_MASK) | new_exti_mode;
                err = vsf_gpio_port_config_pins(gpio_ptr, (vsf_gpio_pin_mask_t)1 << pin, &cfg);
            }
        __vsf_exti_gpio_unprotect(orig);
        if (err != VSF_ERR_NONE) {
            return err;
        }
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_exti_gpio_ctrl(vsf_exti_gpio_t *exti_gpio_ptr,
                             vsf_gpio_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(exti_gpio_ptr != NULL);
    VSF_HAL_ASSERT(exti_gpio_ptr->distributor.gpio != NULL);

    return vsf_gpio_ctrl(exti_gpio_ptr->distributor.gpio, ctrl, param);
}


/*============================ GLOBAL VARIABLES ==============================*/

#define VSF_GPIO_CFG_REIMPLEMENT_API_CAPABILITY             ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_EXTI_IRQ_CONFIG        ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_SWITCH_DIRECTION       ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_SET                    ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_CLEAR                  ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_OUTPUT_AND_SET         ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_OUTPUT_AND_CLEAR       ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_GET_PIN_CONFIGURATION  ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_READ_OUTPUT_REGISTER   ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_SET_INPUT              ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_SET_OUTPUT             ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_PORTS_CONFIG_PINS      ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_PORTS_CONFIG_PIN       ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_CTRL                   ENABLED
#define VSF_GPIO_CFG_IMP_PREFIX                             vsf_exti
#define VSF_GPIO_CFG_IMP_UPCASE_PREFIX                      VSF_EXTI
#define VSF_GPIO_CFG_IMP_EXTERN_OP                          ENABLED
#include "hal/driver/common/gpio/gpio_template.inc"

/*============================ LOCAL VARIABLES ===============================*/

#endif      // VSF_HAL_USE_GPIO
