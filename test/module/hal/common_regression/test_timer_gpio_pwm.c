#include "hal/driver/driver.h"
#include <stdio.h>
#include <string.h>

typedef struct mock_tg_timer_t {
    vsf_timer_t use_as__vsf_timer_t;
    vsf_timer_cfg_t cfg;
    vsf_timer_irq_mask_t enabled_irq;
    uint32_t last_period;
    int init_cnt;
    int fini_cnt;
    int enable_cnt;
    int disable_cnt;
    int set_period_cnt;
    bool fail_next_init;
} mock_tg_timer_t;

static vsf_err_t mock_timer_init(vsf_timer_t *timer_ptr, vsf_timer_cfg_t *cfg_ptr)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->init_cnt++;
    if (t->fail_next_init) {
        t->fail_next_init = false;
        return VSF_ERR_FAIL;
    }
    t->cfg = *cfg_ptr;
    return VSF_ERR_NONE;
}

static void mock_timer_fini(vsf_timer_t *timer_ptr)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->fini_cnt++;
}

static fsm_rt_t mock_timer_enable(vsf_timer_t *timer_ptr)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
    t->enable_cnt++;
    return fsm_rt_cpl;
}

static fsm_rt_t mock_timer_disable(vsf_timer_t *timer_ptr)
{
    mock_tg_timer_t *t = (mock_tg_timer_t *)timer_ptr;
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
    return VSF_ERR_NONE;
}

static const vsf_timer_op_t s_mock_timer_op = {
    .init = mock_timer_init,
    .fini = mock_timer_fini,
    .enable = mock_timer_enable,
    .disable = mock_timer_disable,
    .irq_enable = mock_timer_irq_enable,
    .set_period = mock_timer_set_period,
};

static uint_fast8_t s_gpio_levels[16];
static int s_gpio_call_cnt = 0;

static void mock_gpio_control(uint_fast8_t value)
{
    if (s_gpio_call_cnt < 16) {
        s_gpio_levels[s_gpio_call_cnt] = value ? 1u : 0u;
    }
    s_gpio_call_cnt++;
}

static int test_single_pwm_init_and_waveform(void)
{
    mock_tg_timer_t timer;
    memset(&timer, 0, sizeof(timer));
    timer.use_as__vsf_timer_t.op = &s_mock_timer_op;

    s_gpio_call_cnt = 0;
    memset(s_gpio_levels, 0xFF, sizeof(s_gpio_levels));

    describe_timer_gpio_single_pwm(pwm, &timer.use_as__vsf_timer_t, mock_gpio_control);

    vsf_pwm_cfg_t cfg = {
        .freq = 1000000u,
    };
    if (vsf_pwm_init(&pwm.vsf_pwm, &cfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[init]\n");
        return 1;
    }
    if (timer.init_cnt != 1 || timer.cfg.period != 0 || timer.cfg.freq != 1000000u ||
        timer.cfg.isr.handler_fn == NULL || timer.cfg.isr.prio != vsf_arch_prio_highest ||
        !(timer.enabled_irq & VSF_TIMER_IRQ_MASK_OVERFLOW) ||
        vsf_pwm_get_freq(&pwm.vsf_pwm) != 1000000u) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[timer_cfg]: init=%d period=%u freq=%u prio=%d irq=0x%x\n",
                timer.init_cnt, (unsigned)timer.cfg.period, (unsigned)timer.cfg.freq,
                (int)timer.cfg.isr.prio, (unsigned)timer.enabled_irq);
        return 1;
    }

    if (vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 30) != VSF_ERR_NONE ||
        vsf_pwm_enable(&pwm.vsf_pwm) != fsm_rt_cpl) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[set_enable]\n");
        return 1;
    }
    if (timer.enable_cnt != 1 || s_gpio_call_cnt != 1 || s_gpio_levels[0] != 0 ||
        timer.last_period != 30) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[start_edge]: en=%d calls=%d lvl0=%u period=%u\n",
                timer.enable_cnt, s_gpio_call_cnt, (unsigned)s_gpio_levels[0],
                (unsigned)timer.last_period);
        return 1;
    }

    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t,
                             VSF_TIMER_IRQ_MASK_OVERFLOW);
    if (s_gpio_call_cnt != 2 || s_gpio_levels[1] != 1 || timer.last_period != 70) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[mid_edge]: calls=%d lvl1=%u period=%u\n",
                s_gpio_call_cnt, (unsigned)s_gpio_levels[1], (unsigned)timer.last_period);
        return 1;
    }

    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t,
                             VSF_TIMER_IRQ_MASK_OVERFLOW);
    if (s_gpio_call_cnt != 3 || s_gpio_levels[2] != 0 || timer.last_period != 30) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[next_cycle]: calls=%d lvl2=%u period=%u\n",
                s_gpio_call_cnt, (unsigned)s_gpio_levels[2], (unsigned)timer.last_period);
        return 1;
    }

    if (vsf_pwm_set(&pwm.vsf_pwm, 0, 100, 100) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[full_duty_set]\n");
        return 1;
    }
    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t,
                             VSF_TIMER_IRQ_MASK_OVERFLOW);
    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t,
                             VSF_TIMER_IRQ_MASK_OVERFLOW);
    if (timer.last_period != 0 || s_gpio_levels[4] != 1) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[full_duty]: period=%u lvl=%u\n",
                (unsigned)timer.last_period, (unsigned)s_gpio_levels[4]);
        return 1;
    }

    if (vsf_pwm_disable(&pwm.vsf_pwm) != fsm_rt_cpl) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[disable]\n");
        return 1;
    }
    vsf_pwm_fini(&pwm.vsf_pwm);
    if (timer.fini_cnt != 1) {
        fprintf(stderr, "FAIL timer_gpio_pwm_single[fini]\n");
        return 1;
    }

    printf("PASS timer_gpio_pwm_single\n");
    return 0;
}

static int test_multi_pwm_init_and_lifecycle(void)
{
    mock_tg_timer_t timer;
    memset(&timer, 0, sizeof(timer));
    timer.use_as__vsf_timer_t.op = &s_mock_timer_op;

    vsf_gpio_t dummy_gpio = { 0 };
    describe_timer_gpio_multi_pwm(mpwm, &timer.use_as__vsf_timer_t, &dummy_gpio, 0, 1);

    vsf_pwm_cfg_t cfg = {
        .freq = 2000000u,
    };
    if (vsf_pwm_init(&mpwm.vsf_pwm, &cfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL timer_gpio_pwm_multi[init]\n");
        return 1;
    }
    if (timer.init_cnt != 1 || timer.cfg.period != 0 || timer.cfg.freq != 2000000u ||
        timer.cfg.isr.handler_fn == NULL || timer.cfg.isr.prio != vsf_arch_prio_highest ||
        vsf_pwm_get_freq(&mpwm.vsf_pwm) != 2000000u) {
        fprintf(stderr, "FAIL timer_gpio_pwm_multi[timer_cfg]: init=%d freq=%u prio=%d\n",
                timer.init_cnt, (unsigned)timer.cfg.freq, (int)timer.cfg.isr.prio);
        return 1;
    }

    if (vsf_pwm_set(&mpwm.vsf_pwm, 0, 100, 50) != VSF_ERR_NONE ||
        vsf_pwm_enable(&mpwm.vsf_pwm) != fsm_rt_cpl || timer.enable_cnt != 1 ||
        vsf_pwm_disable(&mpwm.vsf_pwm) != fsm_rt_cpl || timer.disable_cnt != 1) {
        fprintf(stderr, "FAIL timer_gpio_pwm_multi[en_dis]: en=%d dis=%d\n",
                timer.enable_cnt, timer.disable_cnt);
        return 1;
    }
    vsf_pwm_fini(&mpwm.vsf_pwm);
    if (timer.fini_cnt != 1) {
        fprintf(stderr, "FAIL timer_gpio_pwm_multi[fini]\n");
        return 1;
    }

    printf("PASS timer_gpio_pwm_multi\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_single_pwm_init_and_waveform() | test_multi_pwm_init_and_lifecycle();
    }
    if (strcmp(argv[1], "single") == 0) {
        return test_single_pwm_init_and_waveform();
    }
    if (strcmp(argv[1], "multi") == 0) {
        return test_multi_pwm_init_and_lifecycle();
    }
    return 2;
}
