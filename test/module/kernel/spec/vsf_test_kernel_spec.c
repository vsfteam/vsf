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
#include "./vsf_test_kernel_spec.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_KERNEL_SPEC_QUEUE_CAP     4u
#define VSF_KERNEL_SPEC_QUEUE_TOKENS  8u
#define VSF_KERNEL_SPEC_EVT_CMD       (VSF_EVT_USER + 1)
#define VSF_KERNEL_SPEC_EVT_STOP      (VSF_EVT_USER + 2)
#define VSF_KERNEL_SPEC_EVT_WAITER_GO (VSF_EVT_USER + 3)

#if (VSF_OS_CFG_ADD_EVTQ_TO_IDLE == ENABLED) && (VSF_OS_CFG_PRIORITY_NUM > 1)
#define __VSF_KERNEL_SPEC_EDA_PRIO vsf_prio_1
#else
#define __VSF_KERNEL_SPEC_EDA_PRIO vsf_prio_0
#endif

#if defined(VSF_KERNEL_SPEC_HOST_STUB) && (VSF_KERNEL_SPEC_HOST_STUB == 1)
extern void vsf_kernel_spec_host_pump(void);
extern void vsf_kernel_spec_host_advance_ms(uint32_t ms);
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE == ENABLED)
typedef enum vsf_kernel_spec_qcmd_t {
    VSF_KERNEL_QCMD_NONE = 0,
    VSF_KERNEL_QCMD_SEND = 1,
    VSF_KERNEL_QCMD_RECV = 2,
    VSF_KERNEL_QCMD_CANCEL = 3,
    VSF_KERNEL_QCMD_SEND_AND_STEAL = 4,
} vsf_kernel_spec_qcmd_t;

typedef struct vsf_kernel_spec_eda_queue_inst_t {
    vsf_eda_queue_t queue;
    void *storage[VSF_KERNEL_SPEC_QUEUE_CAP];
    void *expected_ring[VSF_KERNEL_SPEC_QUEUE_CAP];
    uint16_t head;
    uint16_t count;
    uint16_t exp_head;
    uint16_t exp_count;
    uint16_t capacity;
    vsf_eda_t driver_eda;
    vsf_teda_t waiter_eda;
    volatile uint8_t driver_running;
    volatile uint8_t waiter_running;
    volatile uint8_t cmd_done;
    volatile uint8_t waiter_done;
    volatile uint8_t waiter_pending;
    volatile uint8_t waiter_sends;
    volatile uint8_t reject_enq;
    volatile uint8_t reject_deq;
    uint8_t cmd_op;
    vsf_timeout_tick_t cmd_timeout;
    vsf_timeout_tick_t waiter_timeout;
    void *sent_node;
    void *recv_node;
    void *waiter_sent_node;
    void *waiter_recv_node;
    volatile vsf_err_t cmd_err;
    volatile vsf_sync_reason_t waiter_reason;
    volatile uint32_t waiter_cpl_cnt;
    volatile uint32_t retry_pending_cnt;
    uint32_t next_tok_idx;
    uint8_t tokens[VSF_KERNEL_SPEC_QUEUE_TOKENS];
    uint8_t inited;
} vsf_kernel_spec_eda_queue_inst_t;
#endif

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED) && \
    (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
typedef struct vsf_kernel_spec_cb_timer_inst_t {
    vsf_callback_timer_t timer;
    volatile uint32_t fire_cnt;
    volatile uint32_t rearm_remaining;
    uint32_t rearm_ms;
    uint8_t inited;
} vsf_kernel_spec_cb_timer_inst_t;
#endif

/*============================ PROTOTYPES ====================================*/

static void __vsf_kernel_spec_pump(vsf_test_ctx_t *runner);
static void __vsf_kernel_spec_advance_ms(vsf_test_ctx_t *runner, uint32_t ms);

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE == ENABLED)
static bool __vsf_kernel_spec_q_enqueue(vsf_eda_queue_t *instance, void *node);
static bool __vsf_kernel_spec_q_dequeue(vsf_eda_queue_t *instance, void **node);
static void __vsf_kernel_spec_driver_evthandler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_kernel_spec_waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt);
static vsf_err_t __vsf_kernel_spec_run_driver_cmd(vsf_test_ctx_t *runner, vsf_kernel_spec_eda_queue_inst_t *inst,
                                                  uint8_t cmd_op, void *node, vsf_timeout_tick_t timeout);
static vsf_err_t __vsf_kernel_eda_queue_exec(void *inst_ptr, vsf_spec_state_t *state,
                                             const vsf_spec_resolved_step_t *step, const char **skip_reason);
static bool __vsf_kernel_eda_queue_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms);
static void __vsf_kernel_eda_queue_sync_cnt(void *inst_ptr, vsf_spec_state_t *state);
static void __vsf_test_kernel_eda_queue_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                            const char *kv);
#endif

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED) && \
    (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
static void __vsf_kernel_spec_on_cb_timer(vsf_callback_timer_t *timer);
static vsf_err_t __vsf_kernel_cb_timer_exec(void *inst_ptr, vsf_spec_state_t *state,
                                            const vsf_spec_resolved_step_t *step, const char **skip_reason);
static bool __vsf_kernel_cb_timer_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms);
static void __vsf_kernel_cb_timer_sync_cnt(void *inst_ptr, vsf_spec_state_t *state);
static void __vsf_test_kernel_cb_timer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                           const char *kv);
#endif

/*============================ LOCAL VARIABLES ===============================*/

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE == ENABLED)
static vsf_kernel_spec_eda_queue_inst_t __vsf_kernel_spec_eda_queue_inst;

static const vsf_test_inst_t __vsf_kernel_spec_eda_queue_vt_inst = {
    .cap_tag = "kernel_eda_queue",
    .name = "eda_queue0",
    .handle = &__vsf_kernel_spec_eda_queue_inst,
};

static const vsf_spec_step_t __steps_eda_queue_send_recv_full_empty[] = {
    VSF_SPEC_STEP_INIT(2u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_RECV, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NOT_READY),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_SEND, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_SEND, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_EXPECT_CNT, 2u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_SEND, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NOT_READY),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_RECV, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_RECV, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_EXPECT_CNT, 0u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_RECV, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NOT_READY),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_eda_queue_wait_notify_and_retry[] = {
    VSF_SPEC_STEP_INIT(2u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_WAITER_RECV, 100u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_SEND_AND_STEAL, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_EXPECT_RETRY_CNT, 1u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_SEND, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_WAIT_DONE, 100u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_EXPECT_REASON, (uint32_t)VSF_SYNC_GET),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_EXPECT_CPL_CNT, 1u),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_eda_queue_cancel_and_timeout[] = {
    VSF_SPEC_STEP_INIT(1u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_WAITER_RECV, 200u),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_WAIT_DONE, 100u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_EXPECT_REASON, (uint32_t)VSF_SYNC_CANCEL),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_WAITER_RECV, 15u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_ADVANCE_MS, 30u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_WAIT_DONE, 100u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_QUEUE_OP_EXPECT_REASON, (uint32_t)VSF_SYNC_TIMEOUT),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_kernel_spec_eda_queue_cases[] = {
    { "eda_queue_send_recv_full_empty", __steps_eda_queue_send_recv_full_empty,
      (uint16_t)dimof(__steps_eda_queue_send_recv_full_empty) },
    { "eda_queue_wait_notify_and_retry", __steps_eda_queue_wait_notify_and_retry,
      (uint16_t)dimof(__steps_eda_queue_wait_notify_and_retry) },
    { "eda_queue_cancel_and_timeout", __steps_eda_queue_cancel_and_timeout,
      (uint16_t)dimof(__steps_eda_queue_cancel_and_timeout) },
};
#endif

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED) && \
    (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
static vsf_kernel_spec_cb_timer_inst_t __vsf_kernel_spec_cb_timer_inst;

static const vsf_test_inst_t __vsf_kernel_spec_cb_timer_vt_inst = {
    .cap_tag = "kernel_cb_timer",
    .name = "cb_timer0",
    .handle = &__vsf_kernel_spec_cb_timer_inst,
};

static const vsf_spec_step_t __steps_cb_timer_oneshot_and_readd[] = {
    VSF_SPEC_STEP_INIT(0u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADD_MS, 10u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADVANCE_MS, 25u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_WAIT_FIRE, 1u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADD_MS, 10u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADVANCE_MS, 25u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_WAIT_FIRE, 2u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_EXPECT_FIRE_CNT, 2u),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_cb_timer_cancel_before_expiry[] = {
    VSF_SPEC_STEP_INIT(0u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADD_MS, 25u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADVANCE_MS, 5u),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADVANCE_MS, 40u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_EXPECT_FIRE_CNT, 0u),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_cb_timer_rearm_chain[] = {
    VSF_SPEC_STEP_INIT(0u),
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, 0u, (uint16_t)VSF_KERNEL_TIMER_OP_SET_REARM | (2u << 8), 8u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADD_MS, 8u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_ADVANCE_MS, 45u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_WAIT_FIRE, 3u),
    VSF_SPEC_STEP_CUSTOM(VSF_KERNEL_TIMER_OP_EXPECT_FIRE_CNT, 3u),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_kernel_spec_cb_timer_cases[] = {
    { "cb_timer_oneshot_and_readd", __steps_cb_timer_oneshot_and_readd,
      (uint16_t)dimof(__steps_cb_timer_oneshot_and_readd) },
    { "cb_timer_cancel_before_expiry", __steps_cb_timer_cancel_before_expiry,
      (uint16_t)dimof(__steps_cb_timer_cancel_before_expiry) },
    { "cb_timer_rearm_chain", __steps_cb_timer_rearm_chain, (uint16_t)dimof(__steps_cb_timer_rearm_chain) },
};
#endif

/*============================ GLOBAL VARIABLES ==============================*/

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE == ENABLED)
const vsf_spec_ops_t vsf_test_kernel_eda_queue_ops = {
    .periph_name = "kernel_eda_queue",
    .exec_step = __vsf_kernel_eda_queue_exec,
    .cleanup = __vsf_kernel_eda_queue_cleanup,
    .sync_xfer_cnt = __vsf_kernel_eda_queue_sync_cnt,
};

const vsf_test_suite_t vsf_test_kernel_spec_eda_queue = {
    .name = "kernel_spec_eda_queue",
    .tags = "module,kernel,spec,eda_queue",
    .cap_req = "kernel_eda_queue",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_kernel_spec_eda_queue_cases),
    .run_fn = __vsf_test_kernel_eda_queue_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_spec_eda_queue);
#endif

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED) && \
    (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
const vsf_spec_ops_t vsf_test_kernel_cb_timer_ops = {
    .periph_name = "kernel_cb_timer",
    .exec_step = __vsf_kernel_cb_timer_exec,
    .cleanup = __vsf_kernel_cb_timer_cleanup,
    .sync_xfer_cnt = __vsf_kernel_cb_timer_sync_cnt,
};

const vsf_test_suite_t vsf_test_kernel_spec_cb_timer = {
    .name = "kernel_spec_cb_timer",
    .tags = "module,kernel,spec,cb_timer",
    .cap_req = "kernel_cb_timer",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_kernel_spec_cb_timer_cases),
    .run_fn = __vsf_test_kernel_cb_timer_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_spec_cb_timer);
#endif

/*============================ IMPLEMENTATION ================================*/

static void __vsf_kernel_spec_wdt_feed(vsf_test_ctx_t *runner)
{
    if ((runner != NULL) && (runner->engine != NULL) && (runner->engine->port != NULL) &&
        (runner->engine->port->wdt_feed != NULL)) {
        runner->engine->port->wdt_feed(runner->engine->port->target);
    }
}

static void __vsf_kernel_spec_pump(vsf_test_ctx_t *runner)
{
#if defined(VSF_KERNEL_SPEC_HOST_STUB) && (VSF_KERNEL_SPEC_HOST_STUB == 1)
    VSF_UNUSED_PARAM(runner);
    vsf_kernel_spec_host_pump();
#else
    vsf_test_delay_ms(1u);
    __vsf_kernel_spec_wdt_feed(runner);
#endif
}

static void __vsf_kernel_spec_advance_ms(vsf_test_ctx_t *runner, uint32_t ms)
{
#if defined(VSF_KERNEL_SPEC_HOST_STUB) && (VSF_KERNEL_SPEC_HOST_STUB == 1)
    VSF_UNUSED_PARAM(runner);
    vsf_kernel_spec_host_advance_ms(ms);
#else
    uint32_t rem = ms;
    while (rem > 0u) {
        uint32_t slice = (rem > 10u) ? 10u : rem;
        vsf_test_delay_ms(slice);
        __vsf_kernel_spec_wdt_feed(runner);
        rem -= slice;
    }
#endif
}

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE == ENABLED)
static bool __vsf_kernel_spec_q_enqueue(vsf_eda_queue_t *instance, void *node)
{
    vsf_kernel_spec_eda_queue_inst_t *inst = vsf_container_of(instance, vsf_kernel_spec_eda_queue_inst_t, queue);
    if (inst->reject_enq != 0u) {
        return false;
    }
    if (inst->count >= VSF_KERNEL_SPEC_QUEUE_CAP) {
        return false;
    }
    uint16_t tail = (uint16_t)((inst->head + inst->count) % VSF_KERNEL_SPEC_QUEUE_CAP);
    inst->storage[tail] = node;
    inst->count++;
    return true;
}

static bool __vsf_kernel_spec_q_dequeue(vsf_eda_queue_t *instance, void **node)
{
    vsf_kernel_spec_eda_queue_inst_t *inst = vsf_container_of(instance, vsf_kernel_spec_eda_queue_inst_t, queue);
    if (inst->reject_deq != 0u) {
        return false;
    }
    if (inst->count == 0u) {
        return false;
    }
    *node = inst->storage[inst->head];
    inst->head = (uint16_t)((inst->head + 1u) % VSF_KERNEL_SPEC_QUEUE_CAP);
    inst->count--;
    return true;
}

static void __vsf_kernel_spec_driver_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_kernel_spec_eda_queue_inst_t *inst = vsf_container_of(eda, vsf_kernel_spec_eda_queue_inst_t, driver_eda);
    if (evt == VSF_EVT_INIT) {
        inst->driver_running = 1u;
        return;
    }
    if (evt == VSF_KERNEL_SPEC_EVT_STOP) {
        inst->driver_running = 0u;
        vsf_eda_return();
        return;
    }
    if (evt != VSF_KERNEL_SPEC_EVT_CMD) {
        return;
    }
    switch (inst->cmd_op) {
    case VSF_KERNEL_QCMD_SEND:
        inst->cmd_err = vsf_eda_queue_send(&inst->queue, inst->sent_node, inst->cmd_timeout);
        break;
    case VSF_KERNEL_QCMD_RECV:
        inst->cmd_err = vsf_eda_queue_recv(&inst->queue, &inst->recv_node, inst->cmd_timeout);
        break;
    case VSF_KERNEL_QCMD_CANCEL:
        vsf_eda_queue_cancel(&inst->queue);
        inst->cmd_err = VSF_ERR_NONE;
        break;
    case VSF_KERNEL_QCMD_SEND_AND_STEAL:
        inst->cmd_err = vsf_eda_queue_send(&inst->queue, inst->sent_node, inst->cmd_timeout);
        if (inst->cmd_err == VSF_ERR_NONE) {
            void *stolen = NULL;
            inst->cmd_err = vsf_eda_queue_recv(&inst->queue, &stolen, 0);
            inst->recv_node = stolen;
        }
        break;
    default:
        inst->cmd_err = VSF_ERR_INVALID_PARAMETER;
        break;
    }
    inst->cmd_done = 1u;
}

static void __vsf_kernel_spec_waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_kernel_spec_eda_queue_inst_t *inst = vsf_container_of((vsf_teda_t *)eda, vsf_kernel_spec_eda_queue_inst_t,
                                                              waiter_eda);
    if (evt == VSF_EVT_INIT) {
        inst->waiter_running = 1u;
        return;
    }
    if (evt == VSF_KERNEL_SPEC_EVT_STOP) {
        inst->waiter_running = 0u;
        vsf_eda_return();
        return;
    }
    if (evt == VSF_KERNEL_SPEC_EVT_WAITER_GO) {
        inst->waiter_done = 0u;
        inst->waiter_pending = 1u;
        vsf_err_t err = inst->waiter_sends
                            ? vsf_eda_queue_send(&inst->queue, inst->waiter_sent_node, inst->waiter_timeout)
                            : vsf_eda_queue_recv(&inst->queue, &inst->waiter_recv_node, inst->waiter_timeout);
        if (err == VSF_ERR_NONE) {
            inst->waiter_reason = VSF_SYNC_GET;
            inst->waiter_cpl_cnt++;
            inst->waiter_pending = 0u;
            inst->waiter_done = 1u;
        }
        return;
    }
    if ((evt == VSF_EVT_SYNC) || (evt == VSF_EVT_SYNC_CANCEL) || (evt == VSF_EVT_TIMER)) {
        vsf_sync_reason_t reason = inst->waiter_sends
                                       ? vsf_eda_queue_send_get_reason(&inst->queue, evt, inst->waiter_sent_node)
                                       : vsf_eda_queue_recv_get_reason(&inst->queue, evt, &inst->waiter_recv_node);
        if (reason == VSF_SYNC_PENDING) {
            inst->retry_pending_cnt++;
            if (inst->waiter_sends == 0u) {
                vsf_err_t retry_err = vsf_eda_queue_recv(&inst->queue, &inst->waiter_recv_node, inst->waiter_timeout);
                if (retry_err == VSF_ERR_NONE) {
                    inst->waiter_reason = VSF_SYNC_GET;
                    inst->waiter_cpl_cnt++;
                    inst->waiter_pending = 0u;
                    inst->waiter_done = 1u;
                }
            }
            return;
        }
        inst->waiter_reason = reason;
        inst->waiter_cpl_cnt++;
        inst->waiter_pending = 0u;
        inst->waiter_done = 1u;
    }
}

static vsf_err_t __vsf_kernel_spec_run_driver_cmd(vsf_test_ctx_t *runner, vsf_kernel_spec_eda_queue_inst_t *inst,
                                                  uint8_t cmd_op, void *node, vsf_timeout_tick_t timeout)
{
    inst->cmd_op = cmd_op;
    inst->sent_node = node;
    inst->recv_node = NULL;
    inst->cmd_timeout = timeout;
    inst->cmd_done = 0u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_eda_post_evt(&inst->driver_eda, VSF_KERNEL_SPEC_EVT_CMD));
    for (uint32_t i = 0u; (i < 200u) && (inst->cmd_done == 0u); i++) {
        __vsf_kernel_spec_pump(runner);
    }
    VSF_TEST_ASSERT(inst->cmd_done != 0u);
    return inst->cmd_err;
}

static void __vsf_kernel_eda_queue_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)
{
    vsf_kernel_spec_eda_queue_inst_t *inst = (vsf_kernel_spec_eda_queue_inst_t *)inst_ptr;
    if ((inst == NULL) || (state == NULL)) {
        return;
    }
    state->actual_tx_cnt = (uint32_t)vsf_eda_queue_get_cnt(&inst->queue);
}

static vsf_err_t __vsf_kernel_eda_queue_exec(void *inst_ptr, vsf_spec_state_t *state,
                                             const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    vsf_kernel_spec_eda_queue_inst_t *inst = (vsf_kernel_spec_eda_queue_inst_t *)inst_ptr;
    VSF_TEST_ASSERT(inst != NULL);

    switch (step->op) {
    case VSF_SPEC_OP_INIT: {
        memset(inst, 0, sizeof(*inst));
        for (uint32_t i = 0u; i < VSF_KERNEL_SPEC_QUEUE_TOKENS; i++) {
            inst->tokens[i] = (uint8_t)(0x30u + i);
        }
        uint16_t cap = (step->arg1 > 0u) ? (uint16_t)step->arg1 : 2u;
        if (cap > VSF_KERNEL_SPEC_QUEUE_CAP) {
            cap = VSF_KERNEL_SPEC_QUEUE_CAP;
        }
        inst->capacity = cap;
        inst->queue.op.enqueue = __vsf_kernel_spec_q_enqueue;
        inst->queue.op.dequeue = __vsf_kernel_spec_q_dequeue;
        VSF_TEST_ASSERT_ERR_NONE(vsf_eda_queue_init(&inst->queue, cap));

        vsf_eda_cfg_t drv_cfg = {
            .fn.evthandler = __vsf_kernel_spec_driver_evthandler,
            .priority = __VSF_KERNEL_SPEC_EDA_PRIO,
        };
        vsf_eda_cfg_t wtr_cfg = {
            .fn.evthandler = __vsf_kernel_spec_waiter_evthandler,
            .priority = __VSF_KERNEL_SPEC_EDA_PRIO,
        };
        VSF_TEST_ASSERT_ERR_NONE(vsf_eda_start(&inst->driver_eda, &drv_cfg));
        VSF_TEST_ASSERT_ERR_NONE(vsf_teda_start(&inst->waiter_eda, &wtr_cfg));
        for (uint32_t i = 0u; (i < 200u) && ((inst->driver_running == 0u) || (inst->waiter_running == 0u)); i++) {
            __vsf_kernel_spec_pump(state->runner);
        }
        VSF_TEST_ASSERT((inst->driver_running != 0u) && (inst->waiter_running != 0u));
        inst->inited = 1u;
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_FINI:
        __vsf_kernel_eda_queue_cleanup(inst_ptr, state, 100u);
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CANCEL:
        return __vsf_kernel_spec_run_driver_cmd(state->runner, inst, (uint8_t)VSF_KERNEL_QCMD_CANCEL, NULL, 0);
    case VSF_SPEC_OP_CUSTOM:
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_SEND) {
            void *tok = &inst->tokens[inst->next_tok_idx % VSF_KERNEL_SPEC_QUEUE_TOKENS];
            inst->next_tok_idx++;
            vsf_err_t err = __vsf_kernel_spec_run_driver_cmd(state->runner, inst, (uint8_t)VSF_KERNEL_QCMD_SEND, tok,
                                                             (vsf_timeout_tick_t)step->arg1);
            if (err == VSF_ERR_NONE) {
                uint16_t pos = (uint16_t)((inst->exp_head + inst->exp_count) % VSF_KERNEL_SPEC_QUEUE_CAP);
                inst->expected_ring[pos] = tok;
                inst->exp_count++;
            } else if ((int32_t)err == 1) {
                /* Kernel enum VSF_ERR_NOT_READY is 1, while vsf_spec_runner uses -10. */
                err = VSF_ERR_NOT_READY;
            }
            return err;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_SEND_AND_STEAL) {
            void *tok = &inst->tokens[inst->next_tok_idx % VSF_KERNEL_SPEC_QUEUE_TOKENS];
            inst->next_tok_idx++;
            vsf_err_t err = __vsf_kernel_spec_run_driver_cmd(state->runner, inst,
                                                             (uint8_t)VSF_KERNEL_QCMD_SEND_AND_STEAL, tok, 0);
            if (err == VSF_ERR_NONE) {
                VSF_TEST_ASSERT(inst->recv_node == tok);
            } else if ((int32_t)err == 1) {
                err = VSF_ERR_NOT_READY;
            }
            return err;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_RECV) {
            vsf_err_t err = __vsf_kernel_spec_run_driver_cmd(state->runner, inst, (uint8_t)VSF_KERNEL_QCMD_RECV, NULL,
                                                             (vsf_timeout_tick_t)step->arg1);
            if (err == VSF_ERR_NONE) {
                VSF_TEST_ASSERT(inst->exp_count > 0u);
                VSF_TEST_ASSERT(inst->recv_node == inst->expected_ring[inst->exp_head]);
                inst->exp_head = (uint16_t)((inst->exp_head + 1u) % VSF_KERNEL_SPEC_QUEUE_CAP);
                inst->exp_count--;
            } else if ((int32_t)err == 1) {
                err = VSF_ERR_NOT_READY;
            }
            return err;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_WAITER_SEND) {
            void *tok = &inst->tokens[inst->next_tok_idx % VSF_KERNEL_SPEC_QUEUE_TOKENS];
            inst->next_tok_idx++;
            inst->waiter_sends = 1u;
            inst->waiter_sent_node = tok;
            inst->waiter_timeout = (step->arg1 > 0u) ? vsf_systimer_ms_to_tick(step->arg1) : -1;
            inst->waiter_done = 0u;
            VSF_TEST_ASSERT_ERR_NONE(
                vsf_eda_post_evt(&inst->waiter_eda.use_as__vsf_eda_t, VSF_KERNEL_SPEC_EVT_WAITER_GO));
            for (uint32_t i = 0u; (i < 50u) && (inst->waiter_pending == 0u) && (inst->waiter_done == 0u); i++) {
                __vsf_kernel_spec_pump(state->runner);
            }
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_WAITER_RECV) {
            inst->waiter_sends = 0u;
            inst->waiter_recv_node = NULL;
            inst->waiter_timeout = (step->arg1 > 0u) ? vsf_systimer_ms_to_tick(step->arg1) : -1;
            inst->waiter_done = 0u;
            VSF_TEST_ASSERT_ERR_NONE(
                vsf_eda_post_evt(&inst->waiter_eda.use_as__vsf_eda_t, VSF_KERNEL_SPEC_EVT_WAITER_GO));
            for (uint32_t i = 0u; (i < 50u) && (inst->waiter_pending == 0u) && (inst->waiter_done == 0u); i++) {
                __vsf_kernel_spec_pump(state->runner);
            }
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_SET_REJECT_DEQ) {
            inst->reject_deq = (uint8_t)(step->arg1 != 0u);
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_SET_REJECT_ENQ) {
            inst->reject_enq = (uint8_t)(step->arg1 != 0u);
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_WAIT_DONE) {
            uint32_t budget = (step->arg1 > 0u) ? step->arg1 : 200u;
            for (uint32_t i = 0u; (i < budget) && (inst->waiter_done == 0u); i++) {
                __vsf_kernel_spec_pump(state->runner);
            }
            VSF_TEST_ASSERT(inst->waiter_done != 0u);
            if ((inst->waiter_sends == 0u) && (inst->waiter_reason == VSF_SYNC_GET)) {
                VSF_TEST_ASSERT(inst->exp_count > 0u);
                VSF_TEST_ASSERT(inst->waiter_recv_node == inst->expected_ring[inst->exp_head]);
                inst->exp_head = (uint16_t)((inst->exp_head + 1u) % VSF_KERNEL_SPEC_QUEUE_CAP);
                inst->exp_count--;
            }
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_ADVANCE_MS) {
            __vsf_kernel_spec_advance_ms(state->runner, step->arg1);
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_EXPECT_CNT) {
            uint32_t cnt = (uint32_t)vsf_eda_queue_get_cnt(&inst->queue);
            VSF_TEST_ASSERT_EQ((int32_t)cnt, (int32_t)step->arg1);
            VSF_TEST_ASSERT_EQ((int32_t)cnt, (int32_t)inst->count);
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_EXPECT_REASON) {
            VSF_TEST_ASSERT_EQ((int32_t)inst->waiter_reason, (int32_t)step->arg1);
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_EXPECT_CPL_CNT) {
            VSF_TEST_ASSERT_EQ((int32_t)inst->waiter_cpl_cnt, (int32_t)step->arg1);
            return VSF_ERR_NONE;
        }
        if (step->arg0 == (uint32_t)VSF_KERNEL_QUEUE_OP_EXPECT_RETRY_CNT) {
            VSF_TEST_ASSERT_EQ((int32_t)inst->retry_pending_cnt, (int32_t)step->arg1);
            return VSF_ERR_NONE;
        }
        return VSF_ERR_INVALID_PARAMETER;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

static bool __vsf_kernel_eda_queue_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms)
{
    VSF_UNUSED_PARAM(timeout_ms);
    vsf_kernel_spec_eda_queue_inst_t *inst = (vsf_kernel_spec_eda_queue_inst_t *)inst_ptr;
    if ((inst != NULL) && (inst->inited != 0u)) {
        inst->reject_enq = 0u;
        inst->reject_deq = 0u;
        if (inst->driver_running != 0u) {
            __vsf_kernel_spec_run_driver_cmd((state != NULL) ? state->runner : NULL, inst,
                                             (uint8_t)VSF_KERNEL_QCMD_CANCEL, NULL, 0);
        }
        if (inst->waiter_running != 0u) {
            vsf_eda_post_evt(&inst->waiter_eda.use_as__vsf_eda_t, VSF_KERNEL_SPEC_EVT_STOP);
        }
        if (inst->driver_running != 0u) {
            vsf_eda_post_evt(&inst->driver_eda, VSF_KERNEL_SPEC_EVT_STOP);
        }
        for (uint32_t i = 0u; (i < 200u) && ((inst->driver_running != 0u) || (inst->waiter_running != 0u)); i++) {
            __vsf_kernel_spec_pump((state != NULL) ? state->runner : NULL);
        }
        inst->inited = 0u;
    }
    if (state != NULL) {
        state->inited = 0u;
    }
    return (inst == NULL) || ((inst->driver_running == 0u) && (inst->waiter_running == 0u));
}

static void __vsf_test_kernel_eda_queue_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                            const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *inst = ((vt_inst != NULL) && (vt_inst->handle != NULL)) ? vt_inst->handle
                                                                  : vsf_spec_find_inst(runner, "kernel_eda_queue", 0u);
    if (inst == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_kernel_spec_eda_queue_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_kernel_eda_queue_ops, inst,
                      &__vsf_kernel_spec_eda_queue_cases[case_idx]);
}
#endif

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED) && \
    (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
static void __vsf_kernel_spec_on_cb_timer(vsf_callback_timer_t *timer)
{
    vsf_kernel_spec_cb_timer_inst_t *inst = vsf_container_of(timer, vsf_kernel_spec_cb_timer_inst_t, timer);
    inst->fire_cnt++;
    if (inst->rearm_remaining > 0u) {
        inst->rearm_remaining--;
        vsf_callback_timer_add_ms(&inst->timer, inst->rearm_ms);
    }
}

static void __vsf_kernel_cb_timer_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)
{
    vsf_kernel_spec_cb_timer_inst_t *inst = (vsf_kernel_spec_cb_timer_inst_t *)inst_ptr;
    if ((inst == NULL) || (state == NULL)) {
        return;
    }
    state->cb_cnt = inst->fire_cnt;
}

static vsf_err_t __vsf_kernel_cb_timer_exec(void *inst_ptr, vsf_spec_state_t *state,
                                            const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    vsf_kernel_spec_cb_timer_inst_t *inst = (vsf_kernel_spec_cb_timer_inst_t *)inst_ptr;
    VSF_TEST_ASSERT(inst != NULL);

    switch (step->op) {
    case VSF_SPEC_OP_INIT:
        memset(inst, 0, sizeof(*inst));
        inst->timer.on_timer = __vsf_kernel_spec_on_cb_timer;
        vsf_callback_timer_init(&inst->timer);
        inst->inited = 1u;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_FINI:
        __vsf_kernel_cb_timer_cleanup(inst_ptr, state, 50u);
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CANCEL:
        inst->rearm_remaining = 0u;
        return vsf_callback_timer_remove(&inst->timer);
    case VSF_SPEC_OP_CUSTOM: {
        uint32_t sub = step->arg0 & 0xFFu;
        if (sub == (uint32_t)VSF_KERNEL_TIMER_OP_ADD_MS) {
            uint32_t ms = (step->arg1 > 0u) ? step->arg1 : 10u;
            return vsf_callback_timer_add_ms(&inst->timer, ms);
        }
        if (sub == (uint32_t)VSF_KERNEL_TIMER_OP_ADD_ISR_MS) {
#if VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR == ENABLED
            uint32_t ms = (step->arg1 > 0u) ? step->arg1 : 10u;
            return vsf_callback_timer_add_isr(&inst->timer, vsf_systimer_ms_to_tick(ms));
#else
            return VSF_ERR_NOT_SUPPORT;
#endif
        }
        if (sub == (uint32_t)VSF_KERNEL_TIMER_OP_REMOVE_ISR) {
#if VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR == ENABLED
            inst->rearm_remaining = 0u;
            return vsf_callback_timer_remove_isr(&inst->timer);
#else
            return VSF_ERR_NOT_SUPPORT;
#endif
        }
        if (sub == (uint32_t)VSF_KERNEL_TIMER_OP_SET_REARM) {
            inst->rearm_remaining = (step->arg0 >> 8u) & 0xFFu;
            inst->rearm_ms = (step->arg1 > 0u) ? step->arg1 : 10u;
            return VSF_ERR_NONE;
        }
        if (sub == (uint32_t)VSF_KERNEL_TIMER_OP_ADVANCE_MS) {
            __vsf_kernel_spec_advance_ms(state->runner, step->arg1);
            state->cb_cnt = inst->fire_cnt;
            return VSF_ERR_NONE;
        }
        if (sub == (uint32_t)VSF_KERNEL_TIMER_OP_WAIT_FIRE) {
            uint32_t target = (step->arg1 > 0u) ? step->arg1 : 1u;
            for (uint32_t i = 0u; (i < 500u) && (inst->fire_cnt < target); i++) {
                __vsf_kernel_spec_advance_ms(state->runner, 1u);
            }
            state->cb_cnt = inst->fire_cnt;
            VSF_TEST_ASSERT(inst->fire_cnt >= target);
            return VSF_ERR_NONE;
        }
        if (sub == (uint32_t)VSF_KERNEL_TIMER_OP_EXPECT_FIRE_CNT) {
            state->cb_cnt = inst->fire_cnt;
            VSF_TEST_ASSERT_EQ((int32_t)inst->fire_cnt, (int32_t)step->arg1);
            return VSF_ERR_NONE;
        }
        return VSF_ERR_INVALID_PARAMETER;
    }
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

static bool __vsf_kernel_cb_timer_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms)
{
    VSF_UNUSED_PARAM(timeout_ms);
    vsf_kernel_spec_cb_timer_inst_t *inst = (vsf_kernel_spec_cb_timer_inst_t *)inst_ptr;
    if ((inst != NULL) && (inst->inited != 0u)) {
        inst->rearm_remaining = 0u;
        vsf_callback_timer_remove(&inst->timer);
        __vsf_kernel_spec_pump((state != NULL) ? state->runner : NULL);
        inst->inited = 0u;
    }
    if (state != NULL) {
        state->inited = 0u;
    }
    return true;
}

static void __vsf_test_kernel_cb_timer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                           const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *inst = ((vt_inst != NULL) && (vt_inst->handle != NULL)) ? vt_inst->handle
                                                                  : vsf_spec_find_inst(runner, "kernel_cb_timer", 0u);
    if (inst == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_kernel_spec_cb_timer_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_kernel_cb_timer_ops, inst,
                      &__vsf_kernel_spec_cb_timer_cases[case_idx]);
}
#endif

void vsf_test_kernel_spec_register(vsf_test_t *engine)
{
    if (engine == NULL) {
        return;
    }
    vsf_spec_runner_t *spec_runner = (vsf_spec_runner_t *)engine->user_data;
#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE == ENABLED)
    vsf_test_register_inst(engine, &__vsf_kernel_spec_eda_queue_vt_inst);
    if (spec_runner != NULL) {
        vsf_spec_register_ops(spec_runner, &vsf_test_kernel_eda_queue_ops);
    }
#endif
#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED) && \
    (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
    vsf_test_register_inst(engine, &__vsf_kernel_spec_cb_timer_vt_inst);
    if (spec_runner != NULL) {
        vsf_spec_register_ops(spec_runner, &vsf_test_kernel_cb_timer_ops);
    }
#endif
}
