#include "hal/driver/driver.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct mock_tg_timer_t {
    vsf_timer_t use_as__vsf_timer_t;
    vsf_timer_cfg_t cfg;
    vsf_timer_irq_mask_t enabled_irq;
    uint64_t now_tick;
    uint64_t deadline;
    uint32_t last_period;
    int init_cnt;
    int fini_cnt;
    int enable_cnt;
    int disable_cnt;
    int set_period_cnt;
    bool hw_enabled;
    bool armed;
    bool fail_next_init;
} mock_tg_timer_t;

typedef struct sim_edge_t {
    uint64_t tick;
    vsf_gpio_pin_mask_t mask;
    vsf_gpio_pin_mask_t value;
} sim_edge_t;

typedef struct mock_tg_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_pin_mask_t last_mask;
    vsf_gpio_pin_mask_t last_value;
    vsf_gpio_pin_mask_t cur_levels;
    int write_cnt;
    uint32_t edge_cnt;
    sim_edge_t edges[256];
} mock_tg_gpio_t;

static vsf_err_t mock_timer_init(vsf_timer_t *timer_ptr, vsf_timer_cfg_t *cfg_ptr)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->init_cnt++;
    if (t->fail_next_init) {
        t->fail_next_init = false;
        return VSF_ERR_FAIL;
    }
    t->cfg = *cfg_ptr;
    t->now_tick = 0u;
    t->deadline = 0u;
    t->armed = false;
    t->hw_enabled = false;
    return VSF_ERR_NONE;
}

static void mock_timer_fini(vsf_timer_t *timer_ptr)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->hw_enabled = false;
    t->armed = false;
    t->fini_cnt++;
}

static fsm_rt_t mock_timer_enable(vsf_timer_t *timer_ptr)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->hw_enabled = true;
    t->enable_cnt++;
    return fsm_rt_cpl;
}

static fsm_rt_t mock_timer_disable(vsf_timer_t *timer_ptr)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->hw_enabled = false;
    t->armed = false;
    t->disable_cnt++;
    return fsm_rt_cpl;
}

static void mock_timer_irq_enable(vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->enabled_irq |= irq_mask;
}

static vsf_err_t mock_timer_set_period(vsf_timer_t *timer_ptr, uint32_t period)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->last_period = period;
    t->set_period_cnt++;
    if (period > 0u) {
        t->armed = true;
        t->deadline = t->now_tick + period;
    } else {
        t->armed = false;
    }
    return VSF_ERR_NONE;
}

static mock_tg_timer_t *s_sim_clock_timer = NULL;

static void mock_gpio_record_edge(mock_tg_gpio_t *g, uint64_t tick,
                                  vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value)
{
    g->cur_levels = (g->cur_levels & ~pin_mask) | (value & pin_mask);
    if (g->edge_cnt < 256u) {
        g->edges[g->edge_cnt++] = (sim_edge_t){
            .tick = tick,
            .mask = pin_mask,
            .value = value,
        };
    }
}

static void mock_gpio_write(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value)
{
    mock_tg_gpio_t *g = (mock_tg_gpio_t *)gpio_ptr;
    uint64_t tick = (s_sim_clock_timer != NULL) ? s_sim_clock_timer->now_tick : 0u;
    g->last_mask = pin_mask;
    g->last_value = value;
    g->write_cnt++;
    mock_gpio_record_edge(g, tick, pin_mask, value);
}

static const vsf_timer_op_t s_mock_timer_op = {
    .init = mock_timer_init,
    .fini = mock_timer_fini,
    .enable = mock_timer_enable,
    .disable = mock_timer_disable,
    .irq_enable = mock_timer_irq_enable,
    .set_period = mock_timer_set_period,
};

static const vsf_gpio_op_t s_mock_gpio_op = {
    .write = mock_gpio_write,
};

static uint_fast8_t s_gpio_levels[16];
static int s_gpio_call_cnt = 0;
static mock_tg_gpio_t *s_sim_single_gpio = NULL;

static void mock_gpio_control(uint_fast8_t value)
{
    uint_fast8_t lvl = value ? 1u : 0u;
    if (s_gpio_call_cnt < 16) {
        s_gpio_levels[s_gpio_call_cnt] = lvl;
    }
    s_gpio_call_cnt++;
    if (s_sim_single_gpio != NULL) {
        uint64_t tick = (s_sim_clock_timer != NULL) ? s_sim_clock_timer->now_tick : 0u;
        mock_gpio_record_edge(s_sim_single_gpio, tick, 1u, lvl);
    }
}

static bool sim_step(mock_tg_timer_t *t, mock_tg_gpio_t *g,
                     uint64_t high_ticks[8], uint64_t low_ticks[8], uint8_t ch_num)
{
    if (!t->hw_enabled || !t->armed) {
        return false;
    }
    uint64_t dt = t->deadline - t->now_tick;
    for (uint8_t ch = 0; ch < ch_num; ch++) {
        if ((g->cur_levels & ((vsf_gpio_pin_mask_t)1u << ch)) != 0u) {
            high_ticks[ch] += dt;
        } else {
            low_ticks[ch] += dt;
        }
    }
    t->now_tick = t->deadline;
    t->armed = false;
    t->cfg.isr.handler_fn(t->cfg.isr.target_ptr, &t->use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    return true;
}

static void sim_run_until(mock_tg_timer_t *t, mock_tg_gpio_t *g, uint64_t end_tick,
                          uint64_t high_ticks[8], uint64_t low_ticks[8], uint8_t ch_num)
{
    while (t->hw_enabled && t->armed && t->deadline <= end_tick) {
        sim_step(t, g, high_ticks, low_ticks, ch_num);
    }
    if (end_tick > t->now_tick) {
        uint64_t rem = end_tick - t->now_tick;
        for (uint8_t ch = 0; ch < ch_num; ch++) {
            if ((g->cur_levels & ((vsf_gpio_pin_mask_t)1u << ch)) != 0u) {
                high_ticks[ch] += rem;
            } else {
                low_ticks[ch] += rem;
            }
        }
        t->now_tick = end_tick;
    }
}

static int test_single_pwm_init_and_waveform(void)
{
    mock_tg_timer_t timer = { .use_as__vsf_timer_t = { .op = &s_mock_timer_op } };
    s_gpio_call_cnt = 0;
    s_sim_clock_timer = NULL;
    s_sim_single_gpio = NULL;
    memset(s_gpio_levels, 0xFF, sizeof(s_gpio_levels));

    describe_timer_gpio_single_pwm(pwm, &timer.use_as__vsf_timer_t, mock_gpio_control);

    vsf_pwm_cfg_t cfg = { .freq = 1000000u };
    assert(vsf_pwm_init(&pwm.vsf_pwm, &cfg) == VSF_ERR_NONE);
    assert(timer.init_cnt == 1 && timer.cfg.period == 0 && timer.cfg.freq == 1000000u);
    assert(timer.cfg.isr.handler_fn != NULL && timer.cfg.isr.prio == vsf_arch_prio_highest);
    assert((timer.enabled_irq & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0);
    assert(vsf_pwm_get_freq(&pwm.vsf_pwm) == 1000000u);

    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 30) == VSF_ERR_NONE);
    assert(vsf_pwm_enable(&pwm.vsf_pwm) == fsm_rt_cpl);
    assert(timer.enable_cnt == 1 && s_gpio_call_cnt == 1 && s_gpio_levels[0] == 0 && timer.last_period == 30);

    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    assert(s_gpio_call_cnt == 2 && s_gpio_levels[1] == 1 && timer.last_period == 70);

    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    assert(s_gpio_call_cnt == 3 && s_gpio_levels[2] == 0 && timer.last_period == 30);

    /* 100% and 0% duty cycle transitions */
    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 100) == VSF_ERR_NONE);
    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    assert(timer.last_period == 0 && s_gpio_levels[4] == 1);
    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 0) == VSF_ERR_NONE);
    assert(timer.last_period == 0 && s_gpio_levels[5] == 0);
    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 40) == VSF_ERR_NONE);
    assert(timer.last_period == 40 && s_gpio_levels[6] == 0);

    int prev_gpio_cnt = s_gpio_call_cnt;
    assert(vsf_pwm_disable(&pwm.vsf_pwm) == fsm_rt_cpl && timer.disable_cnt == 1);
    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    assert(s_gpio_call_cnt == prev_gpio_cnt);
    vsf_pwm_fini(&pwm.vsf_pwm);
    assert(timer.fini_cnt == 1);

    printf("PASS timer_gpio_pwm_single\n");
    return 0;
}

static int test_multi_pwm_init_and_lifecycle(void)
{
    mock_tg_timer_t timer = { .use_as__vsf_timer_t = { .op = &s_mock_timer_op } };
    mock_tg_gpio_t gpio = { .use_as__vsf_gpio_t = { .op = &s_mock_gpio_op } };
    s_sim_clock_timer = NULL;
    describe_timer_gpio_multi_pwm(mpwm, &timer.use_as__vsf_timer_t, &gpio.use_as__vsf_gpio_t, 0, 2);

    vsf_pwm_cfg_t cfg = { .freq = 2000000u };
    assert(vsf_pwm_init(&mpwm.vsf_pwm, &cfg) == VSF_ERR_NONE);
    assert(timer.init_cnt == 1 && timer.cfg.period == 0 && timer.cfg.freq == 2000000u);
    assert(timer.cfg.isr.handler_fn != NULL && timer.cfg.isr.prio == vsf_arch_prio_highest);
    assert((timer.enabled_irq & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0);
    assert(vsf_pwm_get_freq(&mpwm.vsf_pwm) == 2000000u);

    assert(vsf_pwm_set(&mpwm.vsf_pwm, 0, 100, 30) == VSF_ERR_NONE);
    assert(vsf_pwm_set(&mpwm.vsf_pwm, 1, 100, 70) == VSF_ERR_NONE);
    assert(vsf_pwm_enable(&mpwm.vsf_pwm) == fsm_rt_cpl && timer.enable_cnt == 1);
    assert(gpio.last_mask == 0x5u && gpio.last_value == 0x5u && timer.last_period == 30);

    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    assert(gpio.last_mask == 0x5u && gpio.last_value == 0x4u && timer.last_period == 40);

    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    assert(gpio.last_mask == 0x5u && gpio.last_value == 0x0u && timer.last_period == 30);

    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    assert(gpio.last_mask == 0x5u && gpio.last_value == 0x5u && timer.last_period == 30);

    assert(vsf_pwm_disable(&mpwm.vsf_pwm) == fsm_rt_cpl && timer.disable_cnt == 1);
    vsf_pwm_fini(&mpwm.vsf_pwm);
    assert(timer.fini_cnt == 1);

    printf("PASS timer_gpio_pwm_multi\n");
    return 0;
}

static int test_sim_single_pwm_waveform(void)
{
    mock_tg_timer_t timer = { .use_as__vsf_timer_t = { .op = &s_mock_timer_op } };
    mock_tg_gpio_t gpio = { .use_as__vsf_gpio_t = { .op = &s_mock_gpio_op } };
    s_sim_clock_timer = &timer;
    s_sim_single_gpio = &gpio;
    s_gpio_call_cnt = 0;

    describe_timer_gpio_single_pwm(pwm, &timer.use_as__vsf_timer_t, mock_gpio_control);
    pwm.reverse = true; /* Phase-1 (pulse) is HIGH, phase-2 (period - pulse) is LOW */

    vsf_pwm_cfg_t cfg = { .freq = 1000000u };
    assert(vsf_pwm_init(&pwm.vsf_pwm, &cfg) == VSF_ERR_NONE);
    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 0) == VSF_ERR_NONE);
    assert(vsf_pwm_enable(&pwm.vsf_pwm) == fsm_rt_cpl);
    assert(!timer.armed && gpio.cur_levels == 1u);

    uint64_t hi[8] = { 0 }, lo[8] = { 0 };
    sim_run_until(&timer, &gpio, 200u, hi, lo, 1u);
    assert(hi[0] == 200u && lo[0] == 0u);

    /* 0% -> 25%: run 22 full cycles and verify 0-tick error on every cycle */
    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 25) == VSF_ERR_NONE);
    assert(timer.armed && gpio.cur_levels == 1u);
    for (int cyc = 0; cyc < 22; cyc++) {
        uint64_t chi[8] = { 0 }, clo[8] = { 0 };
        uint64_t base = timer.now_tick;
        sim_run_until(&timer, &gpio, base + 100u, chi, clo, 1u);
        assert(chi[0] == 25u && clo[0] == 75u && (chi[0] + clo[0]) == 100u);
    }

    /* 25% -> 100% -> 50% -> 0% transitions on virtual timeline */
    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 100) == VSF_ERR_NONE);
    uint64_t base = timer.now_tick;
    sim_run_until(&timer, &gpio, base + 200u, hi, lo, 1u);
    assert(!timer.armed && gpio.cur_levels == 0u);

    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 50) == VSF_ERR_NONE);
    assert(timer.armed && gpio.cur_levels == 1u);
    for (int cyc = 0; cyc < 4; cyc++) {
        uint64_t chi[8] = { 0 }, clo[8] = { 0 };
        base = timer.now_tick;
        sim_run_until(&timer, &gpio, base + 100u, chi, clo, 1u);
        assert(chi[0] == 50u && clo[0] == 50u);
    }

    assert(vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 0) == VSF_ERR_NONE);
    base = timer.now_tick;
    sim_run_until(&timer, &gpio, base + 100u, hi, lo, 1u);
    assert(!timer.armed && gpio.cur_levels == 1u);

    uint32_t edges_before_disable = gpio.edge_cnt;
    assert(vsf_pwm_disable(&pwm.vsf_pwm) == fsm_rt_cpl && !timer.hw_enabled && !timer.armed);
    base = timer.now_tick;
    sim_run_until(&timer, &gpio, base + 1000u, hi, lo, 1u);
    assert(gpio.edge_cnt == edges_before_disable);

    vsf_pwm_fini(&pwm.vsf_pwm);
    s_sim_clock_timer = NULL;
    s_sim_single_gpio = NULL;
    printf("PASS timer_gpio_pwm_sim_single\n");
    return 0;
}

static int test_sim_multi_pwm_waveform(void)
{
    mock_tg_timer_t timer = { .use_as__vsf_timer_t = { .op = &s_mock_timer_op } };
    mock_tg_gpio_t gpio = { .use_as__vsf_gpio_t = { .op = &s_mock_gpio_op } };
    s_sim_clock_timer = &timer;
    s_sim_single_gpio = NULL;

    /* 5 channels: CH0=0%, CH1=1-tick, CH2=25%, CH3=50%(reverse=1), CH4=100% */
    describe_timer_gpio_multi_pwm(mpwm, &timer.use_as__vsf_timer_t, &gpio.use_as__vsf_gpio_t,
                                  0, 1, 2, (uint8_t)(3u | (1u << 7)), 4);

    vsf_pwm_cfg_t cfg = { .freq = 1000000u };
    assert(vsf_pwm_init(&mpwm.vsf_pwm, &cfg) == VSF_ERR_NONE);
    assert(vsf_pwm_set(&mpwm.vsf_pwm, 0, 100, 0) == VSF_ERR_NONE);
    assert(vsf_pwm_set(&mpwm.vsf_pwm, 1, 100, 1) == VSF_ERR_NONE);
    assert(vsf_pwm_set(&mpwm.vsf_pwm, 2, 100, 25) == VSF_ERR_NONE);
    assert(vsf_pwm_set(&mpwm.vsf_pwm, 3, 100, 50) == VSF_ERR_NONE);
    assert(vsf_pwm_set(&mpwm.vsf_pwm, 4, 100, 100) == VSF_ERR_NONE);
    assert(vsf_pwm_enable(&mpwm.vsf_pwm) == fsm_rt_cpl);

    const uint64_t exp_hi[5] = { 0u, 1u, 25u, 50u, 100u };
    for (int cyc = 0; cyc < 5; cyc++) {
        uint64_t chi[8] = { 0 }, clo[8] = { 0 };
        uint64_t base = timer.now_tick;
        sim_run_until(&timer, &gpio, base + 100u, chi, clo, 5u);
        for (uint8_t ch = 0; ch < 5; ch++) {
            assert(chi[ch] == exp_hi[ch] && clo[ch] == (100u - exp_hi[ch]));
        }
    }

    /* Mid-cycle dynamic duty change on CH2 (25 -> 60) after 1-tick CH1 edge */
    uint64_t chi[8] = { 0 }, clo[8] = { 0 };
    uint64_t cyc_start = timer.now_tick;
    assert(sim_step(&timer, &gpio, chi, clo, 5u));
    assert(timer.now_tick == cyc_start + 1u);
    assert(vsf_pwm_set(&mpwm.vsf_pwm, 2, 100, 60) == VSF_ERR_NONE);
    sim_run_until(&timer, &gpio, cyc_start + 100u, chi, clo, 5u);
    assert(chi[2] == 25u && clo[2] == 75u); /* Current cycle preserves shadow=25 */

    memset(chi, 0, sizeof(chi));
    memset(clo, 0, sizeof(clo));
    sim_run_until(&timer, &gpio, timer.now_tick + 100u, chi, clo, 5u);
    assert(chi[0] == 0u && chi[1] == 1u && chi[2] == 60u && chi[3] == 50u && chi[4] == 100u);

    uint32_t edges_before = gpio.edge_cnt;
    assert(vsf_pwm_disable(&mpwm.vsf_pwm) == fsm_rt_cpl && !timer.hw_enabled && !timer.armed);
    sim_run_until(&timer, &gpio, timer.now_tick + 500u, chi, clo, 5u);
    assert(gpio.edge_cnt == edges_before);

    vsf_pwm_fini(&mpwm.vsf_pwm);
    s_sim_clock_timer = NULL;
    printf("PASS timer_gpio_pwm_sim_multi\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_single_pwm_init_and_waveform() | test_multi_pwm_init_and_lifecycle() |
               test_sim_single_pwm_waveform() | test_sim_multi_pwm_waveform();
    }
    if (strcmp(argv[1], "single") == 0) {
        return test_single_pwm_init_and_waveform();
    }
    if (strcmp(argv[1], "multi") == 0) {
        return test_multi_pwm_init_and_lifecycle();
    }
    if (strcmp(argv[1], "sim_single") == 0) {
        return test_sim_single_pwm_waveform();
    }
    if (strcmp(argv[1], "sim_multi") == 0) {
        return test_sim_multi_pwm_waveform();
    }
    return 2;
}
