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

#include "kernel/vsf_kernel.h"
#include "test_sim_clock_internal.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct self_ev_rec_t {
    uint64_t order[16];
    uint32_t tags[16];
    size_t   count;
} self_ev_rec_t;

static void __self_ev_cb(sim_clock_t *clk, uint64_t tick, void *ctx)
{
    (void)clk;
    uintptr_t packed = (uintptr_t)ctx;
    self_ev_rec_t *rec = (self_ev_rec_t *)(packed & ~(uintptr_t)0xFFu);
    uint32_t tag = (uint32_t)(packed & 0xFFu);
    if (rec->count < 16u) {
        rec->order[rec->count] = tick;
        rec->tags[rec->count] = tag;
        rec->count++;
    }
}

typedef struct self_slot_ctx_t {
    self_ev_rec_t *rec;
    uint32_t       tag;
} self_slot_ctx_t;

static void __self_slot_cb(sim_clock_t *clk, uint64_t tick, void *ctx)
{
    (void)clk;
    self_slot_ctx_t *sc = (self_slot_ctx_t *)ctx;
    if (sc->rec->count < 16u) {
        sc->rec->order[sc->rec->count] = tick;
        sc->rec->tags[sc->rec->count] = sc->tag;
        sc->rec->count++;
    }
}

typedef struct sim_teda_probe_t {
    vsf_teda_t teda;
    uint32_t   id;
    uint64_t   expected_due;
    uint64_t   fired_tick;
    uint32_t   fired_count;
    bool       cancelled;
} sim_teda_probe_t;

typedef struct sim_cb_probe_t {
    vsf_callback_timer_t timer;
    uint32_t             id;
    uint64_t             expected_due;
    uint64_t             fired_tick;
    uint32_t             fired_count;
    bool                 cancelled;
} sim_cb_probe_t;

static sim_clock_t *__g_timq_clk = NULL;
static sim_wave_t *__g_timq_wave = NULL;
static uint32_t __g_fire_seq[16];
static size_t __g_fire_seq_cnt = 0u;

static void __teda_probe_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    sim_teda_probe_t *p = (sim_teda_probe_t *)eda;
    if (evt == VSF_EVT_TIMER) {
        p->fired_tick = sim_clock_now(__g_timq_clk);
        p->fired_count++;
        if (__g_timq_wave != NULL) {
            sim_wave_record(__g_timq_wave, p->fired_tick - 0xFFFFFFF0ULL, (uint8_t)(p->id & 7u), 1u);
            sim_wave_record(__g_timq_wave, p->fired_tick - 0xFFFFFFF0ULL + 1u, (uint8_t)(p->id & 7u), 0u);
        }
        if (__g_fire_seq_cnt < 16u) {
            __g_fire_seq[__g_fire_seq_cnt++] = p->id;
        }
    }
}

static void __cb_probe_handler(vsf_callback_timer_t *timer)
{
    sim_cb_probe_t *p = vsf_container_of(timer, sim_cb_probe_t, timer);
    p->fired_tick = sim_clock_now(__g_timq_clk);
    p->fired_count++;
    if (__g_timq_wave != NULL) {
        sim_wave_record(__g_timq_wave, p->fired_tick - 0xFFFFFFF0ULL, (uint8_t)(6u + (p->id & 3u)), 1u);
        sim_wave_record(__g_timq_wave, p->fired_tick - 0xFFFFFFF0ULL + 1u, (uint8_t)(6u + (p->id & 3u)), 0u);
    }
    if (__g_fire_seq_cnt < 16u) {
        __g_fire_seq[__g_fire_seq_cnt++] = 100u + p->id;
    }
}

static void __pwm_timer_isr(sim_clock_t *clk, uint64_t tick, void *ctx);

static void __pwm_set_gpio(sim_pwm_drv_t *pwm, uint64_t tick, uint8_t level)
{
    pwm->gpio_level = level ? 1u : 0u;
    sim_wave_record(pwm->wave, tick, pwm->signal_id, pwm->gpio_level);
}

static void __pwm_rearm(sim_pwm_drv_t *pwm, uint32_t ticks)
{
    if (pwm->timer_ev != SIM_EVENT_ID_INVALID) {
        sim_clock_cancel(pwm->clk, pwm->timer_ev);
        pwm->timer_ev = SIM_EVENT_ID_INVALID;
    }
    if (ticks > 0u) {
        pwm->timer_ev = sim_clock_schedule_after(pwm->clk, ticks, __pwm_timer_isr, pwm);
    }
}

static void __pwm_update_cycle(sim_pwm_drv_t *pwm, uint64_t tick)
{
    pwm->update_edge = false;
    pwm->pulse_shadow = pwm->pulse;
    pwm->period_shadow = pwm->period;

    if ((pwm->period_shadow == 0u) || (pwm->pulse_shadow == 0u) ||
        (pwm->pulse_shadow >= pwm->period_shadow)) {
        bool high = (pwm->period_shadow > 0u) && (pwm->pulse_shadow >= pwm->period_shadow);
        __pwm_set_gpio(pwm, tick, (uint8_t)(pwm->reverse ^ high));
        __pwm_rearm(pwm, 0u);
        pwm->timer_started = false;
    } else {
        __pwm_set_gpio(pwm, tick, (uint8_t)(pwm->reverse ^ 1u));
        __pwm_rearm(pwm, pwm->pulse_shadow);
        pwm->timer_started = true;
    }
}

static void __pwm_timer_isr(sim_clock_t *clk, uint64_t tick, void *ctx)
{
    (void)clk;
    sim_pwm_drv_t *pwm = (sim_pwm_drv_t *)ctx;
    pwm->timer_ev = SIM_EVENT_ID_INVALID;
    if (!pwm->enabled) {
        pwm->timer_started = false;
        return;
    }
    if (pwm->update_edge) {
        __pwm_update_cycle(pwm, tick);
    } else {
        __pwm_set_gpio(pwm, tick, (uint8_t)pwm->reverse);
        uint32_t low_ticks = pwm->period_shadow - pwm->pulse_shadow;
        __pwm_rearm(pwm, low_ticks);
        pwm->update_edge = true;
    }
}

uint32_t sim_clock_test_seed(void)
{
    const char *env = getenv("VSF_SIM_SEED");
    if ((env != NULL) && (env[0] != '\0')) {
        unsigned long parsed = strtoul(env, NULL, 0);
        if (parsed != 0ul) {
            return (uint32_t)parsed;
        }
    }
    return 0x5EED2026u;
}

double sim_clock_wall_ms(void)
{
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) != TIME_UTC) {
        return 0.0;
    }
    return ((double)ts.tv_sec * 1000.0) + ((double)ts.tv_nsec / 1000000.0);
}

void sim_pwm_drv_init(sim_pwm_drv_t *pwm, sim_clock_t *clk, sim_wave_t *wave, uint8_t signal_id)
{
    memset(pwm, 0, sizeof(*pwm));
    pwm->clk = clk;
    pwm->wave = wave;
    pwm->signal_id = signal_id;
    pwm->timer_ev = SIM_EVENT_ID_INVALID;
}

void sim_pwm_drv_enable(sim_pwm_drv_t *pwm)
{
    if (!pwm->enabled) {
        pwm->enabled = true;
        __pwm_update_cycle(pwm, sim_clock_now(pwm->clk));
    }
}

void sim_pwm_drv_disable(sim_pwm_drv_t *pwm)
{
    pwm->enabled = false;
    pwm->timer_started = false;
    __pwm_rearm(pwm, 0u);
}

void sim_pwm_drv_set(sim_pwm_drv_t *pwm, uint32_t period, uint32_t pulse)
{
    pwm->period = period;
    pwm->pulse = (pulse > period) ? period : pulse;
    if (pwm->enabled && !pwm->timer_started) {
        __pwm_update_cycle(pwm, sim_clock_now(pwm->clk));
    }
}

static void __case_0_self_wraparound(vsf_test_ctx_t *ctx)
{
    sim_clock_t clk;
    sim_clock_init(&clk, 1000000ULL, 0xFFFFFFF0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sim_clock_get_tick32(&clk), 0xFFFFFFF0u);

    self_ev_rec_t rec;
    memset(&rec, 0, sizeof(rec));
    self_slot_ctx_t slots[6];
    for (uint32_t i = 0u; i < 6u; i++) {
        slots[i].rec = &rec;
        slots[i].tag = i;
    }

    sim_event_id_t e0 = sim_clock_schedule_at(&clk, 20u, __self_slot_cb, &slots[0]);
    sim_event_id_t e1 = sim_clock_schedule_at(&clk, 10u, __self_slot_cb, &slots[1]);
    sim_event_id_t e2 = sim_clock_schedule_at(&clk, 10u, __self_slot_cb, &slots[2]);
    sim_event_id_t e3 = sim_clock_schedule_after(&clk, 5u, __self_slot_cb, &slots[3]);
    sim_event_id_t e4 = sim_clock_schedule_at(&clk, 25u, __self_slot_cb, &slots[4]);
    sim_event_id_t e5 = sim_clock_schedule_at(&clk, 32u, __self_slot_cb, &slots[5]);

    VSF_TEST_ASSERT_CTX(ctx, sim_clock_cancel(&clk, e3));
    VSF_TEST_ASSERT_CTX(ctx, !sim_clock_cancel(&clk, e3));
    VSF_TEST_ASSERT_CTX(ctx, sim_clock_cancel(&clk, e4));
    VSF_TEST_ASSERT_CTX(ctx, !sim_clock_cancel(&clk, SIM_EVENT_ID_INVALID));
    (void)e0;
    (void)e1;
    (void)e2;
    (void)e5;

    VSF_TEST_ASSERT_EQ_CTX(ctx, sim_clock_pending_count(&clk), 4u);
    VSF_TEST_ASSERT_CTX(ctx, sim_clock_step_next(&clk));
    VSF_TEST_ASSERT_EQ_CTX(ctx, sim_clock_get_tick32(&clk), 0xFFFFFFFAu);

    uint64_t fired = sim_clock_run_until(&clk, 32u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fired, 3u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sim_clock_get_tick32(&clk), 0x00000010u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rec.count, 4u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rec.tags[0], 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rec.tags[1], 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rec.tags[2], 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rec.tags[3], 5u);

    sim_wave_edge_t buf[32];
    sim_wave_t wave;
    sim_wave_init(&wave, buf, 32u, false);
    sim_wave_define_signal(&wave, 0u, "pwm", 0u);
    sim_wave_define_signal(&wave, 1u, "irq", 0u);
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_record(&wave, 0u, 0u, 1u));
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_record(&wave, 4u, 0u, 0u));
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_record(&wave, 4u, 1u, 1u));
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_record(&wave, 5u, 1u, 0u));
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_record(&wave, 10u, 0u, 1u));
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_record(&wave, 14u, 0u, 0u));
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_record(&wave, 20u, 0u, 1u));

    sim_wave_pulse_stats_t ps;
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_measure_pulse(&wave, 0u, 0u, UINT64_MAX, 1u, &ps));
    VSF_TEST_ASSERT_EQ_CTX(ctx, ps.min_high_ticks, 4u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ps.max_high_ticks, 4u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ps.min_low_ticks, 6u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ps.min_period_ticks, 10u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ps.min_edge_spacing_ticks, 4u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ps.glitch_count, 0u);

    const char *vcd_path = "sim_clock_selftest.vcd";
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_dump_vcd(&wave, vcd_path, 1000u));
    FILE *fp = fopen(vcd_path, "rb");
    VSF_TEST_ASSERT_CTX(ctx, fp != NULL);
    char vcd_buf[512];
    size_t n = fread(vcd_buf, 1u, sizeof(vcd_buf) - 1u, fp);
    fclose(fp);
    vcd_buf[n] = '\0';
    VSF_TEST_ASSERT_CTX(ctx, strstr(vcd_buf, "$timescale 1000ns $end") != NULL);
    VSF_TEST_ASSERT_CTX(ctx, strstr(vcd_buf, "$var wire 1 ! pwm $end") != NULL);
    VSF_TEST_ASSERT_CTX(ctx, strstr(vcd_buf, "#10\n1!") != NULL);
    (void)__self_ev_cb;
}

static void __case_1_timq_dlist_wrap(vsf_test_ctx_t *ctx)
{
    uint32_t seed = sim_clock_test_seed();
    sim_clock_t clk;
    sim_wave_edge_t w_edges[64];
    sim_wave_t w;
    sim_clock_init(&clk, 1000000ULL, 0u);
    clk.now_tick = 0xFFFFFFF0ULL;
    sim_wave_init(&w, w_edges, 64u, false);
    sim_wave_define_signal(&w, 0u, "teda0", 0u);
    sim_wave_define_signal(&w, 1u, "teda1", 0u);
    sim_wave_define_signal(&w, 6u, "cb0", 0u);
    __g_timq_clk = &clk;
    __g_timq_wave = &w;
    __g_fire_seq_cnt = 0u;

    sim_clock_kernel_boot(&clk);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sim_clock_get_tick32(&clk), 0xFFFFFFF0u);

    static sim_teda_probe_t tedas[6];
    static sim_cb_probe_t cbs[4];
    memset(tedas, 0, sizeof(tedas));
    memset(cbs, 0, sizeof(cbs));

    const uint64_t t_dues[6] = {
        0x100000008ULL, 0xFFFFFFF8ULL, 0x100000000ULL,
        0x100000000ULL, 0xFFFFFFFCULL, 0x100000020ULL
    };
    const uint64_t cb_dues[4] = {
        0x100000010ULL, 0x100000000ULL, 0xFFFFFFFAULL, 0x100000000ULL
    };

    for (uint32_t k = 0u; k < 6u; k++) {
        uint32_t i = (k + (seed % 6u)) % 6u;
        tedas[i].id = i;
        tedas[i].expected_due = t_dues[i];
        vsf_eda_cfg_t cfg = {
            .fn.evthandler = __teda_probe_handler,
            .priority      = vsf_prio_0,
        };
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_teda_start(&tedas[i].teda, &cfg), VSF_ERR_NONE);
    }
    sim_clock_kernel_pump();
    for (uint32_t k = 0u; k < 6u; k++) {
        uint32_t i = (k + (seed % 6u)) % 6u;
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_teda_set_due_ex(&tedas[i].teda, t_dues[i]), VSF_ERR_NONE);
    }
    for (uint32_t i = 0u; i < 4u; i++) {
        cbs[i].id = i;
        cbs[i].expected_due = cb_dues[i];
        cbs[i].timer.on_timer = __cb_probe_handler;
        vsf_callback_timer_init(&cbs[i].timer);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_callback_timer_add_due(&cbs[i].timer, cb_dues[i]), VSF_ERR_NONE);
    }

    tedas[4].cancelled = true;
    VSF_TEST_ASSERT_EQ_CTX(ctx, __vsf_teda_cancel_timer(&tedas[4].teda), VSF_ERR_NONE);
    cbs[2].cancelled = true;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_callback_timer_remove(&cbs[2].timer), VSF_ERR_NONE);

    for (uint64_t step = 0u; step <= 0x30u; step++) {
        clk.now_tick = 0xFFFFFFF0ULL + step;
        sim_clock_kernel_tick();
    }
    __g_timq_wave = NULL;
    VSF_TEST_ASSERT_EQ_CTX(ctx, sim_clock_get_tick32(&clk), 0x00000020u);

    bool ok = (__g_fire_seq_cnt == 8u);
    for (uint32_t i = 0u; i < 6u; i++) {
        ok = ok && (tedas[i].cancelled ? (tedas[i].fired_count == 0u)
                    : ((tedas[i].fired_count == 1u) && (tedas[i].fired_tick == tedas[i].expected_due)));
    }
    for (uint32_t i = 0u; i < 4u; i++) {
        ok = ok && (cbs[i].cancelled ? (cbs[i].fired_count == 0u)
                    : ((cbs[i].fired_count == 1u) && (cbs[i].fired_tick == cbs[i].expected_due)));
    }
    if (!ok) {
        sim_wave_dump_vcd(&w, "sim_clock_timq_fail.vcd", 1000u);
        printf("FAIL timq_dlist_wrap seed=0x%08X vcd=sim_clock_timq_fail.vcd\n", seed);
    }
    VSF_TEST_ASSERT_CTX(ctx, ok);
}

static void __case_2_pwm_gpio_edges(vsf_test_ctx_t *ctx)
{
    uint32_t seed = sim_clock_test_seed();
    sim_clock_t clk;
    sim_wave_edge_t edges[256];
    sim_wave_t wave;
    sim_pwm_drv_t pwm;

    sim_clock_init(&clk, 1000000ULL, 0u);
    sim_wave_init(&wave, edges, 256u, false);
    sim_wave_define_signal(&wave, SIM_PWM_SIG_ID, "pwm_gpio", 0u);
    sim_pwm_drv_init(&pwm, &clk, &wave, SIM_PWM_SIG_ID);

    sim_pwm_drv_set(&pwm, 20u, 0u);
    sim_pwm_drv_enable(&pwm);
    sim_clock_run_until(&clk, 40u);
    if (wave.signals[SIM_PWM_SIG_ID].stats.edge_count != 0u) {
        sim_wave_dump_vcd(&wave, "sim_clock_pwm_fail.vcd", 1000u);
        printf("FAIL pwm_0pct seed=0x%08X vcd=sim_clock_pwm_fail.vcd\n", seed);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, wave.signals[SIM_PWM_SIG_ID].stats.edge_count, 0u);

    sim_pwm_drv_set(&pwm, 20u, 5u);
    sim_clock_run_until(&clk, 100u);

    sim_pwm_drv_set(&pwm, 20u, 20u);
    sim_clock_run_until(&clk, 140u);

    sim_pwm_drv_set(&pwm, 20u, 10u);
    sim_clock_run_until(&clk, 200u);

    sim_pwm_drv_set(&pwm, 20u, 1u);
    sim_clock_run_until(&clk, 240u);
    sim_pwm_drv_disable(&pwm);

    sim_wave_pulse_stats_t st;
    bool has_pulse = sim_wave_measure_pulse(&wave, SIM_PWM_SIG_ID, 40u, 100u, 1u, &st);
    if (!has_pulse || (st.min_high_ticks != 5u) || (st.max_high_ticks != 5u) ||
        (st.min_low_ticks != 15u) || (st.min_period_ticks != 20u) || (st.glitch_count != 0u)) {
        sim_wave_dump_vcd(&wave, "sim_clock_pwm_fail.vcd", 1000u);
        printf("FAIL pwm_gpio_edges seed=0x%08X vcd=sim_clock_pwm_fail.vcd\n", seed);
    }
    VSF_TEST_ASSERT_CTX(ctx, has_pulse);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.min_high_ticks, 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.max_high_ticks, 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.min_low_ticks, 15u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.min_period_ticks, 20u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.glitch_count, 0u);

    VSF_TEST_ASSERT_CTX(ctx, sim_wave_measure_pulse(&wave, SIM_PWM_SIG_ID, 199u, 240u, 1u, &st));
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.min_edge_spacing_ticks, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.glitch_count, 0u);

    /* Negative control: inject ISR latency jitter > pulse width and verify waveform oracle catches it. */
    sim_clock_init(&clk, 1000000ULL, 0u);
    sim_clock_set_jitter_pattern(&clk, 0u, 7u, seed, 2u);
    sim_wave_init(&wave, edges, 256u, false);
    sim_wave_define_signal(&wave, SIM_PWM_SIG_ID, "pwm_jitter", 0u);
    sim_pwm_drv_init(&pwm, &clk, &wave, SIM_PWM_SIG_ID);

    sim_pwm_drv_set(&pwm, 20u, 3u);
    sim_pwm_drv_enable(&pwm);
    sim_clock_run_until(&clk, 160u);
    sim_pwm_drv_disable(&pwm);

    VSF_TEST_ASSERT_CTX(ctx, sim_wave_measure_pulse(&wave, SIM_PWM_SIG_ID, 0u, 160u, 1u, &st));
    bool jitter_caught = (st.min_high_ticks != 3u) || (st.max_high_ticks != 3u) || (st.glitch_count > 0u);
    if (!jitter_caught) {
        sim_wave_dump_vcd(&wave, "sim_clock_pwm_jitter_fail.vcd", 1000u);
        printf("FAIL pwm_jitter seed=0x%08X vcd=sim_clock_pwm_jitter_fail.vcd\n", seed);
    }
    VSF_TEST_ASSERT_CTX(ctx, jitter_caught);
}

static void __case_3_dual_clock_drift(vsf_test_ctx_t *ctx)
{
    uint32_t seed = sim_clock_test_seed();
    VSF_TEST_ASSERT_CTX(ctx, seed != 0u);
    sim_clock_run_case_dual_drift(ctx, seed);
}

static void __case_4_soak_24h(vsf_test_ctx_t *ctx)
{
    uint32_t seed = sim_clock_test_seed();
    VSF_TEST_ASSERT_CTX(ctx, seed != 0u);
    sim_clock_run_case_soak_24h(ctx, seed);
}

static void __test_sim_clock_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    switch (case_idx) {
    case 0u:
        __case_0_self_wraparound(ctx);
        break;
    case 1u:
        __case_1_timq_dlist_wrap(ctx);
        break;
    case 2u:
        __case_2_pwm_gpio_edges(ctx);
        break;
    case 3u:
        __case_3_dual_clock_drift(ctx);
        break;
    case 4u:
        __case_4_soak_24h(ctx);
        break;
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_utilities_sim_clock = {
    .name          = "utilities.module.sim_clock",
    .tags          = "module,utilities,sim_clock",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 5u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_sim_clock_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_utilities_sim_clock);
