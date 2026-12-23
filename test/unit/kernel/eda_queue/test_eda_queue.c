#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

extern void vsf_kernel_unit_boot(void);
extern void vsf_kernel_unit_pump(void);
extern void vsf_kernel_unit_tick_set(vsf_systimer_tick_t tick);
extern void vsf_kernel_unit_tick_advance(vsf_systimer_tick_t delta);
extern vsf_evtq_t *vsf_kernel_unit_get_evtq(uint32_t prio);

#define Q_CAP 2u

static vsf_eda_queue_t __queue;
static void *__ring[Q_CAP];
static uint8_t __head;
static uint8_t __tail;
static uint8_t __used;
static bool __force_op_fail;

static uint32_t __items[5] = { 1u, 2u, 3u, 4u, 5u };

static bool __q_enqueue(vsf_eda_queue_t *q, void *node)
{
    (void)q;
    if (__force_op_fail || (__used >= Q_CAP)) {
        return false;
    }
    __ring[__tail] = node;
    __tail = (uint8_t)((__tail + 1u) % Q_CAP);
    __used++;
    return true;
}

static bool __q_dequeue(vsf_eda_queue_t *q, void **node)
{
    (void)q;
    if (__force_op_fail || (__used == 0u)) {
        return false;
    }
    *node = __ring[__head];
    __head = (uint8_t)((__head + 1u) % Q_CAP);
    __used--;
    return true;
}

static void __reset_queue(void)
{
    memset(&__queue, 0, sizeof(__queue));
    memset(__ring, 0, sizeof(__ring));
    __head = 0u;
    __tail = 0u;
    __used = 0u;
    __force_op_fail = false;
    __queue.op.enqueue = __q_enqueue;
    __queue.op.dequeue = __q_dequeue;
    vsf_eda_queue_init(&__queue, Q_CAP);
}

typedef struct tx_ctx_t {
    vsf_eda_t eda;
    void *item;
    uint32_t got_cnt;
    vsf_err_t init_err;
} tx_ctx_t;

static void __tx_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    tx_ctx_t *ctx = (tx_ctx_t *)eda;
    if (evt == VSF_EVT_INIT) {
        ctx->init_err = vsf_eda_queue_send(&__queue, ctx->item, -1);
    } else if (evt == VSF_EVT_SYNC) {
        vsf_sync_reason_t r = vsf_eda_queue_send_get_reason(&__queue, evt, ctx->item);
        if (r == VSF_SYNC_GET) {
            ctx->got_cnt++;
        }
    }
}

static vsf_teda_t __cross_waiter;
static vsf_sync_reason_t __cross_reason;
static bool __cross_reason_seen;

static void __cross_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_TIMER) {
        void *out = NULL;
        __cross_reason = vsf_eda_queue_recv_get_reason(&__queue, evt, &out);
        __cross_reason_seen = true;
    }
}

static void __case_blocking_tx_wakeup(vsf_test_ctx_t *runner)
{
    /* Blocking TX wakeup (and multi-TX sched-lock balance when full again) */
    vsf_kernel_unit_boot();
    __reset_queue();

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_send(&__queue, &__items[0], 0));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_send(&__queue, &__items[1], 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 2u);

    tx_ctx_t tx1 = {
        .eda = { .fn.evthandler = __tx_handler, .priority = 0 },
        .item = &__items[2],
        .init_err = VSF_ERR_NONE,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_init(&tx1.eda, 0));
    vsf_kernel_unit_pump();
    VSF_TEST_ASSERT_ERR_CTX(runner, tx1.init_err, VSF_ERR_NOT_READY);
    VSF_TEST_ASSERT_EQ_CTX(runner, tx1.got_cnt, 0u);

#if VSF_KERNEL_CFG_QUEUE_MULTI_TX_EN == ENABLED
    tx_ctx_t tx2 = {
        .eda = { .fn.evthandler = __tx_handler, .priority = 0 },
        .item = &__items[3],
        .init_err = VSF_ERR_NONE,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_init(&tx2.eda, 0));
    vsf_kernel_unit_pump();
    VSF_TEST_ASSERT_ERR_CTX(runner, tx2.init_err, VSF_ERR_NOT_READY);
#endif

    void *out = NULL;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_recv(&__queue, &out, 0));
    VSF_TEST_ASSERT_CTX(runner, out == &__items[0]);
    /* Pump wakes tx1; under MULTI_TX_EN tx1 fills queue back to max=2 and must unlock sched */
    vsf_kernel_unit_pump();
    VSF_TEST_ASSERT_EQ_CTX(runner, tx1.got_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 2u);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_recv(&__queue, &out, 0));
    VSF_TEST_ASSERT_CTX(runner, out == &__items[1]);
    vsf_kernel_unit_pump();

#if VSF_KERNEL_CFG_QUEUE_MULTI_TX_EN == ENABLED
    VSF_TEST_ASSERT_EQ_CTX(runner, tx2.got_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 2u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_recv(&__queue, &out, 0));
    VSF_TEST_ASSERT_CTX(runner, out == &__items[2]);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_recv(&__queue, &out, 0));
    VSF_TEST_ASSERT_CTX(runner, out == &__items[3]);
#else
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_recv(&__queue, &out, 0));
    VSF_TEST_ASSERT_CTX(runner, out == &__items[2]);
#endif
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 0u);
}

static void __case_op_fail_leaves_cnt(vsf_test_ctx_t *runner)
{
    /* op.enqueue / op.dequeue failure must leave queue count unchanged */
    vsf_kernel_unit_boot();
    __reset_queue();

    __force_op_fail = true;
    VSF_TEST_ASSERT_ERR_CTX(runner, vsf_eda_queue_send(&__queue, &__items[0], 0), VSF_ERR_NOT_READY);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 0u);

    __force_op_fail = false;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_send(&__queue, &__items[0], 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 1u);

    __force_op_fail = true;
    void *out = NULL;
    VSF_TEST_ASSERT_ERR_CTX(runner, vsf_eda_queue_recv(&__queue, &out, 0), VSF_ERR_NOT_READY);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 1u);

    __force_op_fail = false;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_recv(&__queue, &out, 0));
    VSF_TEST_ASSERT_CTX(runner, out == &__items[0]);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 0u);
}

static void __case_isr_rollback(vsf_test_ctx_t *runner)
{
    /* ISR send/recv rollback on post failure or backend op failure, plus normal ISR roundtrip */
    vsf_kernel_unit_boot();
    __reset_queue();

    __force_op_fail = true;
    VSF_TEST_ASSERT_ERR_CTX(runner, vsf_eda_queue_send_isr(&__queue, &__items[0]), VSF_ERR_NOT_READY);
    vsf_kernel_unit_pump();
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 0u);
    __force_op_fail = false;

    /* Queue one valid send_isr so kernel task is ready, then mark kernel task limited
     * so the next vsf_eda_post_evt_msg fails cleanly with VSF_ERR_FAIL */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_send_isr(&__queue, &__items[1]));
    vsf_evtq_t *kern_q = vsf_kernel_unit_get_evtq(VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY);
    vsf_eda_t *kern_eda = NULL;
    vsf_dlist_queue_peek(vsf_eda_t, rdy_node, &kern_q->rdy_list, kern_eda);
    VSF_TEST_ASSERT_CTX(runner, kern_eda != NULL);
    kern_eda->flag.state.is_limitted = true;

    VSF_TEST_ASSERT_ERR_CTX(runner, vsf_eda_queue_send_isr(&__queue, &__items[2]), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __used, 1u);

    kern_eda->flag.state.is_limitted = false;
    vsf_kernel_unit_pump();
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 1u);

    /* Now verify recv_isr rollback on post_evt_msg failure */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_send_isr(&__queue, &__items[3]));
    vsf_dlist_queue_peek(vsf_eda_t, rdy_node, &kern_q->rdy_list, kern_eda);
    VSF_TEST_ASSERT_CTX(runner, kern_eda != NULL);
    kern_eda->flag.state.is_limitted = true;

    void *out = NULL;
    VSF_TEST_ASSERT_ERR_CTX(runner, vsf_eda_queue_recv_isr(&__queue, &out), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __used, 2u);

    kern_eda->flag.state.is_limitted = false;
    vsf_kernel_unit_pump();

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_recv_isr(&__queue, &out));
    VSF_TEST_ASSERT_CTX(runner, out == &__items[1]);
    vsf_kernel_unit_pump();
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_queue_recv_isr(&__queue, &out));
    VSF_TEST_ASSERT_CTX(runner, out == &__items[3]);
    vsf_kernel_unit_pump();
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_eda_queue_get_cnt(&__queue), 0u);
}

static void __case_cross_eda_sync_timer(vsf_test_ctx_t *runner)
{
    /* Cross-EDA sync timer on idle target EDA (!eda->is_ready) */
    vsf_kernel_unit_boot();
    __reset_queue();
    vsf_kernel_unit_tick_set(500u);
    __cross_reason_seen = false;
    __cross_reason = VSF_SYNC_FAIL;

    memset(&__cross_waiter, 0, sizeof(__cross_waiter));
    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = 0;
    cfg.fn.evthandler = __cross_waiter_handler;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_teda_start(&__cross_waiter, &cfg));
    vsf_kernel_unit_pump();
    VSF_TEST_ASSERT_CTX(runner, !__cross_waiter.use_as__vsf_eda_t.is_ready);

    void *out = NULL;
    VSF_TEST_ASSERT_ERR_CTX(
        runner,
        vsf_eda_queue_recv_ex(&__queue, &out, 50, &__cross_waiter.use_as__vsf_eda_t),
        VSF_ERR_NOT_READY
    );
    vsf_kernel_unit_tick_advance(60u);
    VSF_TEST_ASSERT_CTX(runner, __cross_reason_seen);
    VSF_TEST_ASSERT_EQ_CTX(runner, (int)__cross_reason, (int)VSF_SYNC_TIMEOUT);
}

static void __vsf_test_eda_queue_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __case_blocking_tx_wakeup(runner);
    } else if (case_idx == 1u) {
        __case_op_fail_leaves_cnt(runner);
    } else if (case_idx == 2u) {
        __case_isr_rollback(runner);
    } else if (case_idx == 3u) {
        __case_cross_eda_sync_timer(runner);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_eda_queue_unit = {
    .name       = "kernel_eda_queue_unit",
    .tags       = "unit,kernel,queue",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 4u,
    .run_fn     = __vsf_test_eda_queue_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_eda_queue_unit);
