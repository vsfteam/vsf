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

#include "kernel/vsf_kernel.h"
#include "vsf_test_rt_obs.h"
#include "./vsf_test_irq_eda_deadline.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_KERNEL == ENABLED)

#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_IRQ_EDA_DEADLINE_PERIOD_US       1000u
#define VSF_IRQ_EDA_DEADLINE_MAX_FRAMES      256u
#define VSF_IRQ_EDA_DEADLINE_TRACE_CAP       2048u
#define VSF_IRQ_EDA_DEADLINE_TINY_TRACE_CAP  8u
#define VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES  200u
#define VSF_IRQ_EDA_DEADLINE_BURST_LEN       64u
#define VSF_IRQ_EDA_DEADLINE_NEG_FRAMES      10u
#define VSF_IRQ_EDA_DEADLINE_NEG_BLOCKER_US  1400u

#define VSF_IRQ_EDA_DEADLINE_EVT_STOP        (VSF_EVT_USER + 1)
#define VSF_IRQ_EDA_DEADLINE_EVT_MID_WORK    (VSF_EVT_USER + 2)
#define VSF_IRQ_EDA_DEADLINE_EVT_LOW_WORK    (VSF_EVT_USER + 3)
#define VSF_IRQ_EDA_DEADLINE_EVT_BURST_BASE  (VSF_EVT_USER + 0x10)
#define VSF_IRQ_EDA_DEADLINE_EVT_FRAME_BASE  (VSF_EVT_USER + 0x100)

#define RT_STAGE_T0_IRQ  0u
#define RT_STAGE_T1_ISR  1u
#define RT_STAGE_T2_HIGH 2u
#define RT_STAGE_T3_CONS 3u
#define RT_STAGE_T4_DONE 4u

#define RT_CTX_IRQ   0u
#define RT_CTX_ISR   1u
#define RT_CTX_HIGH  2u
#define RT_CTX_CONS  3u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_irq_eda_deadline_cfg_t {
    uint32_t target_frames;
    uint32_t period_us;
    uint32_t isr_cost_us;
    uint32_t high_work_us;
    uint32_t cons_work_us;
    uint32_t contention_x100;
    uint32_t frame_spread_us;
    uint32_t blocker_frames;
    uint32_t blocker_us;
    bool mid_enable;
    uint32_t mid_first_us;
    uint32_t mid_period_us;
    uint32_t mid_work_us;
    uint32_t mid_total_jobs;
    bool low_enable;
    uint32_t low_work_us;
    bool burst_enable;
    uint32_t burst_trigger_seq;
    uint32_t burst_work_us;
    vsf_test_rt_event_t *trace_buf;
    uint32_t trace_cap;
    const char *perf_prefix;
} vsf_irq_eda_deadline_cfg_t;

typedef struct vsf_irq_eda_deadline_summary_t {
    uint32_t frames_matched;
    uint32_t deadline_misses;
    uint32_t max_consec_misses;
    uint64_t irq_to_eda_avg_us;
    uint64_t irq_to_eda_p95_us;
    uint64_t irq_to_eda_max_us;
    uint64_t e2e_avg_us;
    uint64_t e2e_p95_us;
    uint64_t e2e_max_us;
    bool trace_valid;
    bool monotonic_ok;
} vsf_irq_eda_deadline_summary_t;

typedef struct vsf_irq_eda_deadline_run_t {
    vsf_eda_t high_eda;
    vsf_eda_t cons_eda;
    vsf_eda_t mid_eda;
    vsf_eda_t low_eda;
    vsf_eda_t burst_eda;

    vsf_test_perf_t *perf;
    vsf_test_perf_stats_t *host_stats;
    vsf_test_rt_trace_t trace;
    vsf_test_rt_liveness_t frame_liveness;
    vsf_test_rt_liveness_t low_liveness;
    vsf_test_rt_liveness_t burst_liveness;

    vsf_irq_eda_deadline_cfg_t cfg;

    uint64_t frame_t1_tsc[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];
    uint32_t mid_inflight;
    uint32_t mid_completed;
    bool low_stop_req;
    bool burst_injected;
    uint32_t burst_expected_seq;
    bool burst_order_ok;
    uint32_t burst_post_err;
    uint32_t irq_post_err;
    uint32_t high_post_err;

    uint8_t high_inited;
    uint8_t cons_inited;
    uint8_t mid_inited;
    uint8_t low_inited;
    uint8_t burst_inited;
    uint8_t high_stopped;
    uint8_t cons_stopped;
    uint8_t mid_stopped;
    uint8_t low_stopped;
    uint8_t burst_stopped;
} vsf_irq_eda_deadline_run_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_irq_eda_deadline_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static vsf_irq_eda_deadline_run_t __s_run;
static vsf_test_rt_event_t __s_trace_buf[VSF_IRQ_EDA_DEADLINE_TRACE_CAP];

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_kernel_irq_eda_deadline = {
    .name          = "kernel.integ.irq_eda_deadline",
    .tags          = "integration,kernel,realtime,deadline",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 5u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_irq_eda_deadline_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_irq_eda_deadline);

/*============================ IMPLEMENTATION ================================*/

static void __pump(void)
{
#if defined(VSF_IRQ_EDA_DEADLINE_HOST_STUB) && (VSF_IRQ_EDA_DEADLINE_HOST_STUB == 1)
    irq_eda_deadline_host_pump();
#else
    vsf_test_delay_ms(1u);
#endif
}

static uint64_t __rt_ref_time_us(void *ctx)
{
    VSF_UNUSED_PARAM(ctx);
    return irq_eda_deadline_ref_now_us();
}

static uint64_t __rt_dut_time_us(void *ctx)
{
    VSF_UNUSED_PARAM(ctx);
    return irq_eda_deadline_dut_now_us();
}

static void __emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    char rev[24];
    size_t n = 0u;

    if (val == 0u) {
        buf[0] = '0';
        buf[1] = '\0';
    } else {
        while ((val > 0u) && (n < sizeof(rev))) {
            rev[n++] = (char)('0' + (val % 10u));
            val /= 10u;
        }
        for (size_t i = 0u; i < n; i++) {
            buf[i] = rev[n - 1u - i];
        }
        buf[n] = '\0';
    }
    VSF_TEST_METRIC_CTX(ctx, key, "%s", buf);
}

static void __init_perf_timer(vsf_test_ctx_t *ctx, vsf_test_perf_t *perf, uint32_t *cpu_hz_out)
{
    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", 0L);
    if (cpu_mhz < 0L) {
        cpu_mhz = 0L;
    } else if (cpu_mhz > 10000L) {
        cpu_mhz = 10000L;
    }
    uint32_t req_hz = (uint32_t)cpu_mhz * 1000000u;
    (void)vsf_test_perf_init(perf, req_hz);
    uint32_t eff_hz = vsf_test_perf_cpu_hz(perf);
    *cpu_hz_out = (eff_hz > 0u) ? eff_hz : req_hz;
}

static uint32_t __scale_contention_us(uint32_t base_us, uint32_t contention_x100)
{
    return (uint32_t)(((uint64_t)base_us * (uint64_t)contention_x100) / 100u);
}

static void __sort_u64(uint64_t *arr, uint32_t n)
{
    for (uint32_t i = 1u; i < n; i++) {
        uint64_t v = arr[i];
        uint32_t j = i;
        while ((j > 0u) && (arr[j - 1u] > v)) {
            arr[j] = arr[j - 1u];
            j--;
        }
        arr[j] = v;
    }
}

static void __analyze_trace(const vsf_test_rt_trace_t *tr, uint32_t n_frames, uint32_t deadline_us,
                            vsf_irq_eda_deadline_summary_t *out)
{
    uint64_t t0[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];
    uint64_t t1[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];
    uint64_t t2[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];
    uint64_t t3[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];
    uint64_t t4[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];
    uint8_t mask[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];
    uint64_t i2e_samples[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];
    uint64_t e2e_samples[VSF_IRQ_EDA_DEADLINE_MAX_FRAMES];

    memset(out, 0, sizeof(*out));
    out->trace_valid = vsf_test_rt_trace_valid(tr);
    out->monotonic_ok = true;

    if ((tr == NULL) || (tr->buf == NULL) || (n_frames == 0u) || (n_frames > VSF_IRQ_EDA_DEADLINE_MAX_FRAMES)) {
        out->monotonic_ok = false;
        return;
    }

    memset(t0, 0, sizeof(t0));
    memset(t1, 0, sizeof(t1));
    memset(t2, 0, sizeof(t2));
    memset(t3, 0, sizeof(t3));
    memset(t4, 0, sizeof(t4));
    memset(mask, 0, sizeof(mask));

    for (uint32_t i = 0u; i < tr->count; i++) {
        const vsf_test_rt_event_t *e = &tr->buf[i];
        if (e->sequence >= n_frames) {
            continue;
        }
        switch (e->event) {
        case RT_STAGE_T0_IRQ:
            t0[e->sequence] = e->timestamp_us;
            mask[e->sequence] |= (1u << 0);
            break;
        case RT_STAGE_T1_ISR:
            t1[e->sequence] = e->timestamp_us;
            mask[e->sequence] |= (1u << 1);
            break;
        case RT_STAGE_T2_HIGH:
            t2[e->sequence] = e->timestamp_us;
            mask[e->sequence] |= (1u << 2);
            break;
        case RT_STAGE_T3_CONS:
            t3[e->sequence] = e->timestamp_us;
            mask[e->sequence] |= (1u << 3);
            break;
        case RT_STAGE_T4_DONE:
            t4[e->sequence] = e->timestamp_us;
            mask[e->sequence] |= (1u << 4);
            break;
        default:
            break;
        }
    }

    uint64_t i2e_sum = 0u;
    uint64_t e2e_sum = 0u;
    uint32_t cur_consec = 0u;

    for (uint32_t s = 0u; s < n_frames; s++) {
        if (mask[s] != 0x1Fu) {
            continue;
        }
        if ((t1[s] < t0[s]) || (t2[s] < t1[s]) || (t3[s] < t2[s]) || (t4[s] < t3[s])) {
            out->monotonic_ok = false;
        }
        uint64_t i2e = t2[s] - t0[s];
        uint64_t e2e = t4[s] - t0[s];

        i2e_samples[out->frames_matched] = i2e;
        e2e_samples[out->frames_matched] = e2e;
        out->frames_matched++;

        i2e_sum += i2e;
        e2e_sum += e2e;
        if (i2e > out->irq_to_eda_max_us) {
            out->irq_to_eda_max_us = i2e;
        }
        if (e2e > out->e2e_max_us) {
            out->e2e_max_us = e2e;
        }

        if (e2e > (uint64_t)deadline_us) {
            out->deadline_misses++;
            cur_consec++;
            if (cur_consec > out->max_consec_misses) {
                out->max_consec_misses = cur_consec;
            }
        } else {
            cur_consec = 0u;
        }
    }

    if (out->frames_matched > 0u) {
        out->irq_to_eda_avg_us = i2e_sum / out->frames_matched;
        out->e2e_avg_us = e2e_sum / out->frames_matched;

        __sort_u64(i2e_samples, out->frames_matched);
        __sort_u64(e2e_samples, out->frames_matched);

        uint32_t rank = ((out->frames_matched * 95u) + 99u) / 100u;
        uint32_t p95_idx = (rank > 0u) ? (rank - 1u) : 0u;
        if (p95_idx >= out->frames_matched) {
            p95_idx = out->frames_matched - 1u;
        }
        out->irq_to_eda_p95_us = i2e_samples[p95_idx];
        out->e2e_p95_us = e2e_samples[p95_idx];
    }
}

static void __on_frame_irq(void *ctx, uint32_t seq, uint64_t arrival_us, uint64_t isr_post_us)
{
    vsf_irq_eda_deadline_run_t *r = (vsf_irq_eda_deadline_run_t *)ctx;

    if (r->cfg.low_enable) {
        vsf_test_rt_liveness_poll(&r->low_liveness, arrival_us);
    }

    vsf_test_rt_liveness_accept(&r->frame_liveness);
    vsf_test_rt_trace_push(&r->trace, arrival_us, seq, RT_STAGE_T0_IRQ, RT_CTX_IRQ, 0u);
    vsf_test_rt_trace_push(&r->trace, isr_post_us, seq, RT_STAGE_T1_ISR, RT_CTX_ISR, 0u);

    if (seq < VSF_IRQ_EDA_DEADLINE_MAX_FRAMES) {
        r->frame_t1_tsc[seq] = vsf_test_perf_cycles(r->perf);
    }

    if (vsf_eda_post_evt(&r->high_eda, (vsf_evt_t)(VSF_IRQ_EDA_DEADLINE_EVT_FRAME_BASE + (vsf_evt_t)seq)) !=
        VSF_ERR_NONE) {
        r->irq_post_err++;
    }

    if (r->cfg.burst_enable && !r->burst_injected && (seq == r->cfg.burst_trigger_seq)) {
        r->burst_injected = true;
        for (uint32_t k = 0u; k < VSF_IRQ_EDA_DEADLINE_BURST_LEN; k++) {
            vsf_test_rt_liveness_accept(&r->burst_liveness);
            if (vsf_eda_post_evt(&r->burst_eda, (vsf_evt_t)(VSF_IRQ_EDA_DEADLINE_EVT_BURST_BASE + (vsf_evt_t)k)) !=
                VSF_ERR_NONE) {
                r->burst_post_err++;
            }
        }
    }
}

static void __on_mid_tick(void *ctx)
{
    vsf_irq_eda_deadline_run_t *r = (vsf_irq_eda_deadline_run_t *)ctx;
    r->mid_inflight++;
    (void)vsf_eda_post_evt(&r->mid_eda, VSF_IRQ_EDA_DEADLINE_EVT_MID_WORK);
}

static void __high_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_irq_eda_deadline_run_t *r = vsf_container_of(eda, vsf_irq_eda_deadline_run_t, high_eda);
    if (evt == VSF_EVT_INIT) {
        r->high_inited = 1u;
        return;
    }
    if (evt == VSF_IRQ_EDA_DEADLINE_EVT_STOP) {
        r->high_stopped = 1u;
        vsf_eda_return(0);
        return;
    }
    if ((evt >= VSF_IRQ_EDA_DEADLINE_EVT_FRAME_BASE) &&
        (evt < (VSF_IRQ_EDA_DEADLINE_EVT_FRAME_BASE + (vsf_evt_t)VSF_IRQ_EDA_DEADLINE_MAX_FRAMES))) {
        uint32_t seq = (uint32_t)(evt - VSF_IRQ_EDA_DEADLINE_EVT_FRAME_BASE);
        vsf_test_rt_trace_push(&r->trace, irq_eda_deadline_sim_now_us(), seq, RT_STAGE_T2_HIGH, RT_CTX_HIGH, 0u);

        uint32_t work_us = r->cfg.high_work_us;
        if ((r->cfg.frame_spread_us > 0u) && (work_us > 0u)) {
            work_us += (seq % 5u) * r->cfg.frame_spread_us;
        }
        work_us = __scale_contention_us(work_us, r->cfg.contention_x100);
        if ((r->cfg.blocker_us > 0u) && (seq < r->cfg.blocker_frames)) {
            work_us += r->cfg.blocker_us;
        }
        irq_eda_deadline_sim_work_us(work_us);

        if (vsf_eda_post_evt(&r->cons_eda, evt) != VSF_ERR_NONE) {
            r->high_post_err++;
        }
    }
}

static void __cons_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_irq_eda_deadline_run_t *r = vsf_container_of(eda, vsf_irq_eda_deadline_run_t, cons_eda);
    if (evt == VSF_EVT_INIT) {
        r->cons_inited = 1u;
        return;
    }
    if (evt == VSF_IRQ_EDA_DEADLINE_EVT_STOP) {
        r->cons_stopped = 1u;
        vsf_eda_return(0);
        return;
    }
    if ((evt >= VSF_IRQ_EDA_DEADLINE_EVT_FRAME_BASE) &&
        (evt < (VSF_IRQ_EDA_DEADLINE_EVT_FRAME_BASE + (vsf_evt_t)VSF_IRQ_EDA_DEADLINE_MAX_FRAMES))) {
        uint32_t seq = (uint32_t)(evt - VSF_IRQ_EDA_DEADLINE_EVT_FRAME_BASE);
        vsf_test_rt_trace_push(&r->trace, irq_eda_deadline_sim_now_us(), seq, RT_STAGE_T3_CONS, RT_CTX_CONS, 0u);

        uint32_t work_us = __scale_contention_us(r->cfg.cons_work_us, r->cfg.contention_x100);
        irq_eda_deadline_sim_work_us(work_us);

        uint64_t t4_us = irq_eda_deadline_sim_now_us();
        vsf_test_rt_trace_push(&r->trace, t4_us, seq, RT_STAGE_T4_DONE, RT_CTX_CONS, 0u);
        vsf_test_rt_liveness_complete(&r->frame_liveness, irq_eda_deadline_ref_now_us());

        if (seq < VSF_IRQ_EDA_DEADLINE_MAX_FRAMES) {
            uint64_t t4_tsc = vsf_test_perf_cycles(r->perf);
            vsf_test_perf_stats_record(r->host_stats, vsf_test_perf_elapsed_cycles(r->frame_t1_tsc[seq], t4_tsc));
        }
    }
}

static void __mid_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_irq_eda_deadline_run_t *r = vsf_container_of(eda, vsf_irq_eda_deadline_run_t, mid_eda);
    if (evt == VSF_EVT_INIT) {
        r->mid_inited = 1u;
        return;
    }
    if (evt == VSF_IRQ_EDA_DEADLINE_EVT_STOP) {
        r->mid_stopped = 1u;
        vsf_eda_return(0);
        return;
    }
    if (evt == VSF_IRQ_EDA_DEADLINE_EVT_MID_WORK) {
        irq_eda_deadline_sim_work_us(r->cfg.mid_work_us);
        r->mid_completed++;
        if (r->mid_inflight > 0u) {
            r->mid_inflight--;
        }
    }
}

static void __low_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_irq_eda_deadline_run_t *r = vsf_container_of(eda, vsf_irq_eda_deadline_run_t, low_eda);
    if (evt == VSF_EVT_INIT) {
        r->low_inited = 1u;
        return;
    }
    if (evt == VSF_IRQ_EDA_DEADLINE_EVT_STOP) {
        r->low_stopped = 1u;
        vsf_eda_return(0);
        return;
    }
    if (evt == VSF_IRQ_EDA_DEADLINE_EVT_LOW_WORK) {
        irq_eda_deadline_sim_work_us(r->cfg.low_work_us);
        vsf_test_rt_liveness_complete(&r->low_liveness, irq_eda_deadline_ref_now_us());

        if (!r->low_stop_req && (r->frame_liveness.completed < r->cfg.target_frames)) {
            vsf_test_rt_liveness_accept(&r->low_liveness);
            (void)vsf_eda_post_evt(&r->low_eda, VSF_IRQ_EDA_DEADLINE_EVT_LOW_WORK);
        }
    }
}

static void __burst_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_irq_eda_deadline_run_t *r = vsf_container_of(eda, vsf_irq_eda_deadline_run_t, burst_eda);
    if (evt == VSF_EVT_INIT) {
        r->burst_inited = 1u;
        return;
    }
    if (evt == VSF_IRQ_EDA_DEADLINE_EVT_STOP) {
        r->burst_stopped = 1u;
        vsf_eda_return(0);
        return;
    }
    if ((evt >= VSF_IRQ_EDA_DEADLINE_EVT_BURST_BASE) &&
        (evt < (VSF_IRQ_EDA_DEADLINE_EVT_BURST_BASE + (vsf_evt_t)VSF_IRQ_EDA_DEADLINE_BURST_LEN))) {
        uint32_t seq = (uint32_t)(evt - VSF_IRQ_EDA_DEADLINE_EVT_BURST_BASE);
        if (seq != r->burst_expected_seq) {
            r->burst_order_ok = false;
        }
        r->burst_expected_seq++;
        irq_eda_deadline_sim_work_us(r->cfg.burst_work_us);
        vsf_test_rt_liveness_complete(&r->burst_liveness, irq_eda_deadline_ref_now_us());
    }
}

static bool __is_run_done(void *ctx)
{
    const vsf_irq_eda_deadline_run_t *r = (const vsf_irq_eda_deadline_run_t *)ctx;
    if ((r->frame_liveness.completed < r->cfg.target_frames) || (r->frame_liveness.inflight > 0u)) {
        return false;
    }
    if (r->mid_inflight > 0u) {
        return false;
    }
    if (r->low_liveness.inflight > 0u) {
        return false;
    }
    if (r->cfg.burst_enable &&
        (!r->burst_injected || (r->burst_liveness.completed < VSF_IRQ_EDA_DEADLINE_BURST_LEN) ||
         (r->burst_liveness.inflight > 0u))) {
        return false;
    }
    return true;
}

static void __execute_run(vsf_test_ctx_t *ctx, const vsf_irq_eda_deadline_cfg_t *cfg,
                          vsf_irq_eda_deadline_summary_t *summary_out)
{
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t host_stats;
    vsf_test_rt_clock_ops_t clk_ops = {
        .ref_time_us = __rt_ref_time_us,
        .dut_time_us = __rt_dut_time_us,
        .ctx         = NULL,
    };

    __init_perf_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&host_stats);

    memset(&__s_run, 0, sizeof(__s_run));
    __s_run.cfg = *cfg;
    __s_run.perf = &perf;
    __s_run.host_stats = &host_stats;
    __s_run.burst_order_ok = true;

    vsf_test_rt_trace_init(&__s_run.trace, cfg->trace_buf, cfg->trace_cap);

    irq_eda_deadline_sim_reset(cfg->target_frames, cfg->period_us, cfg->isr_cost_us, __on_frame_irq, &__s_run);
    if (cfg->mid_enable) {
        irq_eda_deadline_sim_config_mid(true, cfg->mid_first_us, cfg->mid_period_us, cfg->mid_total_jobs, __on_mid_tick,
                                        &__s_run);
    }

    uint64_t ref_start = clk_ops.ref_time_us(clk_ops.ctx);
    uint64_t dut_start = clk_ops.dut_time_us(clk_ops.ctx);
    vsf_test_rt_liveness_init(&__s_run.frame_liveness, ref_start);
    vsf_test_rt_liveness_init(&__s_run.low_liveness, ref_start);
    vsf_test_rt_liveness_init(&__s_run.burst_liveness, ref_start);

    const vsf_prio_t prio_high = (vsf_prio_t)(VSF_OS_CFG_PRIORITY_NUM - 1);
    const vsf_prio_t prio_mid  = (VSF_OS_CFG_PRIORITY_NUM >= 3) ? vsf_prio_1 : vsf_prio_0;
    const vsf_prio_t prio_low  = vsf_prio_0;

    vsf_eda_cfg_t high_cfg = {
        .fn.evthandler = __high_evthandler,
        .priority      = prio_high,
    };
    vsf_eda_cfg_t cons_cfg = {
        .fn.evthandler = __cons_evthandler,
        .priority      = prio_high,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_run.high_eda, &high_cfg));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_run.cons_eda, &cons_cfg));

    if (cfg->mid_enable) {
        vsf_eda_cfg_t mid_cfg = {
            .fn.evthandler = __mid_evthandler,
            .priority      = prio_mid,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_run.mid_eda, &mid_cfg));
    }
    if (cfg->low_enable) {
        vsf_eda_cfg_t low_cfg = {
            .fn.evthandler = __low_evthandler,
            .priority      = prio_low,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_run.low_eda, &low_cfg));
    }
    if (cfg->burst_enable) {
        vsf_eda_cfg_t burst_cfg = {
            .fn.evthandler = __burst_evthandler,
            .priority      = prio_mid,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_run.burst_eda, &burst_cfg));
    }

    __pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.high_inited, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.cons_inited, 1u);
    if (cfg->mid_enable) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.mid_inited, 1u);
    }
    if (cfg->low_enable) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.low_inited, 1u);
        vsf_test_rt_liveness_accept(&__s_run.low_liveness);
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_run.low_eda, VSF_IRQ_EDA_DEADLINE_EVT_LOW_WORK));
    }
    if (cfg->burst_enable) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.burst_inited, 1u);
    }

    irq_eda_deadline_sim_run_until_done(__is_run_done, &__s_run);

    uint64_t ref_end = clk_ops.ref_time_us(clk_ops.ctx);
    uint64_t dut_end = clk_ops.dut_time_us(clk_ops.ctx);
    vsf_test_rt_drift_result_t drift = vsf_test_rt_calc_drift(ref_start, ref_end, dut_start, dut_end);
    VSF_TEST_ASSERT_CTX(ctx, drift.valid);
    VSF_TEST_ASSERT_EQ_CTX(ctx, drift.drift_us, 0);

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_run.high_eda, VSF_IRQ_EDA_DEADLINE_EVT_STOP));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_run.cons_eda, VSF_IRQ_EDA_DEADLINE_EVT_STOP));
    if (cfg->mid_enable) {
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_run.mid_eda, VSF_IRQ_EDA_DEADLINE_EVT_STOP));
    }
    if (cfg->low_enable) {
        __s_run.low_stop_req = true;
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_run.low_eda, VSF_IRQ_EDA_DEADLINE_EVT_STOP));
    }
    if (cfg->burst_enable) {
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_run.burst_eda, VSF_IRQ_EDA_DEADLINE_EVT_STOP));
    }
    __pump();

    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.high_stopped, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.cons_stopped, 1u);
    if (cfg->mid_enable) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.mid_stopped, 1u);
    }
    if (cfg->low_enable) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.low_stopped, 1u);
    }
    if (cfg->burst_enable) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.burst_stopped, 1u);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.irq_post_err, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.high_post_err, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, irq_eda_deadline_pool_free(), irq_eda_deadline_pool_total());

    __analyze_trace(&__s_run.trace, cfg->target_frames, cfg->period_us, summary_out);

    if (cfg->perf_prefix != NULL) {
        vsf_test_perf_stats_emit(ctx, cfg->perf_prefix, &host_stats, cpu_hz, cfg->period_us);
    }
}

static void __emit_summary_metrics(vsf_test_ctx_t *ctx, const char *pfx, const vsf_irq_eda_deadline_summary_t *s)
{
    char key[64];
    const struct {
        const char *suffix;
        uint64_t val;
    } items[] = {
        { "irq_to_eda_avg_us", s->irq_to_eda_avg_us },
        { "irq_to_eda_p95_us", s->irq_to_eda_p95_us },
        { "irq_to_eda_max_us", s->irq_to_eda_max_us },
        { "e2e_avg_us",        s->e2e_avg_us        },
        { "e2e_p95_us",        s->e2e_p95_us        },
        { "e2e_max_us",        s->e2e_max_us        },
        { "deadline_misses",   s->deadline_misses   },
        { "max_consec_misses", s->max_consec_misses },
    };

    for (size_t i = 0u; i < (sizeof(items) / sizeof(items[0])); i++) {
        size_t pos = 0u;
        for (size_t j = 0u; (pfx[j] != '\0') && (pos + 2u < sizeof(key)); j++) {
            key[pos++] = pfx[j];
        }
        key[pos++] = '_';
        for (size_t j = 0u; (items[i].suffix[j] != '\0') && (pos + 1u < sizeof(key)); j++) {
            key[pos++] = items[i].suffix[j];
        }
        key[pos] = '\0';
        __emit_u64(ctx, key, items[i].val);
    }
}

static void __run_case_nominal_1khz_chain(vsf_test_ctx_t *ctx)
{
    vsf_irq_eda_deadline_cfg_t cfg = {
        .target_frames   = VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES,
        .period_us       = VSF_IRQ_EDA_DEADLINE_PERIOD_US,
        .isr_cost_us     = 5u,
        .high_work_us    = 60u,
        .cons_work_us    = 120u,
        .contention_x100 = 100u,
        .frame_spread_us = 3u,
        .trace_buf       = __s_trace_buf,
        .trace_cap       = VSF_IRQ_EDA_DEADLINE_TRACE_CAP,
        .perf_prefix     = "nominal_host",
    };
    vsf_irq_eda_deadline_summary_t summary;

    __execute_run(ctx, &cfg, &summary);

    VSF_TEST_ASSERT_CTX(ctx, summary.trace_valid);
    VSF_TEST_ASSERT_CTX(ctx, summary.monotonic_ok);
    VSF_TEST_ASSERT_EQ_CTX(ctx, summary.frames_matched, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, summary.deadline_misses, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, summary.max_consec_misses, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.completed, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.inflight, 0u);

    __emit_summary_metrics(ctx, "nominal", &summary);
    __emit_u64(ctx, "nominal_completed", (uint64_t)__s_run.frame_liveness.completed);
    __emit_u64(ctx, "nominal_inflight", (uint64_t)__s_run.frame_liveness.inflight);
    __emit_u64(ctx, "nominal_trace_valid", summary.trace_valid ? 1ULL : 0ULL);
}

static void __run_case_priority_isolation_under_load(vsf_test_ctx_t *ctx)
{
    vsf_irq_eda_deadline_cfg_t cfg = {
        .target_frames   = VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES,
        .period_us       = VSF_IRQ_EDA_DEADLINE_PERIOD_US,
        .isr_cost_us     = 5u,
        .high_work_us    = 60u,
        .cons_work_us    = 120u,
        .contention_x100 = 100u,
        .frame_spread_us = 2u,
        .mid_enable      = true,
        .mid_first_us    = 500u,
        .mid_period_us   = 2000u,
        .mid_work_us     = 1100u,
        .mid_total_jobs  = 100u,
        .low_enable      = true,
        .low_work_us     = 200u,
        .trace_buf       = __s_trace_buf,
        .trace_cap       = VSF_IRQ_EDA_DEADLINE_TRACE_CAP,
        .perf_prefix     = "prio_iso_host",
    };
    vsf_irq_eda_deadline_summary_t summary;

    __execute_run(ctx, &cfg, &summary);

    VSF_TEST_ASSERT_CTX(ctx, summary.trace_valid);
    VSF_TEST_ASSERT_CTX(ctx, summary.monotonic_ok);
    VSF_TEST_ASSERT_EQ_CTX(ctx, summary.frames_matched, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, summary.deadline_misses, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.completed, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.inflight, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.mid_completed, 100u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.mid_inflight, 0u);
    VSF_TEST_ASSERT_CTX(ctx, __s_run.low_liveness.completed > 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.low_liveness.inflight, 0u);
    VSF_TEST_ASSERT_CTX(ctx, __s_run.low_liveness.max_no_progress_us >= 1000u);

    __emit_summary_metrics(ctx, "prio_iso", &summary);
    __emit_u64(ctx, "prio_iso_mid_completed", (uint64_t)__s_run.mid_completed);
    __emit_u64(ctx, "prio_iso_low_completed", (uint64_t)__s_run.low_liveness.completed);
    __emit_u64(ctx, "prio_iso_low_max_no_progress_us", __s_run.low_liveness.max_no_progress_us);
}

static void __run_case_contention_degradation_ratio(vsf_test_ctx_t *ctx)
{
    vsf_irq_eda_deadline_cfg_t base_cfg = {
        .target_frames   = VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES,
        .period_us       = VSF_IRQ_EDA_DEADLINE_PERIOD_US,
        .isr_cost_us     = 5u,
        .high_work_us    = 80u,
        .cons_work_us    = 160u,
        .contention_x100 = 100u,
        .frame_spread_us = 5u,
        .trace_buf       = __s_trace_buf,
        .trace_cap       = VSF_IRQ_EDA_DEADLINE_TRACE_CAP,
        .perf_prefix     = "contention_1x_host",
    };
    vsf_irq_eda_deadline_cfg_t cont_cfg = base_cfg;
    cont_cfg.contention_x100 = 250u;
    cont_cfg.perf_prefix = "contention_2x5_host";

    vsf_irq_eda_deadline_summary_t base_sum;
    vsf_irq_eda_deadline_summary_t cont_sum;

    __execute_run(ctx, &base_cfg, &base_sum);
    VSF_TEST_ASSERT_CTX(ctx, base_sum.trace_valid);
    VSF_TEST_ASSERT_CTX(ctx, base_sum.monotonic_ok);
    VSF_TEST_ASSERT_EQ_CTX(ctx, base_sum.frames_matched, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, base_sum.deadline_misses, 0u);

    __execute_run(ctx, &cont_cfg, &cont_sum);
    VSF_TEST_ASSERT_CTX(ctx, cont_sum.trace_valid);
    VSF_TEST_ASSERT_CTX(ctx, cont_sum.monotonic_ok);
    VSF_TEST_ASSERT_EQ_CTX(ctx, cont_sum.frames_matched, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, cont_sum.deadline_misses, 0u);
    VSF_TEST_ASSERT_CTX(ctx, base_sum.e2e_p95_us > 0u);
    VSF_TEST_ASSERT_CTX(ctx, cont_sum.e2e_p95_us <= VSF_IRQ_EDA_DEADLINE_PERIOD_US);

    uint64_t degradation_ratio_x100 = (cont_sum.e2e_p95_us * 100ULL) / base_sum.e2e_p95_us;
    VSF_TEST_ASSERT_CTX(ctx, degradation_ratio_x100 >= 200ULL);

    __emit_u64(ctx, "contention_base_e2e_p95_us", base_sum.e2e_p95_us);
    __emit_u64(ctx, "contention_2x5_e2e_p95_us", cont_sum.e2e_p95_us);
    __emit_u64(ctx, "contention_2x5_e2e_max_us", cont_sum.e2e_max_us);
    __emit_u64(ctx, "contention_2x5_deadline_misses", (uint64_t)cont_sum.deadline_misses);
    __emit_u64(ctx, "contention_degradation_ratio_x100", degradation_ratio_x100);
}

static void __run_case_burst_pool_recovery(vsf_test_ctx_t *ctx)
{
    vsf_irq_eda_deadline_cfg_t cfg = {
        .target_frames     = VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES,
        .period_us         = VSF_IRQ_EDA_DEADLINE_PERIOD_US,
        .isr_cost_us       = 5u,
        .high_work_us      = 60u,
        .cons_work_us      = 120u,
        .contention_x100   = 100u,
        .frame_spread_us   = 2u,
        .burst_enable      = true,
        .burst_trigger_seq = 50u,
        .burst_work_us     = 20u,
        .trace_buf         = __s_trace_buf,
        .trace_cap         = VSF_IRQ_EDA_DEADLINE_TRACE_CAP,
        .perf_prefix       = "burst_host",
    };
    vsf_irq_eda_deadline_summary_t summary;

    __execute_run(ctx, &cfg, &summary);

    VSF_TEST_ASSERT_CTX(ctx, summary.trace_valid);
    VSF_TEST_ASSERT_CTX(ctx, summary.monotonic_ok);
    VSF_TEST_ASSERT_EQ_CTX(ctx, summary.frames_matched, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, summary.deadline_misses, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.accepted, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.completed, VSF_IRQ_EDA_DEADLINE_NOMINAL_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.inflight, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.burst_post_err, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.burst_liveness.accepted, VSF_IRQ_EDA_DEADLINE_BURST_LEN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.burst_liveness.completed, VSF_IRQ_EDA_DEADLINE_BURST_LEN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.burst_liveness.inflight, 0u);
    VSF_TEST_ASSERT_CTX(ctx, __s_run.burst_order_ok);

    uint32_t total_accepted = __s_run.frame_liveness.accepted + __s_run.burst_liveness.accepted;
    uint32_t total_completed = __s_run.frame_liveness.completed + __s_run.burst_liveness.completed;
    uint32_t total_inflight = __s_run.frame_liveness.inflight + __s_run.burst_liveness.inflight;
    VSF_TEST_ASSERT_EQ_CTX(ctx, total_completed, total_accepted);
    VSF_TEST_ASSERT_EQ_CTX(ctx, total_inflight, 0u);

    __emit_summary_metrics(ctx, "burst", &summary);
    __emit_u64(ctx, "burst_accepted", (uint64_t)total_accepted);
    __emit_u64(ctx, "burst_completed", (uint64_t)total_completed);
    __emit_u64(ctx, "burst_inflight", (uint64_t)total_inflight);
    __emit_u64(ctx, "burst_pool_min_free", (uint64_t)irq_eda_deadline_pool_min_free());
}

static void __run_case_neg_control_deadline_and_overflow(vsf_test_ctx_t *ctx)
{
    /* (a) High-priority blocker (1400 us > 1000 us period) over 10 frames */
    vsf_irq_eda_deadline_cfg_t blocker_cfg = {
        .target_frames   = VSF_IRQ_EDA_DEADLINE_NEG_FRAMES,
        .period_us       = VSF_IRQ_EDA_DEADLINE_PERIOD_US,
        .isr_cost_us     = 5u,
        .high_work_us    = 60u,
        .cons_work_us    = 120u,
        .contention_x100 = 100u,
        .blocker_frames  = VSF_IRQ_EDA_DEADLINE_NEG_FRAMES,
        .blocker_us      = VSF_IRQ_EDA_DEADLINE_NEG_BLOCKER_US,
        .trace_buf       = __s_trace_buf,
        .trace_cap       = VSF_IRQ_EDA_DEADLINE_TRACE_CAP,
        .perf_prefix     = NULL,
    };
    vsf_irq_eda_deadline_summary_t blocker_sum;

    __execute_run(ctx, &blocker_cfg, &blocker_sum);

    VSF_TEST_ASSERT_CTX(ctx, blocker_sum.trace_valid);
    VSF_TEST_ASSERT_CTX(ctx, blocker_sum.monotonic_ok);
    VSF_TEST_ASSERT_EQ_CTX(ctx, blocker_sum.frames_matched, VSF_IRQ_EDA_DEADLINE_NEG_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.completed, VSF_IRQ_EDA_DEADLINE_NEG_FRAMES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.frame_liveness.inflight, 0u);
    VSF_TEST_ASSERT_CTX(ctx, blocker_sum.deadline_misses >= 5u);
    VSF_TEST_ASSERT_CTX(ctx, blocker_sum.max_consec_misses >= 3u);

    /* (b) Tiny 8-entry trace ring must overflow and invalidate measurement */
    vsf_test_rt_event_t tiny_buf[VSF_IRQ_EDA_DEADLINE_TINY_TRACE_CAP];
    vsf_irq_eda_deadline_cfg_t overflow_cfg = {
        .target_frames   = VSF_IRQ_EDA_DEADLINE_NEG_FRAMES,
        .period_us       = VSF_IRQ_EDA_DEADLINE_PERIOD_US,
        .isr_cost_us     = 5u,
        .high_work_us    = 60u,
        .cons_work_us    = 120u,
        .contention_x100 = 100u,
        .trace_buf       = tiny_buf,
        .trace_cap       = VSF_IRQ_EDA_DEADLINE_TINY_TRACE_CAP,
        .perf_prefix     = NULL,
    };
    vsf_irq_eda_deadline_summary_t overflow_sum;

    __execute_run(ctx, &overflow_cfg, &overflow_sum);

    VSF_TEST_ASSERT_CTX(ctx, !overflow_sum.trace_valid);
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_rt_trace_valid(&__s_run.trace));
    VSF_TEST_ASSERT_CTX(ctx, __s_run.trace.overflow_count > 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_run.trace.count, VSF_IRQ_EDA_DEADLINE_TINY_TRACE_CAP);

    __emit_u64(ctx, "neg_ctrl_misses", (uint64_t)blocker_sum.deadline_misses);
    __emit_u64(ctx, "neg_ctrl_consec_misses", (uint64_t)blocker_sum.max_consec_misses);
    __emit_u64(ctx, "neg_ctrl_overflow_count", (uint64_t)__s_run.trace.overflow_count);
    __emit_u64(ctx, "neg_ctrl_caught", 1ULL);
}

static void __vsf_test_irq_eda_deadline_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __run_case_nominal_1khz_chain(ctx);
        break;
    case 1u:
        __run_case_priority_isolation_under_load(ctx);
        break;
    case 2u:
        __run_case_contention_degradation_ratio(ctx);
        break;
    case 3u:
        __run_case_burst_pool_recovery(ctx);
        break;
    case 4u:
        __run_case_neg_control_deadline_and_overflow(ctx);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#endif /* VSF_USE_TEST == ENABLED && VSF_USE_KERNEL == ENABLED */
