/* @cbmc-json {"name": "vsf_hal_timer_gpio_pwm", "group": "hal", "sources": ["source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c"], "flags": ["-DVSF_HAL_USE_TIMER_GPIO_PWM=ENABLED", "-DVSF_TIMER_GPIO_PWM_CFG_MULTI_CLASS=DISABLED", "-Dvsf_arch_prio_highest=vsf_arch_prio_1", "-std=gnu11"], "unwind": 3, "cfg": "hal", "lower_plooc": true, "mutants": [{"name": "single_zero_pulse_arms_timer", "file": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "find": "if ((0 == pwm_ptr->pulse_shadow) || (pwm_ptr->pulse_shadow >= pwm_ptr->period_shadow)) {", "replace": "if (pwm_ptr->pulse_shadow >= pwm_ptr->period_shadow) {"}, {"name": "single_disable_omit_timer_disable", "file": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "find": "    if (pwm_ptr->enabled) {\n        pwm_ptr->enabled = false;\n        pwm_ptr->timer_started = false;\n        pwm_ptr->update_egde = false;\n        vsf_timer_disable(pwm_ptr->timer);\n    }", "replace": "    if (pwm_ptr->enabled) {\n        pwm_ptr->enabled = false;\n    }"}, {"name": "multi_drop_pulse_store", "file": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "find": "    pwm_ptr->period = period;\n    pwm_ptr->channels[channel].pulse = pulse;", "replace": "    pwm_ptr->period = period;"}]} */
/* Direct-link CBMC proof for real VSF HAL Timer+GPIO PWM driver:
 *   - source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c
 *   - source/hal/driver/common/pwm/pwm_common.c
 *
 * Verifies:
 *   1. Single-PWM init/enable/disable/fini lifecycle, 0% and 100% duty cycle
 *      edge cases (no timer-period-0 deadlock), active waveform toggling,
 *      no uint32_t underflow on period - pulse, and stray ISR suppression.
 *   2. Multi-PWM multi-channel pin toggling, period consistency, edge delta
 *      sum == period invariant, and 0%/100%/reverse polarity handling.
 *   3. Balanced interrupt protection (zero lock leaks).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_PWM_CFG_FUNCTION_RENAME               DISABLED
#define VSF_TIMER_CFG_FUNCTION_RENAME             DISABLED
#define VSF_GPIO_CFG_FUNCTION_RENAME              DISABLED
#define __VSF_HAL_TIMER_GPIO_PWM_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include "hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.h"

#define VSF_CBMC_PRIO_PREEMPT_IMPL
#include "../../common/vsf_cbmc_prio_preempt.h"

extern vsf_err_t vsf_timer_gpio_single_pwm_init(vsf_timer_gpio_single_pwm_t *pwm_ptr, vsf_pwm_cfg_t *cfg_ptr);
extern void vsf_timer_gpio_single_pwm_fini(vsf_timer_gpio_single_pwm_t *pwm_ptr);
extern fsm_rt_t vsf_timer_gpio_single_pwm_enable(vsf_timer_gpio_single_pwm_t *pwm_ptr);
extern fsm_rt_t vsf_timer_gpio_single_pwm_disable(vsf_timer_gpio_single_pwm_t *pwm_ptr);
extern vsf_err_t vsf_timer_gpio_single_pwm_set(vsf_timer_gpio_single_pwm_t *pwm_ptr, uint8_t channel,
                                               uint32_t period, uint32_t pulse);
extern uint32_t vsf_timer_gpio_single_pwm_get_freq(vsf_timer_gpio_single_pwm_t *pwm_ptr);

extern vsf_err_t vsf_timer_gpio_multi_pwm_init(vsf_timer_gpio_multi_pwm_t *pwm_ptr, vsf_pwm_cfg_t *cfg_ptr);
extern void vsf_timer_gpio_multi_pwm_fini(vsf_timer_gpio_multi_pwm_t *pwm_ptr);
extern fsm_rt_t vsf_timer_gpio_multi_pwm_enable(vsf_timer_gpio_multi_pwm_t *pwm_ptr);
extern fsm_rt_t vsf_timer_gpio_multi_pwm_disable(vsf_timer_gpio_multi_pwm_t *pwm_ptr);
extern vsf_err_t vsf_timer_gpio_multi_pwm_set(vsf_timer_gpio_multi_pwm_t *pwm_ptr, uint8_t channel,
                                              uint32_t period, uint32_t pulse);
extern uint32_t vsf_timer_gpio_multi_pwm_get_freq(vsf_timer_gpio_multi_pwm_t *pwm_ptr);

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)vsf_cbmc_protect_raise(VSF_CBMC_PRIO_INT);
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    vsf_gint_state_t prev = (vsf_gint_state_t)vsf_cbmc_prio_cur();
    vsf_cbmc_protect_restore((vsf_cbmc_prio_t)level);
    return prev;
}

typedef struct cbmc_tg_timer_t {
    vsf_timer_t use_as__vsf_timer_t;
    vsf_timer_cfg_t cfg;
    vsf_timer_irq_mask_t enabled_irq;
    uint32_t last_period;
    uint32_t init_cnt;
    uint32_t fini_cnt;
    uint32_t enable_cnt;
    uint32_t disable_cnt;
    uint32_t set_period_cnt;
    bool fail_init;
    bool hw_enabled;
} cbmc_tg_timer_t;

typedef struct cbmc_tg_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_pin_mask_t last_mask;
    vsf_gpio_pin_mask_t last_value;
    uint32_t write_cnt;
} cbmc_tg_gpio_t;

vsf_err_t (vsf_timer_init)(vsf_timer_t *timer_ptr, vsf_timer_cfg_t *cfg_ptr)
{
    cbmc_tg_timer_t *t = (cbmc_tg_timer_t *)timer_ptr;
    t->init_cnt++;
    if (t->fail_init) {
        return VSF_ERR_FAIL;
    }
    t->cfg = *cfg_ptr;
    return VSF_ERR_NONE;
}

void (vsf_timer_fini)(vsf_timer_t *timer_ptr)
{
    cbmc_tg_timer_t *t = (cbmc_tg_timer_t *)timer_ptr;
    t->fini_cnt++;
}

fsm_rt_t (vsf_timer_enable)(vsf_timer_t *timer_ptr)
{
    cbmc_tg_timer_t *t = (cbmc_tg_timer_t *)timer_ptr;
    t->enable_cnt++;
    t->hw_enabled = true;
    return fsm_rt_cpl;
}

fsm_rt_t (vsf_timer_disable)(vsf_timer_t *timer_ptr)
{
    cbmc_tg_timer_t *t = (cbmc_tg_timer_t *)timer_ptr;
    t->disable_cnt++;
    t->hw_enabled = false;
    return fsm_rt_cpl;
}

void (vsf_timer_irq_enable)(vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    cbmc_tg_timer_t *t = (cbmc_tg_timer_t *)timer_ptr;
    t->enabled_irq |= irq_mask;
}

vsf_err_t (vsf_timer_set_period)(vsf_timer_t *timer_ptr, uint32_t period)
{
    cbmc_tg_timer_t *t = (cbmc_tg_timer_t *)timer_ptr;
    t->last_period = period;
    t->set_period_cnt++;
    return VSF_ERR_NONE;
}

void (vsf_gpio_write)(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value)
{
    cbmc_tg_gpio_t *g = (cbmc_tg_gpio_t *)gpio_ptr;
    g->last_mask = pin_mask;
    g->last_value = value;
    g->write_cnt++;
}

static uint_fast8_t s_single_pin_level = 0u;
static uint32_t s_single_gpio_calls = 0u;

static void __cbmc_single_gpio_control(uint_fast8_t value)
{
    s_single_pin_level = value ? 1u : 0u;
    s_single_gpio_calls++;
}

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

static void __verify_single_pwm(void)
{
    cbmc_tg_timer_t timer = {
        .fail_init = __nondet_bool(),
    };
    bool rev = __nondet_bool();
    s_single_pin_level = 0u;
    s_single_gpio_calls = 0u;

    vsf_timer_gpio_single_pwm_t pwm = {
        .timer = &timer.use_as__vsf_timer_t,
        .gpio_control = __cbmc_single_gpio_control,
        .reverse = rev,
    };

    uint32_t freq = __nondet_bool() ? 1000000u : 2000000u;
    vsf_pwm_cfg_t cfg = { .freq = freq };

    vsf_err_t err = vsf_timer_gpio_single_pwm_init(&pwm, &cfg);
    if (timer.fail_init) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "timer init failure propagates");
        return;
    }

    __CPROVER_assert(err == VSF_ERR_NONE, "single_pwm init succeeds");
    __CPROVER_assert(timer.cfg.period == 0u && timer.cfg.freq == freq, "timer init config matches");
    __CPROVER_assert(timer.cfg.isr.handler_fn != NULL && timer.cfg.isr.prio == vsf_arch_prio_highest,
                     "timer ISR handler and prio configured");
    __CPROVER_assert((timer.enabled_irq & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0u, "overflow IRQ enabled");
    __CPROVER_assert(vsf_timer_gpio_single_pwm_get_freq(&pwm) == freq, "get_freq returns configured freq");

    uint32_t period = __nondet_u8();
    uint32_t pulse = __nondet_u8();
    __CPROVER_assume(period <= 16u && pulse <= period);

    __CPROVER_assert(vsf_timer_gpio_single_pwm_set(&pwm, 0u, period, pulse) == VSF_ERR_NONE, "single_pwm set succeeds");
    __CPROVER_assert(vsf_timer_gpio_single_pwm_enable(&pwm) == fsm_rt_cpl, "single_pwm enable succeeds");
    __CPROVER_assert(timer.hw_enabled && timer.enable_cnt == 1u, "underlying timer enabled");

    uint_fast8_t inactive_lvl = rev ? 1u : 0u;
    uint_fast8_t active_lvl = rev ? 0u : 1u;

    if (period == 0u || pulse == 0u) {
        __CPROVER_assert(s_single_pin_level == inactive_lvl, "0% duty outputs inactive level");
        __CPROVER_assert(timer.last_period == 0u && !pwm.timer_started, "0% duty stops timer without deadlock");

        /* Transition from 0% duty to active PWM while enabled must re-arm timer */
        __CPROVER_assert(vsf_timer_gpio_single_pwm_set(&pwm, 0u, 100u, 40u) == VSF_ERR_NONE, "recover from 0% set");
        __CPROVER_assert(pwm.timer_started && timer.last_period == 40u && s_single_pin_level == inactive_lvl,
                         "0% -> 40/100 transition re-arms timer");
    } else if (pulse == period) {
        __CPROVER_assert(s_single_pin_level == active_lvl, "100% duty outputs active level");
        __CPROVER_assert(timer.last_period == 0u && !pwm.timer_started, "100% duty stops timer");
    } else {
        __CPROVER_assert(pwm.timer_started && timer.last_period == pulse, "active PWM phase 1 arms pulse");
        __CPROVER_assert(s_single_pin_level == inactive_lvl, "active PWM phase 1 level matches");

        timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
        __CPROVER_assert(timer.last_period == period - pulse, "active PWM phase 2 arms period - pulse");
        __CPROVER_assert(s_single_pin_level == active_lvl, "active PWM phase 2 toggles level");

        timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
        __CPROVER_assert(timer.last_period == pulse, "active PWM wraps back to phase 1");
        __CPROVER_assert(s_single_pin_level == inactive_lvl, "active PWM wraps level back");
    }

    __CPROVER_assert(vsf_timer_gpio_single_pwm_disable(&pwm) == fsm_rt_cpl, "single_pwm disable succeeds");
    __CPROVER_assert(!timer.hw_enabled && timer.disable_cnt == 1u && !pwm.timer_started,
                     "single_pwm disable stops timer and clears timer_started");

    uint32_t calls_before = s_single_gpio_calls;
    uint32_t periods_before = timer.set_period_cnt;
    timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
    __CPROVER_assert(s_single_gpio_calls == calls_before && timer.set_period_cnt == periods_before,
                     "disabled single_pwm ignores stray timer ISR");

    vsf_timer_gpio_single_pwm_fini(&pwm);
    __CPROVER_assert(timer.fini_cnt == 1u, "single_pwm fini forwards to timer");
    vsf_cbmc_prio_assert_idle();
}

static uint_fast8_t __expected_multi_level(uint32_t period, uint32_t pulse, uint32_t cur_pulse, bool rev)
{
    bool active = (period > 0u) && (cur_pulse > 0u) && (pulse >= cur_pulse);
    return active ? (rev ? 0u : 1u) : (rev ? 1u : 0u);
}

static void __verify_multi_pwm(void)
{
    cbmc_tg_timer_t timer = { 0 };
    cbmc_tg_gpio_t gpio = { 0 };
    bool rev0 = __nondet_bool();
    bool rev1 = __nondet_bool();
    vsf_timer_gpio_multi_pwm_channel_t channels[2] = {
        { .pin_idx = 0u, .reverse = rev0 ? 1u : 0u },
        { .pin_idx = 2u, .reverse = rev1 ? 1u : 0u },
    };
    vsf_timer_gpio_multi_pwm_t mpwm = {
        .timer = &timer.use_as__vsf_timer_t,
        .gpio = &gpio.use_as__vsf_gpio_t,
        .channels = channels,
        .channel_num = 2u,
    };

    vsf_pwm_cfg_t cfg = { .freq = 2000000u };
    __CPROVER_assert(vsf_timer_gpio_multi_pwm_init(&mpwm, &cfg) == VSF_ERR_NONE, "multi_pwm init succeeds");
    __CPROVER_assert((timer.enabled_irq & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0u, "multi_pwm enables timer IRQ");
    __CPROVER_assert(vsf_timer_gpio_multi_pwm_get_freq(&mpwm) == 2000000u, "multi_pwm get_freq matches");

    uint32_t period = __nondet_u8();
    uint32_t pulse0 = __nondet_u8();
    uint32_t pulse1 = __nondet_u8();
    __CPROVER_assume(period <= 8u && pulse0 <= period && pulse1 <= period);

    __CPROVER_assert(vsf_timer_gpio_multi_pwm_set(&mpwm, 0u, period, pulse0) == VSF_ERR_NONE, "multi_pwm set ch0");
    __CPROVER_assert(vsf_timer_gpio_multi_pwm_set(&mpwm, 1u, period, pulse1) == VSF_ERR_NONE, "multi_pwm set ch1");
    __CPROVER_assert(mpwm.period == period && channels[0].pulse == pulse0 && channels[1].pulse == pulse1,
                     "multi_pwm stores period and channel pulses");

    __CPROVER_assert(vsf_timer_gpio_multi_pwm_enable(&mpwm) == fsm_rt_cpl, "multi_pwm enable succeeds");
    __CPROVER_assert(gpio.last_mask == 0x5u, "multi_pwm writes both channel pins");

    if (period == 0u) {
        vsf_gpio_pin_mask_t exp0 = (rev0 ? 1u : 0u);
        vsf_gpio_pin_mask_t exp1 = (rev1 ? 4u : 0u);
        __CPROVER_assert(gpio.last_value == (exp0 | exp1), "period==0 outputs inactive levels");
        __CPROVER_assert(timer.last_period == 0u && mpwm.cur_pulse == 0u, "period==0 stops timer");
    } else {
        uint32_t total_ticks = timer.last_period;
        __CPROVER_assert(timer.last_period > 0u && mpwm.cur_pulse == timer.last_period && mpwm.cur_pulse <= period,
                         "first multi_pwm interval valid");
        vsf_gpio_pin_mask_t exp0 = __expected_multi_level(period, pulse0, mpwm.cur_pulse, rev0);
        vsf_gpio_pin_mask_t exp1 = __expected_multi_level(period, pulse1, mpwm.cur_pulse, rev1) << 2;
        __CPROVER_assert(gpio.last_value == (exp0 | exp1), "initial multi_pwm pin levels match");

        for (uint8_t step = 0u; step < 2u; step++) {
            if (mpwm.cur_pulse < period) {
                timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t,
                                         VSF_TIMER_IRQ_MASK_OVERFLOW);
                __CPROVER_assert(timer.last_period > 0u && mpwm.cur_pulse <= period, "next interval positive");
                total_ticks += timer.last_period;
                exp0 = __expected_multi_level(period, pulse0, mpwm.cur_pulse, rev0);
                exp1 = __expected_multi_level(period, pulse1, mpwm.cur_pulse, rev1) << 2;
                __CPROVER_assert(gpio.last_value == (exp0 | exp1), "mid-cycle multi_pwm pin levels match");
            }
        }
        __CPROVER_assert(mpwm.cur_pulse == period && total_ticks == period,
                         "sum of multi_pwm edge deltas equals full period");

        /* Next ISR wraps cleanly to start of next period */
        timer.cfg.isr.handler_fn(timer.cfg.isr.target_ptr, &timer.use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
        __CPROVER_assert(mpwm.cur_pulse > 0u && mpwm.cur_pulse <= period && timer.last_period == mpwm.cur_pulse,
                         "multi_pwm wraps cleanly to next cycle");
    }

    __CPROVER_assert(vsf_timer_gpio_multi_pwm_disable(&mpwm) == fsm_rt_cpl, "multi_pwm disable succeeds");
    __CPROVER_assert(!timer.hw_enabled && timer.disable_cnt == 1u && mpwm.cur_pulse == 0u,
                     "multi_pwm disable stops timer and clears cur_pulse");
    vsf_timer_gpio_multi_pwm_fini(&mpwm);
    __CPROVER_assert(timer.fini_cnt == 1u, "multi_pwm fini forwards to timer");
    vsf_cbmc_prio_assert_idle();
}

int main(void)
{
    vsf_cbmc_prio_init(VSF_CBMC_PRIO_IDLE);
    __verify_single_pwm();
    __verify_multi_pwm();
    return 0;
}
