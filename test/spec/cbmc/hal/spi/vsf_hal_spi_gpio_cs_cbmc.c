/* @cbmc cfg=hal unwind=4 lower_plooc=true extra_args=-DVSF_SPI_CFG_PREFIX=mock,-std=gnu11 sources=source/hal/driver/common/spi/spi_common.c,source/hal/driver/common/gpio/gpio_common.c,source/hal/driver/common/spi/gpio_cs_spi.c */
/* Direct-link CBMC proof for real VSF HAL SPI + GPIO-CS forwarding layers:
 *   - hal/driver/common/spi/spi_common.c
 *   - hal/driver/common/gpio/gpio_common.c
 *   - hal/driver/common/spi/gpio_cs_spi.c
 *
 * Compiled with -DVSF_SPI_CFG_PREFIX=mock so gpio_cs_spi.c calls mock_spi_*
 * directly while the harness invokes real vsf_spi_* multi-class dispatch
 * through spi_common.c (breaking CBMC's recursive vtable over-approximation).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_SPI_CFG_FUNCTION_RENAME DISABLED
#define __VSF_HAL_USE_GPIO_CS_SPI_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include "hal/driver/common/spi/gpio_cs_spi.h"

typedef struct mock_cs_gpio_t {
    vsf_gpio_t base;
    vsf_gpio_pin_mask_t out_val;
    uint32_t cfg_calls;
} mock_cs_gpio_t;

typedef struct mock_spi_dev_t {
    vsf_spi_t base;
    vsf_spi_cfg_t cfg;
    vsf_err_t init_ret;
    vsf_err_t cs_active_ret;
    vsf_err_t cs_inactive_ret;
    vsf_err_t cancel_ret;
    fsm_rt_t disable_ret;
    uint32_t cs_active_calls;
    uint32_t cs_inactive_calls;
    uint_fast8_t last_cs_index;
    uint32_t fini_calls;
} mock_spi_dev_t;

typedef struct mode_change_log_t {
    uint32_t count;
    vsf_gpio_cs_spi_pin_mode_t last_mode;
} mode_change_log_t;

typedef struct user_isr_log_t {
    uint32_t count;
    vsf_spi_irq_mask_t last_mask;
    vsf_spi_t *last_spi;
} user_isr_log_t;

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

static vsf_err_t __mock_gpio_port_config_pins(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                              vsf_gpio_cfg_t *cfg_ptr)
{
    mock_cs_gpio_t *g = (mock_cs_gpio_t *)gpio_ptr;
    (void)pin_mask;
    (void)cfg_ptr;
    g->cfg_calls++;
    return VSF_ERR_NONE;
}

static void __mock_gpio_set(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_cs_gpio_t *g = (mock_cs_gpio_t *)gpio_ptr;
    g->out_val |= pin_mask;
}

static void __mock_gpio_clear(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_cs_gpio_t *g = (mock_cs_gpio_t *)gpio_ptr;
    g->out_val &= ~pin_mask;
}

static const vsf_gpio_op_t __mock_cs_gpio_op = {
    .port_config_pins = __mock_gpio_port_config_pins,
    .set = __mock_gpio_set,
    .clear = __mock_gpio_clear,
};

vsf_err_t mock_spi_init(mock_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    mock_spi_dev_t *s = (mock_spi_dev_t *)spi_ptr;
    if (s->init_ret != VSF_ERR_NONE) {
        return s->init_ret;
    }
    s->cfg = *cfg_ptr;
    return VSF_ERR_NONE;
}

void mock_spi_fini(mock_spi_t *spi_ptr)
{
    mock_spi_dev_t *s = (mock_spi_dev_t *)spi_ptr;
    s->fini_calls++;
}

vsf_err_t mock_spi_get_configuration(mock_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    mock_spi_dev_t *s = (mock_spi_dev_t *)spi_ptr;
    *cfg_ptr = s->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t mock_spi_enable(mock_spi_t *spi_ptr)
{
    (void)spi_ptr;
    return fsm_rt_cpl;
}

fsm_rt_t mock_spi_disable(mock_spi_t *spi_ptr)
{
    mock_spi_dev_t *s = (mock_spi_dev_t *)spi_ptr;
    return s->disable_ret;
}

void mock_spi_irq_enable(mock_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    (void)spi_ptr;
    (void)irq_mask;
}

void mock_spi_irq_disable(mock_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    (void)spi_ptr;
    (void)irq_mask;
}

vsf_spi_irq_mask_t mock_spi_irq_clear(mock_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    (void)spi_ptr;
    return irq_mask;
}

vsf_spi_status_t mock_spi_status(mock_spi_t *spi_ptr)
{
    (void)spi_ptr;
    vsf_spi_status_t st = { 0 };
    return st;
}

vsf_spi_capability_t mock_spi_capability(mock_spi_t *spi_ptr)
{
    (void)spi_ptr;
    vsf_spi_capability_t cap = { 0 };
    cap.cs_count = 1u;
    return cap;
}

vsf_err_t mock_spi_cs_active(mock_spi_t *spi_ptr, uint_fast8_t index)
{
    mock_spi_dev_t *s = (mock_spi_dev_t *)spi_ptr;
    s->cs_active_calls++;
    s->last_cs_index = index;
    return s->cs_active_ret;
}

vsf_err_t mock_spi_cs_inactive(mock_spi_t *spi_ptr, uint_fast8_t index)
{
    mock_spi_dev_t *s = (mock_spi_dev_t *)spi_ptr;
    s->cs_inactive_calls++;
    s->last_cs_index = index;
    return s->cs_inactive_ret;
}

void mock_spi_fifo_transfer(mock_spi_t *spi_ptr, void *out_buf, uint_fast32_t *out_off, void *in_buf,
                            uint_fast32_t *in_off, uint_fast32_t cnt)
{
    (void)spi_ptr;
    (void)out_buf;
    (void)out_off;
    (void)in_buf;
    (void)in_off;
    (void)cnt;
}

vsf_err_t mock_spi_request_transfer(mock_spi_t *spi_ptr, void *out_buf, void *in_buf, uint_fast32_t count)
{
    (void)spi_ptr;
    (void)out_buf;
    (void)in_buf;
    (void)count;
    return VSF_ERR_NONE;
}

vsf_err_t mock_spi_cancel_transfer(mock_spi_t *spi_ptr)
{
    mock_spi_dev_t *s = (mock_spi_dev_t *)spi_ptr;
    return s->cancel_ret;
}

void mock_spi_get_transferred_count(mock_spi_t *spi_ptr, uint_fast32_t *tx_count, uint_fast32_t *rx_count)
{
    (void)spi_ptr;
    if (tx_count != NULL) {
        *tx_count = 4u;
    }
    if (rx_count != NULL) {
        *rx_count = 4u;
    }
}

vsf_err_t mock_spi_ctrl(mock_spi_t *spi_ptr, vsf_spi_ctrl_t ctrl, void *param)
{
    (void)spi_ptr;
    (void)ctrl;
    (void)param;
    return VSF_ERR_NONE;
}

static void __on_mode_change(void *target_ptr, vsf_gpio_cs_spi_t *spi_ptr, vsf_gpio_cs_spi_pin_mode_t pin_mode,
                             vsf_spi_cfg_t *cfg_ptr)
{
    mode_change_log_t *log = (mode_change_log_t *)target_ptr;
    (void)spi_ptr;
    (void)cfg_ptr;
    log->count++;
    log->last_mode = pin_mode;
}

static void __user_spi_isr(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    user_isr_log_t *log = (user_isr_log_t *)target_ptr;
    log->count++;
    log->last_spi = spi_ptr;
    log->last_mask = irq_mask;
}

int main(void)
{
    mock_cs_gpio_t cs_gpio = {
        .base = { .op = &__mock_cs_gpio_op },
    };
    mock_spi_dev_t hw_spi = {
        .init_ret = VSF_ERR_NONE,
        .cs_active_ret = VSF_ERR_NONE,
        .cs_inactive_ret = VSF_ERR_NONE,
        .cancel_ret = VSF_ERR_NONE,
        .disable_ret = fsm_rt_cpl,
    };

    const vsf_gpio_cs_spi_pin_t cs_pins[2] = {
        { .gpio = &cs_gpio.base, .pin_mask = 0x01u, .active_high = false },
        { .gpio = &cs_gpio.base, .pin_mask = 0x02u, .active_high = true },
    };

    mode_change_log_t mode_log = { 0 };
    user_isr_log_t isr_log = { 0 };
    vsf_gpio_cs_spi_t wrapped = {
        .use_as__vsf_spi_t = { .op = &vsf_gpio_cs_spi_op },
        .spi = &hw_spi.base,
        .cs_pins = cs_pins,
        .cs_count = 2u,
        .on_mode_change_fn = __on_mode_change,
        .mode_change_target_ptr = &mode_log,
    };
    vsf_spi_t *sp = (vsf_spi_t *)&wrapped;

    bool init_fail = __nondet_bool();
    bool sw_cs_mode = __nondet_bool();
    bool cs_fail = __nondet_bool();
    uint8_t cs_idx = __nondet_u8();
    __CPROVER_assume(cs_idx <= 2u);

    if (init_fail) {
        hw_spi.init_ret = VSF_ERR_FAIL;
    }

    vsf_spi_cfg_t cfg = {
        .mode = VSF_SPI_MASTER | (sw_cs_mode ? VSF_SPI_CS_SOFTWARE_MODE : VSF_SPI_CS_HARDWARE_MODE),
        .clock_hz = 1000000u,
        .isr = { .handler_fn = __user_spi_isr, .target_ptr = &isr_log },
    };

    vsf_err_t err = vsf_spi_init(sp, &cfg);
    if (init_fail) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "init failure propagates");
        __CPROVER_assert(wrapped.isr.handler_fn == NULL, "isr rolled back on init failure");
        __CPROVER_assert(mode_log.count == 0u, "mode change callback not invoked on init failure");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "init succeeds");
        vsf_spi_capability_t cap = vsf_spi_capability(sp);
        __CPROVER_assert(cap.support_software_cs == 1u && cap.cs_count == 2u,
                         "capability reports sw_cs and cs_count=2");
        vsf_spi_cfg_t readback = { 0 };
        __CPROVER_assert(vsf_spi_get_configuration(sp, &readback) == VSF_ERR_NONE, "get_configuration succeeds");
        __CPROVER_assert(readback.isr.handler_fn == __user_spi_isr, "get_configuration restores user isr");

        hw_spi.cfg.isr.handler_fn(hw_spi.cfg.isr.target_ptr, &hw_spi.base, VSF_SPI_IRQ_MASK_CPL);
        __CPROVER_assert(isr_log.count == 1u && isr_log.last_spi == sp,
                         "wrapper ISR forwards wrapped vsf_spi_t pointer");

        if (sw_cs_mode) {
            __CPROVER_assert(mode_log.last_mode == VSF_GPIO_CS_SPI_PIN_MODE_MASTER_SW_CS,
                             "sw_cs mode callback invoked");
            __CPROVER_assert(cs_gpio.out_val == 0x01u, "CS pins preloaded to inactive polarity");

            if (cs_fail) {
                hw_spi.cs_active_ret = VSF_ERR_FAIL;
            }
            vsf_err_t aerr = vsf_spi_cs_active(sp, cs_idx);
            if (cs_idx >= 2u) {
                __CPROVER_assert(aerr == VSF_ERR_INVALID_PARAMETER, "OOB cs_idx rejected");
                __CPROVER_assert(wrapped.active_cs_mask == 0u, "OOB cs_idx leaves active_cs_mask 0");
            } else if (cs_fail) {
                __CPROVER_assert(aerr == VSF_ERR_FAIL, "underlying cs_active failure propagates");
                __CPROVER_assert(wrapped.active_cs_mask == 0u, "active_cs_mask unchanged on failure");
                __CPROVER_assert(cs_gpio.out_val == 0x01u, "CS pin rolled back to inactive on failure");
            } else {
                __CPROVER_assert(aerr == VSF_ERR_NONE, "cs_active succeeds");
                __CPROVER_assert(wrapped.active_cs_mask == (1ULL << cs_idx), "active_cs_mask bit set");
                if (cs_idx == 0u) {
                    __CPROVER_assert((cs_gpio.out_val & 0x01u) == 0u, "active-low pin0 driven low");
                } else {
                    __CPROVER_assert((cs_gpio.out_val & 0x02u) == 0x02u, "active-high pin1 driven high");
                }

                __CPROVER_assert(vsf_spi_cancel_transfer(sp) == VSF_ERR_NONE, "cancel_transfer succeeds");
                __CPROVER_assert(wrapped.active_cs_mask == 0u, "cancel clears active_cs_mask");
                __CPROVER_assert(cs_gpio.out_val == 0x01u, "cancel restores inactive polarity on all CS pins");
            }
            __CPROVER_assert(vsf_spi_cs_inactive(sp, 2u) == VSF_ERR_INVALID_PARAMETER, "OOB cs_inactive rejected");
        } else {
            __CPROVER_assert(mode_log.last_mode == VSF_GPIO_CS_SPI_PIN_MODE_HW_CS, "hw_cs mode callback invoked");
            __CPROVER_assert(vsf_spi_cs_active(sp, cs_idx) == VSF_ERR_NONE, "hw_cs cs_active forwards");
            __CPROVER_assert(hw_spi.last_cs_index == cs_idx, "hw_cs forwards exact index");
            __CPROVER_assert(vsf_spi_cs_inactive(sp, cs_idx) == VSF_ERR_NONE, "hw_cs cs_inactive forwards");
        }

        __CPROVER_assert(vsf_spi_disable(sp) == fsm_rt_cpl, "disable completes");
        vsf_spi_fini(sp);
        __CPROVER_assert(hw_spi.fini_calls == 1u, "fini forwards to underlying spi");
        __CPROVER_assert(mode_log.last_mode == VSF_GPIO_CS_SPI_PIN_MODE_FINI, "fini invokes mode_change FINI");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(init_fail);
    __CPROVER_cover(!init_fail && sw_cs_mode && cs_idx == 0u && !cs_fail);
    __CPROVER_cover(!init_fail && sw_cs_mode && cs_idx == 1u && !cs_fail);
    __CPROVER_cover(!init_fail && sw_cs_mode && cs_idx == 2u);
    __CPROVER_cover(!init_fail && sw_cs_mode && cs_idx == 0u && cs_fail);
    __CPROVER_cover(!init_fail && !sw_cs_mode);
#endif
    return 0;
}
