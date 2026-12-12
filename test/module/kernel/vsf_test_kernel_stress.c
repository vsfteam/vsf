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

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#if (VSF_USE_KERNEL == ENABLED) && (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && \
    (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED) && (VSF_KERNEL_CFG_SUPPORT_SYNC == ENABLED)

/*============================ MACROS ========================================*/

#if VSF_OS_CFG_PRIORITY_NUM >= 3
#define __VSF_KS_PRIO_HI  vsf_prio_2
#define __VSF_KS_PRIO_MID vsf_prio_1
#define __VSF_KS_PRIO_LO  vsf_prio_0
#elif VSF_OS_CFG_PRIORITY_NUM == 2
#define __VSF_KS_PRIO_HI  vsf_prio_1
#define __VSF_KS_PRIO_MID vsf_prio_1
#define __VSF_KS_PRIO_LO  vsf_prio_0
#else
#define __VSF_KS_PRIO_HI  vsf_prio_0
#define __VSF_KS_PRIO_MID vsf_prio_0
#define __VSF_KS_PRIO_LO  vsf_prio_0
#endif

#define __VSF_KS_BURST_WORKERS 4u
#if defined(VSF_OS_CFG_EVTQ_POOL_SIZE) && (VSF_OS_CFG_EVTQ_POOL_SIZE < 160)
#define __VSF_KS_BURST_PER_WORKER_WAVE 8u
#define __VSF_KS_BURST_WAVES           4u
#else
#define __VSF_KS_BURST_PER_WORKER_WAVE 32u
#define __VSF_KS_BURST_WAVES           2u
#endif

#define __VSF_KS_CANCEL_SYNC_CYCLES   32u
#define __VSF_KS_CANCEL_ASYNC_CYCLES  32u
#define __VSF_KS_CANCEL_QUIET_MS      25u
#define __VSF_KS_CANCEL_FINAL_MS      10u
#define __VSF_KS_CANCEL_POST_MS       20u

#define __VSF_KS_ORDER_TIMERS         5u

#define __VSF_KS_RING_CAP             32u
#define __VSF_KS_PRODUCERS            2u
#define __VSF_KS_CONSUMERS            2u
#define __VSF_KS_ITEMS_PER_PRODUCER   64u
#define __VSF_KS_TOTAL_ITEMS          (__VSF_KS_PRODUCERS * __VSF_KS_ITEMS_PER_PRODUCER)

#define __VSF_KS_EVT_BURST_0          (VSF_EVT_USER + 1)
#define __VSF_KS_EVT_BURST_1          (VSF_EVT_USER + 2)
#define __VSF_KS_EVT_BURST_2          (VSF_EVT_USER + 3)
#define __VSF_KS_EVT_BURST_3          (VSF_EVT_USER + 4)
#define __VSF_KS_EVT_WAVE_GO          (VSF_EVT_USER + 10)
#define __VSF_KS_EVT_WORKER_DONE      (VSF_EVT_USER + 11)
#define __VSF_KS_EVT_POSTER_DONE      (VSF_EVT_USER + 12)
#define __VSF_KS_EVT_DO_CANCEL        (VSF_EVT_USER + 13)
#define __VSF_KS_EVT_QUIET_READY      (VSF_EVT_USER + 14)
#define __VSF_KS_EVT_ARM_FINAL        (VSF_EVT_USER + 15)
#define __VSF_KS_EVT_FINAL_FIRED      (VSF_EVT_USER + 16)
#define __VSF_KS_EVT_STOP             (VSF_EVT_USER + 17)
#define __VSF_KS_EVT_TIMER_DONE       (VSF_EVT_USER + 18)
#define __VSF_KS_EVT_CRIT_WORK        (VSF_EVT_USER + 19)
#define __VSF_KS_EVT_OOM_HOLD_READY   (VSF_EVT_USER + 20)
#define __VSF_KS_EVT_OOM_ITEM         (VSF_EVT_USER + 21)
#define __VSF_KS_EVT_OOM_DRAINED      (VSF_EVT_USER + 22)
#define __VSF_KS_EVT_OOM_RECOVER_ITEM (VSF_EVT_USER + 23)
#define __VSF_KS_EVT_OOM_RECOVERED    (VSF_EVT_USER + 24)

#ifdef VSF_OS_CFG_EVTQ_POOL_SIZE
#define __VSF_KS_OOM_POOL_CAP ((uint32_t)(VSF_OS_CFG_EVTQ_POOL_SIZE))
#else
#define __VSF_KS_OOM_POOL_CAP 256u
#endif
#define __VSF_KS_OOM_OVERFLOW_EXTRA 32u
#define __VSF_KS_OOM_RECOVER_BURST  32u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum vsf_ks_cancel_phase_t {
    VSF_KS_CANCEL_PHASE_SYNC_BURST = 0,
    VSF_KS_CANCEL_PHASE_ASYNC_LOOP = 1,
    VSF_KS_CANCEL_PHASE_QUIET = 2,
    VSF_KS_CANCEL_PHASE_FINAL_ARM = 3,
    VSF_KS_CANCEL_PHASE_POST_QUIET = 4,
} vsf_ks_cancel_phase_t;

typedef enum vsf_ks_pc_step_t {
    VSF_KS_PC_IDLE = 0,
    VSF_KS_PC_WAIT_SEM,
    VSF_KS_PC_WAIT_CRIT,
    VSF_KS_PC_HOLD_CRIT,
} vsf_ks_pc_step_t;

typedef struct vsf_ks_state_t {
    vsf_teda_t main_teda;
    vsf_test_ctx_t *tc;
    uint16_t case_idx;
    bool main_active;
    bool report_pending;
    bool report_ok;
    uint64_t report_dur_us;

    /* Case 0: burst_evt_delivery */
    vsf_eda_t burst_workers[__VSF_KS_BURST_WORKERS];
    vsf_eda_t burst_lo_poster;
    bool burst_worker_active[__VSF_KS_BURST_WORKERS];
    bool burst_poster_active;
    volatile uint32_t burst_rx[__VSF_KS_BURST_WORKERS];
    volatile uint32_t burst_seq_err[__VSF_KS_BURST_WORKERS];
    uint32_t burst_post_err;
    uint32_t burst_wave_idx;
    uint32_t burst_wave_done_cnt;
    uint32_t burst_poster_done_cnt;
    uint64_t burst_t0_us;

    /* Case 1: timer_cancel_race */
    vsf_teda_t cancel_target;
    bool cancel_target_active;
    volatile vsf_ks_cancel_phase_t cancel_phase;
    volatile bool cancel_armed;
    uint32_t cancel_async_iter;
    uint32_t cancel_total_ops;
    volatile uint32_t cancel_stale_cnt;
    volatile uint32_t cancel_final_cnt;
    uint64_t cancel_final_arm_us;
    uint64_t cancel_final_dt_us;
    bool cancel_post_quiet_armed;

    /* Case 2: timer_order_and_expiry */
    vsf_teda_t order_tedas[__VSF_KS_ORDER_TIMERS];
    bool order_active[__VSF_KS_ORDER_TIMERS];
    uint64_t order_arm_us[__VSF_KS_ORDER_TIMERS];
    uint64_t order_fire_us[__VSF_KS_ORDER_TIMERS];
    uint8_t order_seq[__VSF_KS_ORDER_TIMERS];
    uint32_t order_done_cnt;
    bool order_arm_err;

    /* Case 3: sem_and_crit_contention */
    vsf_teda_t pc_prods[__VSF_KS_PRODUCERS];
    vsf_teda_t pc_conss[__VSF_KS_CONSUMERS];
    bool pc_prod_active[__VSF_KS_PRODUCERS];
    bool pc_cons_active[__VSF_KS_CONSUMERS];
    vsf_ks_pc_step_t pc_prod_step[__VSF_KS_PRODUCERS];
    vsf_ks_pc_step_t pc_cons_step[__VSF_KS_CONSUMERS];
    uint32_t pc_prod_sent[__VSF_KS_PRODUCERS];
    uint32_t pc_prod_cur_item[__VSF_KS_PRODUCERS];
    uint32_t pc_sem_contend[__VSF_KS_PRODUCERS + __VSF_KS_CONSUMERS];
    uint32_t pc_crit_contend[__VSF_KS_PRODUCERS + __VSF_KS_CONSUMERS];
    vsf_sem_t pc_space_sem;
    vsf_sem_t pc_item_sem;
    vsf_crit_t pc_crit;
    uint32_t pc_ring[__VSF_KS_RING_CAP];
    uint32_t pc_ring_head;
    uint32_t pc_ring_tail;
    uint32_t pc_ring_count;
    volatile uint32_t pc_crit_holders;
    uint32_t pc_crit_overlap_err;
    uint32_t pc_crit_entries;
    uint32_t pc_produced_items;
    uint32_t pc_consumed_items;
    uint64_t pc_produced_sum;
    uint64_t pc_consumed_sum;
    bool pc_all_done;
    bool pc_ring_empty_err;
    uint32_t pc_workers_done;
    uint64_t pc_t0_us;

    /* Case 4: evtq_exhaust_and_recover */
    vsf_eda_t oom_target;
    bool oom_target_active;
    volatile bool oom_release;
    volatile bool oom_assert_expected;
    volatile uint32_t oom_posted_ok;
    volatile uint32_t oom_rejected_full;
    volatile uint32_t oom_drained;
    volatile uint32_t oom_recover_post_err;
    volatile uint32_t oom_recover_rx;
    uint64_t oom_t0_us;
} vsf_ks_state_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_ks_stop_workers(vsf_ks_state_t *state);
static void __vsf_ks_cleanup(vsf_ks_state_t *state);
static void __vsf_ks_finish_case(vsf_ks_state_t *state, bool ok);
static void __vsf_ks_schedule_report(vsf_ks_state_t *state, bool ok);

static void __vsf_ks_burst_post_wave(vsf_ks_state_t *state);
static void __vsf_ks_burst_worker_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_ks_burst_poster_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_ks_case0_main_handler(vsf_eda_t *eda, vsf_evt_t evt);

static void __vsf_ks_cancel_target_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_ks_case1_main_handler(vsf_eda_t *eda, vsf_evt_t evt);

static void __vsf_ks_order_timer_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_ks_case2_main_handler(vsf_eda_t *eda, vsf_evt_t evt);

static void __vsf_ks_pc_prod_enter_crit(vsf_ks_state_t *state, uint32_t idx);
static void __vsf_ks_pc_prod_leave_crit(vsf_ks_state_t *state, uint32_t idx);
static void __vsf_ks_pc_prod_step_next(vsf_ks_state_t *state, uint32_t idx);
static void __vsf_ks_pc_prod_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_ks_pc_cons_in_crit(vsf_ks_state_t *state, uint32_t idx);
static void __vsf_ks_pc_cons_step_next(vsf_ks_state_t *state, uint32_t idx);
static void __vsf_ks_pc_cons_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_ks_case3_main_handler(vsf_eda_t *eda, vsf_evt_t evt);

static void __vsf_ks_oom_target_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_ks_case4_main_handler(vsf_eda_t *eda, vsf_evt_t evt);

static void __vsf_ks_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);
static void __vsf_ks_teardown(vsf_test_ctx_t *runner, const void *inst);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_ks_state_t __vsf_ks_state;

static const vsf_prio_t __vsf_ks_burst_prios[__VSF_KS_BURST_WORKERS] = {
    __VSF_KS_PRIO_LO,
    __VSF_KS_PRIO_MID,
    __VSF_KS_PRIO_HI,
    __VSF_KS_PRIO_LO,
};

static const uint32_t __vsf_ks_order_ms[__VSF_KS_ORDER_TIMERS] = {
    0u, 5u, 15u, 25u, 40u,
};

static const uint32_t __vsf_ks_order_min_us[__VSF_KS_ORDER_TIMERS] = {
    0u, 4000u, 14000u, 24000u, 39000u,
};

static const uint32_t __vsf_ks_order_max_us[__VSF_KS_ORDER_TIMERS] = {
    20000u, 35000u, 45000u, 55000u, 75000u,
};

static const uint8_t __vsf_ks_order_start_seq[__VSF_KS_ORDER_TIMERS] = {
    4u, 2u, 3u, 1u, 0u,
};

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_kernel_stress_suite = {
    .name = "kernel_stress",
    .tags = "module,kernel,stress",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_EDA,
    .case_count = 5u,
    .timeout_ms = 5000u,
    .run_fn = __vsf_ks_run,
    .teardown = __vsf_ks_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_stress_suite);

/*============================ IMPLEMENTATION ================================*/

int vsf_test_ks_oom_assert_allowed(void)
{
    return __vsf_ks_state.oom_assert_expected ? 1 : 0;
}

static void __vsf_ks_stop_workers(vsf_ks_state_t *state)
{
    if (state == NULL) {
        return;
    }

    for (uint32_t i = 0u; i < __VSF_KS_BURST_WORKERS; i++) {
        if (state->burst_worker_active[i]) {
            (void)vsf_eda_post_evt(&state->burst_workers[i], __VSF_KS_EVT_STOP);
        }
    }
    if (state->burst_poster_active) {
        (void)vsf_eda_post_evt(&state->burst_lo_poster, __VSF_KS_EVT_STOP);
    }
    if (state->cancel_target_active) {
        (void)vsf_eda_post_evt(&state->cancel_target.use_as__vsf_eda_t, __VSF_KS_EVT_STOP);
    }
    for (uint32_t i = 0u; i < __VSF_KS_ORDER_TIMERS; i++) {
        if (state->order_active[i]) {
            (void)vsf_eda_post_evt(&state->order_tedas[i].use_as__vsf_eda_t, __VSF_KS_EVT_STOP);
        }
    }
    if (state->case_idx == 3u) {
        vsf_eda_sync_cancel(&state->pc_space_sem);
        vsf_eda_sync_cancel(&state->pc_item_sem);
        vsf_eda_sync_cancel(&state->pc_crit.use_as__vsf_sync_t);
        for (uint32_t i = 0u; i < __VSF_KS_PRODUCERS; i++) {
            if (state->pc_prod_active[i]) {
                (void)vsf_eda_post_evt(&state->pc_prods[i].use_as__vsf_eda_t, __VSF_KS_EVT_STOP);
            }
        }
        for (uint32_t i = 0u; i < __VSF_KS_CONSUMERS; i++) {
            if (state->pc_cons_active[i]) {
                (void)vsf_eda_post_evt(&state->pc_conss[i].use_as__vsf_eda_t, __VSF_KS_EVT_STOP);
            }
        }
    }
    if (state->oom_target_active) {
        state->oom_assert_expected = false;
        __atomic_store_n(&state->oom_release, true, __ATOMIC_RELEASE);
        (void)vsf_eda_post_evt(&state->oom_target, __VSF_KS_EVT_STOP);
    }
}

static bool __vsf_ks_any_worker_active(const vsf_ks_state_t *state)
{
    for (uint32_t i = 0u; i < __VSF_KS_BURST_WORKERS; i++) {
        if (state->burst_worker_active[i]) {
            return true;
        }
    }
    if (state->burst_poster_active || state->cancel_target_active || state->oom_target_active || state->main_active) {
        return true;
    }
    for (uint32_t i = 0u; i < __VSF_KS_ORDER_TIMERS; i++) {
        if (state->order_active[i]) {
            return true;
        }
    }
    for (uint32_t i = 0u; i < __VSF_KS_PRODUCERS; i++) {
        if (state->pc_prod_active[i]) {
            return true;
        }
    }
    for (uint32_t i = 0u; i < __VSF_KS_CONSUMERS; i++) {
        if (state->pc_cons_active[i]) {
            return true;
        }
    }
    return false;
}

static void __vsf_ks_cleanup(vsf_ks_state_t *state)
{
    if (state == NULL) {
        return;
    }

    state->oom_assert_expected = false;
    __atomic_store_n(&state->oom_release, true, __ATOMIC_RELEASE);
    __vsf_ks_stop_workers(state);
    if (state->main_active) {
        (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_STOP);
    }
    for (uint32_t wait_ms = 0u; (wait_ms < 50u) && __vsf_ks_any_worker_active(state); wait_ms++) {
        vsf_test_delay_ms(1u);
    }
}

static void __vsf_ks_finish_case(vsf_ks_state_t *state, bool ok)
{
    vsf_test_ctx_t *tc = state->tc;
    state->main_active = false;
    (void)vsf_teda_cancel_timer();
    vsf_test_finish(tc, ok ? VSF_TEST_RESULT_PASS : VSF_TEST_RESULT_FAIL);
    vsf_eda_return();
}

static void __vsf_ks_schedule_report(vsf_ks_state_t *state, bool ok)
{
    state->report_pending = true;
    state->report_ok = ok;
    (void)vsf_teda_cancel_timer();
    (void)vsf_teda_set_timer_ms(2u);
}

/*----------------------------------------------------------------------------*
 * Case 0: burst_evt_delivery                                                 *
 *----------------------------------------------------------------------------*/

static void __vsf_ks_burst_post_wave(vsf_ks_state_t *state)
{
    for (uint32_t i = 0u; i < __VSF_KS_BURST_PER_WORKER_WAVE; i++) {
        for (uint32_t w = 0u; w < __VSF_KS_BURST_WORKERS; w++) {
            vsf_evt_t evt = (vsf_evt_t)(__VSF_KS_EVT_BURST_0 + ((i + w) & 3u));
            if (vsf_eda_post_evt(&state->burst_workers[w], evt) != VSF_ERR_NONE) {
                state->burst_post_err++;
            }
        }
    }
}

static void __vsf_ks_burst_worker_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_ks_state_t *state = &__vsf_ks_state;
    uint32_t idx = (uint32_t)(eda - &state->burst_workers[0]);
    if (idx >= __VSF_KS_BURST_WORKERS) {
        return;
    }

    if ((evt >= __VSF_KS_EVT_BURST_0) && (evt <= __VSF_KS_EVT_BURST_3)) {
        uint32_t rx = state->burst_rx[idx];
        vsf_evt_t expected = (vsf_evt_t)(__VSF_KS_EVT_BURST_0 + ((rx + idx) & 3u));
        if (evt != expected) {
            state->burst_seq_err[idx]++;
        }
        rx++;
        state->burst_rx[idx] = rx;

        if ((rx % __VSF_KS_BURST_PER_WORKER_WAVE) == 0u) {
            (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_WORKER_DONE);
        }
        if (rx >= (__VSF_KS_BURST_PER_WORKER_WAVE * __VSF_KS_BURST_WAVES)) {
            state->burst_worker_active[idx] = false;
            vsf_eda_return();
        }
    } else if (evt == __VSF_KS_EVT_STOP) {
        state->burst_worker_active[idx] = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_burst_poster_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_ks_state_t *state = &__vsf_ks_state;

    if (evt == __VSF_KS_EVT_WAVE_GO) {
        __vsf_ks_burst_post_wave(state);
        state->burst_poster_done_cnt++;
        (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_POSTER_DONE);
        if (state->burst_poster_done_cnt >= (__VSF_KS_BURST_WAVES - 1u)) {
            state->burst_poster_active = false;
            vsf_eda_return();
        }
    } else if (evt == __VSF_KS_EVT_STOP) {
        state->burst_poster_active = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_case0_main_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_ks_state_t *state = &__vsf_ks_state;

    if (evt == VSF_EVT_INIT) {
        state->burst_t0_us = vsf_test_uptime_us();
        for (uint32_t w = 0u; w < __VSF_KS_BURST_WORKERS; w++) {
            vsf_eda_cfg_t wcfg = {
                .fn.evthandler = __vsf_ks_burst_worker_handler,
                .priority = __vsf_ks_burst_prios[w],
            };
            if (vsf_eda_start(&state->burst_workers[w], &wcfg) != VSF_ERR_NONE) {
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_eda_start(worker)", "VSF_ERR_NONE",
                                     "err");
                __vsf_ks_finish_case(state, false);
                return;
            }
            state->burst_worker_active[w] = true;
        }

        vsf_eda_cfg_t pcfg = {
            .fn.evthandler = __vsf_ks_burst_poster_handler,
            .priority = __VSF_KS_PRIO_LO,
        };
        if (vsf_eda_start(&state->burst_lo_poster, &pcfg) != VSF_ERR_NONE) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_eda_start(poster)", "VSF_ERR_NONE",
                                 "err");
            __vsf_ks_finish_case(state, false);
            return;
        }
        state->burst_poster_active = true;

        (void)vsf_teda_set_timer_ms(2000u);
        __vsf_ks_burst_post_wave(state);
    } else if ((evt == __VSF_KS_EVT_WORKER_DONE) || (evt == __VSF_KS_EVT_POSTER_DONE)) {
        if (evt == __VSF_KS_EVT_WORKER_DONE) {
            state->burst_wave_done_cnt++;
            if (state->burst_wave_done_cnt == __VSF_KS_BURST_WORKERS) {
                state->burst_wave_idx++;
                if (state->burst_wave_idx < __VSF_KS_BURST_WAVES) {
                    state->burst_wave_done_cnt = 0u;
                    (void)vsf_eda_post_evt(&state->burst_lo_poster, __VSF_KS_EVT_WAVE_GO);
                    return;
                }
            }
        }

        if ((state->burst_wave_idx >= __VSF_KS_BURST_WAVES) && (state->burst_wave_done_cnt == __VSF_KS_BURST_WORKERS) &&
            (state->burst_poster_done_cnt >= (__VSF_KS_BURST_WAVES - 1u))) {
            state->report_dur_us = vsf_test_uptime_us() - state->burst_t0_us;
            uint32_t total_rx = 0u;
            uint32_t seq_errs = 0u;
            for (uint32_t w = 0u; w < __VSF_KS_BURST_WORKERS; w++) {
                total_rx += state->burst_rx[w];
                seq_errs += state->burst_seq_err[w];
            }
            uint32_t expected_total = __VSF_KS_BURST_WORKERS * __VSF_KS_BURST_PER_WORKER_WAVE * __VSF_KS_BURST_WAVES;
            bool ok = (total_rx == expected_total) && (state->burst_post_err == 0u) && (seq_errs == 0u);
            __vsf_ks_schedule_report(state, ok);
        }
    } else if (evt == VSF_EVT_TIMER) {
        if (state->report_pending) {
            uint32_t total_rx = 0u;
            for (uint32_t w = 0u; w < __VSF_KS_BURST_WORKERS; w++) {
                total_rx += state->burst_rx[w];
            }
            vsf_test_metric("burst_evts", "%lu", (unsigned long)total_rx);
            vsf_test_metric("burst_dur_us", "%llu unit=us", (unsigned long long)state->report_dur_us);
            if (!state->report_ok) {
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "burst_evt_delivery", "exact_count",
                                     "mismatch");
            }
            __vsf_ks_finish_case(state, state->report_ok);
            return;
        }
        __vsf_ks_stop_workers(state);
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "burst_evt_delivery", "done", "timeout");
        __vsf_ks_finish_case(state, false);
    } else if (evt == __VSF_KS_EVT_STOP) {
        (void)vsf_teda_cancel_timer();
        state->main_active = false;
        vsf_eda_return();
    }
}

/*----------------------------------------------------------------------------*
 * Case 1: timer_cancel_race                                                  *
 *----------------------------------------------------------------------------*/

static void __vsf_ks_cancel_target_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_ks_state_t *state = &__vsf_ks_state;

    if (evt == VSF_EVT_INIT) {
        state->cancel_phase = VSF_KS_CANCEL_PHASE_SYNC_BURST;
        for (uint32_t i = 0u; i < __VSF_KS_CANCEL_SYNC_CYCLES; i++) {
            state->cancel_armed = false;
            (void)vsf_teda_set_timer_ms(1u);
            (void)vsf_teda_cancel_timer();
            (void)vsf_teda_cancel_timer();
            state->cancel_total_ops++;

            if (vsf_systimer_us_to_tick(200u) > 0u) {
                (void)vsf_teda_set_timer_us(200u);
                (void)vsf_teda_cancel_timer();
                (void)vsf_teda_cancel_timer();
                state->cancel_total_ops++;
            }

            (void)vsf_teda_set_due_ex(&state->cancel_target, vsf_systimer_get_tick());
            (void)vsf_teda_cancel_timer();
            (void)vsf_teda_cancel_timer();
            state->cancel_total_ops++;

            (void)vsf_teda_set_timer_ms(2u);
            (void)vsf_teda_cancel_timer();
            (void)vsf_teda_set_timer_ms(5u);
            (void)vsf_teda_cancel_timer();
            state->cancel_total_ops++;
        }

        state->cancel_phase = VSF_KS_CANCEL_PHASE_ASYNC_LOOP;
        state->cancel_async_iter = 0u;
        state->cancel_armed = false;
        (void)vsf_teda_set_timer_ms(5u);
        (void)vsf_eda_post_evt(&state->cancel_target.use_as__vsf_eda_t, __VSF_KS_EVT_DO_CANCEL);
    } else if (evt == __VSF_KS_EVT_DO_CANCEL) {
        (void)vsf_teda_cancel_timer();
        (void)vsf_teda_cancel_timer();
        state->cancel_total_ops++;
        state->cancel_async_iter++;

        if (state->cancel_async_iter < __VSF_KS_CANCEL_ASYNC_CYCLES) {
            uint32_t ms = ((state->cancel_async_iter & 1u) == 0u) ? 5u : 1u;
            (void)vsf_teda_set_timer_ms(ms);
            (void)vsf_eda_post_evt(&state->cancel_target.use_as__vsf_eda_t, __VSF_KS_EVT_DO_CANCEL);
        } else {
            state->cancel_phase = VSF_KS_CANCEL_PHASE_QUIET;
            (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_QUIET_READY);
        }
    } else if (evt == __VSF_KS_EVT_ARM_FINAL) {
        state->cancel_phase = VSF_KS_CANCEL_PHASE_FINAL_ARM;
        state->cancel_armed = true;
        state->cancel_final_arm_us = vsf_test_uptime_us();
        (void)vsf_teda_set_timer_ms(__VSF_KS_CANCEL_FINAL_MS);
    } else if (evt == VSF_EVT_TIMER) {
        if ((state->cancel_phase == VSF_KS_CANCEL_PHASE_FINAL_ARM) && state->cancel_armed) {
            state->cancel_armed = false;
            state->cancel_final_cnt++;
            state->cancel_final_dt_us = vsf_test_uptime_us() - state->cancel_final_arm_us;
            state->cancel_phase = VSF_KS_CANCEL_PHASE_POST_QUIET;
            (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_FINAL_FIRED);
        } else {
            state->cancel_stale_cnt++;
        }
    } else if (evt == __VSF_KS_EVT_STOP) {
        (void)vsf_teda_cancel_timer();
        state->cancel_target_active = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_case1_main_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_ks_state_t *state = &__vsf_ks_state;

    if (evt == VSF_EVT_INIT) {
        vsf_eda_cfg_t tcfg = {
            .fn.evthandler = __vsf_ks_cancel_target_handler,
            .priority = __VSF_KS_PRIO_LO,
        };
        if (vsf_teda_start(&state->cancel_target, &tcfg) != VSF_ERR_NONE) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_teda_start(target)", "VSF_ERR_NONE",
                                 "err");
            __vsf_ks_finish_case(state, false);
            return;
        }
        state->cancel_target_active = true;
        (void)vsf_teda_set_timer_ms(2000u);
    } else if (evt == __VSF_KS_EVT_QUIET_READY) {
        (void)vsf_teda_cancel_timer();
        (void)vsf_teda_set_timer_ms(__VSF_KS_CANCEL_QUIET_MS);
    } else if (evt == __VSF_KS_EVT_FINAL_FIRED) {
        (void)vsf_teda_cancel_timer();
        state->cancel_post_quiet_armed = true;
        (void)vsf_teda_set_timer_ms(__VSF_KS_CANCEL_POST_MS);
    } else if (evt == VSF_EVT_TIMER) {
        if (state->report_pending) {
            vsf_test_metric("cancel_ops", "%lu", (unsigned long)state->cancel_total_ops);
            vsf_test_metric("cancel_stale", "%lu", (unsigned long)state->cancel_stale_cnt);
            vsf_test_metric("cancel_final_us", "%llu unit=us", (unsigned long long)state->cancel_final_dt_us);
            if (!state->report_ok) {
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "timer_cancel_race",
                                     "stale==0,final==1,dt_in_range", "failed");
            }
            __vsf_ks_finish_case(state, state->report_ok);
            return;
        }

        if (state->cancel_phase == VSF_KS_CANCEL_PHASE_QUIET) {
            if (state->cancel_stale_cnt > 0u) {
                (void)vsf_eda_post_evt(&state->cancel_target.use_as__vsf_eda_t, __VSF_KS_EVT_STOP);
                __vsf_ks_schedule_report(state, false);
                return;
            }
            (void)vsf_teda_set_timer_ms(1000u);
            (void)vsf_eda_post_evt(&state->cancel_target.use_as__vsf_eda_t, __VSF_KS_EVT_ARM_FINAL);
            return;
        }

        if (state->cancel_post_quiet_armed) {
            (void)vsf_eda_post_evt(&state->cancel_target.use_as__vsf_eda_t, __VSF_KS_EVT_STOP);
            bool ok = (state->cancel_stale_cnt == 0u) && (state->cancel_final_cnt == 1u) &&
                      (state->cancel_final_dt_us >= 8000ULL) && (state->cancel_final_dt_us <= 40000ULL);
            __vsf_ks_schedule_report(state, ok);
            return;
        }

        __vsf_ks_stop_workers(state);
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "timer_cancel_race", "done", "timeout");
        __vsf_ks_finish_case(state, false);
    } else if (evt == __VSF_KS_EVT_STOP) {
        (void)vsf_teda_cancel_timer();
        state->main_active = false;
        vsf_eda_return();
    }
}

/*----------------------------------------------------------------------------*
 * Case 2: timer_order_and_expiry                                             *
 *----------------------------------------------------------------------------*/

static void __vsf_ks_order_timer_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_ks_state_t *state = &__vsf_ks_state;
    vsf_teda_t *teda = (vsf_teda_t *)eda;
    uint32_t idx = (uint32_t)(teda - &state->order_tedas[0]);
    if (idx >= __VSF_KS_ORDER_TIMERS) {
        return;
    }

    if (evt == VSF_EVT_INIT) {
        state->order_arm_us[idx] = vsf_test_uptime_us();
        vsf_err_t err;
        if (__vsf_ks_order_ms[idx] == 0u) {
            err = vsf_teda_set_due_ex(teda, vsf_systimer_get_tick());
        } else {
            err = vsf_teda_set_timer_ms(__vsf_ks_order_ms[idx]);
        }
        if (err != VSF_ERR_NONE) {
            state->order_arm_err = true;
        }
    } else if (evt == VSF_EVT_TIMER) {
        state->order_fire_us[idx] = vsf_test_uptime_us();
        if (state->order_done_cnt < __VSF_KS_ORDER_TIMERS) {
            state->order_seq[state->order_done_cnt] = (uint8_t)idx;
        }
        state->order_done_cnt++;
        state->order_active[idx] = false;
        (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_TIMER_DONE);
        vsf_eda_return();
    } else if (evt == __VSF_KS_EVT_STOP) {
        (void)vsf_teda_cancel_timer();
        state->order_active[idx] = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_case2_main_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_ks_state_t *state = &__vsf_ks_state;

    if (evt == VSF_EVT_INIT) {
        for (uint32_t i = 0u; i < __VSF_KS_ORDER_TIMERS; i++) {
            uint32_t idx = __vsf_ks_order_start_seq[i];
            vsf_eda_cfg_t cfg = {
                .fn.evthandler = __vsf_ks_order_timer_handler,
                .priority = __VSF_KS_PRIO_MID,
            };
            if (vsf_teda_start(&state->order_tedas[idx], &cfg) != VSF_ERR_NONE) {
                __vsf_ks_stop_workers(state);
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_teda_start(order)", "VSF_ERR_NONE",
                                     "err");
                __vsf_ks_finish_case(state, false);
                return;
            }
            state->order_active[idx] = true;
        }
        (void)vsf_teda_set_timer_ms(2000u);
    } else if (evt == __VSF_KS_EVT_TIMER_DONE) {
        if (state->order_done_cnt < __VSF_KS_ORDER_TIMERS) {
            return;
        }

        bool ok = !state->order_arm_err;
        for (uint32_t i = 0u; i < __VSF_KS_ORDER_TIMERS; i++) {
            if (state->order_seq[i] != i) {
                ok = false;
            }
            uint64_t dt_us = state->order_fire_us[i] - state->order_arm_us[i];
            if ((dt_us < __vsf_ks_order_min_us[i]) || (dt_us > __vsf_ks_order_max_us[i])) {
                ok = false;
            }
        }
        __vsf_ks_schedule_report(state, ok);
    } else if (evt == VSF_EVT_TIMER) {
        if (state->report_pending) {
            vsf_test_metric("tmr_0ms_us", "%llu unit=us",
                            (unsigned long long)(state->order_fire_us[0] - state->order_arm_us[0]));
            vsf_test_metric("tmr_5ms_us", "%llu unit=us",
                            (unsigned long long)(state->order_fire_us[1] - state->order_arm_us[1]));
            vsf_test_metric("tmr_15ms_us", "%llu unit=us",
                            (unsigned long long)(state->order_fire_us[2] - state->order_arm_us[2]));
            vsf_test_metric("tmr_25ms_us", "%llu unit=us",
                            (unsigned long long)(state->order_fire_us[3] - state->order_arm_us[3]));
            vsf_test_metric("tmr_40ms_us", "%llu unit=us",
                            (unsigned long long)(state->order_fire_us[4] - state->order_arm_us[4]));

            if (!state->report_ok) {
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "timer_order_and_expiry",
                                     "monotonic_and_bounded", "failed");
            }
            __vsf_ks_finish_case(state, state->report_ok);
            return;
        }
        __vsf_ks_stop_workers(state);
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "timer_order_and_expiry", "done", "timeout");
        __vsf_ks_finish_case(state, false);
    } else if (evt == __VSF_KS_EVT_STOP) {
        (void)vsf_teda_cancel_timer();
        state->main_active = false;
        vsf_eda_return();
    }
}

/*----------------------------------------------------------------------------*
 * Case 3: sem_and_crit_contention                                            *
 *----------------------------------------------------------------------------*/

static void __vsf_ks_pc_prod_enter_crit(vsf_ks_state_t *state, uint32_t idx)
{
    if (state->pc_crit_holders != 0u) {
        state->pc_crit_overlap_err++;
    }
    state->pc_crit_holders++;
    if (state->pc_crit_holders != 1u) {
        state->pc_crit_overlap_err++;
    }
    state->pc_crit_entries++;

    uint32_t item = state->pc_prod_cur_item[idx];
    state->pc_ring[state->pc_ring_tail] = item;
    state->pc_ring_tail = (state->pc_ring_tail + 1u) % __VSF_KS_RING_CAP;
    state->pc_ring_count++;
    state->pc_produced_items++;
    state->pc_produced_sum += (uint64_t)item;

    state->pc_prod_step[idx] = VSF_KS_PC_HOLD_CRIT;
    if ((idx == 0u) && ((state->pc_prod_sent[idx] & 7u) == 0u)) {
        (void)vsf_teda_set_timer_ms(1u);
    } else if ((state->pc_prod_sent[idx] & 1u) == 0u) {
        (void)vsf_eda_post_evt(&state->pc_prods[idx].use_as__vsf_eda_t, __VSF_KS_EVT_CRIT_WORK);
    } else {
        __vsf_ks_pc_prod_leave_crit(state, idx);
    }
}

static void __vsf_ks_pc_prod_leave_crit(vsf_ks_state_t *state, uint32_t idx)
{
    if (state->pc_crit_holders != 1u) {
        state->pc_crit_overlap_err++;
    }
    state->pc_crit_holders--;
    (void)vsf_eda_crit_leave(&state->pc_crit);
    (void)vsf_eda_sem_post(&state->pc_item_sem);

    state->pc_prod_sent[idx]++;
    state->pc_prod_step[idx] = VSF_KS_PC_IDLE;

    if (state->pc_prod_sent[idx] < __VSF_KS_ITEMS_PER_PRODUCER) {
        __vsf_ks_pc_prod_step_next(state, idx);
    } else {
        state->pc_prod_active[idx] = false;
        (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_WORKER_DONE);
        vsf_eda_return();
    }
}

static void __vsf_ks_pc_prod_step_next(vsf_ks_state_t *state, uint32_t idx)
{
    while (state->pc_prod_sent[idx] < __VSF_KS_ITEMS_PER_PRODUCER) {
        state->pc_prod_cur_item[idx] = (idx * __VSF_KS_ITEMS_PER_PRODUCER) + state->pc_prod_sent[idx] + 1u;
        state->pc_prod_step[idx] = VSF_KS_PC_WAIT_SEM;
        if (vsf_eda_sem_pend(&state->pc_space_sem, -1) == VSF_ERR_NOT_READY) {
            state->pc_sem_contend[idx]++;
            return;
        }
        state->pc_prod_step[idx] = VSF_KS_PC_WAIT_CRIT;
        if (vsf_eda_crit_enter(&state->pc_crit, -1) == VSF_ERR_NOT_READY) {
            state->pc_crit_contend[idx]++;
            return;
        }
        __vsf_ks_pc_prod_enter_crit(state, idx);
        return;
    }
}

static void __vsf_ks_pc_prod_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_ks_state_t *state = &__vsf_ks_state;
    uint32_t idx = (uint32_t)((vsf_teda_t *)eda - &state->pc_prods[0]);
    if (idx >= __VSF_KS_PRODUCERS) {
        return;
    }

    if (evt == VSF_EVT_INIT) {
        __vsf_ks_pc_prod_step_next(state, idx);
    } else if (evt == VSF_EVT_SYNC) {
        if (state->pc_prod_step[idx] == VSF_KS_PC_WAIT_SEM) {
            (void)vsf_eda_sync_get_reason(&state->pc_space_sem, evt);
            state->pc_prod_step[idx] = VSF_KS_PC_WAIT_CRIT;
            if (vsf_eda_crit_enter(&state->pc_crit, -1) == VSF_ERR_NOT_READY) {
                state->pc_crit_contend[idx]++;
                return;
            }
            __vsf_ks_pc_prod_enter_crit(state, idx);
        } else if (state->pc_prod_step[idx] == VSF_KS_PC_WAIT_CRIT) {
            (void)vsf_eda_sync_get_reason(&state->pc_crit.use_as__vsf_sync_t, evt);
            __vsf_ks_pc_prod_enter_crit(state, idx);
        }
    } else if ((evt == VSF_EVT_TIMER) || (evt == __VSF_KS_EVT_CRIT_WORK)) {
        if (state->pc_prod_step[idx] == VSF_KS_PC_HOLD_CRIT) {
            __vsf_ks_pc_prod_leave_crit(state, idx);
        }
    } else if ((evt == VSF_EVT_SYNC_CANCEL) || (evt == __VSF_KS_EVT_STOP)) {
        (void)vsf_teda_cancel_timer();
        state->pc_prod_active[idx] = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_pc_cons_in_crit(vsf_ks_state_t *state, uint32_t idx)
{
    if (state->pc_crit_holders != 0u) {
        state->pc_crit_overlap_err++;
    }
    state->pc_crit_holders++;
    if (state->pc_crit_holders != 1u) {
        state->pc_crit_overlap_err++;
    }
    state->pc_crit_entries++;

    bool exit_now = false;
    bool notify_done = false;
    if (state->pc_ring_count > 0u) {
        uint32_t item = state->pc_ring[state->pc_ring_head];
        state->pc_ring_head = (state->pc_ring_head + 1u) % __VSF_KS_RING_CAP;
        state->pc_ring_count--;
        state->pc_consumed_items++;
        state->pc_consumed_sum += (uint64_t)item;
        if (state->pc_consumed_items >= __VSF_KS_TOTAL_ITEMS) {
            state->pc_all_done = true;
            notify_done = true;
            exit_now = true;
        }
    } else if (state->pc_all_done) {
        exit_now = true;
    } else {
        state->pc_ring_empty_err = true;
        exit_now = true;
    }

    if (state->pc_crit_holders != 1u) {
        state->pc_crit_overlap_err++;
    }
    state->pc_crit_holders--;
    (void)vsf_eda_crit_leave(&state->pc_crit);

    if (notify_done) {
        for (uint32_t c = 0u; c < __VSF_KS_CONSUMERS; c++) {
            (void)vsf_eda_sem_post(&state->pc_item_sem);
        }
    } else if (!exit_now) {
        (void)vsf_eda_sem_post(&state->pc_space_sem);
    }

    state->pc_cons_step[idx] = VSF_KS_PC_IDLE;
    if (exit_now) {
        state->pc_cons_active[idx] = false;
        (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_WORKER_DONE);
        vsf_eda_return();
    } else {
        __vsf_ks_pc_cons_step_next(state, idx);
    }
}

static void __vsf_ks_pc_cons_step_next(vsf_ks_state_t *state, uint32_t idx)
{
    while (1) {
        state->pc_cons_step[idx] = VSF_KS_PC_WAIT_SEM;
        if (vsf_eda_sem_pend(&state->pc_item_sem, -1) == VSF_ERR_NOT_READY) {
            state->pc_sem_contend[__VSF_KS_PRODUCERS + idx]++;
            return;
        }
        state->pc_cons_step[idx] = VSF_KS_PC_WAIT_CRIT;
        if (vsf_eda_crit_enter(&state->pc_crit, -1) == VSF_ERR_NOT_READY) {
            state->pc_crit_contend[__VSF_KS_PRODUCERS + idx]++;
            return;
        }
        __vsf_ks_pc_cons_in_crit(state, idx);
        return;
    }
}

static void __vsf_ks_pc_cons_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_ks_state_t *state = &__vsf_ks_state;
    uint32_t idx = (uint32_t)((vsf_teda_t *)eda - &state->pc_conss[0]);
    if (idx >= __VSF_KS_CONSUMERS) {
        return;
    }

    if (evt == VSF_EVT_INIT) {
        __vsf_ks_pc_cons_step_next(state, idx);
    } else if (evt == VSF_EVT_SYNC) {
        if (state->pc_cons_step[idx] == VSF_KS_PC_WAIT_SEM) {
            (void)vsf_eda_sync_get_reason(&state->pc_item_sem, evt);
            state->pc_cons_step[idx] = VSF_KS_PC_WAIT_CRIT;
            if (vsf_eda_crit_enter(&state->pc_crit, -1) == VSF_ERR_NOT_READY) {
                state->pc_crit_contend[__VSF_KS_PRODUCERS + idx]++;
                return;
            }
            __vsf_ks_pc_cons_in_crit(state, idx);
        } else if (state->pc_cons_step[idx] == VSF_KS_PC_WAIT_CRIT) {
            (void)vsf_eda_sync_get_reason(&state->pc_crit.use_as__vsf_sync_t, evt);
            __vsf_ks_pc_cons_in_crit(state, idx);
        }
    } else if ((evt == VSF_EVT_SYNC_CANCEL) || (evt == __VSF_KS_EVT_STOP)) {
        (void)vsf_teda_cancel_timer();
        state->pc_cons_active[idx] = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_case3_main_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_ks_state_t *state = &__vsf_ks_state;
    static const vsf_prio_t prod_prios[__VSF_KS_PRODUCERS] = { __VSF_KS_PRIO_LO, __VSF_KS_PRIO_MID };
    static const vsf_prio_t cons_prios[__VSF_KS_CONSUMERS] = { __VSF_KS_PRIO_MID, __VSF_KS_PRIO_HI };

    if (evt == VSF_EVT_INIT) {
        state->pc_t0_us = vsf_test_uptime_us();
        (void)vsf_eda_sem_init(&state->pc_space_sem, __VSF_KS_RING_CAP, __VSF_KS_RING_CAP);
        (void)vsf_eda_sem_init(&state->pc_item_sem, 0u, __VSF_KS_TOTAL_ITEMS + __VSF_KS_CONSUMERS);
        (void)vsf_eda_crit_init(&state->pc_crit);

        for (uint32_t i = 0u; i < __VSF_KS_CONSUMERS; i++) {
            vsf_eda_cfg_t ccfg = {
                .fn.evthandler = __vsf_ks_pc_cons_handler,
                .priority = cons_prios[i],
            };
            if (vsf_teda_start(&state->pc_conss[i], &ccfg) != VSF_ERR_NONE) {
                __vsf_ks_stop_workers(state);
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_teda_start(cons)", "VSF_ERR_NONE",
                                     "err");
                __vsf_ks_finish_case(state, false);
                return;
            }
            state->pc_cons_active[i] = true;
        }
        for (uint32_t i = 0u; i < __VSF_KS_PRODUCERS; i++) {
            vsf_eda_cfg_t pcfg = {
                .fn.evthandler = __vsf_ks_pc_prod_handler,
                .priority = prod_prios[i],
            };
            if (vsf_teda_start(&state->pc_prods[i], &pcfg) != VSF_ERR_NONE) {
                __vsf_ks_stop_workers(state);
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_teda_start(prod)", "VSF_ERR_NONE",
                                     "err");
                __vsf_ks_finish_case(state, false);
                return;
            }
            state->pc_prod_active[i] = true;
        }
        (void)vsf_teda_set_timer_ms(3000u);
    } else if (evt == __VSF_KS_EVT_WORKER_DONE) {
        state->pc_workers_done++;
        if (state->pc_workers_done < (__VSF_KS_PRODUCERS + __VSF_KS_CONSUMERS)) {
            return;
        }

        state->report_dur_us = vsf_test_uptime_us() - state->pc_t0_us;
        uint32_t sem_contend = 0u;
        uint32_t crit_contend = 0u;
        for (uint32_t i = 0u; i < (__VSF_KS_PRODUCERS + __VSF_KS_CONSUMERS); i++) {
            sem_contend += state->pc_sem_contend[i];
            crit_contend += state->pc_crit_contend[i];
        }
        uint64_t expected_sum = ((uint64_t)__VSF_KS_TOTAL_ITEMS * (uint64_t)(__VSF_KS_TOTAL_ITEMS + 1u)) / 2ULL;

        bool ok = (state->pc_produced_items == __VSF_KS_TOTAL_ITEMS) &&
                  (state->pc_consumed_items == __VSF_KS_TOTAL_ITEMS) && (state->pc_ring_count == 0u) &&
                  (state->pc_produced_sum == expected_sum) && (state->pc_consumed_sum == expected_sum) &&
                  (state->pc_crit_overlap_err == 0u) && !state->pc_ring_empty_err && (crit_contend > 0u) &&
                  (sem_contend > 0u);
        __vsf_ks_schedule_report(state, ok);
    } else if (evt == VSF_EVT_TIMER) {
        if (state->report_pending) {
            uint32_t sem_contend = 0u;
            uint32_t crit_contend = 0u;
            for (uint32_t i = 0u; i < (__VSF_KS_PRODUCERS + __VSF_KS_CONSUMERS); i++) {
                sem_contend += state->pc_sem_contend[i];
                crit_contend += state->pc_crit_contend[i];
            }
            vsf_test_metric("pc_items", "%lu", (unsigned long)state->pc_consumed_items);
            vsf_test_metric("pc_crit_entries", "%lu", (unsigned long)state->pc_crit_entries);
            vsf_test_metric("pc_crit_contended", "%lu", (unsigned long)crit_contend);
            vsf_test_metric("pc_sem_contended", "%lu", (unsigned long)sem_contend);
            vsf_test_metric("pc_dur_us", "%llu unit=us", (unsigned long long)state->report_dur_us);

            if (!state->report_ok) {
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "sem_and_crit_contention",
                                     "conservation_and_mutex", "failed");
            }
            __vsf_ks_finish_case(state, state->report_ok);
            return;
        }
        __vsf_ks_stop_workers(state);
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "sem_and_crit_contention", "done", "timeout");
        __vsf_ks_finish_case(state, false);
    } else if (evt == __VSF_KS_EVT_STOP) {
        (void)vsf_teda_cancel_timer();
        state->main_active = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_oom_target_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_ks_state_t *state = &__vsf_ks_state;

    if (evt == VSF_EVT_INIT) {
        (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_OOM_HOLD_READY);
        uint64_t t0_us = vsf_test_uptime_us();
        uint32_t spin = 0u;
        while (!__atomic_load_n(&state->oom_release, __ATOMIC_ACQUIRE) && (spin < 5000000u)) {
            if (vsf_test_has_uptime() && ((vsf_test_uptime_us() - t0_us) >= 500000ULL)) {
                break;
            }
            spin++;
        }
    } else if (evt == __VSF_KS_EVT_OOM_ITEM) {
        state->oom_drained++;
        if (state->oom_drained == state->oom_posted_ok) {
            (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_OOM_DRAINED);
        }
    } else if (evt == __VSF_KS_EVT_OOM_RECOVER_ITEM) {
        state->oom_recover_rx++;
        if (state->oom_recover_rx >= __VSF_KS_OOM_RECOVER_BURST) {
            state->oom_target_active = false;
            (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_KS_EVT_OOM_RECOVERED);
            vsf_eda_return();
        }
    } else if (evt == __VSF_KS_EVT_STOP) {
        state->oom_target_active = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_case4_main_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_ks_state_t *state = &__vsf_ks_state;

    if (evt == VSF_EVT_INIT) {
        state->oom_t0_us = vsf_test_uptime_us();
        vsf_eda_cfg_t tcfg = {
            .fn.evthandler = __vsf_ks_oom_target_handler,
            .priority = __VSF_KS_PRIO_LO,
        };
        if (vsf_eda_start(&state->oom_target, &tcfg) != VSF_ERR_NONE) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_eda_start(oom_target)", "VSF_ERR_NONE",
                                 "err");
            __vsf_ks_finish_case(state, false);
            return;
        }
        state->oom_target_active = true;
        (void)vsf_teda_set_timer_ms(3000u);
    } else if (evt == __VSF_KS_EVT_OOM_HOLD_READY) {
        uint32_t attempts = __VSF_KS_OOM_POOL_CAP + __VSF_KS_OOM_OVERFLOW_EXTRA;
        uint32_t posted_ok = 0u;
        uint32_t rejected_full = 0u;

        state->oom_assert_expected = true;
        for (uint32_t i = 0u; i < attempts; i++) {
            if (vsf_eda_post_evt(&state->oom_target, __VSF_KS_EVT_OOM_ITEM) == VSF_ERR_NONE) {
                posted_ok++;
            } else {
                rejected_full++;
            }
        }
        state->oom_assert_expected = false;

        state->oom_posted_ok = posted_ok;
        state->oom_rejected_full = rejected_full;
        __atomic_store_n(&state->oom_release, true, __ATOMIC_RELEASE);

        if ((posted_ok == 0u) || (rejected_full == 0u) || ((posted_ok + rejected_full) != attempts)) {
            __vsf_ks_stop_workers(state);
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "evtq_exhaust_burst",
                                 "posted_ok>0 && rejected_full>0", "unexpected_counts");
            __vsf_ks_finish_case(state, false);
            return;
        }
    } else if (evt == __VSF_KS_EVT_OOM_DRAINED) {
        for (uint32_t i = 0u; i < __VSF_KS_OOM_RECOVER_BURST; i++) {
            if (vsf_eda_post_evt(&state->oom_target, __VSF_KS_EVT_OOM_RECOVER_ITEM) != VSF_ERR_NONE) {
                state->oom_recover_post_err++;
            }
        }
    } else if (evt == __VSF_KS_EVT_OOM_RECOVERED) {
        state->report_dur_us = vsf_test_uptime_us() - state->oom_t0_us;
        bool ok = (state->oom_posted_ok > 0u) && (state->oom_rejected_full > 0u) &&
                  (state->oom_drained == state->oom_posted_ok) && (state->oom_recover_post_err == 0u) &&
                  (state->oom_recover_rx == __VSF_KS_OOM_RECOVER_BURST);
        __vsf_ks_schedule_report(state, ok);
    } else if (evt == VSF_EVT_TIMER) {
        if (state->report_pending) {
            vsf_test_metric("oom_pool_cap", "%lu", (unsigned long)__VSF_KS_OOM_POOL_CAP);
            vsf_test_metric("oom_posted_ok", "%lu", (unsigned long)state->oom_posted_ok);
            vsf_test_metric("oom_rejected_full", "%lu", (unsigned long)state->oom_rejected_full);
            vsf_test_metric("oom_drained", "%lu", (unsigned long)state->oom_drained);
            vsf_test_metric("oom_recover_rx", "%lu", (unsigned long)state->oom_recover_rx);
            vsf_test_metric("oom_dur_us", "%llu unit=us", (unsigned long long)state->report_dur_us);

            if (!state->report_ok) {
                vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "evtq_exhaust_and_recover",
                                     "full_drain_and_32_recover", "failed");
            }
            __vsf_ks_finish_case(state, state->report_ok);
            return;
        }
        state->oom_assert_expected = false;
        __atomic_store_n(&state->oom_release, true, __ATOMIC_RELEASE);
        __vsf_ks_stop_workers(state);
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "evtq_exhaust_and_recover", "done", "timeout");
        __vsf_ks_finish_case(state, false);
    } else if (evt == __VSF_KS_EVT_STOP) {
        state->oom_assert_expected = false;
        __atomic_store_n(&state->oom_release, true, __ATOMIC_RELEASE);
        (void)vsf_teda_cancel_timer();
        state->main_active = false;
        vsf_eda_return();
    }
}

static void __vsf_ks_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);

    vsf_ks_state_t *state = &__vsf_ks_state;
    if (__vsf_ks_any_worker_active(state)) {
        __vsf_ks_cleanup(state);
    }
    memset(state, 0, sizeof(*state));
    state->tc = runner;
    state->case_idx = case_idx;

    vsf_eda_evthandler_t handler = NULL;
    switch (case_idx) {
    case 0u:
        handler = __vsf_ks_case0_main_handler;
        break;
    case 1u:
        handler = __vsf_ks_case1_main_handler;
        break;
    case 2u:
        handler = __vsf_ks_case2_main_handler;
        break;
    case 3u:
        handler = __vsf_ks_case3_main_handler;
        break;
    case 4u:
        handler = __vsf_ks_case4_main_handler;
        break;
    default:
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "case_idx < 5", "0..4", "invalid");
        vsf_test_finish(runner, VSF_TEST_RESULT_FAIL);
        return;
    }

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = handler,
        .priority = __VSF_KS_PRIO_HI,
    };
    if (vsf_teda_start(&state->main_teda, &cfg) != VSF_ERR_NONE) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_teda_start(main)", "VSF_ERR_NONE", "err");
        vsf_test_finish(runner, VSF_TEST_RESULT_FAIL);
        return;
    }
    state->main_active = true;
}

static void __vsf_ks_teardown(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    __vsf_ks_cleanup(&__vsf_ks_state);
}

#else

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef int __vsf_ks_unused_t;

/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#endif

/* EOF */
