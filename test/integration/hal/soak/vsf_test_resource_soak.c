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

#if defined(__has_include)
#if __has_include("FreeRTOS.h")
#include "FreeRTOS.h"
#include "task.h"
#elif __has_include("freertos/FreeRTOS.h")
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif
#elif defined(__FREERTOS__)
#include "FreeRTOS.h"
#include "task.h"
#endif

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED)

#include <string.h>

/*============================ MACROS ========================================*/

#if defined(VSF_ARCH_RTOS_MODEL_CONCURRENT) || defined(configUSE_PREEMPTION) || defined(tskKERNEL_VERSION_NUMBER)
#define __VSF_TEST_SOAK_HAS_FREERTOS 1
#else
#define __VSF_TEST_SOAK_HAS_FREERTOS 0
#endif

#if (VSF_USE_HEAP == ENABLED) && (VSF_HEAP_CFG_STATISTICS == ENABLED) && \
    ((VSF_USE_ARCH_HEAP != ENABLED) || (VSF_ARCH_HEAP_HAS_STATISTICS == ENABLED))
#define __VSF_TEST_SOAK_HAS_HEAP_STATS 1
#else
#define __VSF_TEST_SOAK_HAS_HEAP_STATS 0
#endif

#if VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE == ENABLED
#define __VSF_TEST_SOAK_HAS_MSG_QUEUE 1
#else
#define __VSF_TEST_SOAK_HAS_MSG_QUEUE 0
#endif

#if VSF_OS_CFG_PRIORITY_NUM >= 2
#define __VSF_TEST_SOAK_PEER_PRIO vsf_prio_1
#else
#define __VSF_TEST_SOAK_PEER_PRIO vsf_prio_0
#endif

#define VSF_TEST_RESOURCE_SOAK_DEFAULT_DUR_MS 3000u
#define VSF_TEST_RESOURCE_SOAK_MIN_DUR_MS     50u
#define VSF_TEST_RESOURCE_SOAK_MAX_DUR_MS     290000u
#define VSF_TEST_RESOURCE_SOAK_SUITE_TMO_MS   300000u
#define VSF_TEST_RESOURCE_SOAK_PERIOD_MS      5u
#define VSF_TEST_RESOURCE_SOAK_MAX_STALL_US   100000u
#define VSF_TEST_RESOURCE_SOAK_HEAP_SLOTS     8u
#define VSF_TEST_RESOURCE_SOAK_CHURN_PER_TICK 2u
#define VSF_TEST_RESOURCE_SOAK_STACK_MIN_B    512u
#define VSF_TEST_RESOURCE_SOAK_GUARD_MS       200u

#define VSF_TEST_RESOURCE_SOAK_EVT_PING       (VSF_EVT_USER + 1)
#define VSF_TEST_RESOURCE_SOAK_EVT_PONG       (VSF_EVT_USER + 2)
#define VSF_TEST_RESOURCE_SOAK_EVT_STOP       (VSF_EVT_USER + 3)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_resource_soak_slot_t {
    uint8_t *ptr;
    uint16_t size;
    uint8_t seed;
} vsf_test_resource_soak_slot_t;

#if __VSF_TEST_SOAK_HAS_MSG_QUEUE
typedef struct vsf_test_resource_soak_msg_t {
    implement(vsf_slist_node_t) uint32_t seq;
} vsf_test_resource_soak_msg_t;
#endif

typedef struct vsf_test_resource_soak_state_t {
    vsf_teda_t main_teda;
    vsf_eda_t peer_eda;
    vsf_test_ctx_t *runner;

#if __VSF_TEST_SOAK_HAS_MSG_QUEUE
    vsf_msg_queue_t req_queue;
    vsf_msg_queue_t rsp_queue;
    vsf_test_resource_soak_msg_t msg_node;
#endif

    vsf_test_resource_soak_slot_t slots[VSF_TEST_RESOURCE_SOAK_HEAP_SLOTS];

    uint32_t dur_ms;
    uint32_t actual_dur_ms;
    uint64_t soak_start_us;
    uint64_t last_tick_us;
    uint32_t ticks;
    uint32_t max_jitter_us;
    uint32_t stall_count;

    uint32_t alloc_cycles;
    uint32_t heap_corrupt;
    uint32_t heap_alloc_fail;
    uint32_t heap_before;
    uint32_t heap_mid;
    uint32_t heap_after;

    uint32_t tx_seq;
    uint32_t expected_peer_seq;
    uint32_t expected_pong_seq;
    uint32_t seq_ok;
    uint32_t seq_err;
    uint32_t peer_err;

    uint32_t min_stack_hwm;
    bool has_stack_hwm;
    bool mid_checked;
    bool ping_in_flight;
    bool peer_started;
    volatile bool peer_stopped;
    bool stopping;
    bool finished;
} vsf_test_resource_soak_state_t;

/*============================ PROTOTYPES ====================================*/

static uint64_t __vsf_test_resource_soak_now_us(void);
static uint32_t __vsf_test_resource_soak_heap_free_bytes(void);
static void __vsf_test_resource_soak_sample_stack(vsf_test_resource_soak_state_t *state);
static void __vsf_test_resource_soak_fill_slot(uint8_t *buf, uint16_t size, uint8_t seed);
static bool __vsf_test_resource_soak_verify_slot(const uint8_t *buf, uint16_t size, uint8_t seed);
static void __vsf_test_resource_soak_flush_slots(vsf_test_resource_soak_state_t *state);
static void __vsf_test_resource_soak_heap_step(vsf_test_resource_soak_state_t *state);
static void __vsf_test_resource_soak_send_ping(vsf_test_resource_soak_state_t *state);
static void __vsf_test_resource_soak_finalize(vsf_test_resource_soak_state_t *state);
static void __vsf_test_resource_soak_peer_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_resource_soak_main_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_resource_soak_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv);
static void __vsf_test_resource_soak_teardown(vsf_test_ctx_t *runner, const void *inst);

/*============================ LOCAL VARIABLES ===============================*/

static const uint16_t __vsf_test_resource_soak_sizes[] = {
    32u, 48u, 64u, 96u, 128u, 192u, 256u, 384u, 512u, 768u, 1024u,
};

static vsf_test_resource_soak_state_t __vsf_test_resource_soak_state;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_resource_soak_suite = {
    .name = "resource_soak",
    .tags = "integration,hal,soak,resource",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_EDA,
    .case_count = 1u,
    .timeout_ms = VSF_TEST_RESOURCE_SOAK_SUITE_TMO_MS,
    .run_fn = __vsf_test_resource_soak_run,
    .teardown = __vsf_test_resource_soak_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_resource_soak_suite);

/*============================ IMPLEMENTATION ================================*/

static uint64_t __vsf_test_resource_soak_now_us(void)
{
    if (vsf_test_has_uptime()) {
        return vsf_test_uptime_us();
    }
    return (uint64_t)vsf_systimer_get_us();
}

static uint32_t __vsf_test_resource_soak_heap_free_bytes(void)
{
#if __VSF_TEST_SOAK_HAS_HEAP_STATS
    vsf_heap_statistics_t stats;
    memset(&stats, 0, sizeof(stats));
    vsf_heap_statistics(&stats);
    return (stats.all_size >= stats.used_size) ? (stats.all_size - stats.used_size) : 0u;
#else
    return 0u;
#endif
}

static void __vsf_test_resource_soak_sample_stack(vsf_test_resource_soak_state_t *state)
{
#if __VSF_TEST_SOAK_HAS_FREERTOS
    UBaseType_t hwm = uxTaskGetStackHighWaterMark(NULL);
    uint32_t hwm_bytes = (uint32_t)hwm * (uint32_t)sizeof(StackType_t);
    if (!state->has_stack_hwm || (hwm_bytes < state->min_stack_hwm)) {
        state->min_stack_hwm = hwm_bytes;
        state->has_stack_hwm = true;
    }
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static void __vsf_test_resource_soak_fill_slot(uint8_t *buf, uint16_t size, uint8_t seed)
{
    for (uint16_t i = 0u; i < size; i++) {
        buf[i] = (uint8_t)((uint32_t)seed + ((uint32_t)i * 13u));
    }
}

static bool __vsf_test_resource_soak_verify_slot(const uint8_t *buf, uint16_t size, uint8_t seed)
{
    for (uint16_t i = 0u; i < size; i++) {
        uint8_t expected = (uint8_t)((uint32_t)seed + ((uint32_t)i * 13u));
        if (buf[i] != expected) {
            return false;
        }
    }
    return true;
}

static void __vsf_test_resource_soak_flush_slots(vsf_test_resource_soak_state_t *state)
{
#if VSF_USE_HEAP == ENABLED
    for (uint32_t i = 0u; i < VSF_TEST_RESOURCE_SOAK_HEAP_SLOTS; i++) {
        vsf_test_resource_soak_slot_t *slot = &state->slots[i];
        if (slot->ptr != NULL) {
            if (!__vsf_test_resource_soak_verify_slot(slot->ptr, slot->size, slot->seed)) {
                state->heap_corrupt++;
            }
            vsf_heap_free(slot->ptr);
            slot->ptr = NULL;
            slot->size = 0u;
            slot->seed = 0u;
        }
    }
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static void __vsf_test_resource_soak_heap_step(vsf_test_resource_soak_state_t *state)
{
#if VSF_USE_HEAP == ENABLED
    for (uint32_t n = 0u; n < VSF_TEST_RESOURCE_SOAK_CHURN_PER_TICK; n++) {
        uint32_t idx = state->alloc_cycles % VSF_TEST_RESOURCE_SOAK_HEAP_SLOTS;
        vsf_test_resource_soak_slot_t *slot = &state->slots[idx];

        if (slot->ptr != NULL) {
            if (!__vsf_test_resource_soak_verify_slot(slot->ptr, slot->size, slot->seed)) {
                state->heap_corrupt++;
            }
            vsf_heap_free(slot->ptr);
            slot->ptr = NULL;
            slot->size = 0u;
            slot->seed = 0u;
        }

        uint16_t size = __vsf_test_resource_soak_sizes[state->alloc_cycles % dimof(__vsf_test_resource_soak_sizes)];
        uint8_t *buf = (uint8_t *)vsf_heap_malloc(size);
        if (buf == NULL) {
            state->heap_alloc_fail++;
        } else {
            uint8_t seed = (uint8_t)((state->alloc_cycles * 37u + 0x5Au) & 0xFFu);
            __vsf_test_resource_soak_fill_slot(buf, size, seed);
            slot->ptr = buf;
            slot->size = size;
            slot->seed = seed;
        }
        state->alloc_cycles++;
    }
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static void __vsf_test_resource_soak_send_ping(vsf_test_resource_soak_state_t *state)
{
    if (state->ping_in_flight) {
        return;
    }

    state->tx_seq++;
    uint32_t seq = state->tx_seq;

#if __VSF_TEST_SOAK_HAS_MSG_QUEUE
    state->msg_node.seq = seq;
    if (vsf_eda_msg_queue_send(&state->req_queue, &state->msg_node, 0) != VSF_ERR_NONE) {
        state->seq_err++;
        return;
    }
#endif

    if (vsf_eda_post_evt_msg(&state->peer_eda, VSF_TEST_RESOURCE_SOAK_EVT_PING, (void *)(uintptr_t)seq) !=
        VSF_ERR_NONE) {
#if __VSF_TEST_SOAK_HAS_MSG_QUEUE
        vsf_test_resource_soak_msg_t *dropped = NULL;
        (void)vsf_eda_msg_queue_recv(&state->req_queue, &dropped, 0);
#endif
        state->seq_err++;
        return;
    }
    state->ping_in_flight = true;
}

static void __vsf_test_resource_soak_finalize(vsf_test_resource_soak_state_t *state)
{
    if (state->finished) {
        return;
    }
    state->finished = true;

    if (state->peer_started && !state->peer_stopped) {
        (void)vsf_eda_post_evt(&state->peer_eda, VSF_TEST_RESOURCE_SOAK_EVT_STOP);
    }

    __vsf_test_resource_soak_flush_slots(state);
    state->heap_after = __vsf_test_resource_soak_heap_free_bytes();

    int64_t heap_delta = (int64_t)state->heap_after - (int64_t)state->heap_before;
    uint32_t total_seq_err = state->seq_err + state->peer_err;
    uint32_t min_expected_ticks = state->dur_ms / (VSF_TEST_RESOURCE_SOAK_PERIOD_MS * 2u);
    if (min_expected_ticks == 0u) {
        min_expected_ticks = 1u;
    }

    vsf_test_metric("dur_ms", "%lu", (unsigned long)state->actual_dur_ms);
    vsf_test_metric("ticks", "%lu", (unsigned long)state->ticks);
    vsf_test_metric("max_jitter_us", "%lu", (unsigned long)state->max_jitter_us);
    vsf_test_metric("alloc_cycles", "%lu", (unsigned long)state->alloc_cycles);
    vsf_test_metric("heap_before", "%lu", (unsigned long)state->heap_before);
    vsf_test_metric("heap_mid", "%lu", (unsigned long)state->heap_mid);
    vsf_test_metric("heap_after", "%lu", (unsigned long)state->heap_after);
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
#if VSF_USE_HEAP == ENABLED
    if ((state->alloc_cycles == 0u) || (state->heap_corrupt > 0u) || (state->heap_alloc_fail > 0u)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "heap_churn_integrity", "corrupt==0,alloc_fail==0",
                             "bad");
    }
#if __VSF_TEST_SOAK_HAS_HEAP_STATS
    if (state->heap_after < state->heap_before) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "heap_after >= heap_before", "no_leak", "leaked");
    }
#endif
#endif
    if ((state->seq_ok == 0u) || (total_seq_err > 0u)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "eda_seq_err == 0", "seq_ok>0,seq_err==0", "bad");
    }
#if __VSF_TEST_SOAK_HAS_FREERTOS
    if (!state->has_stack_hwm || (state->min_stack_hwm <= VSF_TEST_RESOURCE_SOAK_STACK_MIN_B)) {
        ok = false;
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "stack_hwm > 512", ">512", "low");
    }
#endif

    vsf_test_finish(state->runner, ok ? VSF_TEST_RESULT_PASS : VSF_TEST_RESULT_FAIL);
    vsf_eda_return();
}

static void __vsf_test_resource_soak_peer_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_resource_soak_state_t *state = &__vsf_test_resource_soak_state;

    if (evt == VSF_EVT_INIT) {
        __vsf_test_resource_soak_sample_stack(state);
        return;
    }

    if (evt == VSF_TEST_RESOURCE_SOAK_EVT_PING) {
        __vsf_test_resource_soak_sample_stack(state);
        uint32_t seq = (uint32_t)(uintptr_t)vsf_eda_get_cur_msg();
        if (seq != state->expected_peer_seq) {
            state->peer_err++;
        }
        state->expected_peer_seq = seq + 1u;

#if __VSF_TEST_SOAK_HAS_MSG_QUEUE
        vsf_test_resource_soak_msg_t *node = NULL;
        if ((vsf_eda_msg_queue_recv(&state->req_queue, &node, 0) != VSF_ERR_NONE) || (node != &state->msg_node) ||
            (node->seq != seq)) {
            state->peer_err++;
        } else if (vsf_eda_msg_queue_send(&state->rsp_queue, node, 0) != VSF_ERR_NONE) {
            state->peer_err++;
        }
#endif

        if (vsf_eda_post_evt_msg(&state->main_teda.use_as__vsf_eda_t, VSF_TEST_RESOURCE_SOAK_EVT_PONG,
                                 (void *)(uintptr_t)seq) != VSF_ERR_NONE) {
            state->peer_err++;
        }
    } else if (evt == VSF_TEST_RESOURCE_SOAK_EVT_STOP) {
        state->peer_stopped = true;
        vsf_eda_return();
    }
}

static void __vsf_test_resource_soak_main_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_resource_soak_state_t *state = &__vsf_test_resource_soak_state;

    if (evt == VSF_EVT_INIT) {
        __vsf_test_resource_soak_sample_stack(state);

#if __VSF_TEST_SOAK_HAS_MSG_QUEUE
        (void)vsf_eda_msg_queue_init(&state->req_queue, 4u);
        (void)vsf_eda_msg_queue_init(&state->rsp_queue, 4u);
#endif

        vsf_eda_cfg_t peer_cfg = {
            .fn.evthandler = __vsf_test_resource_soak_peer_handler,
            .priority = __VSF_TEST_SOAK_PEER_PRIO,
        };
        if (vsf_eda_start(&state->peer_eda, &peer_cfg) != VSF_ERR_NONE) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_eda_start_peer", "VSF_ERR_NONE", "err");
            vsf_test_finish(state->runner, VSF_TEST_RESULT_FAIL);
            vsf_eda_return();
            return;
        }
        state->peer_started = true;

#if VSF_USE_HEAP == ENABLED
        void *warmup = vsf_heap_malloc(64u);
        if (warmup != NULL) {
            memset(warmup, 0xA5, 64u);
            vsf_heap_free(warmup);
        }
#endif
        state->heap_before = __vsf_test_resource_soak_heap_free_bytes();
        state->heap_mid = state->heap_before;

        state->soak_start_us = __vsf_test_resource_soak_now_us();
        state->last_tick_us = state->soak_start_us;
        (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(VSF_TEST_RESOURCE_SOAK_PERIOD_MS));
        return;
    }

    if (evt == VSF_TEST_RESOURCE_SOAK_EVT_PONG) {
        __vsf_test_resource_soak_sample_stack(state);
        uint32_t seq = (uint32_t)(uintptr_t)vsf_eda_get_cur_msg();
        bool pong_ok = (seq == state->expected_pong_seq);
        state->expected_pong_seq = seq + 1u;

#if __VSF_TEST_SOAK_HAS_MSG_QUEUE
        vsf_test_resource_soak_msg_t *node = NULL;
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

        if (state->stopping) {
            (void)vsf_teda_cancel_timer();
            __vsf_test_resource_soak_finalize(state);
        }
        return;
    }

    if (evt == VSF_EVT_TIMER) {
        if (state->stopping) {
            state->seq_err++;
            state->ping_in_flight = false;
            __vsf_test_resource_soak_finalize(state);
            return;
        }

        uint64_t now_us = __vsf_test_resource_soak_now_us();
        uint32_t dt_us = (now_us >= state->last_tick_us) ? (uint32_t)(now_us - state->last_tick_us) : 0u;
        state->last_tick_us = now_us;

        uint32_t target_us = VSF_TEST_RESOURCE_SOAK_PERIOD_MS * 1000u;
        uint32_t jitter_us = (dt_us >= target_us) ? (dt_us - target_us) : (target_us - dt_us);
        if (jitter_us > state->max_jitter_us) {
            state->max_jitter_us = jitter_us;
        }
        if (dt_us > VSF_TEST_RESOURCE_SOAK_MAX_STALL_US) {
            state->stall_count++;
        }
        state->ticks++;

        __vsf_test_resource_soak_heap_step(state);
        __vsf_test_resource_soak_send_ping(state);

        uint64_t elapsed_us = (now_us >= state->soak_start_us) ? (now_us - state->soak_start_us) : 0ULL;
        if (!state->mid_checked && (elapsed_us >= ((uint64_t)state->dur_ms * 500ULL))) {
            __vsf_test_resource_soak_flush_slots(state);
            state->heap_mid = __vsf_test_resource_soak_heap_free_bytes();
            state->mid_checked = true;
            vsf_test_step("mid_soak", "ticks=%lu heap_mid=%lu seq_ok=%lu", (unsigned long)state->ticks,
                          (unsigned long)state->heap_mid, (unsigned long)state->seq_ok);
        }

        if (elapsed_us >= ((uint64_t)state->dur_ms * 1000ULL)) {
            state->stopping = true;
            state->actual_dur_ms = (uint32_t)(elapsed_us / 1000ULL);
            if (!state->ping_in_flight) {
                __vsf_test_resource_soak_finalize(state);
            } else {
                (void)vsf_teda_set_timer_ex(&state->main_teda,
                                            vsf_systimer_ms_to_tick(VSF_TEST_RESOURCE_SOAK_GUARD_MS));
            }
            return;
        }

        (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(VSF_TEST_RESOURCE_SOAK_PERIOD_MS));
    }
}

static void __vsf_test_resource_soak_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    long dur_param = vsf_test_param_get_int("dur_ms", (long)VSF_TEST_RESOURCE_SOAK_DEFAULT_DUR_MS);
    if ((dur_param < (long)VSF_TEST_RESOURCE_SOAK_MIN_DUR_MS) ||
        (dur_param > (long)VSF_TEST_RESOURCE_SOAK_MAX_DUR_MS)) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "dur_ms in [50..290000]", "[50..290000]",
                             "out_of_range");
        vsf_test_finish(runner, VSF_TEST_RESULT_FAIL);
        return;
    }

    vsf_test_resource_soak_state_t *state = &__vsf_test_resource_soak_state;
    memset(state, 0, sizeof(*state));
    state->runner = runner;
    state->dur_ms = (uint32_t)dur_param;
    state->expected_peer_seq = 1u;
    state->expected_pong_seq = 1u;

    __vsf_test_resource_soak_sample_stack(state);

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = __vsf_test_resource_soak_main_handler,
        .priority = vsf_prio_0,
    };
    if (vsf_teda_start(&state->main_teda, &cfg) != VSF_ERR_NONE) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_teda_start", "VSF_ERR_NONE", "err");
        vsf_test_finish(runner, VSF_TEST_RESULT_FAIL);
    }
}

static void __vsf_test_resource_soak_teardown(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);

    vsf_test_resource_soak_state_t *state = &__vsf_test_resource_soak_state;
    if (state->peer_started && !state->peer_stopped) {
        (void)vsf_eda_post_evt(&state->peer_eda, VSF_TEST_RESOURCE_SOAK_EVT_STOP);
    }
    __vsf_test_resource_soak_flush_slots(state);
}

#else

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef int __vsf_test_resource_soak_unused_t;

/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#endif /* (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == \
          ENABLED) */

/* EOF */
