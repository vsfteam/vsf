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

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#define __VSF_SIM_GPIO_CLASS_IMPLEMENT
#include "./vsf_sim_gpio.h"

#if VSF_HAL_USE_GPIO == ENABLED

#include <string.h>

/*============================ MACROS ========================================*/

#if VSF_GPIO_CFG_MULTI_CLASS == ENABLED
#undef __VSF_HAL_TEMPLATE_API
#define __VSF_HAL_TEMPLATE_API VSF_HAL_TEMPLATE_API_OP
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static uint32_t __vsf_sim_gpio_recompute_level(vsf_sim_bus_gpio_wire_t *wire);
static void __vsf_sim_gpio_sample_and_deliver(vsf_sim_gpio_t *gpio_ptr, uint32_t level);
static vsf_gpio_capability_t __vsf_sim_gpio_capability(vsf_sim_gpio_t *gpio_ptr);
static vsf_err_t __vsf_sim_gpio_port_config_pins(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                                 vsf_gpio_cfg_t *cfg_ptr);
static vsf_err_t __vsf_sim_gpio_get_pin_configuration(vsf_sim_gpio_t *gpio_ptr, uint16_t pin_index,
                                                      vsf_gpio_cfg_t *cfg_ptr);
static void __vsf_sim_gpio_set_direction(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                         vsf_gpio_pin_mask_t direction_mask);
static vsf_gpio_pin_mask_t __vsf_sim_gpio_get_direction(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static void __vsf_sim_gpio_set_input(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static void __vsf_sim_gpio_set_output(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static void __vsf_sim_gpio_switch_direction(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static vsf_gpio_pin_mask_t __vsf_sim_gpio_read(vsf_sim_gpio_t *gpio_ptr);
static vsf_gpio_pin_mask_t __vsf_sim_gpio_read_output_register(vsf_sim_gpio_t *gpio_ptr);
static void __vsf_sim_gpio_write(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value);
static void __vsf_sim_gpio_set(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static void __vsf_sim_gpio_clear(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static void __vsf_sim_gpio_toggle(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static void __vsf_sim_gpio_output_and_set(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static void __vsf_sim_gpio_output_and_clear(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static vsf_err_t __vsf_sim_gpio_exti_irq_config(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr);
static vsf_err_t __vsf_sim_gpio_exti_irq_get_configuration(vsf_sim_gpio_t *gpio_ptr,
                                                           vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr);
static vsf_err_t __vsf_sim_gpio_exti_irq_enable(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static vsf_err_t __vsf_sim_gpio_exti_irq_disable(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
static vsf_gpio_pin_mask_t __vsf_sim_gpio_exti_irq_clear(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
/* NULL-OK(param) param 按具体控制命令语义可为 NULL。 */
static vsf_err_t __vsf_sim_gpio_ctrl(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_ctrl_t ctrl, void *param);

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_GPIO_CFG_MULTI_CLASS == ENABLED
static const vsf_gpio_op_t __vsf_sim_gpio_op = { VSF_GPIO_APIS(__vsf_sim_gpio) };
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static uint32_t __vsf_sim_gpio_recompute_level(vsf_sim_bus_gpio_wire_t *wire)
{
    uint32_t resolved = 0u;
    for (uint32_t pin = 0u; pin < VSF_SIM_GPIO_PIN_COUNT; pin++) {
        uint32_t bit = 1u << pin;
        if ((wire->ext_drive_mask & bit) != 0u) {
            if ((wire->ext_drive_val & bit) != 0u) {
                resolved |= bit;
            }
            continue;
        }
        bool pp_low = false;
        bool pp_high = false;
        bool od_low = false;
        bool has_pu = false;
        bool has_pd = false;
        for (uint32_t s = 0u; s < 2u; s++) {
            const vsf_sim_bus_gpio_side_t *sd = &wire->side[s];
            bool is_out = (sd->out_dir & bit) != 0u;
            bool is_od = (sd->open_drain & bit) != 0u;
            bool val = (sd->out_val & bit) != 0u;
            if (is_out) {
                if (is_od) {
                    if (!val) {
                        od_low = true;
                    }
                } else {
                    if (val) {
                        pp_high = true;
                    } else {
                        pp_low = true;
                    }
                }
            }
            if ((sd->pull_up & bit) != 0u) {
                has_pu = true;
            }
            if ((sd->pull_down & bit) != 0u) {
                has_pd = true;
            }
        }
        if (od_low || pp_low) {
            continue;
        }
        if (pp_high) {
            resolved |= bit;
            continue;
        }
        if (has_pu && !has_pd) {
            resolved |= bit;
        }
    }
    wire->resolved_level = resolved;
    return resolved;
}

static void __vsf_sim_gpio_sample_and_deliver(vsf_sim_gpio_t *gpio_ptr, uint32_t level)
{
    uint32_t prev = gpio_ptr->has_sampled ? (uint32_t)gpio_ptr->last_sampled_level : level;
    uint32_t triggered = 0u;
    for (uint32_t pin = 0u; pin < VSF_SIM_GPIO_PIN_COUNT; pin++) {
        uint32_t bit = 1u << pin;
        uint32_t exti_mode = gpio_ptr->pin_cfg[pin].mode & VSF_GPIO_EXTI_MODE_MASK;
        if ((exti_mode == VSF_GPIO_EXTI_MODE_NONE) || ((gpio_ptr->exti_enable_mask & bit) == 0u)) {
            continue;
        }
        bool prev_high = (prev & bit) != 0u;
        bool now_high = (level & bit) != 0u;
        bool match = false;
        switch (exti_mode) {
        case VSF_GPIO_EXTI_MODE_LOW_LEVEL:
            match = !now_high;
            break;
        case VSF_GPIO_EXTI_MODE_HIGH_LEVEL:
            match = now_high;
            break;
        case VSF_GPIO_EXTI_MODE_RISING:
            match = gpio_ptr->has_sampled && !prev_high && now_high;
            break;
        case VSF_GPIO_EXTI_MODE_FALLING:
            match = gpio_ptr->has_sampled && prev_high && !now_high;
            break;
        case VSF_GPIO_EXTI_MODE_RISING_FALLING:
            match = gpio_ptr->has_sampled && (prev_high != now_high);
            break;
        default:
            break;
        }
        if (match) {
            triggered |= bit;
        }
    }
    gpio_ptr->last_sampled_level = (vsf_gpio_pin_mask_t)level;
    gpio_ptr->has_sampled = true;
    if (triggered != 0u) {
        gpio_ptr->exti_pending_mask |= (vsf_gpio_pin_mask_t)triggered;
        vsf_gpio_pin_mask_t fire_mask = gpio_ptr->exti_pending_mask & gpio_ptr->exti_enable_mask;
        if ((fire_mask != 0u) && (gpio_ptr->exti_irq_cfg.handler_fn != NULL)) {
            gpio_ptr->stats.exti_irq_count++;
            gpio_ptr->exti_pending_mask &= ~fire_mask;
            gpio_ptr->exti_irq_cfg.handler_fn(gpio_ptr->exti_irq_cfg.target_ptr, &gpio_ptr->vsf_gpio, fire_mask);
        }
    }
}

vsf_err_t vsf_sim_gpio_bind(vsf_sim_gpio_t *gpio_ptr, vsf_sim_bus_ipc_t *bus)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    VSF_HAL_ASSERT(bus != NULL);
    if (bus->shm == NULL) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    memset(gpio_ptr, 0, sizeof(*gpio_ptr));
#if VSF_GPIO_CFG_MULTI_CLASS == ENABLED
    gpio_ptr->vsf_gpio.op = &__vsf_sim_gpio_op;
#endif
    gpio_ptr->bus = bus;
    gpio_ptr->bound = true;
    for (uint32_t i = 0u; i < VSF_SIM_GPIO_PIN_COUNT; i++) {
        gpio_ptr->pin_cfg[i].mode = VSF_GPIO_INPUT;
    }
    if (vsf_sim_bus_ipc_lock(bus) == VSF_ERR_NONE) {
        gpio_ptr->last_sampled_level = (vsf_gpio_pin_mask_t)bus->shm->gpio.resolved_level;
        gpio_ptr->has_sampled = true;
        vsf_sim_bus_ipc_unlock(bus);
    }
    return VSF_ERR_NONE;
}

void vsf_sim_gpio_poll(vsf_sim_gpio_t *gpio_ptr)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound || (gpio_ptr->bus == NULL)) {
        return;
    }
    uint32_t level = 0u;
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    level = __vsf_sim_gpio_recompute_level(&gpio_ptr->bus->shm->gpio);
    vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    __vsf_sim_gpio_sample_and_deliver(gpio_ptr, level);
}

void vsf_sim_gpio_inject_external(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                  vsf_gpio_pin_mask_t level_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound || (gpio_ptr->bus == NULL)) {
        return;
    }
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    vsf_sim_bus_gpio_wire_t *wire = &gpio_ptr->bus->shm->gpio;
    uint32_t mask32 = (uint32_t)pin_mask;
    uint32_t val32 = (uint32_t)level_mask;
    wire->ext_drive_mask |= mask32;
    wire->ext_drive_val = (wire->ext_drive_val & ~mask32) | (val32 & mask32);
    uint32_t level = __vsf_sim_gpio_recompute_level(wire);
    vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(gpio_ptr->bus);
    __vsf_sim_gpio_sample_and_deliver(gpio_ptr, level);
}

void vsf_sim_gpio_release_external(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound || (gpio_ptr->bus == NULL)) {
        return;
    }
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    vsf_sim_bus_gpio_wire_t *wire = &gpio_ptr->bus->shm->gpio;
    wire->ext_drive_mask &= ~(uint32_t)pin_mask;
    (void)__vsf_sim_gpio_recompute_level(wire);
    vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(gpio_ptr->bus);
}

void vsf_sim_gpio_stats_get(const vsf_sim_gpio_t *gpio_ptr, vsf_sim_gpio_stats_t *stats_out)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    VSF_HAL_ASSERT(stats_out != NULL);
    *stats_out = gpio_ptr->stats;
}

static vsf_gpio_capability_t __vsf_sim_gpio_capability(vsf_sim_gpio_t *gpio_ptr)
{
    VSF_UNUSED_PARAM(gpio_ptr);
    vsf_gpio_capability_t cap = {
        .is_async = 0u,
        .support_output_and_set = 1u,
        .support_output_and_clear = 1u,
        .can_read_in_gpio_output_mode = 1u,
        .can_read_in_alternate_mode = 1u,
        .support_interrupt = 1u,
        .pin_count = VSF_SIM_GPIO_PIN_COUNT,
        .pin_mask = 0xFFFFFFFFu,
    };
    return cap;
}

static vsf_err_t __vsf_sim_gpio_port_config_pins(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                                 vsf_gpio_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (!gpio_ptr->bound) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) != VSF_ERR_NONE) {
        return VSF_ERR_FAIL;
    }
    vsf_sim_bus_gpio_wire_t *wire = &gpio_ptr->bus->shm->gpio;
    vsf_sim_bus_gpio_side_t *sd = &wire->side[gpio_ptr->bus->side];
    uint32_t mask32 = (uint32_t)pin_mask;
    uint32_t io_mode = cfg_ptr->mode & VSF_GPIO_MODE_MASK;
    uint32_t pull_mode = cfg_ptr->mode & VSF_GPIO_PULL_UP_DOWN_MASK;

    for (uint32_t pin = 0u; pin < VSF_SIM_GPIO_PIN_COUNT; pin++) {
        if ((mask32 & (1u << pin)) != 0u) {
            gpio_ptr->pin_cfg[pin] = *cfg_ptr;
        }
    }

    if (io_mode == VSF_GPIO_OUTPUT_PUSH_PULL) {
        sd->out_dir |= mask32;
        sd->open_drain &= ~mask32;
    } else if (io_mode == VSF_GPIO_OUTPUT_OPEN_DRAIN) {
        sd->out_dir |= mask32;
        sd->open_drain |= mask32;
    } else {
        sd->out_dir &= ~mask32;
        sd->open_drain &= ~mask32;
    }

    if (pull_mode == VSF_GPIO_PULL_UP) {
        sd->pull_up |= mask32;
        sd->pull_down &= ~mask32;
    } else if (pull_mode == VSF_GPIO_PULL_DOWN) {
        sd->pull_up &= ~mask32;
        sd->pull_down |= mask32;
    } else {
        sd->pull_up &= ~mask32;
        sd->pull_down &= ~mask32;
    }

    (void)__vsf_sim_gpio_recompute_level(wire);
    vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(gpio_ptr->bus);
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_gpio_get_pin_configuration(vsf_sim_gpio_t *gpio_ptr, uint16_t pin_index,
                                                      vsf_gpio_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (pin_index >= VSF_SIM_GPIO_PIN_COUNT) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    *cfg_ptr = gpio_ptr->pin_cfg[pin_index];
    return VSF_ERR_NONE;
}

static void __vsf_sim_gpio_set_direction(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                         vsf_gpio_pin_mask_t direction_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound) {
        return;
    }
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    vsf_sim_bus_gpio_wire_t *wire = &gpio_ptr->bus->shm->gpio;
    vsf_sim_bus_gpio_side_t *sd = &wire->side[gpio_ptr->bus->side];
    uint32_t mask32 = (uint32_t)pin_mask;
    uint32_t dir32 = (uint32_t)direction_mask;
    sd->out_dir = (sd->out_dir & ~mask32) | (dir32 & mask32);
    for (uint32_t pin = 0u; pin < VSF_SIM_GPIO_PIN_COUNT; pin++) {
        uint32_t bit = 1u << pin;
        if ((mask32 & bit) != 0u) {
            uint32_t rest = gpio_ptr->pin_cfg[pin].mode & ~(uint32_t)VSF_GPIO_MODE_MASK;
            uint32_t io_mode = ((dir32 & bit) != 0u) ? (((sd->open_drain & bit) != 0u) ? VSF_GPIO_OUTPUT_OPEN_DRAIN
                                                                                       : VSF_GPIO_OUTPUT_PUSH_PULL)
                                                     : VSF_GPIO_INPUT;
            gpio_ptr->pin_cfg[pin].mode = (vsf_gpio_mode_t)(rest | io_mode);
        }
    }
    (void)__vsf_sim_gpio_recompute_level(wire);
    vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(gpio_ptr->bus);
}

static vsf_gpio_pin_mask_t __vsf_sim_gpio_get_direction(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound) {
        return 0u;
    }
    vsf_gpio_pin_mask_t dir = 0u;
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) == VSF_ERR_NONE) {
        dir = (vsf_gpio_pin_mask_t)(gpio_ptr->bus->shm->gpio.side[gpio_ptr->bus->side].out_dir & (uint32_t)pin_mask);
        vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    }
    return dir;
}

static void __vsf_sim_gpio_set_input(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    __vsf_sim_gpio_set_direction(gpio_ptr, pin_mask, 0u);
}

static void __vsf_sim_gpio_set_output(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    __vsf_sim_gpio_set_direction(gpio_ptr, pin_mask, pin_mask);
}

static void __vsf_sim_gpio_switch_direction(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    vsf_gpio_pin_mask_t cur = __vsf_sim_gpio_get_direction(gpio_ptr, pin_mask);
    __vsf_sim_gpio_set_direction(gpio_ptr, pin_mask, (~cur) & pin_mask);
}

static vsf_gpio_pin_mask_t __vsf_sim_gpio_read(vsf_sim_gpio_t *gpio_ptr)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound) {
        return 0u;
    }
    vsf_gpio_pin_mask_t level = 0u;
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) == VSF_ERR_NONE) {
        level = (vsf_gpio_pin_mask_t)__vsf_sim_gpio_recompute_level(&gpio_ptr->bus->shm->gpio);
        vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    }
    return level;
}

static vsf_gpio_pin_mask_t __vsf_sim_gpio_read_output_register(vsf_sim_gpio_t *gpio_ptr)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound) {
        return 0u;
    }
    vsf_gpio_pin_mask_t out = 0u;
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) == VSF_ERR_NONE) {
        out = (vsf_gpio_pin_mask_t)gpio_ptr->bus->shm->gpio.side[gpio_ptr->bus->side].out_val;
        vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    }
    return out;
}

static void __vsf_sim_gpio_write(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound) {
        return;
    }
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    vsf_sim_bus_gpio_wire_t *wire = &gpio_ptr->bus->shm->gpio;
    vsf_sim_bus_gpio_side_t *sd = &wire->side[gpio_ptr->bus->side];
    uint32_t mask32 = (uint32_t)pin_mask;
    uint32_t val32 = (uint32_t)value;
    sd->out_val = (sd->out_val & ~mask32) | (val32 & mask32);
    gpio_ptr->stats.write_count++;
    (void)__vsf_sim_gpio_recompute_level(wire);
    vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(gpio_ptr->bus);
}

static void __vsf_sim_gpio_set(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    __vsf_sim_gpio_write(gpio_ptr, pin_mask, pin_mask);
}

static void __vsf_sim_gpio_clear(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    __vsf_sim_gpio_write(gpio_ptr, pin_mask, 0u);
}

static void __vsf_sim_gpio_toggle(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    vsf_gpio_pin_mask_t cur = __vsf_sim_gpio_read_output_register(gpio_ptr);
    __vsf_sim_gpio_write(gpio_ptr, pin_mask, (~cur) & pin_mask);
}

static void __vsf_sim_gpio_output_and_write(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, bool set)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    if (!gpio_ptr->bound) {
        return;
    }
    if (vsf_sim_bus_ipc_lock(gpio_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    vsf_sim_bus_gpio_wire_t *wire = &gpio_ptr->bus->shm->gpio;
    vsf_sim_bus_gpio_side_t *sd = &wire->side[gpio_ptr->bus->side];
    uint32_t mask32 = (uint32_t)pin_mask;
    if (set) {
        sd->out_val |= mask32;
    } else {
        sd->out_val &= ~mask32;
    }
    sd->out_dir |= mask32;
    gpio_ptr->stats.write_count++;
    (void)__vsf_sim_gpio_recompute_level(wire);
    vsf_sim_bus_ipc_unlock(gpio_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(gpio_ptr->bus);
}

static void __vsf_sim_gpio_output_and_set(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    __vsf_sim_gpio_output_and_write(gpio_ptr, pin_mask, true);
}

static void __vsf_sim_gpio_output_and_clear(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    __vsf_sim_gpio_output_and_write(gpio_ptr, pin_mask, false);
}

static vsf_err_t __vsf_sim_gpio_exti_irq_config(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    VSF_HAL_ASSERT(irq_cfg_ptr != NULL);
    gpio_ptr->exti_irq_cfg = *irq_cfg_ptr;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_gpio_exti_irq_get_configuration(vsf_sim_gpio_t *gpio_ptr,
                                                           vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    VSF_HAL_ASSERT(irq_cfg_ptr != NULL);
    *irq_cfg_ptr = gpio_ptr->exti_irq_cfg;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_gpio_exti_irq_enable(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    gpio_ptr->exti_enable_mask |= pin_mask;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_gpio_exti_irq_disable(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    gpio_ptr->exti_enable_mask &= ~pin_mask;
    return VSF_ERR_NONE;
}

static vsf_gpio_pin_mask_t __vsf_sim_gpio_exti_irq_clear(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    VSF_HAL_ASSERT(gpio_ptr != NULL);
    vsf_gpio_pin_mask_t prev = gpio_ptr->exti_pending_mask & pin_mask;
    gpio_ptr->exti_pending_mask &= ~pin_mask;
    return prev;
}

static vsf_err_t __vsf_sim_gpio_ctrl(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_ctrl_t ctrl, void *param)
{
    VSF_UNUSED_PARAM(gpio_ptr);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

#endif

#endif
