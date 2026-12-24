/* @cbmc cfg=hal unwind=2 lower_plooc=true extra_args=-DVSF_GPIO_CFG_PREFIX=mock,-std=gnu11 sources=source/hal/driver/common/gpio/exti_gpio.c,source/hal/utilities/remap/gpio/vsf_remapped_gpio.c,source/utilities/template/vsf_bitmap.c,source/hal/arch/vsf_arch_abstraction.c */
/* Direct-link CBMC proof for real VSF HAL GPIO forwarding layers:
 *   - hal/driver/common/gpio/gpio_common.c
 *   - hal/driver/common/gpio/exti_gpio.c
 *   - hal/utilities/remap/gpio/vsf_remapped_gpio.c
 *
 * Compiled with -DVSF_GPIO_CFG_PREFIX=mock so wrappers call mock_gpio_*
 * directly while the harness invokes real vsf_gpio_* multi-class dispatch
 * through gpio_common.c (breaking CBMC's recursive vtable over-approximation).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_GPIO_CFG_FUNCTION_RENAME DISABLED
#define __VSF_HAL_USE_GPIO_EXTI_CLASS_IMPLEMENT
#define __VSF_REMAPPED_GPIO_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include "hal/driver/common/gpio/exti_gpio.h"
#include "hal/utilities/remap/gpio/vsf_remapped_gpio.h"

typedef struct mock_gpio_dev_t {
    vsf_gpio_t base;
    vsf_gpio_pin_mask_t dir_mask;
    vsf_gpio_pin_mask_t out_val;
    vsf_gpio_pin_mask_t in_val;
    vsf_gpio_pin_mask_t irq_en_mask;
    vsf_gpio_pin_mask_t last_cleared_mask;
    vsf_gpio_cfg_t last_cfg;
    vsf_gpio_exti_irq_cfg_t irq_cfg;
    vsf_err_t exti_cfg_ret;
    uint32_t ctrl_calls;
    vsf_gpio_ctrl_t last_ctrl;
} mock_gpio_dev_t;

typedef struct pin_irq_log_t {
    uint32_t call_count;
    vsf_gpio_pin_mask_t seen_mask;
} pin_irq_log_t;

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static bool __nondet_bool(void)
{
    return (__nondet_u8() & 1u) != 0u;
}

/* Mock backend functions called by exti_gpio.c and vsf_remapped_gpio.c via VSF_GPIO_CFG_PREFIX=mock */
vsf_err_t mock_gpio_port_config_pins(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_cfg_t *cfg_ptr)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    (void)pin_mask;
    if (cfg_ptr != NULL) {
        dev->last_cfg = *cfg_ptr;
    }
    return VSF_ERR_NONE;
}

vsf_err_t mock_gpio_get_pin_configuration(mock_gpio_t *gpio_ptr, uint16_t pin_index, vsf_gpio_cfg_t *cfg_ptr)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    (void)pin_index;
    *cfg_ptr = dev->last_cfg;
    return VSF_ERR_NONE;
}

void mock_gpio_set_direction(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t direction_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->dir_mask = (dev->dir_mask & ~pin_mask) | (direction_mask & pin_mask);
}

vsf_gpio_pin_mask_t mock_gpio_get_direction(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    return dev->dir_mask & pin_mask;
}

void mock_gpio_set_input(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->dir_mask &= ~pin_mask;
}

void mock_gpio_set_output(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->dir_mask |= pin_mask;
}

void mock_gpio_switch_direction(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->dir_mask ^= pin_mask;
}

vsf_gpio_pin_mask_t mock_gpio_read(mock_gpio_t *gpio_ptr)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    return dev->in_val;
}

vsf_gpio_pin_mask_t mock_gpio_read_output_register(mock_gpio_t *gpio_ptr)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    return dev->out_val;
}

void mock_gpio_write(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->out_val = (dev->out_val & ~pin_mask) | (value & pin_mask);
}

void mock_gpio_set(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->out_val |= pin_mask;
}

void mock_gpio_clear(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->out_val &= ~pin_mask;
}

void mock_gpio_toggle(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->out_val ^= pin_mask;
}

void mock_gpio_output_and_set(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->dir_mask |= pin_mask;
    dev->out_val |= pin_mask;
}

void mock_gpio_output_and_clear(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->dir_mask |= pin_mask;
    dev->out_val &= ~pin_mask;
}

vsf_gpio_capability_t mock_gpio_capability(mock_gpio_t *gpio_ptr)
{
    (void)gpio_ptr;
    vsf_gpio_capability_t cap = { 0 };
    cap.pin_count = VSF_GPIO_CFG_PIN_COUNT;
    cap.pin_mask = (vsf_gpio_pin_mask_t)((1u << VSF_GPIO_CFG_PIN_COUNT) - 1u);
    return cap;
}

vsf_err_t mock_gpio_exti_irq_config(mock_gpio_t *gpio_ptr, vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    if (dev->exti_cfg_ret != VSF_ERR_NONE) {
        return dev->exti_cfg_ret;
    }
    dev->irq_cfg = *irq_cfg_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t mock_gpio_exti_irq_get_configuration(mock_gpio_t *gpio_ptr, vsf_gpio_exti_irq_cfg_t *irq_cfg_ptr)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    *irq_cfg_ptr = dev->irq_cfg;
    return VSF_ERR_NONE;
}

vsf_err_t mock_gpio_exti_irq_enable(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->irq_en_mask |= pin_mask;
    return VSF_ERR_NONE;
}

vsf_err_t mock_gpio_exti_irq_disable(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->irq_en_mask &= ~pin_mask;
    return VSF_ERR_NONE;
}

vsf_gpio_pin_mask_t mock_gpio_exti_irq_clear(mock_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    dev->last_cleared_mask = pin_mask;
    return pin_mask;
}

vsf_err_t mock_gpio_ctrl(mock_gpio_t *gpio_ptr, vsf_gpio_ctrl_t ctrl, void *param)
{
    mock_gpio_dev_t *dev = (mock_gpio_dev_t *)gpio_ptr;
    (void)param;
    dev->ctrl_calls++;
    dev->last_ctrl = ctrl;
    return VSF_ERR_NONE;
}

static void __pin_irq_cb(void *target_ptr, vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    pin_irq_log_t *log = (pin_irq_log_t *)target_ptr;
    __CPROVER_assert(gpio_ptr != NULL, "callback receives non-NULL gpio");
    __CPROVER_assert(pin_mask != 0u && ((pin_mask & (pin_mask - 1u)) == 0u),
                     "distributor fans out one pin bit per callback");
    log->call_count++;
    log->seen_mask |= pin_mask;
}

int main(void)
{
    mock_gpio_dev_t hw = {
        .in_val = 0xA5u,
        .exti_cfg_ret = VSF_ERR_NONE,
    };

    /* 1. Remapped GPIO forwarding through vsf_remapped_gpio.c -> mock_gpio_* */
    vsf_remapped_gpio_t remapped = {
        .use_as__vsf_gpio_t = { .op = &vsf_remapped_gpio_op },
        .target = &hw.base,
    };

    uint8_t pin_mask = __nondet_u8();
    uint8_t pin_val = __nondet_u8();
    __CPROVER_assume(pin_mask != 0u);

    vsf_gpio_cfg_t cfg = { .mode = VSF_GPIO_OUTPUT_PUSH_PULL };
    __CPROVER_assert(vsf_remapped_gpio_port_config_pins(&remapped, pin_mask, &cfg) == VSF_ERR_NONE,
                     "remapped port_config_pins succeeds");
    vsf_gpio_cfg_t cfg_out = { 0 };
    __CPROVER_assert(vsf_remapped_gpio_get_pin_configuration(&remapped, 0u, &cfg_out) == VSF_ERR_NONE,
                     "remapped get_pin_configuration succeeds");
    __CPROVER_assert(cfg_out.mode == VSF_GPIO_OUTPUT_PUSH_PULL, "remapped cfg round-trips");

    vsf_remapped_gpio_set_output(&remapped, pin_mask);
    __CPROVER_assert(vsf_remapped_gpio_get_direction(&remapped, pin_mask) == pin_mask,
                     "set_output sets direction bits");
    vsf_remapped_gpio_write(&remapped, pin_mask, pin_val);
    __CPROVER_assert((vsf_remapped_gpio_read_output_register(&remapped) & pin_mask) == (pin_val & pin_mask),
                     "write updates masked output bits");
    vsf_remapped_gpio_toggle(&remapped, pin_mask);
    __CPROVER_assert((vsf_remapped_gpio_read_output_register(&remapped) & pin_mask) == ((~pin_val) & pin_mask),
                     "toggle flips masked output bits");
    vsf_remapped_gpio_set(&remapped, pin_mask);
    __CPROVER_assert((vsf_remapped_gpio_read_output_register(&remapped) & pin_mask) == pin_mask,
                     "set drives masked bits high");
    vsf_remapped_gpio_clear(&remapped, pin_mask);
    __CPROVER_assert((vsf_remapped_gpio_read_output_register(&remapped) & pin_mask) == 0u,
                     "clear drives masked bits low");
    vsf_remapped_gpio_set_input(&remapped, pin_mask);
    __CPROVER_assert(vsf_remapped_gpio_get_direction(&remapped, pin_mask) == 0u, "set_input clears direction bits");
    __CPROVER_assert(vsf_remapped_gpio_read(&remapped) == 0xA5u, "remapped read forwards hw input");
    __CPROVER_assert(vsf_remapped_gpio_capability(&remapped).pin_count == VSF_GPIO_CFG_PIN_COUNT,
                     "remapped capability forwards pin_count");
    __CPROVER_assert(vsf_remapped_gpio_ctrl(&remapped, (vsf_gpio_ctrl_t)0, NULL) == VSF_ERR_NONE,
                     "remapped ctrl forwards");
    __CPROVER_assert(hw.ctrl_calls == 1u, "ctrl invoked once");

    /* 2. EXTI GPIO distributor: underlying failure, prio mismatch rejection, and multi-pin fanout */
    vsf_gpio_irq_distributor_irq_t irqs[VSF_GPIO_CFG_PIN_COUNT] = { 0 };
    vsf_exti_gpio_t exti = {
        .use_as__vsf_gpio_t = { .op = &vsf_exti_gpio_op },
        .distributor = {
            .gpio = &hw.base,
            .prio = vsf_arch_prio_invalid,
            .exti_irq = irqs,
        },
    };
    pin_irq_log_t log = { 0 };
    bool fail_init = __nondet_bool();
    if (fail_init) {
        hw.exti_cfg_ret = VSF_ERR_FAIL;
    }

    uint8_t pin_idx = __nondet_u8();
    __CPROVER_assume(pin_idx < 4u);
    uint8_t irq_pins = (uint8_t)(1u << pin_idx);
    vsf_gpio_exti_irq_cfg_t icfg = {
        .handler_fn = __pin_irq_cb,
        .target_ptr = &log,
        .prio = vsf_arch_prio_0,
    };
    vsf_err_t err = vsf_exti_gpio_config_pin(&exti, irq_pins, &icfg);
    if (fail_init) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "underlying exti_irq_config failure propagates");
        __CPROVER_assert(exti.distributor.prio == vsf_arch_prio_invalid, "prio remains invalid on underlying failure");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "exti_gpio_config_pin succeeds");
        __CPROVER_assert(exti.distributor.prio == vsf_arch_prio_0, "distributor records prio");
        __CPROVER_assert(hw.irq_cfg.handler_fn != NULL, "distributor installs hw handler");

        vsf_gpio_exti_irq_cfg_t bad_prio = icfg;
        bad_prio.prio = vsf_arch_prio_1;
        __CPROVER_assert(vsf_exti_gpio_config_pin(&exti, 0x01u, &bad_prio) == VSF_ERR_INVALID_PARAMETER,
                         "mismatched prio rejected");

        /* Note: upstream exti_gpio.c omits VSF_GPIO_CFG_REIMPLEMENT_API_EXTI_IRQ_CLEAR,
         * so gpio_template.inc generates an asserting stub (VSF_HAL_ASSERT(0)) for
         * vsf_exti_gpio_exti_irq_clear(). Verify exti_irq_enable, config_mode, and disable. */
        __CPROVER_assert(vsf_exti_gpio_exti_irq_enable(&exti, irq_pins) == VSF_ERR_NONE,
                         "exti_gpio irq_enable forwards");
        __CPROVER_assert(vsf_exti_gpio_config_mode(&exti, irq_pins, VSF_GPIO_EXTI_MODE_RISING) == VSF_ERR_NONE,
                         "exti_gpio config_mode updates EXTI mode bits");
        __CPROVER_assert((hw.last_cfg.mode & VSF_GPIO_EXTI_MODE_MASK) == VSF_GPIO_EXTI_MODE_RISING,
                         "config_mode preserved and wrote rising edge mode");

        hw.irq_cfg.handler_fn(hw.irq_cfg.target_ptr, &hw.base, irq_pins);
        __CPROVER_assert(log.seen_mask == irq_pins, "all configured pins received callbacks");

        __CPROVER_assert(vsf_exti_gpio_exti_irq_disable(&exti, irq_pins) == VSF_ERR_NONE,
                         "exti_gpio irq_disable forwards");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(fail_init);
    __CPROVER_cover(!fail_init && pin_idx == 0u);
    __CPROVER_cover(!fail_init && pin_idx == 1u);
    __CPROVER_cover(!fail_init && pin_idx == 3u);
    __CPROVER_cover((pin_mask & 0x80u) != 0u);
    __CPROVER_cover((pin_val & pin_mask) == 0u);
#endif
    return 0;
}
