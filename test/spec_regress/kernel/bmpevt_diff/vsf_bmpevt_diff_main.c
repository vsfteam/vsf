#define __VSF_EDA_CLASS_IMPLEMENT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg_ptr);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr);
extern void vsf_systimer_on_tick(void);
extern void diff_tick_set(uint64_t tick);
extern uint64_t diff_tick_get(void);

#define DIFF_QUEUE_NUM 2
#define DIFF_Q_WAITER 0
#define DIFF_Q_KERNEL 1

static vsf_evtq_t diff_evtqs[DIFF_QUEUE_NUM];
#if !defined(__VSF_OS_CFG_EVTQ_ARRAY)
static vsf_evt_node_t diff_node_pool[64];
static vsf_evt_node_t *diff_node_free;
#endif
static bool diff_swi_pending[DIFF_QUEUE_NUM];

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    if ((priority >= 0) && (priority < DIFF_QUEUE_NUM)) {
        return &diff_evtqs[priority];
    }
    return NULL;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *this_ptr)
{
    return (vsf_prio_t)(this_ptr - diff_evtqs);
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *this_ptr, vsf_prio_t priority)
{
    (void)this_ptr;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *this_ptr)
{
    int idx = (int)(this_ptr - diff_evtqs);
    if ((idx >= 0) && (idx < DIFF_QUEUE_NUM)) {
        diff_swi_pending[idx] = true;
    }
    return VSF_ERR_NONE;
}

#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    return NULL;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    (void)node;
}
#else
vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = diff_node_free;
    if (node != NULL) {
        diff_node_free = node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = diff_node_free;
    diff_node_free = node;
}
#endif

static void diff_pump(int prio)
{
    int guard = 128;
    while (diff_swi_pending[prio] && (guard-- > 0)) {
        diff_swi_pending[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&diff_evtqs[prio]);
        vsf_evtq_poll(&diff_evtqs[prio]);
        __vsf_set_cur_evtq(old);
    }
}

static void diff_pump_all(void)
{
    int guard = 64;
    while ((diff_swi_pending[DIFF_Q_KERNEL] || diff_swi_pending[DIFF_Q_WAITER]) && (guard-- > 0)) {
        diff_pump(DIFF_Q_KERNEL);
        diff_pump(DIFF_Q_WAITER);
    }
}

static void diff_kernel_tick(void)
{
    vsf_systimer_on_tick();
    diff_pump(DIFF_Q_KERNEL);
}

#define EVT_CMD_PEND (VSF_EVT_USER + 1)

typedef struct waiter_ctx_t {
    vsf_teda_t teda;
    vsf_bmpevt_t *bmpevt;
    vsf_bmpevt_pender_t pender;
    vsf_timeout_tick_t timeout;
    vsf_err_t pend_err;
    bool pending;
    bool done;
    vsf_sync_reason_t reason;
    int wake_count;
    int poll_count;
    int ignored_late_poll;
} waiter_ctx_t;

static void waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    waiter_ctx_t *w = (waiter_ctx_t *)eda;
    if (evt == VSF_EVT_INIT) {
        return;
    }
    if (evt == EVT_CMD_PEND) {
        w->done = false;
        w->reason = VSF_SYNC_PENDING;
        w->wake_count = 0;
        w->poll_count = 0;
        w->ignored_late_poll = 0;
        w->pend_err = vsf_eda_bmpevt_pend(w->bmpevt, &w->pender, w->timeout);
        if (w->pend_err == VSF_ERR_NOT_READY && w->timeout != 0) {
            w->pending = true;
        } else {
            w->pending = false;
            w->done = true;
            if (w->pend_err == VSF_ERR_NONE) {
                w->reason = VSF_SYNC_GET;
                w->wake_count = 1;
            } else if (w->pend_err == VSF_ERR_FAIL) {
                w->reason = VSF_SYNC_CANCEL;
            }
        }
        return;
    }
    if ((evt == VSF_EVT_SYNC_POLL) || (evt == VSF_EVT_SYNC_CANCEL) || (evt == VSF_EVT_TIMER)) {
        if (!w->pending) {
            if (evt == VSF_EVT_SYNC_POLL) {
                w->ignored_late_poll++;
            }
            return;
        }
        w->poll_count++;
        vsf_sync_reason_t r = vsf_eda_bmpevt_poll(w->bmpevt, &w->pender, evt);
        w->reason = r;
        if (r != VSF_SYNC_PENDING) {
            w->pending = false;
            w->done = true;
            w->wake_count++;
        }
    }
}

static void waiter_init(waiter_ctx_t *w, vsf_bmpevt_t *b)
{
    memset(w, 0, sizeof(*w));
    w->bmpevt = b;
    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = DIFF_Q_WAITER;
    cfg.fn.evthandler = waiter_evthandler;
    vsf_err_t err = vsf_teda_start(&w->teda, &cfg);
    VSF_ASSERT(err == VSF_ERR_NONE);
    diff_pump_all();
}

static void waiter_pend(waiter_ctx_t *w, uint32_t mask, uint8_t op, vsf_timeout_tick_t timeout)
{
    w->pender.mask = mask;
    w->pender.op = op;
    w->timeout = timeout;
    vsf_err_t err = vsf_eda_post_evt(&w->teda.use_as__vsf_eda_t, EVT_CMD_PEND);
    VSF_ASSERT(err == VSF_ERR_NONE);
    diff_pump_all();
}

static int test_directed_or_and_autoreset(void)
{
    vsf_bmpevt_t b;
    memset(&b, 0, sizeof(b));
    b.auto_reset = 0x1;
    vsf_eda_bmpevt_init(&b, 0);

    waiter_ctx_t w;
    waiter_init(&w, &b);

    waiter_pend(&w, 0x1, VSF_BMPEVT_OR, 0);
    if ((w.pend_err != VSF_ERR_NOT_READY) || (b.value != 0)) {
        printf("FAIL directed_or_and_autoreset: empty timeout=0\n");
        return 0;
    }

    vsf_eda_bmpevt_set(&b, 0x3);
    waiter_pend(&w, 0x3, VSF_BMPEVT_AND, 0);
    if ((w.pend_err != VSF_ERR_NONE) || (b.value != 0x2)) {
        printf("FAIL directed_or_and_autoreset: AND timeout=0 err=%d val=0x%x\n", (int)w.pend_err, (unsigned)b.value);
        return 0;
    }

    waiter_pend(&w, 0x3, VSF_BMPEVT_AND, -1);
    if (!w.pending || w.done) {
        printf("FAIL directed_or_and_autoreset: AND should stay pending with 0x2\n");
        return 0;
    }

    vsf_eda_bmpevt_set(&b, 0x1);
    diff_pump_all();
    if (!w.done || (w.reason != VSF_SYNC_GET) || (w.wake_count != 1) || (b.value != 0x2)) {
        printf("FAIL directed_or_and_autoreset: AND wake reason=%d val=0x%x\n", (int)w.reason, (unsigned)b.value);
        return 0;
    }

    vsf_eda_bmpevt_reset(&b, 0x2);
    if (b.value != 0) {
        printf("FAIL directed_or_and_autoreset: reset failed val=0x%x\n", (unsigned)b.value);
        return 0;
    }

    printf("PASS directed_or_and_autoreset\n");
    return 1;
}

static int test_directed_timeout_poll_race(void)
{
    vsf_bmpevt_t b;
    memset(&b, 0, sizeof(b));
    b.auto_reset = 0x1;
    vsf_eda_bmpevt_init(&b, 0);

    waiter_ctx_t w;
    waiter_init(&w, &b);

    diff_tick_set(100);
    waiter_pend(&w, 0x2, VSF_BMPEVT_OR, 5);
    if (!w.pending) {
        printf("FAIL directed_timeout_poll_race: not pending\n");
        return 0;
    }

    vsf_eda_bmpevt_set(&b, 0x1);
    diff_tick_set(105);
    diff_kernel_tick();
    diff_pump(DIFF_Q_WAITER);

    diff_tick_set(106);
    diff_kernel_tick();
    diff_pump_all();

    if (!w.done || (w.reason != VSF_SYNC_TIMEOUT) || (w.wake_count != 1)) {
        printf("FAIL directed_timeout_poll_race: done=%d reason=%d wake=%d\n",
            (int)w.done, (int)w.reason, w.wake_count);
        return 0;
    }

    printf("PASS directed_timeout_poll_race\n");
    return 1;
}

static void diff_bmpevt_init_in_task(vsf_bmpevt_t *b, uint_fast8_t adapter_count)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&diff_evtqs[DIFF_Q_WAITER]);
    vsf_eda_bmpevt_init(b, adapter_count);
    __vsf_set_cur_evtq(old);
}

static void diff_bmpevt_reset_in_task(vsf_bmpevt_t *b, uint_fast32_t mask)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&diff_evtqs[DIFF_Q_WAITER]);
    vsf_eda_bmpevt_reset(b, mask);
    __vsf_set_cur_evtq(old);
}

static int test_directed_adapter_sync_isr(void)
{
    vsf_sem_t sem;
    vsf_eda_sem_init(&sem, 0);

    vsf_bmpevt_adapter_sync_t adapter = { 0 };
    adapter.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t.op = &vsf_eda_bmpevt_adapter_sync_op;
    *(uint32_t *)&adapter.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t.mask = 0x1;
    adapter.sync = &sem;

    vsf_bmpevt_adapter_t *adapters[1] = {
        &adapter.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t,
    };

    vsf_bmpevt_t b;
    memset(&b, 0, sizeof(b));
    b.auto_reset = 0x1;
    b.adapters = adapters;
    diff_bmpevt_init_in_task(&b, 1);
    diff_pump_all();

    waiter_ctx_t w;
    waiter_init(&w, &b);

    for (int round = 0; round < 2; round++) {
        waiter_pend(&w, 0x1, VSF_BMPEVT_OR, -1);
        if (!w.pending) {
            printf("FAIL directed_adapter_sync_isr: round %d not pending\n", round);
            return 0;
        }
        vsf_eda_sem_post_isr(&sem);
        diff_pump_all();
        if (!w.done || (w.reason != VSF_SYNC_GET) || (b.value != 0)) {
            printf("FAIL directed_adapter_sync_isr: round %d done=%d reason=%d val=0x%x\n",
                round, (int)w.done, (int)w.reason, (unsigned)b.value);
            return 0;
        }
    }

    printf("PASS directed_adapter_sync_isr\n");
    return 1;
}

static int custom_adapter_reset_calls = 0;

static vsf_err_t custom_adapter_init(vsf_bmpevt_adapter_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

static vsf_err_t custom_adapter_reset(vsf_bmpevt_adapter_t *pthis)
{
    (void)pthis;
    custom_adapter_reset_calls++;
    return VSF_ERR_NONE;
}

static const vsf_bmpevt_adapter_op_t custom_adapter_op = {
    .init = custom_adapter_init,
    .reset = custom_adapter_reset,
};

static int run_bug_probes(void)
{
    int ok = 1;
    printf("=== C BUG PROBES ===\n");

    {
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        vsf_eda_bmpevt_init(&b, 0);
        waiter_ctx_t w;
        waiter_init(&w, &b);
        waiter_pend(&w, 0x2, VSF_BMPEVT_OR, -1);
        vsf_eda_bmpevt_cancel(&b, 0x1);
        diff_pump_all();
        int pass = (!w.done && w.reason == VSF_SYNC_PENDING);
        printf("[%s PROBE-1 cancel_logical_and] actual: done=%d reason=%d (expected: done=0 reason=PENDING)\n",
            pass ? "PASS" : "FAIL", (int)w.done, (int)w.reason);
        ok &= pass;
    }

    {
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        b.auto_reset = 0;
        vsf_eda_bmpevt_init(&b, 0);
        waiter_ctx_t w0, w1;
        waiter_init(&w0, &b);
        waiter_init(&w1, &b);
        waiter_pend(&w0, 0x1, VSF_BMPEVT_OR, -1);
        waiter_pend(&w1, 0x1, VSF_BMPEVT_OR, -1);
        vsf_eda_bmpevt_set(&b, 0x1);
        diff_pump_all();
        int pass = (w0.done && w1.done && w0.reason == VSF_SYNC_GET && w1.reason == VSF_SYNC_GET);
        printf("[%s PROBE-2a next_after_remove_poll] actual: w0_done=%d w1_done=%d (expected: w0_done=1 w1_done=1)\n",
            pass ? "PASS" : "FAIL", (int)w0.done, (int)w1.done);
        ok &= pass;
    }

    {
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        vsf_eda_bmpevt_init(&b, 0);
        waiter_ctx_t w0, w1;
        waiter_init(&w0, &b);
        waiter_init(&w1, &b);
        waiter_pend(&w0, 0x1, VSF_BMPEVT_OR, -1);
        waiter_pend(&w1, 0x1, VSF_BMPEVT_OR, -1);
        vsf_eda_bmpevt_cancel(&b, 0x1);
        diff_pump_all();
        int pass = (w0.done && w1.done && w0.reason == VSF_SYNC_CANCEL && w1.reason == VSF_SYNC_CANCEL);
        printf("[%s PROBE-2b next_after_remove_cancel] actual: w0_done=%d w1_done=%d (expected: w0_done=1 w1_done=1)\n",
            pass ? "PASS" : "FAIL", (int)w0.done, (int)w1.done);
        ok &= pass;
    }

    {
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        vsf_eda_bmpevt_init(&b, 0);
        vsf_eda_bmpevt_cancel(&b, 0x1);
        waiter_ctx_t w;
        waiter_init(&w, &b);
        waiter_pend(&w, 0x1, VSF_BMPEVT_OR, 0);
        int pass = (w.pend_err == VSF_ERR_FAIL);
        printf("[%s PROBE-3 timeout0_ignores_cancel] actual: err=%d (expected: VSF_ERR_FAIL=%d)\n",
            pass ? "PASS" : "FAIL", (int)w.pend_err, (int)VSF_ERR_FAIL);
        ok &= pass;
    }

    {
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        vsf_eda_bmpevt_init(&b, 0);
        waiter_ctx_t w0, w1;
        waiter_init(&w0, &b);
        waiter_init(&w1, &b);
        waiter_pend(&w0, 0x1, VSF_BMPEVT_OR, -1);
        vsf_eda_bmpevt_cancel(&b, 0x1);
        vsf_eda_bmpevt_set(&b, 0x1);
        diff_pump_all();
        waiter_pend(&w1, 0x2, VSF_BMPEVT_OR, -1);
        vsf_eda_bmpevt_set(&b, 0x2);
        diff_pump_all();
        int pass = (!b.state.bits.is_polling && w1.done && w1.reason == VSF_SYNC_GET);
        printf("[%s PROBE-4 cancel_vs_poll_freeze] actual: w0_late_poll=%d is_polling=%u w1_done=%d (expected: is_polling=0 w1_done=1)\n",
            pass ? "PASS" : "FAIL", w0.ignored_late_poll, (unsigned)b.state.bits.is_polling, (int)w1.done);
        ok &= pass;
    }

    {
        vsf_bmpevt_adapter_t adapter = { 0 };
        adapter.op = &custom_adapter_op;
        *(uint32_t *)&adapter.mask = 0x2;
        vsf_bmpevt_adapter_t *adapters[1] = { &adapter };
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        b.adapters = adapters;
        vsf_eda_bmpevt_init(&b, 1);
        vsf_eda_bmpevt_set(&b, 0x3);
        custom_adapter_reset_calls = 0;
        vsf_eda_bmpevt_reset(&b, 0x2);
        int reset_on_bit1 = custom_adapter_reset_calls;
        vsf_eda_bmpevt_reset(&b, 0x1);
        int reset_on_bit0 = custom_adapter_reset_calls;
        int pass = (reset_on_bit1 == 1 && reset_on_bit0 == 1);
        printf("[%s PROBE-5 adapter_mask_vs_index] actual: reset(0x2)->%d reset(0x1)->%d (expected: 1 then 1)\n",
            pass ? "PASS" : "FAIL", reset_on_bit1, reset_on_bit0);
        ok &= pass;
    }

    {
        vsf_bmpevt_t inner, outer;
        memset(&inner, 0, sizeof(inner));
        memset(&outer, 0, sizeof(outer));
        vsf_eda_bmpevt_init(&inner, 0);

        vsf_bmpevt_adapter_bmpevt_t adp = { 0 };
        adp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t.op = &vsf_eda_bmpevt_adapter_bmpevt_op;
        *(uint32_t *)&adp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t.mask = 0x1;
        adp.bmpevt = &inner;
        adp.pender.mask = 0x1;
        adp.pender.op = VSF_BMPEVT_OR;

        vsf_bmpevt_adapter_t *adapters[1] = {
            &adp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t,
        };
        outer.adapters = adapters;
        diff_bmpevt_init_in_task(&outer, 1);
        diff_pump_all();
        vsf_eda_bmpevt_set(&inner, 0x1);
        diff_pump_all();
        int pass = (outer.value == 0x1 && !inner.state.bits.is_polling);
        printf("[%s PROBE-6 adapter_bmpevt_dead] actual: outer.value=0x%x inner.is_polling=%u (expected: outer.value=0x1 inner.is_polling=0)\n",
            pass ? "PASS" : "FAIL", (unsigned)outer.value, (unsigned)inner.state.bits.is_polling);
        ok &= pass;
    }

    {
        vsf_bmpevt_adapter_t adapter31 = { 0 };
        adapter31.op = &custom_adapter_op;
        *(uint32_t *)&adapter31.mask = 0x80000000U;
        vsf_bmpevt_adapter_t *adapters[32];
        memset(adapters, 0, sizeof(adapters));
        adapters[31] = &adapter31;
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        b.adapters = adapters;
        vsf_eda_bmpevt_init(&b, 32);
        vsf_eda_bmpevt_set(&b, 0x80000000U);
        custom_adapter_reset_calls = 0;
        vsf_eda_bmpevt_reset(&b, 0x80000000U);
        int pass = (b.state.bits.adapter_count == 32 && custom_adapter_reset_calls == 1);
        printf("[%s PROBE-7 adapter_count_32_trunc] actual: adapter_count=%u reset31=%d (expected: 32, 1)\n",
            pass ? "PASS" : "FAIL", (unsigned)b.state.bits.adapter_count, custom_adapter_reset_calls);
        ok &= pass;
    }

    {
        vsf_trig_t trig;
        vsf_eda_trig_init(&trig, false, false);
        vsf_bmpevt_adapter_sync_t adp = { 0 };
        adp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t.op = &vsf_eda_bmpevt_adapter_sync_op;
        *(uint32_t *)&adp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t.mask = 0x1;
        adp.sync = &trig;
        vsf_bmpevt_adapter_t *adapters[1] = {
            &adp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t,
        };
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        b.adapters = adapters;
        diff_bmpevt_init_in_task(&b, 1);
        diff_pump_all();
        vsf_eda_trig_set(&trig);
        diff_pump_all();
        diff_bmpevt_reset_in_task(&b, 0x1);
        diff_pump_all();
        int cur_after_reset = (int)trig.cur_union.bits.cur;
        vsf_eda_trig_set(&trig);
        diff_pump_all();
        int pass = (cur_after_reset == 0 && b.value == 0x1);
        printf("[%s PROBE-8 adapter_sync_manual_rst] actual: trig.cur=%d rearm_val=0x%x (expected: 0, 0x1)\n",
            pass ? "PASS" : "FAIL", cur_after_reset, (unsigned)b.value);
        ok &= pass;
    }

    {
        vsf_bmpevt_t b;
        memset(&b, 0, sizeof(b));
        vsf_eda_bmpevt_init(&b, 0);
        vsf_eda_bmpevt_set(&b, 0x1);
        waiter_ctx_t w;
        waiter_init(&w, &b);
        diff_tick_set(500);
        waiter_pend(&w, 0x1, VSF_BMPEVT_OR, 5);
        int pass = (w.done && !w.pending && w.reason == VSF_SYNC_GET);
        printf("[%s PROBE-9 pend_pos_timeout_already_set] actual: done=%d pending=%d reason=%d (expected: done=1 pending=0 reason=GET)\n",
            pass ? "PASS" : "FAIL", (int)w.done, (int)w.pending, (int)w.reason);
        ok &= pass;
    }

    return ok;
}

static uint64_t rng_state = 0x5EEDB175CAFEBABEULL;

static uint32_t rng_next(void)
{
    uint64_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rng_state = x;
    return (uint32_t)x;
}

typedef struct ref_bmpevt_t {
    uint32_t value;
    uint32_t auto_reset;
    uint32_t cancelled;
    bool pending;
    uint32_t p_mask;
    uint8_t p_op;
    bool armed;
    uint64_t due;
} ref_bmpevt_t;

static bool ref_matches(uint32_t val, uint32_t mask, uint8_t op)
{
    uint32_t cur = val & mask;
    if (op == VSF_BMPEVT_AND) {
        return cur == mask;
    }
    return cur != 0;
}

static int test_random_diff(int steps)
{
    vsf_bmpevt_t dut;
    ref_bmpevt_t ref;
    waiter_ctx_t w;

    memset(&dut, 0, sizeof(dut));
    memset(&ref, 0, sizeof(ref));
    dut.auto_reset = 0x5;
    ref.auto_reset = 0x5;
    vsf_eda_bmpevt_init(&dut, 0);
    waiter_init(&w, &dut);

    uint64_t tick = 1000;
    diff_tick_set(tick);

    int cnt_set = 0, cnt_reset = 0, cnt_pend_imm = 0, cnt_pend_blk = 0;
    int cnt_get = 0, cnt_timeout = 0, cnt_cancel = 0, cnt_reinit = 0;

    for (int step = 0; step < steps; step++) {
        uint32_t r = rng_next();
        uint32_t op_sel = r % 10;

        if (op_sel == 0 && !ref.pending) {
            dut.auto_reset = (r >> 4) & 0xF;
            ref.auto_reset = dut.auto_reset;
            ref.value = 0;
            ref.cancelled = 0;
            vsf_eda_bmpevt_init(&dut, 0);
            cnt_reinit++;
        } else if (op_sel <= 3) {
            uint32_t mask = 1u << ((r >> 4) & 3);
            if ((r >> 6) & 1) {
                mask |= 1u << ((r >> 7) & 3);
            }
            vsf_eda_bmpevt_set(&dut, mask);
            ref.value |= mask;
            diff_pump_all();
            cnt_set++;

            if (ref.pending && ref_matches(ref.value, ref.p_mask, ref.p_op)) {
                ref.value &= ~((ref.value & ref.p_mask) & ref.auto_reset);
                ref.pending = false;
                ref.armed = false;
                if (!w.done || (w.reason != VSF_SYNC_GET) || (w.wake_count != 1)) {
                    printf("FAIL diff step=%d set wake: done=%d reason=%d wake=%d\n",
                        step, (int)w.done, (int)w.reason, w.wake_count);
                    return 0;
                }
                cnt_get++;
            }
        } else if (op_sel == 4) {
            uint32_t mask = (r >> 4) & 0xF;
            vsf_eda_bmpevt_reset(&dut, mask);
            ref.value &= ~mask;
            cnt_reset++;
        } else if (op_sel <= 6 && !ref.pending) {
            uint32_t mask = ((r >> 4) & 0xF);
            if (mask == 0) {
                mask = 1;
            }
            uint8_t op = ((r >> 8) & 1) ? VSF_BMPEVT_AND : VSF_BMPEVT_OR;
            uint32_t tmode = (r >> 9) % 3;
            vsf_timeout_tick_t to = (tmode == 0) ? 0 : ((tmode == 1) ? 3 : -1);

            waiter_pend(&w, mask, op, to);

            if (to == 0) {
                cnt_pend_imm++;
                if (mask & ref.cancelled) {
                    if (w.pend_err != VSF_ERR_FAIL) {
                        printf("FAIL diff step=%d imm cancelled: err=%d\n", step, (int)w.pend_err);
                        return 0;
                    }
                } else if (ref_matches(ref.value, mask, op)) {
                    ref.value &= ~((ref.value & mask) & ref.auto_reset);
                    if (w.pend_err != VSF_ERR_NONE) {
                        printf("FAIL diff step=%d imm hit: err=%d\n", step, (int)w.pend_err);
                        return 0;
                    }
                    cnt_get++;
                } else {
                    if (w.pend_err != VSF_ERR_NOT_READY) {
                        printf("FAIL diff step=%d imm miss: err=%d\n", step, (int)w.pend_err);
                        return 0;
                    }
                }
            } else {
                cnt_pend_blk++;
                if (mask & ref.cancelled) {
                    if (w.pend_err != VSF_ERR_FAIL) {
                        printf("FAIL diff step=%d cancelled pend: err=%d\n", step, (int)w.pend_err);
                        return 0;
                    }
                } else if (ref_matches(ref.value, mask, op)) {
                    ref.value &= ~((ref.value & mask) & ref.auto_reset);
                    if (!w.done || (w.reason != VSF_SYNC_GET) || (w.wake_count != 1)) {
                        printf("FAIL diff step=%d blk immediate poll: done=%d reason=%d\n",
                            step, (int)w.done, (int)w.reason);
                        return 0;
                    }
                    cnt_get++;
                } else {
                    ref.pending = true;
                    ref.p_mask = mask;
                    ref.p_op = op;
                    ref.armed = (to > 0);
                    ref.due = tick + (uint64_t)to;
                    if (!w.pending || w.done) {
                        printf("FAIL diff step=%d blk should pend\n", step);
                        return 0;
                    }
                }
            }
        } else if (op_sel <= 8 && ref.pending && ref.armed) {
            tick += 2;
            diff_tick_set(tick);
            diff_kernel_tick();
            diff_pump_all();
            if (tick >= ref.due) {
                ref.pending = false;
                ref.armed = false;
                if (!w.done || (w.reason != VSF_SYNC_TIMEOUT) || (w.wake_count != 1)) {
                    printf("FAIL diff step=%d timeout: done=%d reason=%d wake=%d\n",
                        step, (int)w.done, (int)w.reason, w.wake_count);
                    return 0;
                }
                cnt_timeout++;
            }
        } else if (op_sel == 9 && ref.pending) {
            uint32_t cmask = ref.p_mask;
            vsf_eda_bmpevt_cancel(&dut, cmask);
            ref.cancelled |= cmask;
            diff_pump_all();
            ref.pending = false;
            ref.armed = false;
            if (!w.done || (w.reason != VSF_SYNC_CANCEL) || (w.wake_count != 1)) {
                printf("FAIL diff step=%d cancel: done=%d reason=%d wake=%d\n",
                    step, (int)w.done, (int)w.reason, w.wake_count);
                return 0;
            }
            cnt_cancel++;
        }

        if (dut.value != ref.value) {
            printf("FAIL diff step=%d value mismatch: dut=0x%x ref=0x%x\n",
                step, (unsigned)dut.value, (unsigned)ref.value);
            return 0;
        }
        if (dut.cancelled_value != ref.cancelled) {
            printf("FAIL diff step=%d cancelled mismatch: dut=0x%x ref=0x%x\n",
                step, (unsigned)dut.cancelled_value, (unsigned)ref.cancelled);
            return 0;
        }
        if (w.pending != ref.pending) {
            printf("FAIL diff step=%d pending mismatch: dut=%d ref=%d\n",
                step, (int)w.pending, (int)ref.pending);
            return 0;
        }
    }

    printf("PASS random_diff: steps=%d set=%d reset=%d pend_imm=%d pend_blk=%d get=%d timeout=%d cancel=%d reinit=%d\n",
        steps, cnt_set, cnt_reset, cnt_pend_imm, cnt_pend_blk, cnt_get, cnt_timeout, cnt_cancel, cnt_reinit);
    return 1;
}

int main(void)
{
    int ok = 1;
    setvbuf(stdout, NULL, _IONBF, 0);
#if !defined(__VSF_OS_CFG_EVTQ_ARRAY)
    vsf_evt_node_t **indirect = &diff_node_free;
    for (int i = 0; i < 64; i++) {
        *indirect = &diff_node_pool[i];
        indirect = (vsf_evt_node_t **)&diff_node_pool[i].use_as__vsf_slist_node_t.next;
    }
    *indirect = NULL;
#else
    static vsf_evt_node_t diff_q_nodes[DIFF_QUEUE_NUM][32];
#endif
    for (int i = 0; i < DIFF_QUEUE_NUM; i++) {
#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
        memset(diff_q_nodes[i], 0, sizeof(diff_q_nodes[i]));
        diff_evtqs[i].node = diff_q_nodes[i];
        diff_evtqs[i].bitsize = 5;
#endif
        vsf_evtq_init(&diff_evtqs[i]);
    }
    __vsf_set_cur_evtq(NULL);

    vsf_kernel_cfg_t cfg = { 2, 2 };
    vsf_kernel_init(&cfg);
    if (VSF_ERR_NONE != vsf_kernel_start()) {
        printf("FAIL: kernel start\n");
        return 1;
    }
    diff_pump(DIFF_Q_KERNEL);

    ok &= test_directed_or_and_autoreset();
    ok &= test_directed_timeout_poll_race();
    ok &= test_directed_adapter_sync_isr();
    ok &= test_random_diff(10000);
    ok &= run_bug_probes();

    printf("%s\n", ok ? "BMPEVT_DIFF PASS" : "BMPEVT_DIFF FAIL");
    return ok ? 0 : 1;
}
