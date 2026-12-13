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

#if defined(_MSC_VER)
#include <intrin.h>
#endif

/*============================ MACROS ========================================*/

#define __MC_WAKE_CASE_COUNT          4u
#define __MC_WAKE_RING_CAP            32u
#define __MC_WAKE_RING_MASK           (__MC_WAKE_RING_CAP - 1u)
#define __MC_WAKE_TRACE_CAP           512u
#define __MC_WAKE_MAX_BURST           16u
#define __MC_WAKE_BURST_SWEEPS        2u
#define __MC_WAKE_RACE_ROUNDS         64u
#define __MC_WAKE_FINAL_JOB_COUNT     100u
#define __MC_WAKE_STALL_THRESHOLD_US  5000ULL
#define __MC_WAKE_NEG_STALL_WINDOW_US 6000ULL
#define __MC_WAKE_IDLE_GAP_US         2000ULL
#define __MC_WAKE_SUPERVISOR_STEP_US  500ULL
#define __MC_WAKE_MAX_LATENCY_US      1000ULL

#define __MC_WAKE_JOB_FLAG_NORMAL     0u
#define __MC_WAKE_JOB_FLAG_FINAL      1u

#define __MC_WAKE_EVT_START           1u
#define __MC_WAKE_EVT_PUSH_BURST      2u
#define __MC_WAKE_EVT_IRQ_DELIVER     3u
#define __MC_WAKE_EVT_RECHECK_HIT     4u
#define __MC_WAKE_EVT_SLEEP_ENTER     5u
#define __MC_WAKE_EVT_COMP_NOTIFY     6u
#define __MC_WAKE_EVT_STALL_DETECTED  7u
#define __MC_WAKE_EVT_END             8u

#define __MC_WAKE_CTX_CPU0            0u
#define __MC_WAKE_CTX_CPU1            1u
#define __MC_WAKE_CTX_SUPERVISOR      2u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct __mc_wake_item_t {
    uint32_t seq;
    uint32_t flags;
    uint64_t submit_ref_us;
} __mc_wake_item_t;

typedef struct __mc_wake_comp_t {
    uint32_t seq;
    uint32_t flags;
    uint64_t done_ref_us;
} __mc_wake_comp_t;

typedef struct __mc_wake_bus_t {
    __mc_wake_item_t ring[__MC_WAKE_RING_CAP];
    volatile uint32_t prod_tail;
    volatile uint32_t cons_head;

    __mc_wake_comp_t comp_ring[__MC_WAKE_RING_CAP];
    volatile uint32_t comp_tail;
    volatile uint32_t comp_head;

    volatile bool db_irq_pending;
    volatile bool db_edge_latched;
    uint32_t db_writes;
    uint32_t db_coalesced;
    uint32_t irq_delivered;

    volatile bool comp_irq_pending;
    uint32_t comp_irq_delivered;

    volatile bool cpu1_sleeping;
    volatile bool cpu1_in_wfi;

    bool cfg_recheck_before_sleep;
    bool cfg_drain_all_in_irq;
    bool cfg_conditional_doorbell;

    uint64_t ref_us;
    uint32_t next_prod_seq;
    uint32_t expected_cons_seq;
    uint32_t items_produced;
    uint32_t items_consumed;
    uint32_t last_consumed_seq;

    uint32_t comp_sent;
    uint32_t comp_received;
    uint32_t last_comp_seq;
    uint32_t final_completed;
    uint64_t final_frame_latency_us;

    uint32_t order_errors;
    uint32_t recheck_caught;
    uint32_t lost_wakeups;
} __mc_wake_bus_t;

typedef struct __mc_wake_obs_t {
    vsf_test_perf_t perf;
    vsf_test_rt_event_t trace_buf[__MC_WAKE_TRACE_CAP];
    vsf_test_rt_trace_t trace;
    vsf_test_rt_liveness_t liveness;
} __mc_wake_obs_t;

typedef void (*__mc_wake_race_hook_t)(__mc_wake_bus_t *bus, vsf_test_rt_liveness_t *lv,
                                      vsf_test_rt_trace_t *trace, void *user_ctx);

typedef struct __mc_wake_race_arg_t {
    uint32_t flags;
    bool force_ring;
    bool injected;
} __mc_wake_race_arg_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_multicore_wakeup_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_multicore_wakeup = {
    .name          = "hal.integ.multicore_wakeup",
    .tags          = "integration,hal,multicore,wakeup,liveness",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = __MC_WAKE_CASE_COUNT,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_multicore_wakeup_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_multicore_wakeup);

/*============================ IMPLEMENTATION ================================*/

static void __mc_compiler_barrier(void)
{
#if defined(_MSC_VER)
    _ReadWriteBarrier();
#elif defined(__GNUC__) || defined(__clang__)
    __asm__ __volatile__("" ::: "memory");
#else
    volatile uint32_t fence = 0u;
    (void)fence;
#endif
}

static void __mc_fmt_u64(char *buf, size_t size, uint64_t val)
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

static void __mc_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    __mc_fmt_u64(buf, sizeof(buf), val);
    VSF_TEST_METRIC_CTX(ctx, key, "%s", buf);
}

static void __mc_bus_init(__mc_wake_bus_t *bus, bool recheck_before_sleep, bool drain_all_in_irq,
                          bool conditional_doorbell)
{
    memset(bus, 0, sizeof(*bus));
    bus->cfg_recheck_before_sleep = recheck_before_sleep;
    bus->cfg_drain_all_in_irq = drain_all_in_irq;
    bus->cfg_conditional_doorbell = conditional_doorbell;
    bus->next_prod_seq = 1u;
    bus->expected_cons_seq = 1u;
}

static uint32_t __mc_ring_count(const __mc_wake_bus_t *bus)
{
    return (uint32_t)(bus->prod_tail - bus->cons_head);
}

static bool __mc_ring_is_empty(const __mc_wake_bus_t *bus)
{
    return bus->prod_tail == bus->cons_head;
}

static bool __mc_ring_is_full(const __mc_wake_bus_t *bus)
{
    return __mc_ring_count(bus) >= __MC_WAKE_RING_CAP;
}

static bool __mc_comp_is_empty(const __mc_wake_bus_t *bus)
{
    return bus->comp_tail == bus->comp_head;
}

static void __mc_cpu0_ring_doorbell(__mc_wake_bus_t *bus)
{
    bus->db_writes++;
    if (bus->db_irq_pending) {
        /* Hardware coalesces back-to-back doorbell writes into 1 pending IRQ */
        bus->db_coalesced++;
    } else {
        bus->db_irq_pending = true;
    }
    bus->db_edge_latched = true;
    if (bus->cpu1_in_wfi) {
        bus->cpu1_in_wfi = false;
        bus->cpu1_sleeping = false;
    }
}

static bool __mc_cpu0_push_item(__mc_wake_bus_t *bus, vsf_test_rt_liveness_t *lv, uint32_t flags, bool force_ring)
{
    if (__mc_ring_is_full(bus)) {
        return false;
    }

    uint32_t idx = bus->prod_tail & __MC_WAKE_RING_MASK;
    bus->ring[idx].seq = bus->next_prod_seq++;
    bus->ring[idx].flags = flags;
    bus->ring[idx].submit_ref_us = bus->ref_us;

    __mc_compiler_barrier();
    bus->prod_tail++;
    bus->items_produced++;
    vsf_test_rt_liveness_accept(lv);

    __mc_compiler_barrier();
    if (force_ring || !bus->cfg_conditional_doorbell || bus->cpu1_sleeping) {
        __mc_cpu0_ring_doorbell(bus);
    }
    return true;
}

static void __mc_cpu1_send_completion(__mc_wake_bus_t *bus, uint32_t seq, uint32_t flags)
{
    uint32_t idx = bus->comp_tail & __MC_WAKE_RING_MASK;
    bus->comp_ring[idx].seq = seq;
    bus->comp_ring[idx].flags = flags;
    bus->comp_ring[idx].done_ref_us = bus->ref_us;

    __mc_compiler_barrier();
    bus->comp_tail++;
    bus->comp_sent++;
    bus->comp_irq_pending = true;
}

static void __mc_cpu0_comp_isr(__mc_wake_bus_t *bus, vsf_test_rt_trace_t *trace)
{
    if (!bus->comp_irq_pending) {
        return;
    }
    bus->comp_irq_delivered++;
    bus->comp_irq_pending = false;

    while (!__mc_comp_is_empty(bus)) {
        uint32_t idx = bus->comp_head & __MC_WAKE_RING_MASK;
        __mc_wake_comp_t c = bus->comp_ring[idx];
        __mc_compiler_barrier();
        bus->comp_head++;
        bus->comp_received++;

        if (c.seq != (bus->last_comp_seq + 1u)) {
            bus->order_errors++;
        }
        bus->last_comp_seq = c.seq;

        if ((c.flags & __MC_WAKE_JOB_FLAG_FINAL) != 0u) {
            bus->final_completed = 1u;
            vsf_test_rt_trace_push(trace, bus->ref_us, c.seq, __MC_WAKE_EVT_COMP_NOTIFY, __MC_WAKE_CTX_CPU0, 0u);
        }
    }
}

static void __mc_cpu1_consume_one(__mc_wake_bus_t *bus, vsf_test_rt_liveness_t *lv, bool send_comp_notif)
{
    uint32_t idx = bus->cons_head & __MC_WAKE_RING_MASK;
    __mc_wake_item_t item = bus->ring[idx];

    if (item.seq != bus->expected_cons_seq) {
        bus->order_errors++;
    }
    bus->expected_cons_seq = item.seq + 1u;
    bus->last_consumed_seq = item.seq;

    __mc_compiler_barrier();
    bus->cons_head++;
    bus->items_consumed++;

    bus->ref_us += 5ULL;
    vsf_test_rt_liveness_complete(lv, bus->ref_us);

    if ((item.flags & __MC_WAKE_JOB_FLAG_FINAL) != 0u) {
        bus->final_frame_latency_us = bus->ref_us - item.submit_ref_us;
    }
    if (send_comp_notif) {
        __mc_cpu1_send_completion(bus, item.seq, item.flags);
    }
}

static void __mc_cpu1_doorbell_isr(__mc_wake_bus_t *bus, vsf_test_rt_liveness_t *lv, vsf_test_rt_trace_t *trace,
                                   bool send_comp_notif)
{
    if (!bus->db_irq_pending) {
        return;
    }

    bus->irq_delivered++;
    bus->db_irq_pending = false;
    bus->db_edge_latched = false;
    bus->cpu1_sleeping = false;
    bus->cpu1_in_wfi = false;

    vsf_test_rt_trace_push(trace, bus->ref_us, bus->irq_delivered, __MC_WAKE_EVT_IRQ_DELIVER, __MC_WAKE_CTX_CPU1, 1u);

    if (bus->cfg_drain_all_in_irq) {
        while (!__mc_ring_is_empty(bus)) {
            __mc_cpu1_consume_one(bus, lv, send_comp_notif);
        }
    } else if (!__mc_ring_is_empty(bus)) {
        /* Broken ISR: pops a single item per IRQ without draining the ring */
        __mc_cpu1_consume_one(bus, lv, send_comp_notif);
    }
}

static bool __mc_cpu1_try_enter_sleep(__mc_wake_bus_t *bus, vsf_test_rt_liveness_t *lv, vsf_test_rt_trace_t *trace,
                                      bool send_comp_notif, __mc_wake_race_hook_t race_hook, void *race_ctx)
{
    if (!__mc_ring_is_empty(bus)) {
        if (bus->cfg_drain_all_in_irq) {
            while (!__mc_ring_is_empty(bus)) {
                __mc_cpu1_consume_one(bus, lv, send_comp_notif);
            }
        }
        return false;
    }

    /* Race window: after consumer checks ring empty, before it enters WFI */
    if (race_hook != NULL) {
        race_hook(bus, lv, trace, race_ctx);
    }

    bus->cpu1_sleeping = true;
    __mc_compiler_barrier();

    if (bus->cfg_recheck_before_sleep) {
        if (!__mc_ring_is_empty(bus) || bus->db_irq_pending) {
            bus->cpu1_sleeping = false;
            bus->recheck_caught++;
            vsf_test_rt_trace_push(trace, bus->ref_us, bus->next_prod_seq - 1u, __MC_WAKE_EVT_RECHECK_HIT,
                                   __MC_WAKE_CTX_CPU1, 1u);
            bus->db_irq_pending = false;
            bus->db_edge_latched = false;
            while (!__mc_ring_is_empty(bus)) {
                __mc_cpu1_consume_one(bus, lv, send_comp_notif);
            }
            return false;
        }
    } else {
        /* Broken sleep handoff: clears wakeup edge latch and enters WFI without re-checking ring */
        bus->db_irq_pending = false;
        bus->db_edge_latched = false;
    }

    bus->cpu1_in_wfi = true;
    vsf_test_rt_trace_push(trace, bus->ref_us, bus->items_consumed, __MC_WAKE_EVT_SLEEP_ENTER, __MC_WAKE_CTX_CPU1, 1u);
    return true;
}

static bool __mc_supervisor_check_stall(__mc_wake_bus_t *bus, vsf_test_rt_liveness_t *lv, vsf_test_rt_trace_t *trace,
                                        uint64_t wait_us)
{
    uint64_t elapsed = 0ULL;
    bool stalled = false;

    while (elapsed < wait_us) {
        uint64_t step = wait_us - elapsed;
        if (step > __MC_WAKE_SUPERVISOR_STEP_US) {
            step = __MC_WAKE_SUPERVISOR_STEP_US;
        }
        bus->ref_us += step;
        elapsed += step;
        vsf_test_rt_liveness_poll(lv, bus->ref_us);

        if ((lv->inflight > 0u) && ((bus->ref_us - lv->last_progress_ref_us) >= __MC_WAKE_STALL_THRESHOLD_US) &&
            !stalled) {
            stalled = true;
            bus->lost_wakeups++;
            vsf_test_rt_trace_push(trace, bus->ref_us, lv->inflight, __MC_WAKE_EVT_STALL_DETECTED,
                                   __MC_WAKE_CTX_SUPERVISOR, 2u);
        }
    }
    return stalled;
}

static void __mc_race_inject_last_item(__mc_wake_bus_t *bus, vsf_test_rt_liveness_t *lv, vsf_test_rt_trace_t *trace,
                                       void *user_ctx)
{
    __mc_wake_race_arg_t *arg = (__mc_wake_race_arg_t *)user_ctx;
    (void)trace;

    if ((arg != NULL) && !arg->injected) {
        bus->ref_us += 2ULL;
        if (__mc_cpu0_push_item(bus, lv, arg->flags, arg->force_ring)) {
            arg->injected = true;
        }
    }
}

static void __run_case_0_coalesced_doorbell(vsf_test_ctx_t *ctx, __mc_wake_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "coalesced_doorbell_drain_all", "max_burst=%u", (unsigned)__MC_WAKE_MAX_BURST);

    __mc_wake_bus_t bus;
    __mc_bus_init(&bus, true, true, false);
    bus.cpu1_sleeping = true;
    bus.cpu1_in_wfi = true;

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, bus.ref_us);
    vsf_test_rt_trace_push(&obs->trace, bus.ref_us, 0u, __MC_WAKE_EVT_START, __MC_WAKE_CTX_CPU0, 0u);

    for (uint32_t sweep = 0u; sweep < __MC_WAKE_BURST_SWEEPS; sweep++) {
        for (uint32_t burst = 1u; burst <= __MC_WAKE_MAX_BURST; burst++) {
            for (uint32_t k = 0u; k < burst; k++) {
                bool ok = __mc_cpu0_push_item(&bus, &obs->liveness, __MC_WAKE_JOB_FLAG_NORMAL, true);
                VSF_TEST_ASSERT_CTX(ctx, ok);
                bus.ref_us += 1ULL;
            }
            vsf_test_rt_trace_push(&obs->trace, bus.ref_us, burst, __MC_WAKE_EVT_PUSH_BURST, __MC_WAKE_CTX_CPU0, 0u);

            /* Hardware doorbell coalesced all `burst` writes into 1 IRQ */
            bus.ref_us += 10ULL;
            __mc_cpu1_doorbell_isr(&bus, &obs->liveness, &obs->trace, false);
            (void)__mc_cpu1_try_enter_sleep(&bus, &obs->liveness, &obs->trace, false, NULL, NULL);
        }
    }

    (void)__mc_supervisor_check_stall(&bus, &obs->liveness, &obs->trace, __MC_WAKE_SUPERVISOR_STEP_US);

    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, bus.ref_us, bus.items_consumed, __MC_WAKE_EVT_END, __MC_WAKE_CTX_SUPERVISOR,
                           2u);

    __mc_emit_u64(ctx, "items_produced", (uint64_t)bus.items_produced);
    __mc_emit_u64(ctx, "items_consumed", (uint64_t)bus.items_consumed);
    __mc_emit_u64(ctx, "db_writes", (uint64_t)bus.db_writes);
    __mc_emit_u64(ctx, "irq_delivered", (uint64_t)bus.irq_delivered);
    __mc_emit_u64(ctx, "db_coalesced", (uint64_t)bus.db_coalesced);
    __mc_emit_u64(ctx, "lost_wakeups", (uint64_t)bus.lost_wakeups);
    __mc_emit_u64(ctx, "inflight", (uint64_t)obs->liveness.inflight);
    __mc_emit_u64(ctx, "order_errors", (uint64_t)bus.order_errors);
    __mc_emit_u64(ctx, "max_no_progress_us", obs->liveness.max_no_progress_us);
    __mc_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __mc_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, bus.items_produced == bus.items_consumed);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.accepted == obs->liveness.completed);
    VSF_TEST_ASSERT_CTX(ctx, bus.lost_wakeups == 0u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, bus.order_errors == 0u);
    VSF_TEST_ASSERT_CTX(ctx, bus.db_coalesced > 0u);
    VSF_TEST_ASSERT_CTX(ctx, bus.irq_delivered == (__MC_WAKE_BURST_SWEEPS * __MC_WAKE_MAX_BURST));
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.max_no_progress_us < __MC_WAKE_STALL_THRESHOLD_US);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_1_sleep_handoff_race(vsf_test_ctx_t *ctx, __mc_wake_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "sleep_handoff_recheck_race", "rounds=%u", (unsigned)__MC_WAKE_RACE_ROUNDS);

    __mc_wake_bus_t bus;
    __mc_bus_init(&bus, true, true, false);
    bus.cpu1_sleeping = true;
    bus.cpu1_in_wfi = true;

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, bus.ref_us);
    vsf_test_rt_trace_push(&obs->trace, bus.ref_us, 0u, __MC_WAKE_EVT_START, __MC_WAKE_CTX_CPU0, 0u);

    for (uint32_t round = 0u; round < __MC_WAKE_RACE_ROUNDS; round++) {
        /* Push initial batch and drain normally */
        for (uint32_t k = 0u; k < 3u; k++) {
            bool ok = __mc_cpu0_push_item(&bus, &obs->liveness, __MC_WAKE_JOB_FLAG_NORMAL, true);
            VSF_TEST_ASSERT_CTX(ctx, ok);
        }
        bus.ref_us += 10ULL;
        __mc_cpu1_doorbell_isr(&bus, &obs->liveness, &obs->trace, false);

        /* Consumer sees ring empty -> race hook injects LAST item + rings doorbell BEFORE WFI */
        __mc_wake_race_arg_t race_arg;
        race_arg.flags = (round == (__MC_WAKE_RACE_ROUNDS - 1u)) ? __MC_WAKE_JOB_FLAG_FINAL : __MC_WAKE_JOB_FLAG_NORMAL;
        race_arg.force_ring = true;
        race_arg.injected = false;

        bool entered_sleep = __mc_cpu1_try_enter_sleep(&bus, &obs->liveness, &obs->trace, false,
                                                       __mc_race_inject_last_item, &race_arg);
        VSF_TEST_ASSERT_CTX(ctx, race_arg.injected);
        VSF_TEST_ASSERT_CTX(ctx, !entered_sleep);

        /* Now ring is genuinely empty, consumer safely enters WFI */
        entered_sleep = __mc_cpu1_try_enter_sleep(&bus, &obs->liveness, &obs->trace, false, NULL, NULL);
        VSF_TEST_ASSERT_CTX(ctx, entered_sleep);
    }

    (void)__mc_supervisor_check_stall(&bus, &obs->liveness, &obs->trace, __MC_WAKE_SUPERVISOR_STEP_US);

    uint32_t last_item_consumed =
        ((bus.items_produced > 0u) && (bus.last_consumed_seq == (bus.next_prod_seq - 1u)) &&
         (obs->liveness.inflight == 0u))
            ? 1u
            : 0u;

    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, bus.ref_us, bus.items_consumed, __MC_WAKE_EVT_END, __MC_WAKE_CTX_SUPERVISOR,
                           2u);

    __mc_emit_u64(ctx, "rounds", (uint64_t)__MC_WAKE_RACE_ROUNDS);
    __mc_emit_u64(ctx, "recheck_caught", (uint64_t)bus.recheck_caught);
    __mc_emit_u64(ctx, "lost_wakeups", (uint64_t)bus.lost_wakeups);
    __mc_emit_u64(ctx, "last_item_consumed", (uint64_t)last_item_consumed);
    __mc_emit_u64(ctx, "inflight", (uint64_t)obs->liveness.inflight);
    __mc_emit_u64(ctx, "order_errors", (uint64_t)bus.order_errors);
    __mc_emit_u64(ctx, "max_no_progress_us", obs->liveness.max_no_progress_us);
    __mc_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __mc_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, bus.lost_wakeups == 0u);
    VSF_TEST_ASSERT_CTX(ctx, last_item_consumed == 1u);
    VSF_TEST_ASSERT_CTX(ctx, bus.recheck_caught == __MC_WAKE_RACE_ROUNDS);
    VSF_TEST_ASSERT_CTX(ctx, bus.order_errors == 0u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.max_no_progress_us <= __MC_WAKE_MAX_LATENCY_US);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_2_final_frame_notify(vsf_test_ctx_t *ctx, __mc_wake_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "final_frame_completion_notify", "jobs=%u", (unsigned)__MC_WAKE_FINAL_JOB_COUNT);

    __mc_wake_bus_t bus;
    __mc_bus_init(&bus, true, true, false);
    bus.cpu1_sleeping = true;
    bus.cpu1_in_wfi = true;

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, bus.ref_us);
    vsf_test_rt_trace_push(&obs->trace, bus.ref_us, 0u, __MC_WAKE_EVT_START, __MC_WAKE_CTX_CPU0, 0u);

    /* Submit first 99 async jobs in bursts, draining and completing each batch */
    uint32_t submitted = 0u;
    while (submitted < (__MC_WAKE_FINAL_JOB_COUNT - 1u)) {
        uint32_t batch = (__MC_WAKE_FINAL_JOB_COUNT - 1u) - submitted;
        if (batch > 9u) {
            batch = 9u;
        }
        for (uint32_t k = 0u; k < batch; k++) {
            bool ok = __mc_cpu0_push_item(&bus, &obs->liveness, __MC_WAKE_JOB_FLAG_NORMAL, true);
            VSF_TEST_ASSERT_CTX(ctx, ok);
            submitted++;
        }
        bus.ref_us += 10ULL;
        __mc_cpu1_doorbell_isr(&bus, &obs->liveness, &obs->trace, true);
        (void)__mc_cpu1_try_enter_sleep(&bus, &obs->liveness, &obs->trace, true, NULL, NULL);
        __mc_cpu0_comp_isr(&bus, &obs->trace);
    }

    VSF_TEST_ASSERT_CTX(ctx, bus.comp_received == (__MC_WAKE_FINAL_JOB_COUNT - 1u));
    VSF_TEST_ASSERT_CTX(ctx, bus.final_completed == 0u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, bus.cpu1_in_wfi);

    /* Idle gap before single trailing final frame */
    bus.ref_us += __MC_WAKE_IDLE_GAP_US;

    /* Submit single trailing final job (job 100) */
    bool ok = __mc_cpu0_push_item(&bus, &obs->liveness, __MC_WAKE_JOB_FLAG_FINAL, true);
    VSF_TEST_ASSERT_CTX(ctx, ok);

    bus.ref_us += 10ULL;
    __mc_cpu1_doorbell_isr(&bus, &obs->liveness, &obs->trace, true);
    (void)__mc_cpu1_try_enter_sleep(&bus, &obs->liveness, &obs->trace, true, NULL, NULL);
    __mc_cpu0_comp_isr(&bus, &obs->trace);

    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, bus.ref_us, bus.comp_received, __MC_WAKE_EVT_END, __MC_WAKE_CTX_CPU0, 0u);

    __mc_emit_u64(ctx, "jobs_submitted", (uint64_t)bus.items_produced);
    __mc_emit_u64(ctx, "jobs_completed", (uint64_t)bus.items_consumed);
    __mc_emit_u64(ctx, "comp_notifs_received", (uint64_t)bus.comp_received);
    __mc_emit_u64(ctx, "final_completed", (uint64_t)bus.final_completed);
    __mc_emit_u64(ctx, "final_frame_latency_us", bus.final_frame_latency_us);
    __mc_emit_u64(ctx, "inflight", (uint64_t)obs->liveness.inflight);
    __mc_emit_u64(ctx, "order_errors", (uint64_t)bus.order_errors);
    __mc_emit_u64(ctx, "max_no_progress_us", obs->liveness.max_no_progress_us);
    __mc_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __mc_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, bus.items_produced == __MC_WAKE_FINAL_JOB_COUNT);
    VSF_TEST_ASSERT_CTX(ctx, bus.items_consumed == __MC_WAKE_FINAL_JOB_COUNT);
    VSF_TEST_ASSERT_CTX(ctx, bus.comp_received == __MC_WAKE_FINAL_JOB_COUNT);
    VSF_TEST_ASSERT_CTX(ctx, bus.final_completed == 1u);
    VSF_TEST_ASSERT_CTX(ctx, bus.last_comp_seq == __MC_WAKE_FINAL_JOB_COUNT);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight == 0u);
    VSF_TEST_ASSERT_CTX(ctx, bus.order_errors == 0u);
    VSF_TEST_ASSERT_CTX(ctx, bus.final_frame_latency_us <= __MC_WAKE_MAX_LATENCY_US);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.max_no_progress_us < __MC_WAKE_STALL_THRESHOLD_US);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_3_neg_control(vsf_test_ctx_t *ctx, __mc_wake_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "neg_control_broken_sleep_handoff_loses_last_wakeup", "stall_thresh_us=%u",
                      (unsigned)__MC_WAKE_STALL_THRESHOLD_US);

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, 0ULL);
    vsf_test_rt_trace_push(&obs->trace, 0ULL, 0u, __MC_WAKE_EVT_START, __MC_WAKE_CTX_SUPERVISOR, 2u);

    uint32_t total_lost_wakeups = 0u;
    uint32_t total_db_coalesced = 0u;

    /* Fault 1: Broken sleep handoff (re-check before sleep disabled; classic check-then-sleep race) */
    {
        __mc_wake_bus_t bus_a;
        __mc_bus_init(&bus_a, false, true, true);

        __mc_wake_race_arg_t race_arg;
        race_arg.flags = __MC_WAKE_JOB_FLAG_FINAL;
        race_arg.force_ring = false;
        race_arg.injected = false;

        bool entered_sleep = __mc_cpu1_try_enter_sleep(&bus_a, &obs->liveness, &obs->trace, false,
                                                       __mc_race_inject_last_item, &race_arg);
        VSF_TEST_ASSERT_CTX(ctx, race_arg.injected);
        VSF_TEST_ASSERT_CTX(ctx, entered_sleep);
        VSF_TEST_ASSERT_CTX(ctx, bus_a.cpu1_in_wfi);

        bool stalled_a = __mc_supervisor_check_stall(&bus_a, &obs->liveness, &obs->trace,
                                                     __MC_WAKE_NEG_STALL_WINDOW_US);
        VSF_TEST_ASSERT_CTX(ctx, stalled_a);
        total_lost_wakeups += bus_a.lost_wakeups;
    }

    /* Fault 2: Single-item-per-IRQ ISR without drain loop under coalesced hardware doorbell */
    {
        __mc_wake_bus_t bus_b;
        __mc_bus_init(&bus_b, true, false, false);
        bus_b.ref_us = __MC_WAKE_NEG_STALL_WINDOW_US;
        bus_b.cpu1_sleeping = true;
        bus_b.cpu1_in_wfi = true;

        /* Producer pushes 4 items; hardware coalesces 4 doorbell writes into 1 IRQ */
        for (uint32_t k = 0u; k < 4u; k++) {
            bool ok = __mc_cpu0_push_item(&bus_b, &obs->liveness,
                                          (k == 3u) ? __MC_WAKE_JOB_FLAG_FINAL : __MC_WAKE_JOB_FLAG_NORMAL, true);
            VSF_TEST_ASSERT_CTX(ctx, ok);
        }
        VSF_TEST_ASSERT_CTX(ctx, bus_b.db_coalesced == 3u);
        total_db_coalesced += bus_b.db_coalesced;

        /* Consumer wakes, ISR pops only 1 item and returns directly to WFI */
        bus_b.ref_us += 10ULL;
        __mc_cpu1_doorbell_isr(&bus_b, &obs->liveness, &obs->trace, false);
        bus_b.cpu1_sleeping = true;
        bus_b.cpu1_in_wfi = true;
        vsf_test_rt_trace_push(&obs->trace, bus_b.ref_us, bus_b.items_consumed, __MC_WAKE_EVT_SLEEP_ENTER,
                               __MC_WAKE_CTX_CPU1, 1u);

        bool stalled_b = __mc_supervisor_check_stall(&bus_b, &obs->liveness, &obs->trace,
                                                     __MC_WAKE_NEG_STALL_WINDOW_US);
        VSF_TEST_ASSERT_CTX(ctx, stalled_b);
        total_lost_wakeups += bus_b.lost_wakeups;
    }

    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, 2ULL * __MC_WAKE_NEG_STALL_WINDOW_US, total_lost_wakeups, __MC_WAKE_EVT_END,
                           __MC_WAKE_CTX_SUPERVISOR, 2u);

    uint32_t neg_ctrl_caught =
        ((total_lost_wakeups >= 2u) && (obs->liveness.inflight > 0u) &&
         (obs->liveness.max_no_progress_us >= __MC_WAKE_STALL_THRESHOLD_US))
            ? 1u
            : 0u;

    __mc_emit_u64(ctx, "neg_ctrl_lost_wakeups", (uint64_t)total_lost_wakeups);
    __mc_emit_u64(ctx, "neg_ctrl_caught", (uint64_t)neg_ctrl_caught);
    __mc_emit_u64(ctx, "inflight", (uint64_t)obs->liveness.inflight);
    __mc_emit_u64(ctx, "max_no_progress_us", obs->liveness.max_no_progress_us);
    __mc_emit_u64(ctx, "db_coalesced", (uint64_t)total_db_coalesced);
    __mc_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __mc_emit_u64(ctx, "host_cycles", vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));

    VSF_TEST_ASSERT_CTX(ctx, total_lost_wakeups >= 2u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.inflight > 0u);
    VSF_TEST_ASSERT_CTX(ctx, obs->liveness.max_no_progress_us >= __MC_WAKE_STALL_THRESHOLD_US);
    VSF_TEST_ASSERT_CTX(ctx, neg_ctrl_caught == 1u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __vsf_test_multicore_wakeup_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= __MC_WAKE_CASE_COUNT) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    __mc_wake_obs_t obs;
    memset(&obs, 0, sizeof(obs));
    (void)vsf_test_perf_init(&obs.perf, 0u);
    vsf_test_rt_trace_init(&obs.trace, obs.trace_buf, __MC_WAKE_TRACE_CAP);

    switch (case_idx) {
    case 0u:
        __run_case_0_coalesced_doorbell(ctx, &obs);
        break;
    case 1u:
        __run_case_1_sleep_handoff_race(ctx, &obs);
        break;
    case 2u:
        __run_case_2_final_frame_notify(ctx, &obs);
        break;
    case 3u:
        __run_case_3_neg_control(ctx, &obs);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#else

typedef int __vsf_test_multicore_wakeup_unused_t;

#endif /* VSF_USE_TEST == ENABLED */
