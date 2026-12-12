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
#include "./vsf_test_kernel_perf.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_KERNEL == ENABLED)

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_KERNEL_PERF_DEFAULT_ITERS   200u
#define VSF_KERNEL_PERF_DEFAULT_WARMUP  10u
#define VSF_KERNEL_PERF_BURST_LEN       64u
#define VSF_KERNEL_PERF_BURST_ROUNDS    20u
#define VSF_KERNEL_PERF_PRIO_ITERS      100u

#define VSF_KERNEL_PERF_EVT_PING        (VSF_EVT_USER + 10)
#define VSF_KERNEL_PERF_EVT_BURST_BASE  (VSF_EVT_USER + 20)
#define VSF_KERNEL_PERF_EVT_PRIO_LO     (VSF_EVT_USER + 100)
#define VSF_KERNEL_PERF_EVT_PRIO_HI     (VSF_EVT_USER + 101)
#define VSF_KERNEL_PERF_EVT_STOP        (VSF_EVT_USER + 120)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_kernel_perf_ping_ctx_t {
    vsf_eda_t eda;
    vsf_test_perf_t *perf;
    uint64_t dispatch_tsc;
    uint32_t dispatch_cnt;
    uint8_t inited;
    uint8_t stopped;
} vsf_kernel_perf_ping_ctx_t;

typedef struct vsf_kernel_perf_burst_ctx_t {
    vsf_eda_t eda;
    uint32_t rx_count;
    uint32_t expected_seq;
    bool order_ok;
    uint8_t inited;
    uint8_t stopped;
} vsf_kernel_perf_burst_ctx_t;

typedef struct vsf_kernel_perf_prio_ctx_t {
    vsf_eda_t eda_lo;
    vsf_eda_t eda_hi;
    vsf_test_perf_t *perf;
    uint64_t hi_dispatch_tsc;
    uint8_t order[2];
    uint8_t order_idx;
    uint8_t lo_inited;
    uint8_t hi_inited;
} vsf_kernel_perf_prio_ctx_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_kernel_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static vsf_kernel_perf_ping_ctx_t __s_ping_ctx;
static vsf_kernel_perf_burst_ctx_t __s_burst_ctx;
static vsf_kernel_perf_prio_ctx_t __s_prio_ctx;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_kernel_eda_latency = {
    .name          = "kernel.perf.eda_latency",
    .tags          = "module,kernel,perf",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_kernel_perf_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_eda_latency);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_kernel_perf_pump(void)
{
#if defined(VSF_KERNEL_PERF_HOST_STUB) && (VSF_KERNEL_PERF_HOST_STUB == 1)
    vsf_kernel_perf_host_pump();
#else
    vsf_test_delay_ms(1u);
#endif
}

static uint64_t __vsf_kernel_perf_calc_rate_per_sec(uint64_t ops, uint64_t cycles, uint32_t cpu_hz)
{
    if ((ops == 0u) || (cpu_hz == 0u)) {
        return 0u;
    }
    uint64_t denom = (cycles > 0u) ? cycles : 1u;
    uint64_t a = ops;
    uint64_t b = (uint64_t)cpu_hz;
    while ((a > (UINT64_MAX / b)) && (denom > 1u)) {
        a >>= 1u;
        denom >>= 1u;
    }
    if (a > (UINT64_MAX / b)) {
        return UINT64_MAX;
    }
    return (a * b) / denom;
}

static void __vsf_kernel_perf_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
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

static void __vsf_kernel_perf_init_timer(vsf_test_ctx_t *ctx, vsf_test_perf_t *perf, uint32_t *cpu_hz_out)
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

static void __ping_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_kernel_perf_ping_ctx_t *p = vsf_container_of(eda, vsf_kernel_perf_ping_ctx_t, eda);
    if (evt == VSF_EVT_INIT) {
        p->inited = 1u;
        return;
    }
    if (evt == VSF_KERNEL_PERF_EVT_STOP) {
        p->stopped = 1u;
        vsf_eda_return(0);
        return;
    }
    if (evt == VSF_KERNEL_PERF_EVT_PING) {
        p->dispatch_tsc = vsf_test_perf_cycles(p->perf);
        p->dispatch_cnt++;
    }
}

static void __burst_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_kernel_perf_burst_ctx_t *b = vsf_container_of(eda, vsf_kernel_perf_burst_ctx_t, eda);
    if (evt == VSF_EVT_INIT) {
        b->inited = 1u;
        return;
    }
    if (evt == VSF_KERNEL_PERF_EVT_STOP) {
        b->stopped = 1u;
        vsf_eda_return(0);
        return;
    }
    if ((evt >= VSF_KERNEL_PERF_EVT_BURST_BASE) &&
        (evt < (VSF_KERNEL_PERF_EVT_BURST_BASE + (vsf_evt_t)VSF_KERNEL_PERF_BURST_LEN))) {
        uint32_t seq = (uint32_t)(evt - VSF_KERNEL_PERF_EVT_BURST_BASE);
        if (seq != b->expected_seq) {
            b->order_ok = false;
        }
        b->expected_seq++;
        b->rx_count++;
    }
}

static void __prio_lo_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_kernel_perf_prio_ctx_t *pr = vsf_container_of(eda, vsf_kernel_perf_prio_ctx_t, eda_lo);
    if (evt == VSF_EVT_INIT) {
        pr->lo_inited = 1u;
        return;
    }
    if (evt == VSF_KERNEL_PERF_EVT_STOP) {
        pr->lo_inited = 0u;
        vsf_eda_return(0);
        return;
    }
    if (evt == VSF_KERNEL_PERF_EVT_PRIO_LO) {
        if (pr->order_idx < 2u) {
            pr->order[pr->order_idx++] = 2u;
        }
    }
}

static void __prio_hi_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_kernel_perf_prio_ctx_t *pr = vsf_container_of(eda, vsf_kernel_perf_prio_ctx_t, eda_hi);
    if (evt == VSF_EVT_INIT) {
        pr->hi_inited = 1u;
        return;
    }
    if (evt == VSF_KERNEL_PERF_EVT_STOP) {
        pr->hi_inited = 0u;
        vsf_eda_return(0);
        return;
    }
    if (evt == VSF_KERNEL_PERF_EVT_PRIO_HI) {
        pr->hi_dispatch_tsc = vsf_test_perf_cycles(pr->perf);
        if (pr->order_idx < 2u) {
            pr->order[pr->order_idx++] = 1u;
        }
    }
}

static void __run_case_eda_post_dispatch(vsf_test_ctx_t *ctx)
{
    long iters_cfg = vsf_test_param_get_int_ctx(ctx, "iters", (long)VSF_KERNEL_PERF_DEFAULT_ITERS);
    long warmup_cfg = vsf_test_param_get_int_ctx(ctx, "warmup", (long)VSF_KERNEL_PERF_DEFAULT_WARMUP);
    if (iters_cfg < 1L) {
        iters_cfg = 1L;
    } else if (iters_cfg > 10000L) {
        iters_cfg = 10000L;
    }
    if (warmup_cfg < 0L) {
        warmup_cfg = 0L;
    } else if (warmup_cfg > 1000L) {
        warmup_cfg = 1000L;
    }

    uint32_t iters = (uint32_t)iters_cfg;
    uint32_t warmup = (uint32_t)warmup_cfg;
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t stats;

    __vsf_kernel_perf_init_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&stats);

    memset(&__s_ping_ctx, 0, sizeof(__s_ping_ctx));
    __s_ping_ctx.perf = &perf;

    vsf_eda_cfg_t ping_cfg = {
        .fn.evthandler = __ping_evthandler,
        .priority = vsf_prio_0,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_ping_ctx.eda, &ping_cfg));
    __vsf_kernel_perf_pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ping_ctx.inited, 1u);

    uint32_t total = warmup + iters;
    for (uint32_t i = 0u; i < total; i++) {
        uint32_t prev_cnt = __s_ping_ctx.dispatch_cnt;
        uint64_t t0 = vsf_test_perf_cycles(&perf);
        vsf_err_t err = vsf_eda_post_evt(&__s_ping_ctx.eda, VSF_KERNEL_PERF_EVT_PING);
        __vsf_kernel_perf_pump();

        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, err);
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ping_ctx.dispatch_cnt, prev_cnt + 1u);

        if (i >= warmup) {
            uint64_t dt = vsf_test_perf_elapsed_cycles(t0, __s_ping_ctx.dispatch_tsc);
            vsf_test_perf_stats_record(&stats, dt);
        }
    }

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_ping_ctx.eda, VSF_KERNEL_PERF_EVT_STOP));
    __vsf_kernel_perf_pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ping_ctx.stopped, 1u);

    vsf_test_perf_stats_emit(ctx, "eda_post_dispatch", &stats, cpu_hz, 0u);
    __vsf_kernel_perf_emit_u64(ctx, "eda_post_dispatch_iters", (uint64_t)iters);
}

static void __run_case_eda_burst_queue(vsf_test_ctx_t *ctx)
{
    long rounds_cfg = vsf_test_param_get_int_ctx(ctx, "rounds", (long)VSF_KERNEL_PERF_BURST_ROUNDS);
    if (rounds_cfg < 1L) {
        rounds_cfg = 1L;
    } else if (rounds_cfg > 1000L) {
        rounds_cfg = 1000L;
    }

    uint32_t rounds = (uint32_t)rounds_cfg;
    uint32_t warmup = 2u;
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t burst_stats;

    __vsf_kernel_perf_init_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&burst_stats);

    memset(&__s_burst_ctx, 0, sizeof(__s_burst_ctx));

    vsf_eda_cfg_t burst_cfg = {
        .fn.evthandler = __burst_evthandler,
        .priority = vsf_prio_0,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_burst_ctx.eda, &burst_cfg));
    __vsf_kernel_perf_pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_burst_ctx.inited, 1u);

    uint64_t total_cycles = 0u;
    uint64_t total_events = 0u;
    uint32_t total_rounds = warmup + rounds;

    for (uint32_t r = 0u; r < total_rounds; r++) {
        __s_burst_ctx.rx_count = 0u;
        __s_burst_ctx.expected_seq = 0u;
        __s_burst_ctx.order_ok = true;

        uint64_t t0 = vsf_test_perf_cycles(&perf);
        for (uint32_t k = 0u; k < VSF_KERNEL_PERF_BURST_LEN; k++) {
            vsf_err_t err = vsf_eda_post_evt(
                &__s_burst_ctx.eda, (vsf_evt_t)(VSF_KERNEL_PERF_EVT_BURST_BASE + (vsf_evt_t)k));
            VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, err);
        }
        __vsf_kernel_perf_pump();
        uint64_t t1 = vsf_test_perf_cycles(&perf);

        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_burst_ctx.rx_count, VSF_KERNEL_PERF_BURST_LEN);
        VSF_TEST_ASSERT_CTX(ctx, __s_burst_ctx.order_ok);

        if (r >= warmup) {
            uint64_t dt = vsf_test_perf_elapsed_cycles(t0, t1);
            vsf_test_perf_stats_record(&burst_stats, dt);
            total_cycles += dt;
            total_events += VSF_KERNEL_PERF_BURST_LEN;
        }
    }

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_burst_ctx.eda, VSF_KERNEL_PERF_EVT_STOP));
    __vsf_kernel_perf_pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_burst_ctx.stopped, 1u);

    uint64_t cycles_per_evt = (total_events > 0u) ? (total_cycles / total_events) : 0u;
    uint64_t events_per_sec = __vsf_kernel_perf_calc_rate_per_sec(total_events, total_cycles, cpu_hz);

    vsf_test_perf_stats_emit(ctx, "eda_burst_queue", &burst_stats, cpu_hz, 0u);
    __vsf_kernel_perf_emit_u64(ctx, "eda_burst_queue_cycles_per_event", cycles_per_evt);
    __vsf_kernel_perf_emit_u64(ctx, "eda_burst_queue_events_per_sec", events_per_sec);
    __vsf_kernel_perf_emit_u64(ctx, "eda_burst_queue_total_events", total_events);
}

static void __run_case_eda_prio_order(vsf_test_ctx_t *ctx)
{
    long iters_cfg = vsf_test_param_get_int_ctx(ctx, "prio_iters", (long)VSF_KERNEL_PERF_PRIO_ITERS);
    if (iters_cfg < 1L) {
        iters_cfg = 1L;
    } else if (iters_cfg > 10000L) {
        iters_cfg = 10000L;
    }

    uint32_t iters = (uint32_t)iters_cfg;
    uint32_t warmup = 10u;
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t prio_stats;

    __vsf_kernel_perf_init_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&prio_stats);

    memset(&__s_prio_ctx, 0, sizeof(__s_prio_ctx));
    __s_prio_ctx.perf = &perf;

    vsf_eda_cfg_t lo_cfg = {
        .fn.evthandler = __prio_lo_evthandler,
        .priority = vsf_prio_0,
    };
    vsf_eda_cfg_t hi_cfg = {
        .fn.evthandler = __prio_hi_evthandler,
        .priority = vsf_prio_1,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_prio_ctx.eda_lo, &lo_cfg));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_prio_ctx.eda_hi, &hi_cfg));
    __vsf_kernel_perf_pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_prio_ctx.lo_inited, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_prio_ctx.hi_inited, 1u);

    uint32_t total = warmup + iters;
    for (uint32_t i = 0u; i < total; i++) {
        __s_prio_ctx.order_idx = 0u;
        __s_prio_ctx.order[0] = 0u;
        __s_prio_ctx.order[1] = 0u;

        /* Post low-priority EDA first, then high-priority EDA; high-priority must dispatch first. */
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_prio_ctx.eda_lo, VSF_KERNEL_PERF_EVT_PRIO_LO));
        uint64_t t0 = vsf_test_perf_cycles(&perf);
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_prio_ctx.eda_hi, VSF_KERNEL_PERF_EVT_PRIO_HI));
        __vsf_kernel_perf_pump();

        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_prio_ctx.order_idx, 2u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_prio_ctx.order[0], 1u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_prio_ctx.order[1], 2u);

        if (i >= warmup) {
            uint64_t dt = vsf_test_perf_elapsed_cycles(t0, __s_prio_ctx.hi_dispatch_tsc);
            vsf_test_perf_stats_record(&prio_stats, dt);
        }
    }

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_prio_ctx.eda_hi, VSF_KERNEL_PERF_EVT_STOP));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__s_prio_ctx.eda_lo, VSF_KERNEL_PERF_EVT_STOP));
    __vsf_kernel_perf_pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_prio_ctx.lo_inited, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_prio_ctx.hi_inited, 0u);

    vsf_test_perf_stats_emit(ctx, "eda_prio_order", &prio_stats, cpu_hz, 0u);
    __vsf_kernel_perf_emit_u64(ctx, "eda_prio_order_iters", (uint64_t)iters);
}

static void __vsf_test_kernel_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __run_case_eda_post_dispatch(ctx);
        break;
    case 1u:
        __run_case_eda_burst_queue(ctx);
        break;
    case 2u:
        __run_case_eda_prio_order(ctx);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#endif /* VSF_USE_TEST == ENABLED && VSF_USE_KERNEL == ENABLED */
