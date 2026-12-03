#define __VSF_EDA_CLASS_IMPLEMENT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "kernel/shell/simple/vsf_simple.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg_ptr);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr);
extern void vsf_systimer_on_tick(void);
extern void diff_tick_set(uint64_t tick);
extern uint64_t diff_tick_get(void);

void simple_shell_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define DIFF_QUEUE_NUM 2
#define DIFF_Q_WAITER 0
#define DIFF_Q_KERNEL 1

static vsf_evtq_t diff_evtqs[DIFF_QUEUE_NUM];
static vsf_evt_node_t diff_node_pool[128];
static vsf_evt_node_t *diff_node_free;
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

static void diff_pump_all(void);

static void diff_kernel_reset(void)
{
    memset(diff_evtqs, 0, sizeof(diff_evtqs));
    memset(diff_node_pool, 0, sizeof(diff_node_pool));
    memset(diff_swi_pending, 0, sizeof(diff_swi_pending));
    diff_node_free = NULL;
    for (int i = 0; i < 128; i++) {
        diff_node_pool[i].use_as__vsf_slist_node_t.next = diff_node_free;
        diff_node_free = &diff_node_pool[i];
    }
    diff_tick_set(1);

    static vsf_kernel_cfg_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    for (int i = 0; i < DIFF_QUEUE_NUM; i++) {
        vsf_evtq_init(&diff_evtqs[i]);
    }
    vsf_kernel_init(&cfg);
    vsf_kernel_start();
    diff_pump_all();
}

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

static void diff_advance_ticks(uint64_t delta)
{
    for (uint64_t i = 0; i < delta; i++) {
        diff_tick_set(diff_tick_get() + 1);
        vsf_systimer_on_tick();
        diff_pump_all();
    }
}

#define EVT_CMD_START   (VSF_EVT_USER + 1)
#define EVT_SPURIOUS    (VSF_EVT_USER + 2)

typedef enum {
    OP_NONE = 0,
    OP_DELAY,
    OP_YIELD,
    OP_SEM,
    OP_MUTEX,
    OP_BMPEVT,
    OP_QUEUE_RECV,
} shell_op_t;

typedef struct {
    vsf_eda_queue_t queue;
    int buf[4];
    int head;
    int tail;
    int count;
} test_queue_t;

static bool test_queue_enqueue(vsf_eda_queue_t *q, void *node)
{
    test_queue_t *tq = (test_queue_t *)q;
    if (tq->count >= 4) {
        return false;
    }
    tq->buf[tq->tail] = *(int *)node;
    tq->tail = (tq->tail + 1) % 4;
    tq->count++;
    return true;
}

static bool test_queue_dequeue(vsf_eda_queue_t *q, void **node)
{
    test_queue_t *tq = (test_queue_t *)q;
    if (tq->count <= 0) {
        return false;
    }
    *(int *)(*node) = tq->buf[tq->head];
    tq->head = (tq->head + 1) % 4;
    tq->count--;
    return true;
}

typedef struct {
    vsf_teda_t teda;
    shell_op_t op;
    vsf_systimer_tick_t delay_ticks;
    vsf_timeout_tick_t timeout;
    vsf_sem_t *sem;
    vsf_mutex_t *mtx;
    vsf_bmpevt_t *bmpevt;
    vsf_bmpevt_pender_t pender;
    test_queue_t *tq;
    int rx_val;
    int done_count;
    vsf_evt_t last_evt;
    vsf_sync_reason_t last_reason;
    bool polling_after;
} worker_t;

static void worker_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    worker_t *w = (worker_t *)eda;
    if (evt == VSF_EVT_INIT) {
        return;
    }
    switch (w->op) {
    case OP_DELAY: {
        vsf_evt_t r = __vsf_delay(w->delay_ticks);
        w->last_evt = r;
        w->polling_after = vsf_eda_polling_state_get(eda);
        if (r == VSF_EVT_TIMER) {
            w->done_count++;
            w->op = OP_NONE;
        }
        break;
    }
    case OP_YIELD: {
        vsf_evt_t r = __vsf_yield();
        w->last_evt = r;
        w->polling_after = vsf_eda_polling_state_get(eda);
        if (r == VSF_EVT_YIELD) {
            w->done_count++;
            w->op = OP_NONE;
        }
        break;
    }
    case OP_SEM: {
        vsf_sync_reason_t r = __vsf_sem_pend(w->sem, w->timeout);
        w->last_reason = r;
        w->polling_after = vsf_eda_polling_state_get(eda);
        if (r != VSF_SYNC_PENDING) {
            w->done_count++;
            w->op = OP_NONE;
        }
        break;
    }
    case OP_MUTEX: {
        vsf_sync_reason_t r = __vsf_mutex_enter(w->mtx, w->timeout);
        w->last_reason = r;
        w->polling_after = vsf_eda_polling_state_get(eda);
        if (r != VSF_SYNC_PENDING) {
            if (r == VSF_SYNC_GET) {
                vsf_eda_mutex_leave(w->mtx);
            }
            w->done_count++;
            w->op = OP_NONE;
        }
        break;
    }
    case OP_BMPEVT: {
        vsf_sync_reason_t r = __vsf_bmpevt_wait_for(w->bmpevt, &w->pender, w->timeout);
        w->last_reason = r;
        w->polling_after = vsf_eda_polling_state_get(eda);
        if (r != VSF_SYNC_PENDING) {
            w->done_count++;
            w->op = OP_NONE;
        }
        break;
    }
    case OP_QUEUE_RECV: {
        void *dst = &w->rx_val;
        if (!vsf_eda_polling_state_get(eda)) {
            vsf_err_t err = vsf_eda_queue_recv(&w->tq->queue, &dst, w->timeout);
            if (err == VSF_ERR_NONE) {
                w->last_reason = VSF_SYNC_GET;
                w->polling_after = false;
                w->done_count++;
                w->op = OP_NONE;
            } else if (err == VSF_ERR_NOT_READY) {
                vsf_eda_polling_state_set(eda, true);
                w->last_reason = VSF_SYNC_PENDING;
                w->polling_after = true;
            } else {
                w->last_reason = VSF_SYNC_FAIL;
                w->polling_after = false;
                w->done_count++;
                w->op = OP_NONE;
            }
        } else {
            vsf_sync_reason_t r = vsf_eda_queue_recv_get_reason(&w->tq->queue, evt, &dst);
            w->last_reason = r;
            if (r != VSF_SYNC_PENDING) {
                vsf_eda_polling_state_set(eda, false);
                w->polling_after = false;
                w->done_count++;
                w->op = OP_NONE;
            } else {
                w->polling_after = true;
            }
        }
        break;
    }
    case OP_NONE:
    default:
        break;
    }
}

static void init_worker(worker_t *w)
{
    memset(w, 0, sizeof(*w));
    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = DIFF_Q_WAITER;
    cfg.fn.evthandler = worker_evthandler;
    vsf_err_t err = vsf_teda_start(&w->teda, &cfg);
    VSF_ASSERT(err == VSF_ERR_NONE);
    diff_pump_all();
}

static int run_diff_suite(void)
{
    diff_kernel_reset();
    worker_t w;
    init_worker(&w);

    w.op = OP_DELAY;
    w.delay_ticks = 0;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    if (w.done_count != 1 || w.last_evt != VSF_EVT_TIMER || w.polling_after) {
        fprintf(stderr, "FAIL delay(0): done=%d evt=%d poll=%d\n", w.done_count, w.last_evt, w.polling_after);
        return 1;
    }

    w.op = OP_DELAY;
    w.delay_ticks = 5;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    if (w.done_count != 1 || !w.polling_after) {
        fprintf(stderr, "FAIL delay(5) arm: done=%d poll=%d\n", w.done_count, w.polling_after);
        return 1;
    }
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_SPURIOUS);
    diff_pump_all();
    if (w.done_count != 1 || !w.polling_after) {
        fprintf(stderr, "FAIL delay(5) spurious: done=%d poll=%d\n", w.done_count, w.polling_after);
        return 1;
    }
    diff_advance_ticks(5);
    if (w.done_count != 2 || w.last_evt != VSF_EVT_TIMER || w.polling_after) {
        fprintf(stderr, "FAIL delay(5) fire: done=%d evt=%d poll=%d\n", w.done_count, w.last_evt, w.polling_after);
        return 1;
    }

    w.op = OP_YIELD;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    if (w.done_count != 3 || w.last_evt != VSF_EVT_YIELD || w.polling_after) {
        fprintf(stderr, "FAIL yield: done=%d evt=%d poll=%d\n", w.done_count, w.last_evt, w.polling_after);
        return 1;
    }

    vsf_sem_t sem;
    vsf_eda_sem_init(&sem, 1);
    w.op = OP_SEM;
    w.sem = &sem;
    w.timeout = -1;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    if (w.done_count != 4 || w.last_reason != VSF_SYNC_GET || w.polling_after) {
        fprintf(stderr, "FAIL sem fast: done=%d r=%d poll=%d\n", w.done_count, w.last_reason, w.polling_after);
        return 1;
    }

    w.op = OP_SEM;
    w.timeout = 4;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    if (w.done_count != 4 || !w.polling_after) {
        fprintf(stderr, "FAIL sem block: done=%d poll=%d\n", w.done_count, w.polling_after);
        return 1;
    }
    vsf_eda_sem_post(&sem);
    diff_pump_all();
    if (w.done_count != 5 || w.last_reason != VSF_SYNC_GET || w.polling_after) {
        fprintf(stderr, "FAIL sem wake: done=%d r=%d poll=%d\n", w.done_count, w.last_reason, w.polling_after);
        return 1;
    }

    w.op = OP_SEM;
    w.timeout = 3;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    diff_advance_ticks(3);
    if (w.done_count != 6 || w.last_reason != VSF_SYNC_TIMEOUT || w.polling_after) {
        fprintf(stderr, "FAIL sem timeout: done=%d r=%d poll=%d\n", w.done_count, w.last_reason, w.polling_after);
        return 1;
    }

    w.op = OP_SEM;
    w.timeout = -1;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    vsf_eda_sync_cancel(&sem);
    diff_pump_all();
    if (w.done_count != 7 || w.last_reason != VSF_SYNC_CANCEL || w.polling_after) {
        fprintf(stderr, "FAIL sem cancel: done=%d r=%d poll=%d\n", w.done_count, w.last_reason, w.polling_after);
        return 1;
    }

    vsf_mutex_t mtx;
    vsf_eda_mutex_init(&mtx);
    w.op = OP_MUTEX;
    w.mtx = &mtx;
    w.timeout = 5;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    if (w.done_count != 8 || w.last_reason != VSF_SYNC_GET || w.polling_after) {
        fprintf(stderr, "FAIL mutex enter: done=%d r=%d poll=%d\n", w.done_count, w.last_reason, w.polling_after);
        return 1;
    }

    vsf_bmpevt_t bmpevt;
    memset(&bmpevt, 0, sizeof(bmpevt));
    bmpevt.auto_reset = 0x3;
    vsf_eda_bmpevt_init(&bmpevt, 0);
    vsf_eda_bmpevt_set(&bmpevt, 0x1);
    w.op = OP_BMPEVT;
    w.bmpevt = &bmpevt;
    w.pender.mask = 0x3;
    w.pender.op = VSF_BMPEVT_OR;
    w.timeout = -1;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    if (w.done_count != 9 || w.last_reason != VSF_SYNC_GET || w.polling_after) {
        fprintf(stderr, "FAIL bmpevt OR fast: done=%d r=%d poll=%d\n", w.done_count, w.last_reason, w.polling_after);
        return 1;
    }

    w.op = OP_BMPEVT;
    w.pender.mask = 0x3;
    w.pender.op = VSF_BMPEVT_AND;
    w.timeout = -1;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    if (w.done_count != 9 || !w.polling_after) {
        fprintf(stderr, "FAIL bmpevt AND block: done=%d poll=%d\n", w.done_count, w.polling_after);
        return 1;
    }
    vsf_eda_bmpevt_set(&bmpevt, 0x1);
    diff_pump_all();
    if (w.done_count != 9) {
        fprintf(stderr, "FAIL bmpevt AND partial: done=%d\n", w.done_count);
        return 1;
    }
    vsf_eda_bmpevt_set(&bmpevt, 0x2);
    diff_pump_all();
    if (w.done_count != 10 || w.last_reason != VSF_SYNC_GET || w.polling_after) {
        fprintf(stderr, "FAIL bmpevt AND wake: done=%d r=%d poll=%d\n", w.done_count, w.last_reason, w.polling_after);
        return 1;
    }

    test_queue_t tq;
    memset(&tq, 0, sizeof(tq));
    tq.queue.op.enqueue = test_queue_enqueue;
    tq.queue.op.dequeue = test_queue_dequeue;
    vsf_eda_queue_init(&tq.queue, 4);

    w.op = OP_QUEUE_RECV;
    w.tq = &tq;
    w.timeout = 4;
    w.rx_val = 0;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    int payload = 42;
    vsf_eda_queue_send(&tq.queue, &payload, 0);
    diff_pump_all();
    if (w.done_count != 11 || w.last_reason != VSF_SYNC_GET || w.rx_val != 42 || w.polling_after) {
        fprintf(stderr, "FAIL queue wake: done=%d r=%d rx=%d poll=%d\n",
                w.done_count, w.last_reason, w.rx_val, w.polling_after);
        return 1;
    }

    w.op = OP_QUEUE_RECV;
    w.timeout = 3;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();
    diff_advance_ticks(3);
    if (w.done_count != 12 || w.last_reason != VSF_SYNC_TIMEOUT || w.polling_after) {
        fprintf(stderr, "FAIL queue timeout: done=%d r=%d poll=%d\n", w.done_count, w.last_reason, w.polling_after);
        return 1;
    }

    printf("simple_shell_diff: PASS (12/12 scenarios verified)\n");
    return 0;
}

static int repro_bmpevt_timeout(void)
{
    diff_kernel_reset();
    worker_t w;
    init_worker(&w);

    vsf_bmpevt_t bmpevt;
    memset(&bmpevt, 0, sizeof(bmpevt));
    vsf_eda_bmpevt_init(&bmpevt, 0);

    w.op = OP_BMPEVT;
    w.bmpevt = &bmpevt;
    w.pender.mask = 0x1;
    w.pender.op = VSF_BMPEVT_AND;
    w.timeout = 3;
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_CMD_START);
    diff_pump_all();

    diff_advance_ticks(5);
    if (w.done_count != 1 || w.last_reason != VSF_SYNC_TIMEOUT || w.polling_after) {
        fprintf(stderr, "FAIL: __vsf_bmpevt_wait_for(timeout=3) done=%d reason=%d polling=%d\n",
                w.done_count, (int)w.last_reason, (int)w.polling_after);
        return 1;
    }
    return 0;
}

static int repro_yield_spurious(void)
{
    diff_kernel_reset();
    worker_t w;
    init_worker(&w);
    w.op = OP_YIELD;
    vsf_eda_polling_state_set(&w.teda.use_as__vsf_eda_t, true);
    vsf_eda_post_evt(&w.teda.use_as__vsf_eda_t, EVT_SPURIOUS);
    diff_pump_all();
    if (w.done_count != 0 || w.last_evt != VSF_EVT_NONE || !w.polling_after) {
        fprintf(stderr, "FAIL: __vsf_yield() spurious done=%d evt=%d polling=%d\n",
                w.done_count, (int)w.last_evt, (int)w.polling_after);
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-bmpevt-timeout") == 0) {
        return repro_bmpevt_timeout();
    }
    if (argc > 1 && strcmp(argv[1], "--repro-yield-spurious") == 0) {
        return repro_yield_spurious();
    }
    return run_diff_suite();
}
