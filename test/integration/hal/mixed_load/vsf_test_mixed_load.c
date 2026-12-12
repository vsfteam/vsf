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

#include "vsf_test_mixed_load_common.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_mixed_load_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv);
static void __vsf_test_mixed_load_teardown(vsf_test_ctx_t *runner, const void *inst);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

vsf_test_mixed_load_state_t __vsf_test_mixed_load_state;

const vsf_test_suite_t vsf_test_hal_mixed_load_suite = {
    .name = "hal_mixed_load",
    .tags = "integration,hal,mixed_load",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_EDA,
    .case_count = 1u,
    .timeout_ms = VSF_TEST_MIXED_LOAD_SUITE_TMO_MS,
    .run_fn = __vsf_test_mixed_load_run,
    .teardown = __vsf_test_mixed_load_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_mixed_load_suite);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_mixed_load_send_ping(vsf_test_mixed_load_state_t *state)
{
    if (state->ping_in_flight || !state->bg_active || state->bg_stopped) {
        return;
    }

    state->tx_seq++;
    uint32_t seq = state->tx_seq;

#if __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE
    state->msg_node.seq = seq;
    if (vsf_eda_msg_queue_send(&state->req_queue, &state->msg_node, 0) != VSF_ERR_NONE) {
        state->seq_err++;
        return;
    }
#endif

    if (vsf_eda_post_evt_msg(&state->bg_eda, VSF_TEST_MIXED_LOAD_EVT_PING, (void *)(uintptr_t)seq) != VSF_ERR_NONE) {
#if __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE
        vsf_test_mixed_load_msg_t *dropped = NULL;
        (void)vsf_eda_msg_queue_recv(&state->req_queue, &dropped, 0);
#endif
        state->seq_err++;
        return;
    }
    state->ping_in_flight = true;
}

static bool __vsf_test_mixed_load_workers_stopped(const vsf_test_mixed_load_state_t *state)
{
    if (state->periph_active && !state->periph_stopped) {
        return false;
    }
    if (state->flash_active && !state->flash_stopped) {
        return false;
    }
    if (state->bg_active && !state->bg_stopped) {
        return false;
    }
    return true;
}

static void __vsf_test_mixed_load_finalize(vsf_test_mixed_load_state_t *state)
{
    if (state->finished) {
        return;
    }
    state->finished = true;

    __vsf_test_mixed_load_flush_slots(state);
    state->heap_after = __vsf_test_mixed_load_heap_free_bytes();

    if (state->periph_active && !state->periph_stopped) {
        state->periph_err++;
    }
    if (state->flash_active && !state->flash_stopped) {
        state->flash_err++;
    }
    if (state->bg_active && !state->bg_stopped) {
        state->bg_err++;
    }

    __vsf_test_mixed_load_periph_teardown(state);
    __vsf_test_mixed_load_flash_teardown(state);

    int64_t heap_delta = (int64_t)state->heap_after - (int64_t)state->heap_before;
    uint32_t total_seq_err = state->seq_err + state->bg_err;
    uint32_t min_expected_ticks = state->dur_ms / (VSF_TEST_MIXED_LOAD_PERIOD_MS * 2u);
    if (min_expected_ticks == 0u) {
        min_expected_ticks = 1u;
    }

    vsf_test_metric("dur_ms", "%lu", (unsigned long)state->actual_dur_ms);
    vsf_test_metric("ticks", "%lu", (unsigned long)state->ticks);
    vsf_test_metric("max_jitter_us", "%lu", (unsigned long)state->max_jitter_us);
    vsf_test_metric("periph_xfers", "%lu", (unsigned long)state->periph_xfers);
    vsf_test_metric("periph_err", "%lu", (unsigned long)state->periph_err);
    vsf_test_metric("flash_reads", "%lu", (unsigned long)state->flash_reads);
    vsf_test_metric("flash_err", "%lu", (unsigned long)state->flash_err);
    vsf_test_metric("heap_delta", "%lld", (long long)heap_delta);
    vsf_test_metric("seq_ok", "%lu", (unsigned long)state->seq_ok);
    vsf_test_metric("seq_err", "%lu", (unsigned long)total_seq_err);
    vsf_test_metric("stack_hwm", "%lu", (unsigned long)state->min_stack_hwm);

    bool ok = true;
    if ((state->ticks < min_expected_ticks) || (state->stall_count > 0u)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "timer_ticks_and_stall", "ticks>=min,stall==0",
                             "bad");
    }
    if ((state->periph_kind != VSF_TEST_MIXED_LOAD_PERIPH_NONE) && (state->periph_xfers == 0u)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "periph_xfers > 0", ">0", "0");
    }
    if (state->periph_err > 0u) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "periph_err == 0", "0", "nonzero");
    }
    if ((state->flash_region != NULL) && (state->flash_inst != NULL) && (state->flash_reads == 0u)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "flash_reads > 0", ">0", "0");
    }
    if (state->flash_err > 0u) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "flash_err == 0", "0", "nonzero");
    }
#if VSF_USE_HEAP == ENABLED
    if ((state->alloc_cycles == 0u) || (state->heap_corrupt > 0u) || (state->heap_alloc_fail > 0u)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "heap_churn_integrity", "corrupt==0,alloc_fail==0",
                             "bad");
    }
#if __VSF_TEST_MIXED_LOAD_HAS_HEAP_STATS
    if (heap_delta != 0) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "heap_delta == 0", "0", "leaked");
    }
#endif
#endif
    if ((state->seq_ok == 0u) || (total_seq_err > 0u)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "eda_seq_err == 0", "seq_ok>0,seq_err==0", "bad");
    }
#if __VSF_TEST_MIXED_LOAD_HAS_FREERTOS
    if (!state->has_stack_hwm || (state->min_stack_hwm <= VSF_TEST_MIXED_LOAD_STACK_MIN_B)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "stack_hwm > 512", ">512", "low");
    }
#endif

    vsf_test_finish(state->runner, ok ? VSF_TEST_RESULT_PASS : VSF_TEST_RESULT_FAIL);
    vsf_eda_return();
}

static void __vsf_test_mixed_load_bg_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_mixed_load_state_t *state = &__vsf_test_mixed_load_state;

    if (evt == VSF_EVT_INIT) {
        __vsf_test_mixed_load_sample_stack(state);
        return;
    }

    if (evt == VSF_TEST_MIXED_LOAD_EVT_PING) {
        __vsf_test_mixed_load_sample_stack(state);
        uint32_t seq = (uint32_t)(uintptr_t)vsf_eda_get_cur_msg();
        if (seq != state->expected_bg_seq) {
            state->bg_err++;
        }
        state->expected_bg_seq = seq + 1u;

        __vsf_test_mixed_load_heap_step(state);

#if __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE
        vsf_test_mixed_load_msg_t *node = NULL;
        if ((vsf_eda_msg_queue_recv(&state->req_queue, &node, 0) != VSF_ERR_NONE) || (node != &state->msg_node) ||
            (node->seq != seq)) {
            state->bg_err++;
        } else if (vsf_eda_msg_queue_send(&state->rsp_queue, node, 0) != VSF_ERR_NONE) {
            state->bg_err++;
        }
#endif

        if (vsf_eda_post_evt_msg(&state->timer_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_PONG,
                                 (void *)(uintptr_t)seq) != VSF_ERR_NONE) {
            state->bg_err++;
        }
    } else if (evt == VSF_TEST_MIXED_LOAD_EVT_STOP) {
        state->bg_stopped = true;
        (void)vsf_eda_post_evt(&state->timer_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_WKR_DONE);
        vsf_eda_return();
    }
}

static void __vsf_test_mixed_load_timer_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_mixed_load_state_t *state = &__vsf_test_mixed_load_state;

    if (evt == VSF_EVT_INIT) {
        __vsf_test_mixed_load_sample_stack(state);

#if __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE
        (void)vsf_eda_msg_queue_init(&state->req_queue, 4u);
        (void)vsf_eda_msg_queue_init(&state->rsp_queue, 4u);
#endif

        (void)__vsf_test_mixed_load_periph_setup(state);
        (void)__vsf_test_mixed_load_flash_setup(state);

#if VSF_USE_HEAP == ENABLED
        void *warmup = vsf_heap_malloc(64u);
        if (warmup != NULL) {
            memset(warmup, 0xA5, 64u);
            vsf_heap_free(warmup);
        }
#endif
        state->heap_before = __vsf_test_mixed_load_heap_free_bytes();

        vsf_eda_cfg_t bg_cfg = {
            .fn.evthandler = __vsf_test_mixed_load_bg_handler,
            .priority = __VSF_TEST_MIXED_LOAD_BG_PRIO,
        };
        if (vsf_eda_start(&state->bg_eda, &bg_cfg) != VSF_ERR_NONE) {
            __vsf_test_mixed_load_flash_teardown(state);
            __vsf_test_mixed_load_periph_teardown(state);
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_eda_start_bg", "VSF_ERR_NONE", "err");
            vsf_test_finish(state->runner, VSF_TEST_RESULT_FAIL);
            vsf_eda_return();
            return;
        }
        state->bg_active = true;

        if (state->periph_inited) {
            vsf_eda_cfg_t periph_cfg = {
                .fn.evthandler = __vsf_test_mixed_load_periph_handler,
                .priority = __VSF_TEST_MIXED_LOAD_PERIPH_PRIO,
            };
            if (vsf_teda_start(&state->periph_teda, &periph_cfg) != VSF_ERR_NONE) {
                state->periph_err++;
                __vsf_test_mixed_load_periph_teardown(state);
            } else {
                state->periph_active = true;
            }
        }

        if (state->flash_inited) {
            vsf_eda_cfg_t flash_cfg = {
                .fn.evthandler = __vsf_test_mixed_load_flash_handler,
                .priority = __VSF_TEST_MIXED_LOAD_BG_PRIO,
            };
            if (vsf_teda_start(&state->flash_teda, &flash_cfg) != VSF_ERR_NONE) {
                state->flash_err++;
                __vsf_test_mixed_load_flash_teardown(state);
            } else {
                state->flash_active = true;
            }
        }

        state->load_start_us = __vsf_test_mixed_load_now_us();
        state->last_tick_us = state->load_start_us;
        (void)vsf_teda_set_timer_ex(&state->timer_teda, vsf_systimer_ms_to_tick(VSF_TEST_MIXED_LOAD_PERIOD_MS));
        return;
    }

    if (evt == VSF_TEST_MIXED_LOAD_EVT_PONG) {
        __vsf_test_mixed_load_sample_stack(state);
        uint32_t seq = (uint32_t)(uintptr_t)vsf_eda_get_cur_msg();
        bool pong_ok = (seq == state->expected_pong_seq);
        state->expected_pong_seq = seq + 1u;

#if __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE
        vsf_test_mixed_load_msg_t *node = NULL;
        if ((vsf_eda_msg_queue_recv(&state->rsp_queue, &node, 0) != VSF_ERR_NONE) || (node != &state->msg_node) ||
            (node->seq != seq)) {
            pong_ok = false;
        }
#endif

        if (pong_ok) {
            state->seq_ok++;
        } else {
            state->seq_err++;
        }
        state->ping_in_flight = false;

        if (state->stopping && !state->settling && __vsf_test_mixed_load_workers_stopped(state)) {
            state->settling = true;
            (void)__vsf_teda_cancel_timer(&state->timer_teda);
            (void)vsf_teda_set_timer_ex(&state->timer_teda, vsf_systimer_ms_to_tick(5u));
        }
        return;
    }

    if (evt == VSF_TEST_MIXED_LOAD_EVT_WKR_DONE) {
        if (state->stopping && !state->settling && !state->ping_in_flight &&
            __vsf_test_mixed_load_workers_stopped(state)) {
            state->settling = true;
            (void)__vsf_teda_cancel_timer(&state->timer_teda);
            (void)vsf_teda_set_timer_ex(&state->timer_teda, vsf_systimer_ms_to_tick(5u));
        }
        return;
    }

    if (evt == VSF_EVT_TIMER) {
        if (state->stopping) {
            if (!state->settling && state->ping_in_flight) {
                state->seq_err++;
                state->ping_in_flight = false;
            }
            __vsf_test_mixed_load_finalize(state);
            return;
        }

        uint64_t now_us = __vsf_test_mixed_load_now_us();
        uint32_t dt_us = (now_us >= state->last_tick_us) ? (uint32_t)(now_us - state->last_tick_us) : 0u;
        state->last_tick_us = now_us;

        uint32_t target_us = VSF_TEST_MIXED_LOAD_PERIOD_MS * 1000u;
        uint32_t jitter_us = (dt_us >= target_us) ? (dt_us - target_us) : (target_us - dt_us);
        if (jitter_us > state->max_jitter_us) {
            state->max_jitter_us = jitter_us;
        }
        if (dt_us > VSF_TEST_MIXED_LOAD_MAX_STALL_US) {
            state->stall_count++;
        }
        state->ticks++;

        __vsf_test_mixed_load_sample_stack(state);
        __vsf_test_mixed_load_send_ping(state);

        uint64_t elapsed_us = (now_us >= state->load_start_us) ? (now_us - state->load_start_us) : 0ULL;
        if (elapsed_us >= ((uint64_t)state->dur_ms * 1000ULL)) {
            state->stopping = true;
            state->actual_dur_ms = (uint32_t)(elapsed_us / 1000ULL);
            if (state->periph_active && !state->periph_stopped) {
                (void)vsf_eda_post_evt(&state->periph_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_STOP);
            }
            if (state->flash_active && !state->flash_stopped) {
                (void)vsf_eda_post_evt(&state->flash_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_STOP);
            }
            if (state->bg_active && !state->bg_stopped) {
                (void)vsf_eda_post_evt(&state->bg_eda, VSF_TEST_MIXED_LOAD_EVT_STOP);
            }
            if (!state->ping_in_flight && __vsf_test_mixed_load_workers_stopped(state)) {
                __vsf_test_mixed_load_finalize(state);
            } else {
                (void)vsf_teda_set_timer_ex(&state->timer_teda,
                                            vsf_systimer_ms_to_tick(VSF_TEST_MIXED_LOAD_STOP_GUARD_MS));
            }
            return;
        }

        (void)vsf_teda_set_timer_ex(&state->timer_teda, vsf_systimer_ms_to_tick(VSF_TEST_MIXED_LOAD_PERIOD_MS));
    }
}

static void __vsf_test_mixed_load_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    long dur_param = vsf_test_param_get_int("dur_ms", (long)VSF_TEST_MIXED_LOAD_DEFAULT_DUR_MS);
    if ((dur_param < (long)VSF_TEST_MIXED_LOAD_MIN_DUR_MS) || (dur_param > (long)VSF_TEST_MIXED_LOAD_MAX_DUR_MS)) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "dur_ms in [50..290000]", "[50..290000]",
                             "out_of_range");
        vsf_test_finish(runner, VSF_TEST_RESULT_FAIL);
        return;
    }

    vsf_test_mixed_load_state_t *state = &__vsf_test_mixed_load_state;
    memset(state, 0, sizeof(*state));
    state->runner = runner;
    state->dur_ms = (uint32_t)dur_param;
    state->expected_bg_seq = 1u;
    state->expected_pong_seq = 1u;

    __vsf_test_mixed_load_sample_stack(state);

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = __vsf_test_mixed_load_timer_handler,
        .priority = __VSF_TEST_MIXED_LOAD_TIMER_PRIO,
    };
    if (vsf_teda_start(&state->timer_teda, &cfg) != VSF_ERR_NONE) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_teda_start", "VSF_ERR_NONE", "err");
        vsf_test_finish(runner, VSF_TEST_RESULT_FAIL);
    }
}

static void __vsf_test_mixed_load_teardown(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);

    vsf_test_mixed_load_state_t *state = &__vsf_test_mixed_load_state;
    if (state->periph_active && !state->periph_stopped) {
        (void)vsf_eda_post_evt(&state->periph_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_STOP);
    }
    if (state->flash_active && !state->flash_stopped) {
        (void)vsf_eda_post_evt(&state->flash_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_STOP);
    }
    if (state->bg_active && !state->bg_stopped) {
        (void)vsf_eda_post_evt(&state->bg_eda, VSF_TEST_MIXED_LOAD_EVT_STOP);
    }
    __vsf_test_mixed_load_flush_slots(state);
}

#else

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef int __vsf_test_mixed_load_unused_t;

/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#endif /* (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == \
          ENABLED) */
