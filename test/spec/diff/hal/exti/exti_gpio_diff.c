#include "hal/driver/driver.h"
#include "hal/driver/common/gpio/exti_gpio.h"
#include <inttypes.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern jmp_buf g_vsf_test_assert_jmp;

#define MOCK_PIN_COUNT 8

typedef struct mock_hw_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_cfg_t pin_cfg[MOCK_PIN_COUNT];
    vsf_gpio_pin_mask_t dir_mask;
    vsf_gpio_exti_irq_cfg_t exti_cfg;
    vsf_gpio_pin_mask_t exti_en_mask;
    vsf_err_t next_exti_cfg_err;
} mock_hw_gpio_t;

static vsf_err_t hw_port_config_pins(vsf_gpio_t *p, vsf_gpio_pin_mask_t mask, vsf_gpio_cfg_t *cfg)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    for (int i = 0; i < MOCK_PIN_COUNT; i++) {
        if (mask & ((vsf_gpio_pin_mask_t)1 << i)) {
            m->pin_cfg[i] = *cfg;
        }
    }
    return VSF_ERR_NONE;
}

static vsf_err_t hw_get_pin_cfg(vsf_gpio_t *p, uint16_t pin_idx, vsf_gpio_cfg_t *cfg)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    if (pin_idx >= MOCK_PIN_COUNT) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    *cfg = m->pin_cfg[pin_idx];
    return VSF_ERR_NONE;
}

static void hw_set_dir(vsf_gpio_t *p, vsf_gpio_pin_mask_t mask, vsf_gpio_pin_mask_t dir)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    m->dir_mask = (m->dir_mask & ~mask) | (dir & mask);
}

static vsf_gpio_pin_mask_t hw_get_dir(vsf_gpio_t *p, vsf_gpio_pin_mask_t mask)
{
    return ((mock_hw_gpio_t *)p)->dir_mask & mask;
}

static vsf_err_t hw_exti_irq_config(vsf_gpio_t *p, vsf_gpio_exti_irq_cfg_t *cfg)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    if (m->next_exti_cfg_err != VSF_ERR_NONE) {
        vsf_err_t e = m->next_exti_cfg_err;
        m->next_exti_cfg_err = VSF_ERR_NONE;
        return e;
    }
    m->exti_cfg = *cfg;
    return VSF_ERR_NONE;
}

static vsf_err_t hw_exti_irq_enable(vsf_gpio_t *p, vsf_gpio_pin_mask_t mask)
{
    ((mock_hw_gpio_t *)p)->exti_en_mask |= mask;
    return VSF_ERR_NONE;
}

static vsf_err_t hw_exti_irq_disable(vsf_gpio_t *p, vsf_gpio_pin_mask_t mask)
{
    ((mock_hw_gpio_t *)p)->exti_en_mask &= ~mask;
    return VSF_ERR_NONE;
}

static vsf_gpio_capability_t hw_capability(vsf_gpio_t *p)
{
    (void)p;
    vsf_gpio_capability_t c = { 0 };
    c.pin_count = MOCK_PIN_COUNT;
    c.pin_mask = (vsf_gpio_pin_mask_t)((1u << MOCK_PIN_COUNT) - 1u);
    return c;
}

static const vsf_gpio_op_t s_hw_op = {
    .port_config_pins = hw_port_config_pins,
    .get_pin_configuration = hw_get_pin_cfg,
    .set_direction = hw_set_dir,
    .get_direction = hw_get_dir,
    .exti_irq_config = hw_exti_irq_config,
    .exti_irq_enable = hw_exti_irq_enable,
    .exti_irq_disable = hw_exti_irq_disable,
    .capability = hw_capability,
};

typedef struct cb_slot_t {
    int pin;
    int gen;
    int hits;
} cb_slot_t;

static cb_slot_t s_slots[MOCK_PIN_COUNT][4];
static int s_last_hits[MOCK_PIN_COUNT];
static int s_torn_pair_err = 0;

static void handler_gen0(void *target, vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask)
{
    (void)gpio; (void)mask;
    cb_slot_t *s = (cb_slot_t *)target;
    if (s->gen != 0) { s_torn_pair_err++; }
    s->hits++;
    s_last_hits[s->pin]++;
}

static void handler_gen1(void *target, vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask)
{
    (void)gpio; (void)mask;
    cb_slot_t *s = (cb_slot_t *)target;
    if (s->gen != 1) { s_torn_pair_err++; }
    s->hits++;
    s_last_hits[s->pin]++;
}

static void handler_gen2(void *target, vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask)
{
    (void)gpio; (void)mask;
    cb_slot_t *s = (cb_slot_t *)target;
    if (s->gen != 2) { s_torn_pair_err++; }
    s->hits++;
    s_last_hits[s->pin]++;
}

static void handler_gen3(void *target, vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask)
{
    (void)gpio; (void)mask;
    cb_slot_t *s = (cb_slot_t *)target;
    if (s->gen != 3) { s_torn_pair_err++; }
    s->hits++;
    s_last_hits[s->pin]++;
}

static vsf_gpio_exti_isr_handler_t *const s_handlers[4] = {
    handler_gen0, handler_gen1, handler_gen2, handler_gen3
};

typedef struct ref_exti_t {
    vsf_arch_prio_t prio;
    int pin_gen[MOCK_PIN_COUNT]; /* -1 = unconfigured */
    vsf_gpio_pin_mask_t en_mask;
    int expected_hits[MOCK_PIN_COUNT];
} ref_exti_t;

static uint32_t s_rng = 0x2468ace1u;
static uint32_t next_u32(void)
{
    uint32_t x = s_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rng = x;
    return x;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    for (int p = 0; p < MOCK_PIN_COUNT; p++) {
        for (int g = 0; g < 4; g++) {
            s_slots[p][g].pin = p;
            s_slots[p][g].gen = g;
            s_slots[p][g].hits = 0;
        }
    }

    mock_hw_gpio_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_gpio_t.op = &s_hw_op;

    vsf_gpio_irq_distributor_irq_t irqs[VSF_GPIO_CFG_PIN_COUNT];
    memset(irqs, 0, sizeof(irqs));

    vsf_exti_gpio_t exti;
    memset(&exti, 0, sizeof(exti));
    exti.use_as__vsf_gpio_t.op = &vsf_exti_gpio_op;
    exti.distributor.gpio = &hw.use_as__vsf_gpio_t;
    exti.distributor.prio = vsf_arch_prio_invalid;
    exti.distributor.exti_irq = irqs;

    ref_exti_t ref;
    ref.prio = vsf_arch_prio_invalid;
    ref.en_mask = 0;
    for (int p = 0; p < MOCK_PIN_COUNT; p++) {
        ref.pin_gen[p] = -1;
        ref.expected_hits[p] = 0;
        s_last_hits[p] = 0;
    }

    uint64_t total_steps = 50000;
    uint64_t cfg_ok = 0, cfg_reject = 0, isr_fires = 0;

    for (uint64_t step = 0; step < total_steps; step++) {
        uint32_t r = next_u32();
        uint32_t op = r % 100u;

        if (op < 35u) {
            /* Configure a single pin's EXTI IRQ (valid or mismatched prio or hw fail) */
            int pin = (int)((r >> 8) % MOCK_PIN_COUNT);
            int gen = (int)((r >> 12) & 3u);
            vsf_arch_prio_t prio = ((r >> 16) % 5u == 0u) ? (vsf_arch_prio_t)(vsf_arch_prio_0 + 1) : vsf_arch_prio_0;
            bool inject_hw_fail = (ref.prio == vsf_arch_prio_invalid) && ((r >> 20) % 5u == 0u);
            if (inject_hw_fail) {
                hw.next_exti_cfg_err = VSF_ERR_FAIL;
            }

            vsf_gpio_exti_irq_cfg_t icfg = {
                .handler_fn = s_handlers[gen],
                .target_ptr = &s_slots[pin][gen],
                .prio = prio,
            };
            vsf_err_t err = vsf_gpio_irq_distributor_pin_config(&exti.distributor, (vsf_gpio_pin_mask_t)(1u << pin), &icfg);

            bool prio_conflict = (ref.prio != vsf_arch_prio_invalid && ref.prio != prio);
            if (prio_conflict) {
                hw.next_exti_cfg_err = VSF_ERR_NONE; /* not consumed if rejected before hw */
                if (err == VSF_ERR_NONE) {
                    fprintf(stderr, "FAIL step=%" PRIu64 ": expected prio conflict rejection\n", step);
                    return 1;
                }
                cfg_reject++;
            } else if (inject_hw_fail) {
                if (err == VSF_ERR_NONE) {
                    fprintf(stderr, "FAIL step=%" PRIu64 ": expected hw fail propagation\n", step);
                    return 1;
                }
                cfg_reject++;
            } else {
                if (err != VSF_ERR_NONE) {
                    fprintf(stderr, "FAIL step=%" PRIu64 ": unexpected config failure %d\n", step, (int)err);
                    return 1;
                }
                ref.prio = prio;
                ref.pin_gen[pin] = gen;
                cfg_ok++;
            }
        } else if (op < 55u) {
            /* Enable or disable pin mask */
            vsf_gpio_pin_mask_t mask = (vsf_gpio_pin_mask_t)((r >> 8) & ((1u << MOCK_PIN_COUNT) - 1u));
            if (mask == 0) { continue; }
            if ((r >> 16) & 1u) {
                vsf_gpio_exti_irq_enable(&exti.use_as__vsf_gpio_t, mask);
                ref.en_mask |= mask;
            } else {
                vsf_gpio_exti_irq_disable(&exti.use_as__vsf_gpio_t, mask);
                ref.en_mask &= ~mask;
            }
        } else if (op < 90u) {
            /* Fire HW EXTI ISR on random pin subset */
            if (hw.exti_cfg.handler_fn == NULL) {
                continue;
            }
            vsf_gpio_pin_mask_t fire_mask = (vsf_gpio_pin_mask_t)(((r >> 8) & ((1u << MOCK_PIN_COUNT) - 1u)) & ref.en_mask);
            if (fire_mask == 0) {
                continue;
            }
            isr_fires++;
            hw.exti_cfg.handler_fn(hw.exti_cfg.target_ptr, &hw.use_as__vsf_gpio_t, fire_mask);
            for (int p = 0; p < MOCK_PIN_COUNT; p++) {
                if ((fire_mask & ((vsf_gpio_pin_mask_t)1 << p)) && ref.pin_gen[p] >= 0) {
                    ref.expected_hits[p]++;
                }
            }
        } else {
            /* Update pin mode via port_config_pins */
            int pin = (int)((r >> 8) % MOCK_PIN_COUNT);
            vsf_gpio_cfg_t pcfg = { .mode = VSF_GPIO_INPUT | VSF_GPIO_EXTI_MODE_RISING };
            vsf_gpio_port_config_pins(&exti.use_as__vsf_gpio_t, (vsf_gpio_pin_mask_t)(1u << pin), &pcfg);
        }

        if (s_torn_pair_err != 0) {
            fprintf(stderr, "FAIL step=%" PRIu64 ": torn (handler, target) pair detected!\n", step);
            return 1;
        }
        for (int p = 0; p < MOCK_PIN_COUNT; p++) {
            if (s_last_hits[p] != ref.expected_hits[p]) {
                fprintf(stderr, "DIVERGENCE step=%" PRIu64 " pin=%d: actual_hits=%d expected=%d\n",
                        step, p, s_last_hits[p], ref.expected_hits[p]);
                return 1;
            }
        }
    }

    /* Negative-domain check: out-of-range high pin_mask must not corrupt valid pins or abort */
    vsf_gpio_cfg_t saved_pin_cfg[MOCK_PIN_COUNT];
    vsf_gpio_irq_distributor_irq_t saved_irqs[MOCK_PIN_COUNT];
    memcpy(saved_pin_cfg, hw.pin_cfg, sizeof(saved_pin_cfg));
    memcpy(saved_irqs, irqs, sizeof(saved_irqs));
    vsf_gpio_pin_mask_t saved_dir_mask = hw.dir_mask;
    vsf_gpio_pin_mask_t saved_en_mask = hw.exti_en_mask;
    vsf_arch_prio_t saved_prio = exti.distributor.prio;

    vsf_gpio_pin_mask_t oob_mask = (vsf_gpio_pin_mask_t)1 << MOCK_PIN_COUNT;
    vsf_err_t oob_mode_err = VSF_ERR_NONE;
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        oob_mode_err = vsf_exti_gpio_config_mode(
            &exti, oob_mask, VSF_GPIO_INPUT | VSF_GPIO_EXTI_MODE_RISING);
    }
    g_vsf_test_catch_assert = false;
    if (oob_mode_err == VSF_ERR_NONE && g_vsf_test_assert_count == 0) {
        fprintf(stderr, "FAIL: out-of-range config_mode unexpectedly succeeded\n");
        return 1;
    }

    vsf_gpio_exti_irq_cfg_t oob_icfg = {
        .handler_fn = s_handlers[0],
        .target_ptr = &s_slots[0][0],
        .prio = (saved_prio != vsf_arch_prio_invalid) ? saved_prio : vsf_arch_prio_0,
    };
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_exti_gpio_config_pin(&exti, oob_mask, &oob_icfg);
    }
    g_vsf_test_catch_assert = false;

    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_exti_gpio_config_pin(&exti, (vsf_gpio_pin_mask_t)0, &oob_icfg);
    }
    g_vsf_test_catch_assert = false;
    if (g_vsf_test_assert_count == 0) {
        fprintf(stderr, "FAIL: zero pin_mask config_pin expected assert guard\n");
        return 1;
    }

    if (memcmp(saved_pin_cfg, hw.pin_cfg, sizeof(saved_pin_cfg)) != 0
        || memcmp(saved_irqs, irqs, sizeof(saved_irqs)) != 0
        || hw.dir_mask != saved_dir_mask
        || hw.exti_en_mask != saved_en_mask
        || exti.distributor.prio != saved_prio) {
        fprintf(stderr, "FAIL: out-of-range pin_mask corrupted valid pin state\n");
        return 1;
    }

    printf("PASS exti_gpio_diff: steps=%" PRIu64 " cfg_ok=%" PRIu64 " cfg_reject=%" PRIu64 " isr_fires=%" PRIu64 " neg_oob=ok\n",
           total_steps, cfg_ok, cfg_reject, isr_fires);
    return 0;
}
