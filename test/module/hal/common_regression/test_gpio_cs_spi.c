#include "hal/driver/driver.h"
#include "hal/driver/common/spi/gpio_cs_spi.h"
#include <stdio.h>
#include <string.h>

typedef enum mock_gpio_op_kind_t {
    MOCK_GPIO_OP_NONE = 0,
    MOCK_GPIO_OP_SET,
    MOCK_GPIO_OP_CLEAR,
    MOCK_GPIO_OP_CONFIG_OUTPUT,
} mock_gpio_op_kind_t;

typedef struct mock_gpio_op_rec_t {
    mock_gpio_op_kind_t kind;
    vsf_gpio_pin_mask_t pin_mask;
} mock_gpio_op_rec_t;

typedef struct mock_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_pin_mask_t out_reg;
    vsf_gpio_pin_mask_t dir_reg;
    mock_gpio_op_rec_t ops[32];
    uint32_t op_count;
} mock_gpio_t;

static void __mgpio_record(mock_gpio_t *gpio_ptr, mock_gpio_op_kind_t kind, vsf_gpio_pin_mask_t pin_mask)
{
    if (gpio_ptr->op_count < dimof(gpio_ptr->ops)) {
        gpio_ptr->ops[gpio_ptr->op_count++] = (mock_gpio_op_rec_t){
            .kind = kind,
            .pin_mask = pin_mask,
        };
    }
}

static vsf_err_t __mgpio_port_config_pins(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_cfg_t *cfg_ptr)
{
    mock_gpio_t *mgpio = (mock_gpio_t *)gpio_ptr;
    if ((cfg_ptr->mode & VSF_GPIO_MODE_MASK) == VSF_GPIO_OUTPUT_PUSH_PULL) {
        mgpio->dir_reg |= pin_mask;
        __mgpio_record(mgpio, MOCK_GPIO_OP_CONFIG_OUTPUT, pin_mask);
    } else {
        mgpio->dir_reg &= ~pin_mask;
    }
    return VSF_ERR_NONE;
}

static void __mgpio_set_direction(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                  vsf_gpio_pin_mask_t direction_mask)
{
    mock_gpio_t *mgpio = (mock_gpio_t *)gpio_ptr;
    mgpio->dir_reg = (mgpio->dir_reg & ~pin_mask) | (direction_mask & pin_mask);
}

static vsf_gpio_pin_mask_t __mgpio_get_direction(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    return ((mock_gpio_t *)gpio_ptr)->dir_reg & pin_mask;
}

static vsf_gpio_pin_mask_t __mgpio_read(vsf_gpio_t *gpio_ptr)
{
    return ((mock_gpio_t *)gpio_ptr)->out_reg;
}

static void __mgpio_write(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value)
{
    mock_gpio_t *mgpio = (mock_gpio_t *)gpio_ptr;
    mgpio->out_reg = (mgpio->out_reg & ~pin_mask) | (value & pin_mask);
}

static void __mgpio_set(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_t *mgpio = (mock_gpio_t *)gpio_ptr;
    mgpio->out_reg |= pin_mask;
    __mgpio_record(mgpio, MOCK_GPIO_OP_SET, pin_mask);
}

static void __mgpio_clear(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_t *mgpio = (mock_gpio_t *)gpio_ptr;
    mgpio->out_reg &= ~pin_mask;
    __mgpio_record(mgpio, MOCK_GPIO_OP_CLEAR, pin_mask);
}

static void __mgpio_toggle(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    ((mock_gpio_t *)gpio_ptr)->out_reg ^= pin_mask;
}

static vsf_gpio_capability_t __mgpio_capability(vsf_gpio_t *gpio_ptr)
{
    VSF_UNUSED_PARAM(gpio_ptr);
    return (vsf_gpio_capability_t){
        .pin_count = 32,
        .pin_mask = 0xFFFFFFFFu,
    };
}

static const vsf_gpio_op_t s_mock_gpio_op = {
    .port_config_pins = __mgpio_port_config_pins,
    .set_direction = __mgpio_set_direction,
    .get_direction = __mgpio_get_direction,
    .read = __mgpio_read,
    .write = __mgpio_write,
    .set = __mgpio_set,
    .clear = __mgpio_clear,
    .toggle = __mgpio_toggle,
    .capability = __mgpio_capability,
};

typedef struct mock_spi_t {
    vsf_spi_t use_as__vsf_spi_t;
    vsf_spi_cfg_t cfg;
    uint32_t cs_active_calls;
    uint32_t cs_inactive_calls;
    uint_fast8_t last_cs_idx;
    uint32_t disable_calls_remaining;
    bool fail_cs_active;
    bool fini_called;
} mock_spi_t;

static vsf_err_t __mspi_init(vsf_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    ((mock_spi_t *)spi_ptr)->cfg = *cfg_ptr;
    return VSF_ERR_NONE;
}

static void __mspi_fini(vsf_spi_t *spi_ptr)
{
    ((mock_spi_t *)spi_ptr)->fini_called = true;
}

static vsf_err_t __mspi_get_configuration(vsf_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    *cfg_ptr = ((mock_spi_t *)spi_ptr)->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t __mspi_enable(vsf_spi_t *spi_ptr)
{
    VSF_UNUSED_PARAM(spi_ptr);
    return fsm_rt_cpl;
}

static fsm_rt_t __mspi_disable(vsf_spi_t *spi_ptr)
{
    mock_spi_t *mspi = (mock_spi_t *)spi_ptr;
    if (mspi->disable_calls_remaining > 0u) {
        mspi->disable_calls_remaining--;
        return fsm_rt_on_going;
    }
    return fsm_rt_cpl;
}

static void __mspi_irq_enable(vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(spi_ptr);
    VSF_UNUSED_PARAM(irq_mask);
}

static void __mspi_irq_disable(vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(spi_ptr);
    VSF_UNUSED_PARAM(irq_mask);
}

static vsf_spi_irq_mask_t __mspi_irq_clear(vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(spi_ptr);
    return irq_mask;
}

static vsf_spi_status_t __mspi_status(vsf_spi_t *spi_ptr)
{
    VSF_UNUSED_PARAM(spi_ptr);
    return (vsf_spi_status_t){ 0 };
}

static vsf_spi_capability_t __mspi_capability(vsf_spi_t *spi_ptr)
{
    VSF_UNUSED_PARAM(spi_ptr);
    return (vsf_spi_capability_t){
        .irq_mask = VSF_SPI_IRQ_MASK_CPL,
        .support_hardware_cs = 1u,
        .support_software_cs = 0u,
        .cs_count = 1u,
        .max_clock_hz = 20000000u,
        .min_clock_hz = 100000u,
    };
}

static vsf_err_t __mspi_cs_active(vsf_spi_t *spi_ptr, uint_fast8_t index)
{
    mock_spi_t *mspi = (mock_spi_t *)spi_ptr;
    mspi->cs_active_calls++;
    mspi->last_cs_idx = index;
    return mspi->fail_cs_active ? VSF_ERR_FAIL : VSF_ERR_NONE;
}

static vsf_err_t __mspi_cs_inactive(vsf_spi_t *spi_ptr, uint_fast8_t index)
{
    mock_spi_t *mspi = (mock_spi_t *)spi_ptr;
    mspi->cs_inactive_calls++;
    mspi->last_cs_idx = index;
    return VSF_ERR_NONE;
}

static void __mspi_fifo_transfer(vsf_spi_t *spi_ptr, void *out_buf, uint_fast32_t *out_off, void *in_buf,
                                 uint_fast32_t *in_off, uint_fast32_t count)
{
    VSF_UNUSED_PARAM(spi_ptr);
    VSF_UNUSED_PARAM(out_buf);
    VSF_UNUSED_PARAM(out_off);
    VSF_UNUSED_PARAM(in_buf);
    VSF_UNUSED_PARAM(in_off);
    VSF_UNUSED_PARAM(count);
}

static vsf_err_t __mspi_request_transfer(vsf_spi_t *spi_ptr, void *out_buf, void *in_buf, uint_fast32_t count)
{
    VSF_UNUSED_PARAM(spi_ptr);
    VSF_UNUSED_PARAM(out_buf);
    VSF_UNUSED_PARAM(in_buf);
    VSF_UNUSED_PARAM(count);
    return VSF_ERR_NONE;
}

static vsf_err_t __mspi_cancel_transfer(vsf_spi_t *spi_ptr)
{
    VSF_UNUSED_PARAM(spi_ptr);
    return VSF_ERR_NONE;
}

static void __mspi_get_transferred_count(vsf_spi_t *spi_ptr, uint_fast32_t *tx_count, uint_fast32_t *rx_count)
{
    VSF_UNUSED_PARAM(spi_ptr);
    if (tx_count != NULL) {
        *tx_count = 0u;
    }
    if (rx_count != NULL) {
        *rx_count = 0u;
    }
}

static vsf_err_t __mspi_ctrl(vsf_spi_t *spi_ptr, vsf_spi_ctrl_t ctrl, void *param)
{
    VSF_UNUSED_PARAM(spi_ptr);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static const vsf_spi_op_t s_mock_spi_op = {
    .init = __mspi_init,
    .fini = __mspi_fini,
    .get_configuration = __mspi_get_configuration,
    .enable = __mspi_enable,
    .disable = __mspi_disable,
    .irq_enable = __mspi_irq_enable,
    .irq_disable = __mspi_irq_disable,
    .irq_clear = __mspi_irq_clear,
    .status = __mspi_status,
    .capability = __mspi_capability,
    .cs_active = __mspi_cs_active,
    .cs_inactive = __mspi_cs_inactive,
    .fifo_transfer = __mspi_fifo_transfer,
    .request_transfer = __mspi_request_transfer,
    .cancel_transfer = __mspi_cancel_transfer,
    .get_transferred_count = __mspi_get_transferred_count,
    .ctrl = __mspi_ctrl,
};

typedef struct test_hook_state_t {
    vsf_gpio_cs_spi_pin_mode_t modes[8];
    uint32_t mode_count;
    uint32_t isr_calls;
    vsf_spi_t *last_isr_spi;
    vsf_spi_irq_mask_t last_irq_mask;
} test_hook_state_t;

static void __test_mode_change(void *target_ptr, vsf_gpio_cs_spi_t *spi_ptr, vsf_gpio_cs_spi_pin_mode_t pin_mode,
                               vsf_spi_cfg_t *cfg_ptr)
{
    VSF_UNUSED_PARAM(spi_ptr);
    VSF_UNUSED_PARAM(cfg_ptr);
    test_hook_state_t *hook = (test_hook_state_t *)target_ptr;
    if (hook->mode_count < dimof(hook->modes)) {
        hook->modes[hook->mode_count++] = pin_mode;
    }
}

static void __test_user_isr(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    test_hook_state_t *hook = (test_hook_state_t *)target_ptr;
    hook->isr_calls++;
    hook->last_isr_spi = spi_ptr;
    hook->last_irq_mask = irq_mask;
}

static void __setup_gpio_cs(mock_spi_t *hw, mock_gpio_t *gpio, vsf_gpio_cs_spi_pin_t *pins, uint8_t pin_count,
                            vsf_gpio_cs_spi_t *gcs, test_hook_state_t *hook)
{
    memset(hw, 0, sizeof(*hw));
    hw->use_as__vsf_spi_t.op = &s_mock_spi_op;
    memset(gpio, 0, sizeof(*gpio));
    gpio->use_as__vsf_gpio_t.op = &s_mock_gpio_op;
    memset(hook, 0, sizeof(*hook));
    memset(gcs, 0, sizeof(*gcs));
    gcs->use_as__vsf_spi_t.op = &vsf_gpio_cs_spi_op;
    gcs->spi = &hw->use_as__vsf_spi_t;
    gcs->cs_pins = pins;
    gcs->cs_count = pin_count;
    gcs->on_mode_change_fn = __test_mode_change;
    gcs->mode_change_target_ptr = hook;
}

static int __test_capability(void)
{
    mock_spi_t hw;
    mock_gpio_t gpio;
    test_hook_state_t hook;
    vsf_gpio_cs_spi_pin_t pins[2] = {
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 4, .active_high = false },
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 5, .active_high = true },
    };
    vsf_gpio_cs_spi_t gcs;
    __setup_gpio_cs(&hw, &gpio, pins, 2u, &gcs, &hook);

    vsf_spi_capability_t cap = vsf_spi_capability(&gcs.use_as__vsf_spi_t);
    if ((cap.cs_count != 2u) || (cap.support_software_cs != 1u) || (cap.max_clock_hz != 20000000u)) {
        fprintf(stderr, "FAIL capability: cs_count=%u sw=%u max_hz=%u\n", cap.cs_count, cap.support_software_cs,
                cap.max_clock_hz);
        return 1;
    }
    return 0;
}

static int __test_preload_no_glitch(void)
{
    mock_spi_t hw;
    mock_gpio_t gpio;
    test_hook_state_t hook;
    vsf_gpio_cs_spi_pin_t pins[2] = {
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 4, .active_high = false },
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 5, .active_high = true },
    };
    vsf_gpio_cs_spi_t gcs;
    __setup_gpio_cs(&hw, &gpio, pins, 2u, &gcs, &hook);
    gpio.out_reg = (1u << 5);

    vsf_spi_cfg_t cfg = {
        .mode = VSF_SPI_MASTER | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_MODE_0 | VSF_SPI_DATASIZE_8,
        .clock_hz = 1000000u,
    };
    if (vsf_spi_init(&gcs.use_as__vsf_spi_t, &cfg) != VSF_ERR_NONE) {
        return 1;
    }

    if ((gpio.op_count != 4u) || (gpio.ops[0].kind != MOCK_GPIO_OP_SET) || (gpio.ops[0].pin_mask != (1u << 4)) ||
        (gpio.ops[1].kind != MOCK_GPIO_OP_CONFIG_OUTPUT) || (gpio.ops[1].pin_mask != (1u << 4)) ||
        (gpio.ops[2].kind != MOCK_GPIO_OP_CLEAR) || (gpio.ops[2].pin_mask != (1u << 5)) ||
        (gpio.ops[3].kind != MOCK_GPIO_OP_CONFIG_OUTPUT) || (gpio.ops[3].pin_mask != (1u << 5))) {
        fprintf(stderr, "FAIL preload_no_glitch: unexpected GPIO op sequence\n");
        return 1;
    }
    if ((gpio.out_reg & ((1u << 4) | (1u << 5))) != (1u << 4)) {
        fprintf(stderr, "FAIL preload_no_glitch: out_reg=0x%x\n", (unsigned)gpio.out_reg);
        return 1;
    }
    return 0;
}

static int __test_cs_active_inactive(void)
{
    mock_spi_t hw;
    mock_gpio_t gpio;
    test_hook_state_t hook;
    vsf_gpio_cs_spi_pin_t pins[2] = {
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 4, .active_high = false },
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 5, .active_high = true },
    };
    vsf_gpio_cs_spi_t gcs;
    __setup_gpio_cs(&hw, &gpio, pins, 2u, &gcs, &hook);

    vsf_spi_cfg_t cfg = {
        .mode = VSF_SPI_MASTER | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_MODE_0 | VSF_SPI_DATASIZE_8,
        .clock_hz = 1000000u,
    };
    vsf_spi_init(&gcs.use_as__vsf_spi_t, &cfg);

    if (vsf_spi_cs_active(&gcs.use_as__vsf_spi_t, 0u) != VSF_ERR_NONE) {
        return 1;
    }
    if ((gpio.out_reg & (1u << 4)) != 0u) {
        return 1;
    }
    if (vsf_spi_cs_inactive(&gcs.use_as__vsf_spi_t, 0u) != VSF_ERR_NONE) {
        return 1;
    }
    if ((gpio.out_reg & (1u << 4)) == 0u) {
        return 1;
    }

    if (vsf_spi_cs_active(&gcs.use_as__vsf_spi_t, 1u) != VSF_ERR_NONE) {
        return 1;
    }
    if (((gpio.out_reg & (1u << 5)) == 0u) || (hw.last_cs_idx != 0u)) {
        return 1;
    }
    if (vsf_spi_cs_inactive(&gcs.use_as__vsf_spi_t, 1u) != VSF_ERR_NONE) {
        return 1;
    }
    if ((gpio.out_reg & (1u << 5)) != 0u) {
        return 1;
    }
    return 0;
}

static int __test_out_of_range(void)
{
    mock_spi_t hw;
    mock_gpio_t gpio;
    test_hook_state_t hook;
    vsf_gpio_cs_spi_pin_t pins[2] = {
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 4, .active_high = false },
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 5, .active_high = false },
    };
    vsf_gpio_cs_spi_t gcs;
    __setup_gpio_cs(&hw, &gpio, pins, 2u, &gcs, &hook);

    vsf_spi_cfg_t cfg = {
        .mode = VSF_SPI_MASTER | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_MODE_0 | VSF_SPI_DATASIZE_8,
        .clock_hz = 1000000u,
    };
    vsf_spi_init(&gcs.use_as__vsf_spi_t, &cfg);

    if (vsf_spi_cs_active(&gcs.use_as__vsf_spi_t, 2u) != VSF_ERR_INVALID_PARAMETER) {
        return 1;
    }
    if (vsf_spi_cs_inactive(&gcs.use_as__vsf_spi_t, 2u) != VSF_ERR_INVALID_PARAMETER) {
        return 1;
    }
    if ((hw.cs_active_calls != 0u) || (hw.cs_inactive_calls != 0u)) {
        return 1;
    }
    return 0;
}

static int __test_auto_deassert(void)
{
    mock_spi_t hw;
    mock_gpio_t gpio;
    test_hook_state_t hook;
    vsf_gpio_cs_spi_pin_t pins[2] = {
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 4, .active_high = false },
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 5, .active_high = true },
    };
    vsf_gpio_cs_spi_t gcs;
    __setup_gpio_cs(&hw, &gpio, pins, 2u, &gcs, &hook);

    vsf_spi_cfg_t cfg = {
        .mode = VSF_SPI_MASTER | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_MODE_0 | VSF_SPI_DATASIZE_8,
        .clock_hz = 1000000u,
    };
    vsf_spi_init(&gcs.use_as__vsf_spi_t, &cfg);
    vsf_spi_enable(&gcs.use_as__vsf_spi_t);

    vsf_spi_cs_active(&gcs.use_as__vsf_spi_t, 0u);
    hw.disable_calls_remaining = 1u;
    if (vsf_spi_disable(&gcs.use_as__vsf_spi_t) != fsm_rt_on_going) {
        return 1;
    }
    if ((gpio.out_reg & (1u << 4)) != 0u) {
        return 1;
    }
    if (vsf_spi_disable(&gcs.use_as__vsf_spi_t) != fsm_rt_cpl) {
        return 1;
    }
    if ((gpio.out_reg & (1u << 4)) == 0u) {
        return 1;
    }

    vsf_spi_cs_active(&gcs.use_as__vsf_spi_t, 0u);
    vsf_spi_cs_active(&gcs.use_as__vsf_spi_t, 1u);
    if (vsf_spi_cancel_transfer(&gcs.use_as__vsf_spi_t) != VSF_ERR_NONE) {
        return 1;
    }
    if (((gpio.out_reg & (1u << 4)) == 0u) || ((gpio.out_reg & (1u << 5)) != 0u)) {
        return 1;
    }

    vsf_spi_cs_active(&gcs.use_as__vsf_spi_t, 0u);
    vsf_spi_fini(&gcs.use_as__vsf_spi_t);
    if (!hw.fini_called || ((gpio.out_reg & (1u << 4)) == 0u)) {
        return 1;
    }
    return 0;
}

static int __test_isr_and_mode_hook(void)
{
    mock_spi_t hw;
    mock_gpio_t gpio;
    test_hook_state_t hook;
    vsf_gpio_cs_spi_pin_t pins[1] = {
        { .gpio = &gpio.use_as__vsf_gpio_t, .pin_mask = 1u << 4, .active_high = false },
    };
    vsf_gpio_cs_spi_t gcs;
    __setup_gpio_cs(&hw, &gpio, pins, 1u, &gcs, &hook);

    vsf_spi_cfg_t cfg = {
        .mode = VSF_SPI_MASTER | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_MODE_0 | VSF_SPI_DATASIZE_8,
        .clock_hz = 1000000u,
        .isr = {
            .handler_fn = __test_user_isr,
            .target_ptr = &hook,
        },
    };
    vsf_spi_init(&gcs.use_as__vsf_spi_t, &cfg);

    vsf_spi_cfg_t read_cfg = { 0 };
    if (vsf_spi_get_configuration(&gcs.use_as__vsf_spi_t, &read_cfg) != VSF_ERR_NONE) {
        return 1;
    }
    if ((read_cfg.isr.handler_fn != __test_user_isr) || (read_cfg.isr.target_ptr != &hook)) {
        return 1;
    }

    hw.cfg.isr.handler_fn(hw.cfg.isr.target_ptr, &hw.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL);
    if ((hook.isr_calls != 1u) || (hook.last_isr_spi != &gcs.use_as__vsf_spi_t) ||
        (hook.last_irq_mask != VSF_SPI_IRQ_MASK_CPL)) {
        return 1;
    }

    vsf_spi_cfg_t slave_cfg = {
        .mode = VSF_SPI_SLAVE | VSF_SPI_CS_HARDWARE_MODE | VSF_SPI_MODE_1 | VSF_SPI_DATASIZE_8,
        .clock_hz = 1000000u,
    };
    vsf_spi_init(&gcs.use_as__vsf_spi_t, &slave_cfg);
    vsf_spi_fini(&gcs.use_as__vsf_spi_t);

    if ((hook.mode_count != 3u) || (hook.modes[0] != VSF_GPIO_CS_SPI_PIN_MODE_MASTER_SW_CS) ||
        (hook.modes[1] != VSF_GPIO_CS_SPI_PIN_MODE_HW_CS) || (hook.modes[2] != VSF_GPIO_CS_SPI_PIN_MODE_FINI)) {
        fprintf(stderr, "FAIL isr_and_mode_hook: mode_count=%u\n", (unsigned)hook.mode_count);
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <test_name>\n", argv[0]);
        return 2;
    }
    const char *name = argv[1];
    if (strcmp(name, "capability") == 0) {
        return __test_capability();
    } else if (strcmp(name, "preload_no_glitch") == 0) {
        return __test_preload_no_glitch();
    } else if (strcmp(name, "cs_active_inactive") == 0) {
        return __test_cs_active_inactive();
    } else if (strcmp(name, "out_of_range") == 0) {
        return __test_out_of_range();
    } else if (strcmp(name, "auto_deassert") == 0) {
        return __test_auto_deassert();
    } else if (strcmp(name, "isr_and_mode_hook") == 0) {
        return __test_isr_and_mode_hook();
    }
    fprintf(stderr, "Unknown test: %s\n", name);
    return 2;
}
