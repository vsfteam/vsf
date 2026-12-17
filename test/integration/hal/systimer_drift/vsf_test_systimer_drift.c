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

#if !defined(VSF_TEST_CFG_STANDALONE) || !VSF_TEST_CFG_STANDALONE
#include "vsf.h"
#endif

#include "component/test/vsf_test/vsf_test.h"
#include "vsf_test_rt_obs.h"

#if VSF_USE_TEST == ENABLED

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/*============================ MACROS ========================================*/

#if (!defined(VSF_TEST_CFG_STANDALONE) || !VSF_TEST_CFG_STANDALONE) && \
    defined(VSF_USE_KERNEL) && (VSF_USE_KERNEL == ENABLED) && \
    defined(VSF_KERNEL_CFG_EDA_SUPPORT_TIMER) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED)
#define __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW 1
#else
#define __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW 0
#endif

#define __SYSTIMER_DRIFT_CASE_COUNT         6u
#define __SYSTIMER_DRIFT_TRACE_CAP          64u
#define __SYSTIMER_DRIFT_MAX_TIMERS         32u

#define __SYSTIMER_DRIFT_DEFAULT_IDLE_MS    500L
#define __SYSTIMER_DRIFT_DEFAULT_ACTIVE_MS  1000L
#define __SYSTIMER_DRIFT_REARM_TARGET       3000u
#define __SYSTIMER_DRIFT_WRAP_OPS_PER_BOUND 100u
#define __SYSTIMER_DRIFT_NEG_HALT_US        9u

#define __SYSTIMER_DRIFT_EVT_START          1u
#define __SYSTIMER_DRIFT_EVT_CHECKPOINT     2u
#define __SYSTIMER_DRIFT_EVT_WRAP_SIGN      3u
#define __SYSTIMER_DRIFT_EVT_WRAP_ZERO      4u
#define __SYSTIMER_DRIFT_EVT_END            5u

#define __SYSTIMER_DRIFT_CTX_MAIN           0u
#define __SYSTIMER_DRIFT_CTX_ISR            1u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct __systimer_sim_timer_t {
    bool active;
    uint32_t due32;
    uint64_t due64;
    uint32_t seq;
} __systimer_sim_timer_t;

typedef struct __systimer_sim_t {
    uint64_t ref_ns;
    uint64_t reload_start_ns;
    uint64_t dut_ticks64;
    uint64_t residual_ns;
    uint64_t tick_ns;
    uint32_t hw_tick32;
    uint32_t last_tick32;
    uint32_t next_seq;
    __systimer_sim_timer_t timers[__SYSTIMER_DRIFT_MAX_TIMERS];
} __systimer_sim_t;

#if __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW
typedef struct __systimer_board_clk_t {
    vsf_test_perf_t *perf;
    uint32_t cpu_hz;
    vsf_systimer_tick_t last_dut_raw;
    uint64_t dut_accum_us;
} __systimer_board_clk_t;

#if defined(VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER) && (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
typedef struct __systimer_board_cb_t {
    vsf_callback_timer_t timer;
    vsf_systimer_tick_t due_tick;
    vsf_test_rt_clock_ops_t *clk;
    vsf_test_rt_liveness_t *liveness;
    uint64_t early_tol_us;
    volatile uint64_t deadline_us;
    volatile uint32_t fired_count;
    volatile uint32_t early_deliveries;
    volatile uint32_t late_deliveries;
    volatile bool armed;
    volatile bool timed_out;
} __systimer_board_cb_t;

/* Static lifetime ensures delayed callbacks can never access a freed stack
 * frame after timeout or assertion longjmp.
 */
static __systimer_board_cb_t __board_stress_cb;
static __systimer_board_cb_t __board_canary_cb;
static __systimer_board_cb_t __board_probe_cb;
#endif
#endif

typedef struct __systimer_drift_obs_t {
    vsf_test_perf_t perf;
    vsf_test_rt_event_t trace_buf[__SYSTIMER_DRIFT_TRACE_CAP];
    vsf_test_rt_trace_t trace;
    vsf_test_rt_liveness_t liveness;
} __systimer_drift_obs_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_systimer_drift_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_systimer_drift = {
    .name          = "hal.integ.systimer_drift",
    .tags          = "integration,hal,systimer,drift,realtime",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = __SYSTIMER_DRIFT_CASE_COUNT,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_systimer_drift_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_systimer_drift);

/*============================ IMPLEMENTATION ================================*/

static long __systimer_clamp_long(long val, long lo, long hi)
{
    if (val < lo) {
        return lo;
    }
    if (val > hi) {
        return hi;
    }
    return val;
}

static void __systimer_fmt_u64(char *buf, size_t size, uint64_t val)
{
    char tmp[24];
    size_t len = 0u;
    size_t pos = 0u;

    if ((buf == NULL) || (size == 0u)) {
        return;
    }
    do {
        tmp[len++] = (char)('0' + (char)(val % 10ULL));
        val /= 10ULL;
    } while ((val > 0ULL) && (len < sizeof(tmp)));

    while ((len > 0u) && ((pos + 1u) < size)) {
        buf[pos++] = tmp[--len];
    }
    buf[pos] = '\0';
}

static void __systimer_fmt_i64(char *buf, size_t size, int64_t val)
{
    if ((buf == NULL) || (size == 0u)) {
        return;
    }
    if (val < 0) {
        if (size < 2u) {
            buf[0] = '\0';
            return;
        }
        buf[0] = '-';
        uint64_t mag = (uint64_t)(-(val + 1)) + 1ULL;
        __systimer_fmt_u64(buf + 1, size - 1u, mag);
        return;
    }
    __systimer_fmt_u64(buf, size, (uint64_t)val);
}

static void __systimer_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    __systimer_fmt_u64(buf, sizeof(buf), val);
    VSF_TEST_METRIC_CTX(ctx, key, "%s", buf);
}

static void __systimer_emit_i64(vsf_test_ctx_t *ctx, const char *key, int64_t val)
{
    char buf[28];
    __systimer_fmt_i64(buf, sizeof(buf), val);
    VSF_TEST_METRIC_CTX(ctx, key, "%s", buf);
}

static uint32_t __systimer_prng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static bool __tick32_reached(uint32_t now32, uint32_t due32)
{
    return (uint32_t)(now32 - due32) < 0x80000000u;
}

static void __sim_init(__systimer_sim_t *sim, uint32_t seed_tick32, uint64_t tick_ns)
{
    memset(sim, 0, sizeof(*sim));
    sim->tick_ns = (tick_ns > 0ULL) ? tick_ns : 1000ULL;
    sim->hw_tick32 = seed_tick32;
    sim->last_tick32 = seed_tick32;
    sim->next_seq = 1u;
}

static uint64_t __sim_ref_time_us(void *ctx)
{
    const __systimer_sim_t *sim = (const __systimer_sim_t *)ctx;
    return sim->ref_ns / 1000ULL;
}

static uint64_t __sim_dut_time_us(void *ctx)
{
    const __systimer_sim_t *sim = (const __systimer_sim_t *)ctx;
    uint64_t pending_ticks = (sim->ref_ns - sim->reload_start_ns) / sim->tick_ns;
    return ((sim->dut_ticks64 + pending_ticks) * sim->tick_ns) / 1000ULL;
}

static void __sim_advance_free_running(__systimer_sim_t *sim, uint64_t delta_ns)
{
    sim->ref_ns += delta_ns;
    uint64_t elapsed_ticks = (sim->ref_ns - sim->reload_start_ns) / sim->tick_ns;
    if (elapsed_ticks > 0ULL) {
        sim->reload_start_ns += elapsed_ticks * sim->tick_ns;
        sim->hw_tick32 += (uint32_t)elapsed_ticks;
        uint32_t d32 = sim->hw_tick32 - sim->last_tick32;
        sim->dut_ticks64 += (uint64_t)d32;
        sim->last_tick32 = sim->hw_tick32;
    }
}

static void __sim_tickless_reprogram(__systimer_sim_t *sim, bool carry_residual, uint64_t uncomp_halt_ns)
{
    if (uncomp_halt_ns > 0ULL) {
        /* Uncompensated SysTick halt: reference clock keeps ticking while DUT counter stops */
        sim->ref_ns += uncomp_halt_ns;
        sim->reload_start_ns = sim->ref_ns;
        return;
    }

    uint64_t span_ns = sim->ref_ns - sim->reload_start_ns;
    uint64_t whole_ticks = span_ns / sim->tick_ns;
    uint64_t rem_ns = span_ns % sim->tick_ns;

    sim->hw_tick32 += (uint32_t)whole_ticks;
    if (carry_residual) {
        sim->residual_ns += rem_ns;
        if (sim->residual_ns >= sim->tick_ns) {
            uint64_t carry = sim->residual_ns / sim->tick_ns;
            sim->residual_ns %= sim->tick_ns;
            sim->hw_tick32 += (uint32_t)carry;
        }
    }

    uint32_t d32 = sim->hw_tick32 - sim->last_tick32;
    sim->dut_ticks64 += (uint64_t)d32;
    sim->last_tick32 = sim->hw_tick32;
    sim->reload_start_ns = sim->ref_ns;
}

static void __sim_timer_arm(__systimer_sim_t *sim, uint32_t slot, uint32_t delay_ticks,
                            vsf_test_rt_liveness_t *lv)
{
    __systimer_sim_timer_t *t = &sim->timers[slot];
    if (t->active) {
        vsf_test_rt_liveness_cancel(lv, __sim_ref_time_us(sim));
        t->active = false;
    }
    t->due32 = sim->hw_tick32 + delay_ticks;
    t->due64 = sim->dut_ticks64 + (uint64_t)delay_ticks;
    t->seq = sim->next_seq++;
    t->active = true;
    vsf_test_rt_liveness_accept(lv);
}

static bool __sim_timer_cancel(__systimer_sim_t *sim, uint32_t slot, vsf_test_rt_liveness_t *lv)
{
    __systimer_sim_timer_t *t = &sim->timers[slot];
    if (!t->active) {
        return false;
    }
    t->active = false;
    vsf_test_rt_liveness_cancel(lv, __sim_ref_time_us(sim));
    return true;
}

static uint32_t __sim_expire_due(__systimer_sim_t *sim, vsf_test_rt_liveness_t *lv,
                                 uint64_t *last_fired_due64, uint32_t *premature_cnt,
                                 uint32_t *order_err_cnt)
{
    uint32_t fired = 0u;
    for (;;) {
        int32_t best_idx = -1;
        uint64_t best_due64 = 0ULL;
        for (uint32_t i = 0u; i < __SYSTIMER_DRIFT_MAX_TIMERS; i++) {
            __systimer_sim_timer_t *t = &sim->timers[i];
            if (!t->active) {
                continue;
            }
            if (!__tick32_reached(sim->hw_tick32, t->due32)) {
                continue;
            }
            if ((best_idx < 0) || (t->due64 < best_due64) ||
                ((t->due64 == best_due64) && (t->seq < sim->timers[best_idx].seq))) {
                best_idx = (int32_t)i;
                best_due64 = t->due64;
            }
        }
        if (best_idx < 0) {
            break;
        }
        __systimer_sim_timer_t *chosen = &sim->timers[best_idx];
        if (sim->dut_ticks64 < chosen->due64) {
            (*premature_cnt)++;
        }
        if (chosen->due64 < *last_fired_due64) {
            (*order_err_cnt)++;
        }
        *last_fired_due64 = chosen->due64;
        chosen->active = false;
        vsf_test_rt_liveness_complete(lv, __sim_ref_time_us(sim));
        fired++;
    }
    return fired;
}

static uint32_t __sim_count_active(const __systimer_sim_t *sim)
{
    uint32_t cnt = 0u;
    for (uint32_t i = 0u; i < __SYSTIMER_DRIFT_MAX_TIMERS; i++) {
        if (sim->timers[i].active) {
            cnt++;
        }
    }
    return cnt;
}

static void __emit_common_drift_metrics(vsf_test_ctx_t *ctx, const vsf_test_rt_drift_result_t *drift,
                                        const vsf_test_rt_trace_t *trace)
{
    __systimer_emit_u64(ctx, "ref_elapsed_us", drift->ref_elapsed_us);
    __systimer_emit_u64(ctx, "dut_elapsed_us", drift->dut_elapsed_us);
    __systimer_emit_i64(ctx, "drift_us", drift->drift_us);
    __systimer_emit_i64(ctx, "drift_ppm", drift->drift_ppm);
    __systimer_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(trace) ? 1ULL : 0ULL);
}

#if __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW

static uint64_t __board_ref_time_us(void *ctx)
{
    __systimer_board_clk_t *b = (__systimer_board_clk_t *)ctx;
    vsf_protect_t orig = vsf_protect_int();
        uint64_t cyc = vsf_test_perf_cycles(b->perf);
    vsf_unprotect_int(orig);
    return vsf_test_perf_cycles_to_us(cyc, b->cpu_hz);
}

static uint64_t __board_dut_time_us(void *ctx)
{
    __systimer_board_clk_t *b = (__systimer_board_clk_t *)ctx;
    vsf_systimer_tick_t raw = vsf_systimer_get_us();
    vsf_systimer_tick_t delta = raw - b->last_dut_raw;
    b->last_dut_raw = raw;
    b->dut_accum_us += (uint64_t)delta;
    return b->dut_accum_us;
}

static bool __systimer_tick_is_backward(vsf_systimer_tick_t cur, vsf_systimer_tick_t prev)
{
    vsf_systimer_tick_t delta = cur - prev;
    vsf_systimer_tick_t half_range = ((vsf_systimer_tick_t)~(vsf_systimer_tick_t)0) >> 1;
    return delta > half_range;
}

static bool __board_init_clock(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs,
                               __systimer_board_clk_t *bclk, vsf_test_rt_clock_ops_t *ops)
{
#if defined(__FREERTOS__) && (VSF_ARCH_RTOS_CFG_CUSTOM_SYSTIMER != ENABLED)
    /* Generic FreeRTOS backend does not implement vsf_systimer_tick_to_us(). */
    VSF_UNUSED_PARAM(obs);
    VSF_UNUSED_PARAM(bclk);
    VSF_UNUSED_PARAM(ops);
    VSF_TEST_SKIP_CTX(ctx, "freertos_no_us_conv");
    return false;
#else
    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", 0L);
    cpu_mhz = __systimer_clamp_long(cpu_mhz, 0L, 4000L);
    uint32_t req_hz = (uint32_t)cpu_mhz * 1000000u;
    bool has_cycles = vsf_test_perf_init(&obs->perf, req_hz);
    uint32_t eff_hz = vsf_test_perf_cpu_hz(&obs->perf);

    if (!has_cycles || (eff_hz == 0u)) {
        VSF_TEST_SKIP_CTX(ctx, "no_hw_ref_clock");
        return false;
    }

    memset(bclk, 0, sizeof(*bclk));
    bclk->perf = &obs->perf;
    bclk->cpu_hz = eff_hz;
    bclk->last_dut_raw = vsf_systimer_get_us();
    bclk->dut_accum_us = 0ULL;

    ops->ref_time_us = __board_ref_time_us;
    ops->dut_time_us = __board_dut_time_us;
    ops->ctx = bclk;
    return true;
#endif
}

#if defined(VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER) && (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
static void __board_cb_on_timer(vsf_callback_timer_t *timer)
{
    __systimer_board_cb_t *cb = vsf_container_of(timer, __systimer_board_cb_t, timer);
    vsf_protect_t orig = vsf_protect_sched();
        if (cb->armed) {
            if (cb->timed_out) {
                cb->armed = false;
                cb->timed_out = false;
                cb->deadline_us = 0ULL;
            } else {
                uint64_t deadline_us = cb->deadline_us;
                uint64_t now_us = (cb->clk != NULL) ? cb->clk->ref_time_us(cb->clk->ctx) : 0ULL;
                cb->armed = false;
                cb->deadline_us = 0ULL;
                cb->fired_count++;
                if (cb->liveness != NULL) {
                    vsf_test_rt_liveness_complete(cb->liveness, now_us);
                }
                if ((cb->clk != NULL) && (deadline_us > 0ULL)) {
                    if (!vsf_systimer_is_due(cb->due_tick)
                        || ((now_us + cb->early_tol_us) < deadline_us)) {
                        cb->early_deliveries++;
                    }
                    if (now_us > (deadline_us + 5000ULL)) {
                        cb->late_deliveries++;
                    }
                }
            }
        }
    vsf_unprotect_sched(orig);
}

/* Safely cancel if still strictly future (!is_due), or detach stack pointers
 * and mark timed_out so a due node already in callback_timq_done is never
 * passed to vsf_callback_timer_remove() and never touches freed stack state.
 */
static void __board_cb_detach_safe(__systimer_board_cb_t *cb)
{
    vsf_protect_t orig = vsf_protect_sched();
        if (cb->armed) {
            if (!vsf_systimer_is_due(cb->due_tick)) {
                (void)vsf_callback_timer_remove(&cb->timer);
                cb->armed = false;
                cb->timed_out = false;
                cb->deadline_us = 0ULL;
            } else {
                cb->timed_out = true;
            }
        }
        cb->clk = NULL;
        cb->liveness = NULL;
    vsf_unprotect_sched(orig);
}

static void __board_cb_cancel_and_classify(
    vsf_test_ctx_t *ctx,
    __systimer_board_cb_t *cb,
    vsf_test_rt_clock_ops_t *clk,
    vsf_test_rt_liveness_t *liveness,
    uint32_t *canceled_count,
    uint32_t *expired_undelivered_count,
    uint32_t *overdue_canceled_count,
    uint32_t *delivery_timeouts)
{
    /* Atomically check pending state under scheduler lock before cancelling.
     * VSF moves due callback timers from callback_timq to callback_timq_done
     * before executing on_timer(), while timer->due is still non-zero; calling
     * vsf_callback_timer_remove() on a due timer can unlink from the wrong
     * queue. Only remove while !vsf_systimer_is_due(due_tick); if already due,
     * wait briefly for normal callback delivery instead of touching the queue.
     */
    uint64_t cancel_us = 0ULL;
    bool removed_early = false;
    bool already_due = false;
    uint64_t deadline_us = 0ULL;
    vsf_protect_t orig = vsf_protect_sched();
        if (cb->armed && !cb->timed_out) {
            deadline_us = cb->deadline_us;
            if (!vsf_systimer_is_due(cb->due_tick)) {
                cancel_us = clk->ref_time_us(clk->ctx);
                (void)vsf_callback_timer_remove(&cb->timer);
                cb->armed = false;
                cb->deadline_us = 0ULL;
                removed_early = true;
            } else {
                already_due = true;
            }
        }
    vsf_unprotect_sched(orig);

    if (removed_early) {
        vsf_test_rt_liveness_cancel(liveness, cancel_us);
        if ((deadline_us > 0ULL) && (cancel_us > (deadline_us + 5000ULL))) {
            (*overdue_canceled_count)++;
        } else if ((deadline_us > 0ULL) && (cancel_us >= deadline_us)) {
            (*expired_undelivered_count)++;
        } else {
            (*canceled_count)++;
        }
    } else if (already_due) {
        uint64_t wait_t0 = clk->ref_time_us(clk->ctx);
        while (cb->armed && ((clk->ref_time_us(clk->ctx) - wait_t0) < 5000ULL)) {
            vsf_test_delay_ms_ctx(ctx->engine, 1u);
        }
        bool timed_out_now = false;
        vsf_protect_t orig_to = vsf_protect_sched();
            if (cb->armed && !cb->timed_out) {
                cb->timed_out = true;
                cb->clk = NULL;
                cb->liveness = NULL;
                timed_out_now = true;
            }
        vsf_unprotect_sched(orig_to);
        if (timed_out_now) {
            cancel_us = clk->ref_time_us(clk->ctx);
            vsf_test_rt_liveness_cancel(liveness, cancel_us);
            (*delivery_timeouts)++;
        }
    }
}
#endif

static void __run_board_case_0_idle(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs)
{
    __systimer_board_clk_t bclk;
    vsf_test_rt_clock_ops_t clk;
    if (!__board_init_clock(ctx, obs, &bclk, &clk)) {
        return;
    }

    long win_ms = __systimer_clamp_long(vsf_test_param_get_int_ctx(ctx, "window_ms", __SYSTIMER_DRIFT_DEFAULT_IDLE_MS),
                                        10L, 60000L);
    uint64_t target_us = (uint64_t)win_ms * 1000ULL;

    uint64_t ref_start = clk.ref_time_us(clk.ctx);
    uint64_t dut_start = clk.dut_time_us(clk.ctx);
    vsf_test_rt_liveness_init(&obs->liveness, ref_start);
    vsf_test_rt_trace_push(&obs->trace, ref_start, 0u, __SYSTIMER_DRIFT_EVT_START, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    uint32_t seq = 1u;
    uint64_t ref_now = ref_start;
    uint64_t dut_now = dut_start;
    while ((ref_now - ref_start) < target_us) {
        vsf_test_delay_ms_ctx(ctx->engine, 10u);
        ref_now = clk.ref_time_us(clk.ctx);
        dut_now = clk.dut_time_us(clk.ctx);
        vsf_test_rt_liveness_poll(&obs->liveness, ref_now);
        if ((seq % 10u) == 0u) {
            vsf_test_rt_trace_push(&obs->trace, ref_now, seq, __SYSTIMER_DRIFT_EVT_CHECKPOINT,
                                   __SYSTIMER_DRIFT_CTX_MAIN, 0u);
        }
        seq++;
    }

    vsf_test_rt_trace_push(&obs->trace, ref_now, seq, __SYSTIMER_DRIFT_EVT_END, __SYSTIMER_DRIFT_CTX_MAIN, 0u);
    vsf_test_rt_drift_result_t drift = vsf_test_rt_calc_drift(ref_start, ref_now, dut_start, dut_now);

    __emit_common_drift_metrics(ctx, &drift, &obs->trace);
    VSF_TEST_ASSERT_CTX(ctx, drift.valid);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
    VSF_TEST_ASSERT_RANGE_CTX(ctx, drift.drift_ppm, -100, 100);
}

static void __run_board_case_1_or_2(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs, bool tickless_mode)
{
#if defined(VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER) && (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
    __systimer_board_clk_t bclk;
    vsf_test_rt_clock_ops_t clk;
    if (!__board_init_clock(ctx, obs, &bclk, &clk)) {
        return;
    }

    long win_ms = __systimer_clamp_long(vsf_test_param_get_int_ctx(ctx, "window_ms", __SYSTIMER_DRIFT_DEFAULT_ACTIVE_MS),
                                        100L, 60000L);
    uint64_t target_us = (uint64_t)win_ms * 1000ULL;

#if VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_NONE
    uint64_t early_tol_us = (uint64_t)vsf_systimer_tick_to_us(1u);
    if (early_tol_us < 100ULL) {
        early_tol_us = 100ULL;
    }
#elif (VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_TICK_MODE)               \
   || (defined(VSF_KERNEL_CFG_TIMER_MODE) && (VSF_KERNEL_CFG_TIMER_MODE == VSF_KERNEL_CFG_TIMER_MODE_TICK))
    uint32_t st_freq = vsf_systimer_get_freq();
    uint64_t early_tol_us = (st_freq > 0u) ? ((1000000ULL + (uint64_t)st_freq - 1ULL) / (uint64_t)st_freq) : 1000ULL;
    if (early_tol_us < 100ULL) {
        early_tol_us = 100ULL;
    }
#else
    uint64_t early_tol_us = 0ULL;
#endif

    VSF_TEST_ASSERT_CTX(ctx, !__board_stress_cb.armed && !__board_canary_cb.armed && !__board_probe_cb.armed);
    if (__board_stress_cb.armed || __board_canary_cb.armed || __board_probe_cb.armed) {
        return;
    }

    __systimer_board_cb_t *cb = &__board_stress_cb;
    memset(cb, 0, sizeof(*cb));
    cb->timer.on_timer = __board_cb_on_timer;
    cb->clk = &clk;
    cb->liveness = &obs->liveness;
    cb->early_tol_us = early_tol_us;
    vsf_callback_timer_init(&cb->timer);

    /* Uncancelable in-window canary timer to verify live delivery during stress */
    __systimer_board_cb_t *canary = &__board_canary_cb;
    memset(canary, 0, sizeof(*canary));
    canary->timer.on_timer = __board_cb_on_timer;
    canary->clk = &clk;
    canary->early_tol_us = early_tol_us;
    vsf_callback_timer_init(&canary->timer);
    uint32_t canary_armed_count = 0u;
    uint32_t next_canary_rearm = 500u;

    uint64_t ref_start = clk.ref_time_us(clk.ctx);
    uint64_t dut_start = clk.dut_time_us(clk.ctx);
    vsf_test_rt_liveness_init(&obs->liveness, ref_start);
    vsf_test_rt_trace_push(&obs->trace, ref_start, 0u, __SYSTIMER_DRIFT_EVT_START, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    uint32_t rng = 0x13572468u;
    uint32_t rearms = 0u;
    uint32_t add_fail = 0u;
    uint32_t canceled_count = 0u;
    uint32_t expired_undelivered_count = 0u;
    uint32_t overdue_canceled_count = 0u;
    uint32_t delivery_timeouts = 0u;
    uint32_t ops_per_ms = (__SYSTIMER_DRIFT_REARM_TARGET + (uint32_t)win_ms - 1u) / (uint32_t)win_ms;
    if (ops_per_ms == 0u) {
        ops_per_ms = 1u;
    }

    uint64_t ref_now = ref_start;
    while ((rearms + add_fail) < __SYSTIMER_DRIFT_REARM_TARGET) {
        for (uint32_t k = 0u; (k < ops_per_ms) && ((rearms + add_fail) < __SYSTIMER_DRIFT_REARM_TARGET); k++) {
            uint32_t delay_us = 1000u;
            if (tickless_mode) {
                uint32_t r = __systimer_prng_next(&rng);
                delay_us = ((r & 1u) != 0u) ? (50u + (r % 250u)) : (300u + (r % 2700u));
            }
            __board_cb_cancel_and_classify(ctx, cb, &clk, &obs->liveness,
                                           &canceled_count, &expired_undelivered_count,
                                           &overdue_canceled_count, &delivery_timeouts);
            if (cb->armed) {
                add_fail++;
                continue;
            }
            vsf_protect_t orig = vsf_protect_sched();
                vsf_systimer_tick_t delay_ticks = vsf_systimer_us_to_tick(delay_us);
                uint64_t quantized_delay_us = (uint64_t)vsf_systimer_tick_to_us(delay_ticks);
                vsf_protect_t orig_int = vsf_protect_int();
                    vsf_systimer_tick_t now_tick = vsf_systimer_get_tick();
                    uint64_t now_ref_us = clk.ref_time_us(clk.ctx);
                vsf_unprotect_int(orig_int);
                cb->clk = &clk;
                cb->liveness = &obs->liveness;
                cb->timed_out = false;
                cb->due_tick = now_tick + delay_ticks;
                cb->deadline_us = now_ref_us + quantized_delay_us;
                cb->armed = true;
                vsf_err_t add_err = vsf_callback_timer_add_due(&cb->timer, cb->due_tick);
                if (add_err == VSF_ERR_NONE) {
                    vsf_test_rt_liveness_accept(&obs->liveness);
                } else {
                    cb->armed = false;
                    cb->deadline_us = 0ULL;
                }
            vsf_unprotect_sched(orig);
            if (add_err == VSF_ERR_NONE) {
                rearms++;
            } else {
                add_fail++;
            }
            if (((rearms + add_fail) % 128u) == 0u) {
                vsf_test_rt_trace_push(&obs->trace, clk.ref_time_us(clk.ctx), rearms,
                                       __SYSTIMER_DRIFT_EVT_CHECKPOINT, __SYSTIMER_DRIFT_CTX_MAIN, 0u);
            }
            if ((rearms >= next_canary_rearm) && !canary->armed && (canary_armed_count < 5u)) {
                vsf_protect_t orig_c = vsf_protect_sched();
                    vsf_systimer_tick_t canary_ticks = vsf_systimer_us_to_tick(2000u);
                    vsf_protect_t orig_int = vsf_protect_int();
                        vsf_systimer_tick_t now_tick = vsf_systimer_get_tick();
                        uint64_t now_ref_us = clk.ref_time_us(clk.ctx);
                    vsf_unprotect_int(orig_int);
                    canary->clk = &clk;
                    canary->timed_out = false;
                    canary->due_tick = now_tick + canary_ticks;
                    canary->deadline_us = now_ref_us + (uint64_t)vsf_systimer_tick_to_us(canary_ticks);
                    canary->armed = true;
                    if (VSF_ERR_NONE == vsf_callback_timer_add_due(&canary->timer, canary->due_tick)) {
                        canary_armed_count++;
                        next_canary_rearm += 500u;
                    } else {
                        canary->armed = false;
                        canary->deadline_us = 0ULL;
                    }
                vsf_unprotect_sched(orig_c);
            }
        }
        uint64_t batch_wait_t0 = clk.ref_time_us(clk.ctx);
        vsf_test_delay_ms_ctx(ctx->engine, 1u);
        if (!tickless_mode && (cb->fired_count == 0u) && cb->armed) {
            /* When the test port uses an uncalibrated busy-wait delay_ms,
             * wait against the independent reference clock so at least one
             * 1000 us stress timer has a real opportunity to expire and fire.
             */
            while (cb->armed && ((clk.ref_time_us(clk.ctx) - batch_wait_t0) < 2500ULL)) {
                vsf_test_delay_ms_ctx(ctx->engine, 1u);
            }
        }
        ref_now = clk.ref_time_us(clk.ctx);
        vsf_test_rt_liveness_poll(&obs->liveness, ref_now);
    }

    /* Tear down any remaining stress timer with the exact same pending/overdue
     * classification rule used inside the loop, and freeze stress-window
     * counters and drift timestamps BEFORE running the standalone liveness probe.
     */
    __board_cb_cancel_and_classify(ctx, cb, &clk, &obs->liveness,
                                   &canceled_count, &expired_undelivered_count,
                                   &overdue_canceled_count, &delivery_timeouts);
    __board_cb_detach_safe(cb);
    {
        uint64_t canary_wait_t0 = clk.ref_time_us(clk.ctx);
        while ((canary->fired_count < canary_armed_count) &&
               ((clk.ref_time_us(clk.ctx) - canary_wait_t0) < 20000ULL)) {
            vsf_test_delay_ms_ctx(ctx->engine, 1u);
        }
        __board_cb_detach_safe(canary);
    }
    uint32_t stress_fired_count = cb->fired_count;
    uint32_t stress_early_deliveries = cb->early_deliveries;
    uint32_t stress_late_deliveries = cb->late_deliveries;
    uint32_t missed_deadlines_gt_5ms = overdue_canceled_count + delivery_timeouts + stress_late_deliveries;
    uint32_t due_expected_count = stress_fired_count + expired_undelivered_count + overdue_canceled_count + delivery_timeouts;

    ref_now = clk.ref_time_us(clk.ctx);
    while ((ref_now - ref_start) < target_us) {
        vsf_test_delay_ms_ctx(ctx->engine, 1u);
        ref_now = clk.ref_time_us(clk.ctx);
    }
    uint64_t dut_now = clk.dut_time_us(clk.ctx);

    vsf_test_rt_trace_push(&obs->trace, ref_now, rearms, __SYSTIMER_DRIFT_EVT_END, __SYSTIMER_DRIFT_CTX_MAIN, 0u);
    vsf_test_rt_drift_result_t drift = vsf_test_rt_calc_drift(ref_start, ref_now, dut_start, dut_now);

    /* Standalone post-stress liveness probe (outside drift measurement window,
     * separate timer instance & counter).
     */
    __systimer_board_cb_t *probe = &__board_probe_cb;
    memset(probe, 0, sizeof(*probe));
    probe->timer.on_timer = __board_cb_on_timer;
    probe->clk = &clk;
    probe->early_tol_us = early_tol_us;
    vsf_callback_timer_init(&probe->timer);
    uint32_t liveness_probe_fired = 0u;
    uint32_t liveness_probe_early = 0u;
    uint32_t liveness_probe_late = 0u;
    {
        vsf_protect_t orig = vsf_protect_sched();
            vsf_systimer_tick_t probe_ticks = vsf_systimer_us_to_tick(2000u);
            vsf_protect_t orig_int = vsf_protect_int();
                vsf_systimer_tick_t now_tick = vsf_systimer_get_tick();
                uint64_t now_ref_us = clk.ref_time_us(clk.ctx);
            vsf_unprotect_int(orig_int);
            probe->due_tick = now_tick + probe_ticks;
            probe->deadline_us = now_ref_us + (uint64_t)vsf_systimer_tick_to_us(probe_ticks);
            probe->armed = true;
            vsf_err_t probe_err = vsf_callback_timer_add_due(&probe->timer, probe->due_tick);
            if (probe_err != VSF_ERR_NONE) {
                probe->armed = false;
                probe->deadline_us = 0ULL;
            }
        vsf_unprotect_sched(orig);
        if (probe_err == VSF_ERR_NONE) {
            uint64_t wait_t0 = clk.ref_time_us(clk.ctx);
            while ((0u == probe->fired_count) && ((clk.ref_time_us(clk.ctx) - wait_t0) < 20000ULL)) {
                vsf_test_delay_ms_ctx(ctx->engine, 1u);
            }
            __board_cb_detach_safe(probe);
            liveness_probe_fired = probe->fired_count;
            liveness_probe_early = probe->early_deliveries;
            liveness_probe_late = probe->late_deliveries;
        } else {
            __board_cb_detach_safe(probe);
        }
    }

    __emit_common_drift_metrics(ctx, &drift, &obs->trace);
    __systimer_emit_u64(ctx, "rearms", (uint64_t)rearms);
    __systimer_emit_u64(ctx, "add_failures", (uint64_t)add_fail);
    __systimer_emit_u64(ctx, "canceled_count", (uint64_t)canceled_count);
    __systimer_emit_u64(ctx, "expired_undelivered_count", (uint64_t)expired_undelivered_count);
    __systimer_emit_u64(ctx, "delivery_timeouts", (uint64_t)delivery_timeouts);
    __systimer_emit_u64(ctx, "due_expected_count", (uint64_t)due_expected_count);
    __systimer_emit_u64(ctx, "stress_fired_count", (uint64_t)stress_fired_count);
    __systimer_emit_u64(ctx, "canary_armed_count", (uint64_t)canary_armed_count);
    __systimer_emit_u64(ctx, "canary_fired_count", (uint64_t)canary->fired_count);
    __systimer_emit_u64(ctx, "canary_early_deliveries", (uint64_t)canary->early_deliveries);
    __systimer_emit_u64(ctx, "canary_late_deliveries", (uint64_t)canary->late_deliveries);
    /* Early deliveries: any callback fired before its due tick (asserted == 0) */
    __systimer_emit_u64(ctx, "stress_early_deliveries", (uint64_t)stress_early_deliveries);
    /* Observational subset of stress_fired_count (>5 ms past deadline) */
    __systimer_emit_u64(ctx, "stress_late_deliveries", (uint64_t)stress_late_deliveries);
    __systimer_emit_u64(ctx, "liveness_probe_fired", (uint64_t)liveness_probe_fired);
    __systimer_emit_u64(ctx, "liveness_probe_early", (uint64_t)liveness_probe_early);
    __systimer_emit_u64(ctx, "liveness_probe_late", (uint64_t)liveness_probe_late);
    __systimer_emit_u64(ctx, "liveness_inflight", (uint64_t)obs->liveness.inflight);
    __systimer_emit_u64(ctx, "missed_deadlines_gt_5ms", (uint64_t)missed_deadlines_gt_5ms);
    VSF_TEST_ASSERT_CTX(ctx, drift.valid);
    VSF_TEST_ASSERT_CTX(ctx, rearms == __SYSTIMER_DRIFT_REARM_TARGET);
    VSF_TEST_ASSERT_CTX(ctx, 0u == add_fail);
    VSF_TEST_ASSERT_CTX(ctx, rearms == (canceled_count + expired_undelivered_count + overdue_canceled_count + delivery_timeouts + stress_fired_count));
    VSF_TEST_ASSERT_CTX(ctx, 0u == delivery_timeouts);
    VSF_TEST_ASSERT_CTX(ctx, 0u == obs->liveness.inflight);
    VSF_TEST_ASSERT_CTX(ctx, stress_fired_count > 0u);
    VSF_TEST_ASSERT_CTX(ctx, 0u == stress_early_deliveries);
    VSF_TEST_ASSERT_CTX(ctx, canary_armed_count > 0u);
    VSF_TEST_ASSERT_CTX(ctx, canary->fired_count == canary_armed_count);
    VSF_TEST_ASSERT_CTX(ctx, 0u == canary->early_deliveries);
    VSF_TEST_ASSERT_CTX(ctx, canary->late_deliveries == 0u);
    VSF_TEST_ASSERT_CTX(ctx, liveness_probe_fired == 1u);
    VSF_TEST_ASSERT_CTX(ctx, 0u == liveness_probe_early);
    VSF_TEST_ASSERT_CTX(ctx, liveness_probe_late == 0u);
    VSF_TEST_ASSERT_CTX(ctx, 0u == missed_deadlines_gt_5ms);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
    if (tickless_mode) {
        VSF_TEST_ASSERT_RANGE_CTX(ctx, drift.drift_ppm, -1000, 1000);
    } else {
        VSF_TEST_ASSERT_RANGE_CTX(ctx, drift.drift_ppm, -500, 500);
    }
#else
    VSF_UNUSED_PARAM(obs);
    VSF_UNUSED_PARAM(tickless_mode);
    VSF_TEST_SKIP_CTX(ctx, "no_callback_timer");
#endif
}

#endif /* __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW */

static void __run_sim_case_0_idle(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs)
{
    long win_ms = __systimer_clamp_long(vsf_test_param_get_int_ctx(ctx, "window_ms", __SYSTIMER_DRIFT_DEFAULT_IDLE_MS),
                                        10L, 60000L);
    __systimer_sim_t sim;
    __sim_init(&sim, 0u, 1000ULL);
    vsf_test_rt_clock_ops_t clk = {
        .ref_time_us = __sim_ref_time_us,
        .dut_time_us = __sim_dut_time_us,
        .ctx = &sim,
    };

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    uint64_t ref_start = clk.ref_time_us(clk.ctx);
    uint64_t dut_start = clk.dut_time_us(clk.ctx);
    vsf_test_rt_liveness_init(&obs->liveness, ref_start);
    vsf_test_rt_trace_push(&obs->trace, ref_start, 0u, __SYSTIMER_DRIFT_EVT_START, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    uint32_t steps = (uint32_t)win_ms;
    for (uint32_t i = 0u; i < steps; i++) {
        __sim_advance_free_running(&sim, 1000000ULL);
        uint64_t ref_now = clk.ref_time_us(clk.ctx);
        vsf_test_rt_liveness_poll(&obs->liveness, ref_now);
        if (((i + 1u) % 100u) == 0u) {
            vsf_test_rt_trace_push(&obs->trace, ref_now, i + 1u, __SYSTIMER_DRIFT_EVT_CHECKPOINT,
                                   __SYSTIMER_DRIFT_CTX_MAIN, 0u);
        }
    }

    uint64_t ref_end = clk.ref_time_us(clk.ctx);
    uint64_t dut_end = clk.dut_time_us(clk.ctx);
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, ref_end, steps, __SYSTIMER_DRIFT_EVT_END, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    vsf_test_rt_drift_result_t drift = vsf_test_rt_calc_drift(ref_start, ref_end, dut_start, dut_end);

    __emit_common_drift_metrics(ctx, &drift, &obs->trace);
    __systimer_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));
    VSF_TEST_ASSERT_CTX(ctx, drift.valid);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
    VSF_TEST_ASSERT_RANGE_CTX(ctx, drift.drift_ppm, -100, 100);
}

static void __run_sim_case_1_periodic_rearm(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs)
{
    long win_ms = __systimer_clamp_long(vsf_test_param_get_int_ctx(ctx, "window_ms", __SYSTIMER_DRIFT_DEFAULT_ACTIVE_MS),
                                        100L, 60000L);
    __systimer_sim_t sim;
    __sim_init(&sim, 0u, 1000ULL);
    vsf_test_rt_clock_ops_t clk = {
        .ref_time_us = __sim_ref_time_us,
        .dut_time_us = __sim_dut_time_us,
        .ctx = &sim,
    };

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    uint64_t ref_start = clk.ref_time_us(clk.ctx);
    uint64_t dut_start = clk.dut_time_us(clk.ctx);
    vsf_test_rt_liveness_init(&obs->liveness, ref_start);
    vsf_test_rt_trace_push(&obs->trace, ref_start, 0u, __SYSTIMER_DRIFT_EVT_START, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    uint32_t rearms = 0u;
    uint32_t premature = 0u;
    uint32_t order_err = 0u;
    uint64_t last_fired_due = 0ULL;
    uint32_t total_ms = (uint32_t)win_ms;
    uint32_t ops_per_ms = (__SYSTIMER_DRIFT_REARM_TARGET + total_ms - 1u) / total_ms;
    if (ops_per_ms < 3u) {
        ops_per_ms = 3u;
    }

    for (uint32_t ms = 0u; ms < total_ms; ms++) {
        uint32_t rem_ms = total_ms - ms;
        for (uint32_t op = 0u; (op < ops_per_ms) && (rearms < __SYSTIMER_DRIFT_REARM_TARGET); op++) {
            uint32_t slot = op % 8u;
            uint32_t delay_ticks = (rem_ms > 2u) ? 2000u : (rem_ms * 1000u);
            if ((op & 1u) == 0u) {
                __sim_timer_arm(&sim, slot, delay_ticks, &obs->liveness);
            } else {
                (void)__sim_timer_cancel(&sim, slot, &obs->liveness);
                __sim_timer_arm(&sim, slot, (rem_ms > 1u) ? 1000u : (rem_ms * 1000u), &obs->liveness);
            }
            rearms++;
            if ((rearms % 150u) == 0u) {
                vsf_test_rt_trace_push(&obs->trace, clk.ref_time_us(clk.ctx), rearms,
                                       __SYSTIMER_DRIFT_EVT_CHECKPOINT, __SYSTIMER_DRIFT_CTX_MAIN, 0u);
            }
        }

        /* Fixed 1 ms free-running tick advance: no hardware counter reload loss */
        __sim_advance_free_running(&sim, 1000000ULL);
        (void)__sim_expire_due(&sim, &obs->liveness, &last_fired_due, &premature, &order_err);
    }

    uint64_t ref_end = clk.ref_time_us(clk.ctx);
    uint64_t dut_end = clk.dut_time_us(clk.ctx);
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, ref_end, rearms, __SYSTIMER_DRIFT_EVT_END, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    vsf_test_rt_drift_result_t drift = vsf_test_rt_calc_drift(ref_start, ref_end, dut_start, dut_end);

    __emit_common_drift_metrics(ctx, &drift, &obs->trace);
    __systimer_emit_u64(ctx, "rearms", (uint64_t)rearms);
    __systimer_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, drift.valid);
    VSF_TEST_ASSERT_CTX(ctx, rearms == __SYSTIMER_DRIFT_REARM_TARGET);
    VSF_TEST_ASSERT_CTX(ctx, premature == 0u);
    VSF_TEST_ASSERT_CTX(ctx, order_err == 0u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, __sim_count_active(&sim) == 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
    VSF_TEST_ASSERT_RANGE_CTX(ctx, drift.drift_ppm, -500, 500);
}

static void __run_sim_case_2_tickless(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs)
{
    long win_ms = __systimer_clamp_long(vsf_test_param_get_int_ctx(ctx, "window_ms", __SYSTIMER_DRIFT_DEFAULT_ACTIVE_MS),
                                        100L, 60000L);
    uint64_t window_ns = (uint64_t)win_ms * 1000000ULL;
    uint64_t active_ns = window_ns - 5000000ULL;

    __systimer_sim_t sim;
    __sim_init(&sim, 0u, 1000ULL);
    vsf_test_rt_clock_ops_t clk = {
        .ref_time_us = __sim_ref_time_us,
        .dut_time_us = __sim_dut_time_us,
        .ctx = &sim,
    };

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    uint64_t ref_start = clk.ref_time_us(clk.ctx);
    uint64_t dut_start = clk.dut_time_us(clk.ctx);
    vsf_test_rt_liveness_init(&obs->liveness, ref_start);
    vsf_test_rt_trace_push(&obs->trace, ref_start, 0u, __SYSTIMER_DRIFT_EVT_START, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    uint32_t rng = 0x5A17C0DEu;
    uint32_t rearms = 0u;
    uint32_t premature = 0u;
    uint32_t order_err = 0u;
    uint64_t last_fired_due = 0ULL;

    for (uint32_t i = 0u; i < __SYSTIMER_DRIFT_REARM_TARGET; i++) {
        uint32_t r = __systimer_prng_next(&rng);
        uint64_t next_ref_ns = (((uint64_t)(i + 1u) * active_ns) / __SYSTIMER_DRIFT_REARM_TARGET) + (r % 997u);
        if (next_ref_ns > active_ns) {
            next_ref_ns = active_ns;
        }
        if (next_ref_ns > sim.ref_ns) {
            sim.ref_ns = next_ref_ns;
        }

        /* Tickless reprogram with residual-tick carry absorbs sub-tick remainder */
        __sim_tickless_reprogram(&sim, true, 0ULL);
        (void)__sim_expire_due(&sim, &obs->liveness, &last_fired_due, &premature, &order_err);

        uint32_t delay_ticks = ((r & 1u) != 0u) ? (50u + (r % 250u)) : (300u + (r % 2700u));
        uint32_t slot = i % 8u;
        if ((i % 3u) == 0u) {
            (void)__sim_timer_cancel(&sim, slot, &obs->liveness);
        }
        __sim_timer_arm(&sim, slot, delay_ticks, &obs->liveness);
        rearms++;

        if ((rearms % 150u) == 0u) {
            vsf_test_rt_trace_push(&obs->trace, clk.ref_time_us(clk.ctx), rearms,
                                   __SYSTIMER_DRIFT_EVT_CHECKPOINT, __SYSTIMER_DRIFT_CTX_ISR, 0u);
        }
    }

    /* Drain remaining armed timers inside the 1,000 ms window */
    while (sim.ref_ns < window_ns) {
        uint64_t step_ns = sim.ref_ns + 500000ULL;
        sim.ref_ns = (step_ns < window_ns) ? step_ns : window_ns;
        __sim_tickless_reprogram(&sim, true, 0ULL);
        (void)__sim_expire_due(&sim, &obs->liveness, &last_fired_due, &premature, &order_err);
    }

    uint32_t missed = __sim_count_active(&sim);
    uint64_t ref_end = clk.ref_time_us(clk.ctx);
    uint64_t dut_end = clk.dut_time_us(clk.ctx);
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, ref_end, rearms, __SYSTIMER_DRIFT_EVT_END, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    vsf_test_rt_drift_result_t drift = vsf_test_rt_calc_drift(ref_start, ref_end, dut_start, dut_end);

    __emit_common_drift_metrics(ctx, &drift, &obs->trace);
    __systimer_emit_u64(ctx, "rearms", (uint64_t)rearms);
    __systimer_emit_u64(ctx, "missed_deadlines", (uint64_t)missed);
    __systimer_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, drift.valid);
    VSF_TEST_ASSERT_CTX(ctx, rearms == __SYSTIMER_DRIFT_REARM_TARGET);
    VSF_TEST_ASSERT_CTX(ctx, missed == 0u);
    VSF_TEST_ASSERT_CTX(ctx, premature == 0u);
    VSF_TEST_ASSERT_CTX(ctx, order_err == 0u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
    VSF_TEST_ASSERT_RANGE_CTX(ctx, drift.drift_ppm, -1000, 1000);
}

static void __run_wrap_phase(__systimer_sim_t *sim, vsf_test_rt_trace_t *trace, vsf_test_rt_liveness_t *lv,
                             uint32_t seed_tick32, uint16_t boundary_evt, uint32_t *rng,
                             uint32_t *ops_done, uint32_t *premature, uint32_t *missed,
                             uint32_t *order_err, bool *monotonic_ok, bool *crossed_boundary)
{
    __sim_init(sim, seed_tick32, 1000ULL);
    uint64_t prev_dut64 = sim->dut_ticks64;
    uint64_t last_fired_due = 0ULL;
    bool boundary_logged = false;

    for (uint32_t i = 0u; i < __SYSTIMER_DRIFT_WRAP_OPS_PER_BOUND; i++) {
        uint32_t r = __systimer_prng_next(rng);
        uint32_t slot = i % 8u;
        if ((i % 4u) == 0u) {
            (void)__sim_timer_cancel(sim, slot, lv);
        }
        uint32_t delay_ticks = 8u + (r % 64u);
        __sim_timer_arm(sim, slot, delay_ticks, lv);
        (*ops_done)++;

        for (uint32_t t = 0u; t < 6u; t++) {
            uint32_t before32 = sim->hw_tick32;
            __sim_advance_free_running(sim, 1000ULL);
            if (sim->dut_ticks64 < prev_dut64) {
                *monotonic_ok = false;
            }
            prev_dut64 = sim->dut_ticks64;

            if (!boundary_logged) {
                bool wrapped_here = (boundary_evt == __SYSTIMER_DRIFT_EVT_WRAP_SIGN)
                                        ? ((before32 < 0x80000000u) && (sim->hw_tick32 >= 0x80000000u))
                                        : ((before32 >= 0xFFFFFF00u) && (sim->hw_tick32 < 0x80000000u));
                if (wrapped_here) {
                    *crossed_boundary = true;
                    boundary_logged = true;
                    vsf_test_rt_trace_push(trace, __sim_ref_time_us(sim), *ops_done, boundary_evt,
                                           __SYSTIMER_DRIFT_CTX_ISR, 0u);
                }
            }
            (void)__sim_expire_due(sim, lv, &last_fired_due, premature, order_err);
        }
    }

    for (uint32_t drain = 0u; drain < 128u; drain++) {
        __sim_advance_free_running(sim, 1000ULL);
        if (sim->dut_ticks64 < prev_dut64) {
            *monotonic_ok = false;
        }
        prev_dut64 = sim->dut_ticks64;
        (void)__sim_expire_due(sim, lv, &last_fired_due, premature, order_err);
    }

    *missed += __sim_count_active(sim);
}

static void __run_sim_case_3_wraparound(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs)
{
    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, 0ULL);
    vsf_test_rt_trace_push(&obs->trace, 0ULL, 0u, __SYSTIMER_DRIFT_EVT_START, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    __systimer_sim_t sim;
    uint32_t rng = 0xCAFEBABEu;
    uint32_t wrap_ops = 0u;
    uint32_t premature = 0u;
    uint32_t missed = 0u;
    uint32_t order_err = 0u;
    bool monotonic_ok = true;
    bool crossed_sign = false;
    bool crossed_zero = false;

    __run_wrap_phase(&sim, &obs->trace, &obs->liveness, 0x7FFFFF00u, __SYSTIMER_DRIFT_EVT_WRAP_SIGN, &rng,
                     &wrap_ops, &premature, &missed, &order_err, &monotonic_ok, &crossed_sign);
    uint64_t ref_total_us = __sim_ref_time_us(&sim);
    uint64_t dut_total_us = __sim_dut_time_us(&sim);

    __run_wrap_phase(&sim, &obs->trace, &obs->liveness, 0xFFFFFF00u, __SYSTIMER_DRIFT_EVT_WRAP_ZERO, &rng,
                     &wrap_ops, &premature, &missed, &order_err, &monotonic_ok, &crossed_zero);
    ref_total_us += __sim_ref_time_us(&sim);
    dut_total_us += __sim_dut_time_us(&sim);

    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, ref_total_us, wrap_ops, __SYSTIMER_DRIFT_EVT_END,
                           __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    vsf_test_rt_drift_result_t drift = vsf_test_rt_calc_drift(0ULL, ref_total_us, 0ULL, dut_total_us);

    __emit_common_drift_metrics(ctx, &drift, &obs->trace);
    __systimer_emit_u64(ctx, "wrap_ops", (uint64_t)wrap_ops);
    __systimer_emit_u64(ctx, "premature_fires", (uint64_t)premature);
    __systimer_emit_u64(ctx, "missed_fires", (uint64_t)missed);
    __systimer_emit_u64(ctx, "order_errors", (uint64_t)order_err);
    __systimer_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, drift.valid);
    VSF_TEST_ASSERT_CTX(ctx, wrap_ops == (2u * __SYSTIMER_DRIFT_WRAP_OPS_PER_BOUND));
    VSF_TEST_ASSERT_CTX(ctx, crossed_sign);
    VSF_TEST_ASSERT_CTX(ctx, crossed_zero);
    VSF_TEST_ASSERT_CTX(ctx, monotonic_ok);
    VSF_TEST_ASSERT_CTX(ctx, premature == 0u);
    VSF_TEST_ASSERT_CTX(ctx, missed == 0u);
    VSF_TEST_ASSERT_CTX(ctx, order_err == 0u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
    VSF_TEST_ASSERT_RANGE_CTX(ctx, drift.drift_ppm, -500, 500);
}

static void __run_sim_case_4_neg_control(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs)
{
    uint64_t window_ns = 1000000000ULL;
    uint64_t halt_ns_per_rearm = (uint64_t)__SYSTIMER_DRIFT_NEG_HALT_US * 1000ULL;

    __systimer_sim_t sim;
    __sim_init(&sim, 0u, 1000ULL);
    vsf_test_rt_clock_ops_t clk = {
        .ref_time_us = __sim_ref_time_us,
        .dut_time_us = __sim_dut_time_us,
        .ctx = &sim,
    };

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    uint64_t ref_start = clk.ref_time_us(clk.ctx);
    uint64_t dut_start = clk.dut_time_us(clk.ctx);
    vsf_test_rt_liveness_init(&obs->liveness, ref_start);
    vsf_test_rt_trace_push(&obs->trace, ref_start, 0u, __SYSTIMER_DRIFT_EVT_START, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    uint32_t premature = 0u;
    uint32_t order_err = 0u;
    uint64_t last_fired_due = 0ULL;
    uint32_t rearms = 0u;

    for (uint32_t i = 0u; i < __SYSTIMER_DRIFT_REARM_TARGET; i++) {
        uint64_t slot_end_ns = ((uint64_t)(i + 1u) * window_ns) / __SYSTIMER_DRIFT_REARM_TARGET;
        uint64_t step_ns = slot_end_ns - sim.ref_ns;
        uint64_t run_ns = (step_ns > halt_ns_per_rearm) ? (step_ns - halt_ns_per_rearm) : 0ULL;

        if (run_ns > 0ULL) {
            __sim_advance_free_running(&sim, run_ns);
            __sim_tickless_reprogram(&sim, true, 0ULL);
        }
        (void)__sim_expire_due(&sim, &obs->liveness, &last_fired_due, &premature, &order_err);

        /* Directed fault injection: 9 us uncompensated SysTick halt per re-arm */
        __sim_tickless_reprogram(&sim, false, halt_ns_per_rearm);

        uint32_t slot = i % 4u;
        (void)__sim_timer_cancel(&sim, slot, &obs->liveness);
        __sim_timer_arm(&sim, slot, 200u, &obs->liveness);
        rearms++;

        if ((rearms % 150u) == 0u) {
            vsf_test_rt_trace_push(&obs->trace, clk.ref_time_us(clk.ctx), rearms,
                                   __SYSTIMER_DRIFT_EVT_CHECKPOINT, __SYSTIMER_DRIFT_CTX_MAIN, 0u);
        }
    }

    for (uint32_t s = 0u; s < __SYSTIMER_DRIFT_MAX_TIMERS; s++) {
        (void)__sim_timer_cancel(&sim, s, &obs->liveness);
    }

    uint64_t ref_end = clk.ref_time_us(clk.ctx);
    uint64_t dut_end = clk.dut_time_us(clk.ctx);
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, ref_end, rearms, __SYSTIMER_DRIFT_EVT_END, __SYSTIMER_DRIFT_CTX_MAIN, 0u);

    vsf_test_rt_drift_result_t drift = vsf_test_rt_calc_drift(ref_start, ref_end, dut_start, dut_end);
    bool exceeds_gate = (drift.drift_ppm < -5000) || (drift.drift_ppm > 5000);
    uint32_t neg_ctrl_caught = (drift.valid && (drift.drift_ppm < -20000) && exceeds_gate) ? 1u : 0u;

    __systimer_emit_u64(ctx, "ref_elapsed_us", drift.ref_elapsed_us);
    __systimer_emit_u64(ctx, "dut_elapsed_us", drift.dut_elapsed_us);
    __systimer_emit_i64(ctx, "drift_us", drift.drift_us);
    __systimer_emit_i64(ctx, "neg_ctrl_drift_ppm", drift.drift_ppm);
    __systimer_emit_u64(ctx, "neg_ctrl_caught", (uint64_t)neg_ctrl_caught);
    __systimer_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __systimer_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, drift.valid);
    VSF_TEST_ASSERT_CTX(ctx, drift.drift_ppm < -20000);
    VSF_TEST_ASSERT_CTX(ctx, exceeds_gate);
    VSF_TEST_ASSERT_CTX(ctx, neg_ctrl_caught == 1u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

#if __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW
static void __run_board_case_5_irq_latency_and_monotonic(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs)
{
    __systimer_board_clk_t bclk;
    vsf_test_rt_clock_ops_t clk;
    if (!__board_init_clock(ctx, obs, &bclk, &clk)) {
        return;
    }
    uint32_t cpu_hz = bclk.cpu_hz;

    const uint32_t get_iters = 1000u;
    uint64_t get_sum_cyc = 0ULL;
    uint64_t get_max_cyc = 0ULL;
    uint32_t backward_steps = 0u;
    uint64_t max_step_us = 0ULL;

    vsf_systimer_tick_t prev = vsf_systimer_get_tick();
    for (uint32_t i = 0u; i < get_iters; i++) {
        uint64_t c0 = vsf_test_perf_cycles(&obs->perf);
        vsf_systimer_tick_t cur = vsf_systimer_get_tick();
        uint64_t c1 = vsf_test_perf_cycles(&obs->perf);
        uint64_t dt_cyc = vsf_test_perf_elapsed_cycles(c0, c1);
        get_sum_cyc += dt_cyc;
        if (dt_cyc > get_max_cyc) {
            get_max_cyc = dt_cyc;
        }
        if (__systimer_tick_is_backward(cur, prev)) {
            backward_steps++;
        } else {
            vsf_systimer_tick_t delta = cur - prev;
            uint64_t step_us = (uint64_t)vsf_systimer_tick_to_us(delta);
            if (step_us > max_step_us) {
                max_step_us = step_us;
            }
        }
        prev = cur;
    }

    uint64_t get_avg_cyc = get_sum_cyc / get_iters;
    uint64_t get_avg_ns = (cpu_hz > 0u) ? ((get_avg_cyc * 1000000000ULL) / cpu_hz) : 0ULL;
    uint64_t get_max_ns = (cpu_hz > 0u) ? ((get_max_cyc * 1000000000ULL) / cpu_hz) : 0ULL;

    uint64_t set_avg_cyc = 0ULL;
    uint64_t set_max_cyc = 0ULL;
    uint64_t set_avg_ns = 0ULL;
    uint64_t set_max_ns = 0ULL;

#if defined(VSF_SYSTIMER_CFG_IMPL_MODE) && \
    (VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_WITH_NORMAL_TIMER) && \
    defined(VSF_KERNEL_CFG_TIMER_MODE) && \
    (VSF_KERNEL_CFG_TIMER_MODE == VSF_KERNEL_CFG_TIMER_MODE_TICKLESS)
    /* Direct vsf_systimer_set() microbenchmark and rearm dead-time calibration
     * temporarily override the hardware timer deadline with `horizon`, which
     * can delay unrelated concurrent kernel timers. Gate it behind an explicit
     * opt-in parameter (`direct_rearm=1`) for exclusive-systimer calibration
     * runs so default Case 5 stays non-intrusive.
     */
    long direct_rearm = vsf_test_param_get_int_ctx(ctx, "direct_rearm", 0L);
    if (direct_rearm != 0L) {
        const uint32_t set_iters = 200u;
        uint64_t set_sum_cyc = 0ULL;
        vsf_systimer_tick_t horizon = vsf_systimer_ms_to_tick(50u);
        vsf_systimer_tick_t jump_limit = vsf_systimer_ms_to_tick(5u);
        uint32_t post_set_jumps = 0u;
        uint32_t set_failures = 0u;
        for (uint32_t i = 0u; i < set_iters; i++) {
            vsf_systimer_tick_t now = vsf_systimer_get_tick();
            if (__systimer_tick_is_backward(now, prev)) {
                backward_steps++;
            }
            prev = now;
            uint64_t c0 = vsf_test_perf_cycles(&obs->perf);
            if (!vsf_systimer_set(now + horizon)) {
                set_failures++;
            }
            uint64_t c1 = vsf_test_perf_cycles(&obs->perf);
            /* RC3 check: immediate read right after CVR=0 must neither rewind nor jump */
            vsf_systimer_tick_t after_set = vsf_systimer_get_tick();
            if (__systimer_tick_is_backward(after_set, now)) {
                backward_steps++;
            } else if ((after_set - now) > jump_limit) {
                post_set_jumps++;
            }
            prev = after_set;
            uint64_t dt_cyc = vsf_test_perf_elapsed_cycles(c0, c1);
            set_sum_cyc += dt_cyc;
            if (dt_cyc > set_max_cyc) {
                set_max_cyc = dt_cyc;
            }
        }
        set_avg_cyc = set_sum_cyc / set_iters;
        set_avg_ns = (cpu_hz > 0u) ? ((set_avg_cyc * 1000000000ULL) / cpu_hz) : 0ULL;
        set_max_ns = (cpu_hz > 0u) ? ((set_max_cyc * 1000000000ULL) / cpu_hz) : 0ULL;
        __systimer_emit_u64(ctx, "post_set_jumps", (uint64_t)post_set_jumps);
        __systimer_emit_u64(ctx, "set_failures", (uint64_t)set_failures);

        /* Rearm dead-time mean-estimate calibration tool:
         * Measure (delta_ref_ticks - delta_systimer_ticks) across cal_iters
         * consecutive vsf_systimer_set() calls. Any failed set() invalidates
         * the batch and suppresses the mean estimate output.
         */
        uint32_t cal_set_failures = 0u;
        uint64_t cal_overshoot = 0ULL;
        {
            const uint32_t cal_iters = 512u;
            uint32_t st_freq = vsf_systimer_get_freq();
#ifdef VSF_ARCH_SYSTIMER_CFG_REARM_COMPENSATION
            int64_t cur_comp = (int64_t)VSF_ARCH_SYSTIMER_CFG_REARM_COMPENSATION;
#else
            int64_t cur_comp = 0;
#endif
            vsf_protect_t cal_orig0 = vsf_protect_int();
            uint64_t cal_ref0 = vsf_test_perf_cycles(&obs->perf);
            vsf_systimer_tick_t cal_dut0 = vsf_systimer_get_tick();
            vsf_unprotect_int(cal_orig0);
            for (uint32_t i = 0u; i < cal_iters; i++) {
                if (!vsf_systimer_set(cal_dut0 + horizon + ((vsf_systimer_tick_t)i << 8))) {
                    cal_set_failures++;
                }
            }
            vsf_protect_t cal_orig1 = vsf_protect_int();
            uint64_t cal_ref1 = vsf_test_perf_cycles(&obs->perf);
            vsf_systimer_tick_t cal_dut1 = vsf_systimer_get_tick();
            vsf_unprotect_int(cal_orig1);
            __systimer_emit_u64(ctx, "cal_set_failures", (uint64_t)cal_set_failures);
            __systimer_emit_u64(ctx, "rearm_comp_current", (uint64_t)cur_comp);
            bool cal_backward = __systimer_tick_is_backward(cal_dut1, cal_dut0);
            if (cal_backward) {
                backward_steps++;
            }
            if ((0u == cal_set_failures) && !cal_backward) {
                uint64_t cal_ref_cyc = vsf_test_perf_elapsed_cycles(cal_ref0, cal_ref1);
                uint64_t cal_dut_ticks = (uint64_t)(cal_dut1 - cal_dut0);
                uint64_t cal_ref_ticks = (cpu_hz > 0u)
                    ? ((cal_ref_cyc * (uint64_t)st_freq) / (uint64_t)cpu_hz)
                    : cal_ref_cyc;
                cal_overshoot = (cal_dut_ticks > cal_ref_ticks)
                    ? (cal_dut_ticks - cal_ref_ticks) : 0ULL;
                int64_t cal_lost_ticks = (int64_t)cal_ref_ticks - (int64_t)cal_dut_ticks;
                int64_t cal_lost_per_rearm = (cal_lost_ticks >= 0)
                    ? ((cal_lost_ticks + (int64_t)(cal_iters / 2u)) / (int64_t)cal_iters)
                    : ((cal_lost_ticks - (int64_t)(cal_iters / 2u)) / (int64_t)cal_iters);
                int64_t cal_comp_mean = cur_comp + cal_lost_per_rearm;
                if (cal_comp_mean < 0) {
                    cal_comp_mean = 0;
                }
                __systimer_emit_u64(ctx, "overshoot", cal_overshoot);
                __systimer_emit_i64(ctx, "rearm_dead_ticks_residual", cal_lost_per_rearm);
                __systimer_emit_u64(ctx, "rearm_comp_mean_estimate", (uint64_t)cal_comp_mean);
            }
        }
        /* Request kernel timer queue rescheduling BEFORE assertions (which may
         * longjmp under VSF_TEST_CFG_LONGJMP) so pre-existing timers are never
         * left delayed by horizon.
         */
        {
            extern void vsf_systimer_evthandler(vsf_systimer_tick_t tick);
            vsf_systimer_evthandler(vsf_systimer_get_tick());
        }
        VSF_TEST_ASSERT_CTX(ctx, post_set_jumps == 0u);
        VSF_TEST_ASSERT_CTX(ctx, set_failures == 0u);
        VSF_TEST_ASSERT_CTX(ctx, 0u == cal_set_failures);
        VSF_TEST_ASSERT_CTX(ctx, 0ULL == cal_overshoot);
    }
#endif

    __systimer_emit_u64(ctx, "get_cycles_avg", get_avg_cyc);
    __systimer_emit_u64(ctx, "get_cycles_max", get_max_cyc);
    __systimer_emit_u64(ctx, "get_ns_avg", get_avg_ns);
    __systimer_emit_u64(ctx, "get_ns_max", get_max_ns);
    __systimer_emit_u64(ctx, "set_cycles_avg", set_avg_cyc);
    __systimer_emit_u64(ctx, "set_cycles_max", set_max_cyc);
    __systimer_emit_u64(ctx, "set_ns_avg", set_avg_ns);
    __systimer_emit_u64(ctx, "set_ns_max", set_max_ns);
    __systimer_emit_u64(ctx, "backward_steps", (uint64_t)backward_steps);
    __systimer_emit_u64(ctx, "max_step_us", max_step_us);

    VSF_TEST_ASSERT_CTX(ctx, backward_steps == 0u);
    VSF_TEST_ASSERT_CTX(ctx, max_step_us < 50000ULL);
}
#else
static void __run_sim_case_5_monotonicity(vsf_test_ctx_t *ctx, __systimer_drift_obs_t *obs)
{
    __systimer_sim_t sim;
    __sim_init(&sim, 0u, 1000ULL);
    __systimer_sim_t sim_bad;
    __sim_init(&sim_bad, 0u, 1000ULL);

    uint32_t backward_steps = 0u;
    uint32_t state_changes = 0u;
    uint64_t prev_us = __sim_dut_time_us(&sim);
    for (uint32_t i = 0u; i < 2000u; i++) {
        uint64_t step_ns = 250333ULL + (uint64_t)((i * 73u) % 997u);
        uint64_t before_ticks = sim.dut_ticks64;
        uint64_t before_rem = sim.residual_ns;
        sim.ref_ns += step_ns;
        sim_bad.ref_ns += step_ns;
        __sim_tickless_reprogram(&sim, true, 0ULL);
        __sim_tickless_reprogram(&sim_bad, false, 0ULL);
        if ((sim.dut_ticks64 != before_ticks) || (sim.residual_ns != before_rem)) {
            state_changes++;
        }
        uint64_t cur_us = __sim_dut_time_us(&sim);
        if (cur_us < prev_us) {
            backward_steps++;
        }
        prev_us = cur_us;
    }

    uint64_t good_us = __sim_dut_time_us(&sim);
    uint64_t bad_us = __sim_dut_time_us(&sim_bad);
    __systimer_emit_u64(ctx, "backward_steps", (uint64_t)backward_steps);
    __systimer_emit_u64(ctx, "state_changes", (uint64_t)state_changes);
    __systimer_emit_u64(ctx, "sim_steps", 2000ULL);
    VSF_TEST_ASSERT_CTX(ctx, backward_steps == 0u);
    VSF_TEST_ASSERT_CTX(ctx, state_changes == 2000u);
    VSF_TEST_ASSERT_CTX(ctx, good_us > bad_us);
    VSF_UNUSED_PARAM(obs);
}
#endif

static void __vsf_test_systimer_drift_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= __SYSTIMER_DRIFT_CASE_COUNT) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    __systimer_drift_obs_t obs;
    memset(&obs, 0, sizeof(obs));
    (void)vsf_test_perf_init(&obs.perf, 0u);
    vsf_test_rt_trace_init(&obs.trace, obs.trace_buf, __SYSTIMER_DRIFT_TRACE_CAP);

    switch (case_idx) {
    case 0u:
#if __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW
        __run_board_case_0_idle(ctx, &obs);
#else
        __run_sim_case_0_idle(ctx, &obs);
#endif
        break;
    case 1u:
#if __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW
        __run_board_case_1_or_2(ctx, &obs, false);
#else
        __run_sim_case_1_periodic_rearm(ctx, &obs);
#endif
        break;
    case 2u:
#if __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW
        __run_board_case_1_or_2(ctx, &obs, true);
#else
        __run_sim_case_2_tickless(ctx, &obs);
#endif
        break;
    case 3u:
        __run_sim_case_3_wraparound(ctx, &obs);
        break;
    case 4u:
        __run_sim_case_4_neg_control(ctx, &obs);
        break;
    case 5u:
#if __VSF_TEST_SYSTIMER_DRIFT_BOARD_HW
        __run_board_case_5_irq_latency_and_monotonic(ctx, &obs);
#else
        __run_sim_case_5_monotonicity(ctx, &obs);
#endif
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#else

typedef int __vsf_test_systimer_drift_unused_t;

#endif /* VSF_USE_TEST == ENABLED */
