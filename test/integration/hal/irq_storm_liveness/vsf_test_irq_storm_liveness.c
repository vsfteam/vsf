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

#define __IRQ_STORM_CASE_COUNT            4u
#define __IRQ_STORM_TRACE_CAP             128u
#define __IRQ_STORM_MAX_STACK             4u

#define __IRQ_ID_NONE                     (-1)
#define __IRQ_ID_FAULT                    0
#define __IRQ_ID_PEER                     1
#define __IRQ_ID_SYSTICK                  2
#define __IRQ_COUNT                       3

#define __IRQ_PRIO_THREAD                 255u

#define __IRQ_STORM_SYSTICK_PERIOD_US     1000u
#define __IRQ_STORM_SYSTICK_ISR_US        5u
#define __IRQ_STORM_PEER_ISR_US           4u
#define __IRQ_STORM_NOMINAL_ISR_US        4u
#define __IRQ_STORM_FAULT_ISR_US          14u
#define __IRQ_STORM_EDA_PERIOD_US         500u

#define __IRQ_STORM_DEFAULT_BUDGET        32u
#define __IRQ_STORM_NOMINAL_BURST_COUNT   500u
#define __IRQ_STORM_RECOVERY_BURST_COUNT  100u

#define __IRQ_STORM_EVT_START             1u
#define __IRQ_STORM_EVT_CHECKPOINT        2u
#define __IRQ_STORM_EVT_FAULT_ASSERT      3u
#define __IRQ_STORM_EVT_MITIGATE_MASK     4u
#define __IRQ_STORM_EVT_FAULT_CLEAR       5u
#define __IRQ_STORM_EVT_RECOVER_DONE      6u
#define __IRQ_STORM_EVT_STARVE_DETECT     7u
#define __IRQ_STORM_EVT_END               8u

#define __IRQ_STORM_CTX_MAIN              0u
#define __IRQ_STORM_CTX_ISR_FAULT         1u
#define __IRQ_STORM_CTX_ISR_PEER          2u
#define __IRQ_STORM_CTX_ISR_SYSTICK       3u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct __irq_line_t {
    uint8_t prio;
    bool enabled;
    bool pending;
    uint32_t isr_duration_us;
    uint32_t entries;
} __irq_line_t;

typedef struct __nvic_frame_t {
    int32_t irq_id;
    uint32_t remaining_us;
} __nvic_frame_t;

typedef struct __irq_storm_sim_t {
    uint64_t ref_us;

    __irq_line_t irqs[__IRQ_COUNT];
    __nvic_frame_t stack[__IRQ_STORM_MAX_STACK];
    uint32_t stack_depth;

    /* Faulting peripheral & mitigation driver */
    bool fault_latched;
    bool mitigation_enabled;
    bool mitigation_tripped;
    uint32_t no_progress_budget;
    uint32_t consec_no_progress;
    uint64_t mitigation_trip_ref_us;
    uint32_t irq_handled;
    uint32_t irq_no_progress;

    /* Legitimate peripheral work generator */
    uint32_t periph_period_us;
    uint32_t periph_target_count;
    uint32_t periph_issued;
    uint32_t periph_pending_work;
    uint32_t periph_completed;
    uint64_t periph_next_issue_us;

    /* Unrelated peer peripheral */
    uint32_t peer_period_us;
    uint32_t peer_target_count;
    uint32_t peer_issued;
    uint32_t peer_pending_work;
    uint32_t peer_completed;
    uint64_t peer_next_issue_us;

    /* SysTick & software timeout */
    uint32_t systick_period_us;
    uint32_t systick_advances;
    uint64_t last_systick_val;
    bool systick_monotonic;
    bool sw_timeout_armed;
    uint32_t sw_timeout_ticks_left;
    bool sw_timeout_fired;

    /* Low-priority EDA heartbeat */
    uint32_t eda_period_us;
    uint64_t last_eda_ref_us;
    uint32_t eda_heartbeats;

    /* External reference-clock liveness supervisors */
    vsf_test_rt_liveness_t *systick_lv;
    vsf_test_rt_liveness_t eda_lv;
    vsf_test_rt_liveness_t peer_lv;
    vsf_test_rt_liveness_t periph_lv;
    vsf_test_rt_trace_t *trace;
    uint32_t trace_seq;
} __irq_storm_sim_t;

typedef struct __irq_storm_obs_t {
    vsf_test_perf_t perf;
    vsf_test_rt_event_t trace_buf[__IRQ_STORM_TRACE_CAP];
    vsf_test_rt_trace_t trace;
    vsf_test_rt_liveness_t liveness;
} __irq_storm_obs_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_irq_storm_liveness_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst,
                                              const char *kv);

/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_irq_storm_liveness = {
    .name          = "hal.integ.irq_storm_liveness",
    .tags          = "integration,hal,irq,liveness,realtime",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = __IRQ_STORM_CASE_COUNT,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_irq_storm_liveness_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_irq_storm_liveness);

/*============================ IMPLEMENTATION ================================*/

static void __irq_storm_fmt_u64(char *buf, size_t size, uint64_t val)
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

static void __irq_storm_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    __irq_storm_fmt_u64(buf, sizeof(buf), val);
    VSF_TEST_METRIC_CTX(ctx, key, "%s", buf);
}

static void __sim_trace_evt(__irq_storm_sim_t *sim, uint16_t evt, uint8_t ctx_id)
{
    if (sim->trace != NULL) {
        sim->trace_seq++;
        vsf_test_rt_trace_push(sim->trace, sim->ref_us, sim->trace_seq, evt, ctx_id, 0u);
    }
}

static void __sim_init(__irq_storm_sim_t *sim, __irq_storm_obs_t *obs,
                       uint8_t fault_prio, uint8_t peer_prio, uint8_t systick_prio,
                       bool mitigation_enabled, uint32_t budget)
{
    memset(sim, 0, sizeof(*sim));

    sim->irqs[__IRQ_ID_FAULT].prio = fault_prio;
    sim->irqs[__IRQ_ID_FAULT].enabled = true;
    sim->irqs[__IRQ_ID_FAULT].isr_duration_us = __IRQ_STORM_NOMINAL_ISR_US;

    sim->irqs[__IRQ_ID_PEER].prio = peer_prio;
    sim->irqs[__IRQ_ID_PEER].enabled = true;
    sim->irqs[__IRQ_ID_PEER].isr_duration_us = __IRQ_STORM_PEER_ISR_US;

    sim->irqs[__IRQ_ID_SYSTICK].prio = systick_prio;
    sim->irqs[__IRQ_ID_SYSTICK].enabled = true;
    sim->irqs[__IRQ_ID_SYSTICK].isr_duration_us = __IRQ_STORM_SYSTICK_ISR_US;

    sim->mitigation_enabled = mitigation_enabled;
    sim->no_progress_budget = (budget > 0u) ? budget : __IRQ_STORM_DEFAULT_BUDGET;

    sim->systick_period_us = __IRQ_STORM_SYSTICK_PERIOD_US;
    sim->systick_monotonic = true;
    sim->eda_period_us = __IRQ_STORM_EDA_PERIOD_US;

    sim->systick_lv = &obs->liveness;
    sim->trace = &obs->trace;

    vsf_test_rt_liveness_init(sim->systick_lv, 0ULL);
    vsf_test_rt_liveness_init(&sim->eda_lv, 0ULL);
    vsf_test_rt_liveness_init(&sim->peer_lv, 0ULL);
    vsf_test_rt_liveness_init(&sim->periph_lv, 0ULL);
}

static void __sim_start_fault(__irq_storm_sim_t *sim)
{
    sim->fault_latched = true;
    sim->consec_no_progress = 0u;
    sim->irqs[__IRQ_ID_FAULT].isr_duration_us = __IRQ_STORM_FAULT_ISR_US;
    sim->irqs[__IRQ_ID_FAULT].pending = true;
    __sim_trace_evt(sim, __IRQ_STORM_EVT_FAULT_ASSERT, __IRQ_STORM_CTX_MAIN);
}

static void __sim_clear_fault_and_reenable(__irq_storm_sim_t *sim, bool reenable)
{
    sim->fault_latched = false;
    sim->consec_no_progress = 0u;
    sim->irqs[__IRQ_ID_FAULT].isr_duration_us = __IRQ_STORM_NOMINAL_ISR_US;
    if (sim->periph_pending_work == 0u) {
        sim->irqs[__IRQ_ID_FAULT].pending = false;
    }
    if (reenable) {
        sim->irqs[__IRQ_ID_FAULT].enabled = true;
    }
    __sim_trace_evt(sim, __IRQ_STORM_EVT_FAULT_CLEAR, __IRQ_STORM_CTX_MAIN);
}

static void __sim_arm_periph_burst(__irq_storm_sim_t *sim, uint32_t count, uint32_t period_us)
{
    sim->periph_period_us = period_us;
    sim->periph_target_count = count;
    sim->periph_issued = 0u;
    sim->periph_pending_work = 0u;
    sim->periph_completed = 0u;
    sim->periph_next_issue_us = sim->ref_us + (uint64_t)period_us;
}

static void __sim_arm_peer(__irq_storm_sim_t *sim, uint32_t count, uint32_t period_us)
{
    sim->peer_period_us = period_us;
    sim->peer_target_count = count;
    sim->peer_issued = 0u;
    sim->peer_pending_work = 0u;
    sim->peer_completed = 0u;
    sim->peer_next_issue_us = sim->ref_us + (uint64_t)period_us;
}

static void __sim_arm_sw_timeout(__irq_storm_sim_t *sim, uint32_t ticks)
{
    sim->sw_timeout_armed = (ticks > 0u);
    sim->sw_timeout_ticks_left = ticks;
    sim->sw_timeout_fired = false;
}

static uint8_t __sim_active_prio(const __irq_storm_sim_t *sim)
{
    if (sim->stack_depth == 0u) {
        return __IRQ_PRIO_THREAD;
    }
    int32_t active_id = sim->stack[sim->stack_depth - 1u].irq_id;
    return sim->irqs[active_id].prio;
}

static void __sim_trigger_sources(__irq_storm_sim_t *sim)
{
    uint64_t t = sim->ref_us;

    if ((t > 0ULL) && ((t % (uint64_t)sim->systick_period_us) == 0ULL)) {
        sim->irqs[__IRQ_ID_SYSTICK].pending = true;
    }

    if ((sim->peer_issued < sim->peer_target_count) && (t >= sim->peer_next_issue_us)) {
        sim->peer_issued++;
        sim->peer_pending_work++;
        sim->peer_next_issue_us += (uint64_t)sim->peer_period_us;
        sim->irqs[__IRQ_ID_PEER].pending = true;
        vsf_test_rt_liveness_accept(&sim->peer_lv);
    }

    if (!sim->fault_latched && (sim->periph_issued < sim->periph_target_count) &&
        (t >= sim->periph_next_issue_us)) {
        sim->periph_issued++;
        sim->periph_pending_work++;
        sim->periph_next_issue_us += (uint64_t)sim->periph_period_us;
        sim->irqs[__IRQ_ID_FAULT].pending = true;
        vsf_test_rt_liveness_accept(&sim->periph_lv);
    }

    if (sim->fault_latched) {
        /* Level-triggered fault line stays asserted continuously until fault clears */
        sim->irqs[__IRQ_ID_FAULT].pending = true;
    }
}

static void __sim_nvic_arbitrate(__irq_storm_sim_t *sim)
{
    uint8_t cur_prio = __sim_active_prio(sim);
    int32_t best_irq = __IRQ_ID_NONE;
    uint8_t best_prio = cur_prio;

    for (int32_t i = 0; i < __IRQ_COUNT; i++) {
        const __irq_line_t *q = &sim->irqs[i];
        if (q->enabled && q->pending && (q->prio < best_prio)) {
            best_prio = q->prio;
            best_irq = i;
        }
    }

    if ((best_irq != __IRQ_ID_NONE) && (sim->stack_depth < __IRQ_STORM_MAX_STACK)) {
        sim->stack[sim->stack_depth].irq_id = best_irq;
        sim->stack[sim->stack_depth].remaining_us = sim->irqs[best_irq].isr_duration_us;
        sim->stack_depth++;
        sim->irqs[best_irq].entries++;
        if ((best_irq != __IRQ_ID_FAULT) || !sim->fault_latched) {
            sim->irqs[best_irq].pending = false;
        }
    }
}

static void __sim_complete_irq(__irq_storm_sim_t *sim, int32_t irq_id)
{
    if (irq_id == __IRQ_ID_SYSTICK) {
        uint64_t next_tick = sim->last_systick_val + 1ULL;
        if (next_tick <= sim->last_systick_val) {
            sim->systick_monotonic = false;
        }
        sim->last_systick_val = next_tick;
        sim->systick_advances++;
        vsf_test_rt_liveness_complete(sim->systick_lv, sim->ref_us);
        if (sim->sw_timeout_armed && (sim->sw_timeout_ticks_left > 0u)) {
            sim->sw_timeout_ticks_left--;
            if (sim->sw_timeout_ticks_left == 0u) {
                sim->sw_timeout_fired = true;
            }
        }
    } else if (irq_id == __IRQ_ID_PEER) {
        if (sim->peer_pending_work > 0u) {
            sim->peer_pending_work--;
            sim->peer_completed++;
            vsf_test_rt_liveness_complete(&sim->peer_lv, sim->ref_us);
        }
        if (sim->peer_pending_work > 0u) {
            sim->irqs[__IRQ_ID_PEER].pending = true;
        }
    } else if (irq_id == __IRQ_ID_FAULT) {
        if (sim->fault_latched) {
            sim->irq_no_progress++;
            sim->consec_no_progress++;
            if (sim->mitigation_enabled && !sim->mitigation_tripped &&
                (sim->consec_no_progress >= sim->no_progress_budget)) {
                sim->irqs[__IRQ_ID_FAULT].enabled = false;
                sim->mitigation_tripped = true;
                sim->mitigation_trip_ref_us = sim->ref_us;
                __sim_trace_evt(sim, __IRQ_STORM_EVT_MITIGATE_MASK, __IRQ_STORM_CTX_ISR_FAULT);
            }
        } else {
            if (sim->periph_pending_work > 0u) {
                sim->periph_pending_work--;
                sim->periph_completed++;
                sim->irq_handled++;
                sim->consec_no_progress = 0u;
                vsf_test_rt_liveness_complete(&sim->periph_lv, sim->ref_us);
            }
            if (sim->periph_pending_work > 0u) {
                sim->irqs[__IRQ_ID_FAULT].pending = true;
            }
        }
    }
}

static void __sim_run_until(__irq_storm_sim_t *sim, uint64_t target_ref_us)
{
    while (sim->ref_us < target_ref_us) {
        __sim_trigger_sources(sim);
        __sim_nvic_arbitrate(sim);

        sim->ref_us++;
        if (sim->stack_depth > 0u) {
            __nvic_frame_t *top = &sim->stack[sim->stack_depth - 1u];
            if (top->remaining_us > 0u) {
                top->remaining_us--;
            }
            if (top->remaining_us == 0u) {
                int32_t finished_id = top->irq_id;
                __sim_complete_irq(sim, finished_id);
                sim->stack_depth--;
            }
        } else {
            if ((sim->ref_us - sim->last_eda_ref_us) >= (uint64_t)sim->eda_period_us) {
                sim->last_eda_ref_us = sim->ref_us;
                sim->eda_heartbeats++;
                vsf_test_rt_liveness_complete(&sim->eda_lv, sim->ref_us);
            }
        }

        /* External reference-clock liveness supervision (independent of SysTick) */
        vsf_test_rt_liveness_poll(sim->systick_lv, sim->ref_us);
        vsf_test_rt_liveness_poll(&sim->eda_lv, sim->ref_us);
        vsf_test_rt_liveness_poll(&sim->peer_lv, sim->ref_us);
        vsf_test_rt_liveness_poll(&sim->periph_lv, sim->ref_us);
    }
}

static void __run_case_0_nominal_burst(vsf_test_ctx_t *ctx, __irq_storm_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "nominal_burst_with_progress", "burst=500");

    __irq_storm_sim_t sim;
    __sim_init(&sim, obs, 1u, 2u, 3u, true, __IRQ_STORM_DEFAULT_BUDGET);

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    __sim_trace_evt(&sim, __IRQ_STORM_EVT_START, __IRQ_STORM_CTX_MAIN);

    __sim_arm_periph_burst(&sim, __IRQ_STORM_NOMINAL_BURST_COUNT, 20u);
    __sim_arm_peer(&sim, 20u, 500u);

    for (uint32_t chunk = 1u; chunk <= 10u; chunk++) {
        __sim_run_until(&sim, (uint64_t)chunk * 1000ULL);
        __sim_trace_evt(&sim, __IRQ_STORM_EVT_CHECKPOINT, __IRQ_STORM_CTX_MAIN);
    }
    __sim_run_until(&sim, 10200ULL);

    __sim_trace_evt(&sim, __IRQ_STORM_EVT_END, __IRQ_STORM_CTX_MAIN);
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);

    __irq_storm_emit_u64(ctx, "irq_handled", (uint64_t)sim.irq_handled);
    __irq_storm_emit_u64(ctx, "irq_no_progress", (uint64_t)sim.irq_no_progress);
    __irq_storm_emit_u64(ctx, "periph_completed", (uint64_t)sim.periph_completed);
    __irq_storm_emit_u64(ctx, "systick_advances", (uint64_t)sim.systick_advances);
    __irq_storm_emit_u64(ctx, "systick_monotonic", sim.systick_monotonic ? 1ULL : 0ULL);
    __irq_storm_emit_u64(ctx, "eda_heartbeats", (uint64_t)sim.eda_heartbeats);
    __irq_storm_emit_u64(ctx, "peer_completed", (uint64_t)sim.peer_completed);
    __irq_storm_emit_u64(ctx, "peer_expected", (uint64_t)sim.peer_target_count);
    __irq_storm_emit_u64(ctx, "max_no_progress_us", obs->liveness.max_no_progress_us);
    __irq_storm_emit_u64(ctx, "low_max_no_progress_us", sim.eda_lv.max_no_progress_us);
    __irq_storm_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __irq_storm_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, sim.periph_completed == __IRQ_STORM_NOMINAL_BURST_COUNT);
    VSF_TEST_ASSERT_CTX(ctx, sim.irq_handled == __IRQ_STORM_NOMINAL_BURST_COUNT);
    VSF_TEST_ASSERT_CTX(ctx, sim.irq_no_progress == 0u);
    VSF_TEST_ASSERT_CTX(ctx, sim.systick_monotonic);
    VSF_TEST_ASSERT_CTX(ctx, sim.systick_advances >= 9u);
    VSF_TEST_ASSERT_CTX(ctx, sim.eda_heartbeats >= 15u);
    VSF_TEST_ASSERT_CTX(ctx, sim.peer_completed == sim.peer_target_count);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.max_no_progress_us <= 1500ULL);
    VSF_TEST_ASSERT_CTX(ctx, sim.periph_lv.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, sim.peer_lv.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_1_storm_mitigated(vsf_test_ctx_t *ctx, __irq_storm_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "storm_mitigated_by_budget", "budget=32,storm_period_us=14");

    __irq_storm_sim_t sim;
    __sim_init(&sim, obs, 1u, 2u, 3u, true, __IRQ_STORM_DEFAULT_BUDGET);

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    __sim_trace_evt(&sim, __IRQ_STORM_EVT_START, __IRQ_STORM_CTX_MAIN);

    __sim_arm_peer(&sim, 16u, 250u);
    __sim_start_fault(&sim);
    __sim_run_until(&sim, 5000ULL);
    __sim_trace_evt(&sim, __IRQ_STORM_EVT_CHECKPOINT, __IRQ_STORM_CTX_MAIN);

    /* Fault clears and driver re-enables peripheral IRQ for 100% recovery */
    __sim_clear_fault_and_reenable(&sim, true);
    __sim_arm_periph_burst(&sim, __IRQ_STORM_RECOVERY_BURST_COUNT, 20u);
    __sim_run_until(&sim, 7200ULL);
    __sim_trace_evt(&sim, __IRQ_STORM_EVT_RECOVER_DONE, __IRQ_STORM_CTX_MAIN);

    __sim_trace_evt(&sim, __IRQ_STORM_EVT_END, __IRQ_STORM_CTX_MAIN);
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);

    __irq_storm_emit_u64(ctx, "irq_no_progress", (uint64_t)sim.irq_no_progress);
    __irq_storm_emit_u64(ctx, "mitigation_tripped", sim.mitigation_tripped ? 1ULL : 0ULL);
    __irq_storm_emit_u64(ctx, "mitigation_trip_us", sim.mitigation_trip_ref_us);
    __irq_storm_emit_u64(ctx, "systick_advances", (uint64_t)sim.systick_advances);
    __irq_storm_emit_u64(ctx, "eda_heartbeats", (uint64_t)sim.eda_heartbeats);
    __irq_storm_emit_u64(ctx, "peer_completed", (uint64_t)sim.peer_completed);
    __irq_storm_emit_u64(ctx, "peer_expected", (uint64_t)sim.peer_target_count);
    __irq_storm_emit_u64(ctx, "recovery_completed", (uint64_t)sim.periph_completed);
    __irq_storm_emit_u64(ctx, "recovery_expected", (uint64_t)sim.periph_target_count);
    __irq_storm_emit_u64(ctx, "max_no_progress_us", obs->liveness.max_no_progress_us);
    __irq_storm_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __irq_storm_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, sim.mitigation_tripped);
    VSF_TEST_ASSERT_CTX(ctx, sim.irq_no_progress == __IRQ_STORM_DEFAULT_BUDGET);
    VSF_TEST_ASSERT_CTX(ctx, sim.systick_advances > 0u);
    VSF_TEST_ASSERT_CTX(ctx, sim.eda_heartbeats > 0u);
    VSF_TEST_ASSERT_CTX(ctx, sim.peer_completed == sim.peer_target_count);
    VSF_TEST_ASSERT_CTX(ctx, sim.periph_completed == __IRQ_STORM_RECOVERY_BURST_COUNT);
    VSF_TEST_ASSERT_CTX(ctx, sim.periph_lv.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, sim.peer_lv.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_2_priority_isolation(vsf_test_ctx_t *ctx, __irq_storm_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "storm_priority_isolation", "fault_prio=6,systick_prio=3,peer_prio=2");

    __irq_storm_sim_t sim;
    /* Faulting peripheral runs at prio 6 (lower than peer prio 2 and SysTick prio 3) */
    __sim_init(&sim, obs, 6u, 2u, 3u, false, __IRQ_STORM_DEFAULT_BUDGET);

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    __sim_trace_evt(&sim, __IRQ_STORM_EVT_START, __IRQ_STORM_CTX_MAIN);

    __sim_arm_peer(&sim, 16u, 250u);
    __sim_start_fault(&sim);
    __sim_run_until(&sim, 5050ULL);
    __sim_trace_evt(&sim, __IRQ_STORM_EVT_CHECKPOINT, __IRQ_STORM_CTX_MAIN);

    /* Clear fault after 5+ ms isolation window and let low-priority EDA resume */
    __sim_clear_fault_and_reenable(&sim, true);
    __sim_run_until(&sim, 6200ULL);

    __sim_trace_evt(&sim, __IRQ_STORM_EVT_END, __IRQ_STORM_CTX_MAIN);
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);

    __irq_storm_emit_u64(ctx, "systick_advances", (uint64_t)sim.systick_advances);
    __irq_storm_emit_u64(ctx, "peer_completed", (uint64_t)sim.peer_completed);
    __irq_storm_emit_u64(ctx, "peer_expected", (uint64_t)sim.peer_target_count);
    __irq_storm_emit_u64(ctx, "eda_heartbeats", (uint64_t)sim.eda_heartbeats);
    __irq_storm_emit_u64(ctx, "irq_no_progress", (uint64_t)sim.irq_no_progress);
    __irq_storm_emit_u64(ctx, "max_no_progress_us", obs->liveness.max_no_progress_us);
    __irq_storm_emit_u64(ctx, "low_max_no_progress_us", sim.eda_lv.max_no_progress_us);
    __irq_storm_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __irq_storm_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, sim.systick_advances >= 5u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.max_no_progress_us < 2000ULL);
    VSF_TEST_ASSERT_CTX(ctx, sim.peer_completed == sim.peer_target_count);
    VSF_TEST_ASSERT_CTX(ctx, sim.eda_lv.max_no_progress_us >= 5000ULL);
    VSF_TEST_ASSERT_CTX(ctx, sim.eda_heartbeats > 0u);
    VSF_TEST_ASSERT_CTX(ctx, sim.peer_lv.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_3_neg_control_starves_systick(vsf_test_ctx_t *ctx, __irq_storm_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "neg_control_unmitigated_storm_starves_systick", "fault_prio=1,mitigation=0");

    __irq_storm_sim_t sim;
    /* Faulting peripheral at higher NVIC prio (1) than SysTick (3) with mitigation disabled */
    __sim_init(&sim, obs, 1u, 2u, 3u, false, __IRQ_STORM_DEFAULT_BUDGET);

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    __sim_trace_evt(&sim, __IRQ_STORM_EVT_START, __IRQ_STORM_CTX_MAIN);

    /* Arm a 3-tick (3 ms) software timeout driven by SysTick */
    __sim_arm_sw_timeout(&sim, 3u);
    __sim_start_fault(&sim);
    __sim_run_until(&sim, 6000ULL);

    uint32_t neg_ctrl_caught =
        ((sim.systick_advances == 0u) && (sim.eda_heartbeats == 0u) && (!sim.sw_timeout_fired) &&
         (obs->liveness.max_no_progress_us >= 5000ULL))
            ? 1u
            : 0u;
    if (neg_ctrl_caught == 1u) {
        __sim_trace_evt(&sim, __IRQ_STORM_EVT_STARVE_DETECT, __IRQ_STORM_CTX_MAIN);
    }

    __sim_trace_evt(&sim, __IRQ_STORM_EVT_END, __IRQ_STORM_CTX_MAIN);
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);

    __irq_storm_emit_u64(ctx, "systick_advances", (uint64_t)sim.systick_advances);
    __irq_storm_emit_u64(ctx, "eda_heartbeats", (uint64_t)sim.eda_heartbeats);
    __irq_storm_emit_u64(ctx, "sw_timeout_fired", sim.sw_timeout_fired ? 1ULL : 0ULL);
    __irq_storm_emit_u64(ctx, "irq_no_progress", (uint64_t)sim.irq_no_progress);
    __irq_storm_emit_u64(ctx, "neg_ctrl_starved_us", obs->liveness.max_no_progress_us);
    __irq_storm_emit_u64(ctx, "neg_ctrl_caught", (uint64_t)neg_ctrl_caught);
    __irq_storm_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __irq_storm_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, sim.systick_advances == 0u);
    VSF_TEST_ASSERT_CTX(ctx, sim.eda_heartbeats == 0u);
    VSF_TEST_ASSERT_CTX(ctx, !sim.sw_timeout_fired);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.max_no_progress_us >= 5000ULL);
    VSF_TEST_ASSERT_CTX(ctx, neg_ctrl_caught == 1u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __vsf_test_irq_storm_liveness_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst,
                                              const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= __IRQ_STORM_CASE_COUNT) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    __irq_storm_obs_t obs;
    memset(&obs, 0, sizeof(obs));
    (void)vsf_test_perf_init(&obs.perf, 0u);
    vsf_test_rt_trace_init(&obs.trace, obs.trace_buf, __IRQ_STORM_TRACE_CAP);

    switch (case_idx) {
    case 0u:
        __run_case_0_nominal_burst(ctx, &obs);
        break;
    case 1u:
        __run_case_1_storm_mitigated(ctx, &obs);
        break;
    case 2u:
        __run_case_2_priority_isolation(ctx, &obs);
        break;
    case 3u:
        __run_case_3_neg_control_starves_systick(ctx, &obs);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#else

typedef int __vsf_test_irq_storm_liveness_unused_t;

#endif /* VSF_USE_TEST == ENABLED */
