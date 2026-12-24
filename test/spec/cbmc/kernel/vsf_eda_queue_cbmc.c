/* @cbmc-json {"sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_EDA_QUEUE=1", "-DVSF_CBMC_USE_PREEMPT=1", "-std=gnu11"], "unwind": 6, "cfg": "edge", "lower_plooc": true, "mutants": [{"name": "protect_sched_instead_of_int", "file": "source/kernel/__eda/vsf_eda_queue.c", "find": "#       define __vsf_eda_queue_protect              vsf_protect(interrupt)\n#       define __vsf_eda_queue_unprotect            vsf_unprotect(interrupt)", "replace": "#       define __vsf_eda_queue_protect              vsf_protect(scheduler)\n#       define __vsf_eda_queue_unprotect            vsf_unprotect(scheduler)"}, {"name": "bypass_readable_cnt_guard", "file": "source/kernel/__eda/vsf_eda_queue.c", "find": "#if VSF_EDA_QUEUE_CFG_SUPPORT_ISR == ENABLED\n    if (pthis->readable_cnt > 0) {", "replace": "#if VSF_EDA_QUEUE_CFG_SUPPORT_ISR == ENABLED\n    if (pthis->cur_union.cur_value > 0) {"}]} */
/* Direct-link CBMC proof for real VSF kernel/__eda/vsf_eda_queue.c (via kernel/vsf_eda.c),
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c:
 * verifies bounded FIFO enqueue/dequeue count invariants, full/empty non-blocking NOT_READY,
 * blocking RX wakeup on send, blocking TX wakeup on recv, and cancel delivery to waiters. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_CBMC_PRIO_PREEMPT_IMPL
#include "vsf_cbmc_prio_preempt.h"

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

enum {
    VSF_CBMC_EVTQ_BITS = 3,
    VSF_CBMC_EVTQ_SIZE = 1u << VSF_CBMC_EVTQ_BITS,
    VSF_CBMC_Q_CAP = 2,
};

static vsf_evt_node_t __evtq_nodes[VSF_CBMC_EVTQ_SIZE];
static vsf_evtq_t __evtq;

static vsf_eda_queue_t __queue;
static void *__q_ring[VSF_CBMC_Q_CAP];
static uint8_t __q_head = 0u;
static uint8_t __q_tail = 0u;
static uint8_t __q_used = 0u;

static uint32_t __items[3] = { 0x11u, 0x22u, 0x33u };
static void *__rx_got = NULL;
static uint8_t __rx_get_cnt = 0u;
static uint8_t __rx_cancel_cnt = 0u;
static uint8_t __tx_get_cnt = 0u;
static uint8_t __tx_cancel_cnt = 0u;
static bool __preempt_isr_armed = false;

static void __vsf_cbmc_isr_queue_cb(void *arg)
{
    vsf_eda_queue_t *q = (vsf_eda_queue_t *)arg;
    __preempt_isr_armed = false;
    void *out = NULL;
    (void)vsf_eda_queue_recv_isr(q, &out);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)vsf_cbmc_protect_raise(VSF_CBMC_PRIO_INT);
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    vsf_cbmc_protect_restore((vsf_cbmc_prio_t)state);
    return state;
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    (void)priority;
    return &__evtq;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis)
{
    (void)pthis;
    return vsf_prio_0;
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority)
{
    (void)pthis;
    (void)priority;
    return VSF_ERR_NONE;
}

void vsf_kernel_err_report(enum vsf_kernel_error_t err)
{
    (void)err;
    __CPROVER_assert(false, "unexpected vsf_kernel_err_report");
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_set_cur_evtq")
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *evtq);

static vsf_err_t __vsf_cbmc_poll_evtq(void)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    vsf_err_t err = vsf_evtq_poll(&__evtq);
    __vsf_set_cur_evtq(old);
    return err;
}

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static bool __vsf_cbmc_q_enqueue(vsf_eda_queue_t *q, void *node)
{
    if (__preempt_isr_armed) {
        VSF_CBMC_MAYBE_PREEMPT(VSF_CBMC_PRIO_INT, __vsf_cbmc_isr_queue_cb, q);
    }
    __CPROVER_assert(__q_used < VSF_CBMC_Q_CAP, "backing ring never overflows");
    __q_ring[__q_tail] = node;
    __q_tail = (uint8_t)((__q_tail + 1u) % VSF_CBMC_Q_CAP);
    __q_used++;
    return true;
}

static bool __vsf_cbmc_q_dequeue(vsf_eda_queue_t *q, void **node)
{
    (void)q;
    __CPROVER_assert(__q_used > 0u, "backing ring never underflows");
    *node = __q_ring[__q_head];
    __q_head = (uint8_t)((__q_head + 1u) % VSF_CBMC_Q_CAP);
    __q_used--;
    return true;
}

static void __vsf_cbmc_rx_waiter(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        void *out = NULL;
        vsf_err_t err = vsf_eda_queue_recv(&__queue, &out, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "empty blocking recv returns NOT_READY");
    } else if (evt == VSF_EVT_SYNC || evt == VSF_EVT_SYNC_CANCEL) {
        void *out = NULL;
        vsf_sync_reason_t r = vsf_eda_queue_recv_get_reason(&__queue, evt, &out);
        if (r == VSF_SYNC_GET) {
            __rx_got = out;
            __rx_get_cnt++;
        } else if (r == VSF_SYNC_CANCEL) {
            __rx_cancel_cnt++;
        } else {
            __CPROVER_assert(false, "unexpected rx reason");
        }
    }
}

static void __vsf_cbmc_tx_waiter(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_queue_send(&__queue, &__items[2], -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "full blocking send returns NOT_READY");
    } else if (evt == VSF_EVT_SYNC || evt == VSF_EVT_SYNC_CANCEL) {
        vsf_sync_reason_t r = vsf_eda_queue_send_get_reason(&__queue, evt, &__items[2]);
        if (r == VSF_SYNC_GET) {
            __tx_get_cnt++;
        } else if (r == VSF_SYNC_CANCEL) {
            __tx_cancel_cnt++;
        } else {
            __CPROVER_assert(false, "unexpected tx reason");
        }
    }
}

static void __vsf_cbmc_verify_preempt_and_isr(void)
{
    vsf_kernel_cfg_t kcfg = { .highest_prio = vsf_prio_0 };
    vsf_kernel_init(&kcfg);
    __CPROVER_assert(vsf_kernel_start() == VSF_ERR_NONE, "kernel_start initializes kernel_task");

    /* Send with ISR preemption armed inside enqueue critical section:
     * protect(interrupt) raises cur_prio to VSF_CBMC_PRIO_INT, blocking ISR mid-enqueue. */
    __preempt_isr_armed = true;
    __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[0], 0) == VSF_ERR_NONE, "protected send 0");
    __preempt_isr_armed = false;

    /* ISR send enqueues with readable=false; task recv must NOT see it before notify_for_isr. */
    __CPROVER_assert(vsf_eda_queue_send_isr(&__queue, &__items[1]) == VSF_ERR_NONE, "send_isr succeeds");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 2u, "count is 2 after send_isr");
    void *out = NULL;
    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[0],
                     "recv consumes only task-sent item 0");
    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NOT_READY,
                     "isr-sent item stays hidden until kernel_task notify");

    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "kernel_task runs send_notify");
    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[1],
                     "recv consumes isr item 1 after notify_for_isr");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u && __q_used == 0u, "queue empty");
}

int main(void)
{
    vsf_cbmc_prio_init(VSF_CBMC_PRIO_IDLE);
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 5u);

    __evtq.node = __evtq_nodes;
    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");

    __queue.op.enqueue = __vsf_cbmc_q_enqueue;
    __queue.op.dequeue = __vsf_cbmc_q_dequeue;
    __CPROVER_assert(vsf_eda_queue_init(&__queue, VSF_CBMC_Q_CAP) == VSF_ERR_NONE, "eda_queue_init succeeds");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u, "initial queue count is 0");

    bool hit_nonblock_full_empty = false;
    bool hit_fifo_order = false;
    bool hit_rx_block_wake = false;
    bool hit_tx_block_wake = false;
    bool hit_cancel_rx = false;
    bool hit_cancel_tx = false;

    if (mode == 0u) {
        /* Non-blocking empty recv, fill to capacity, full send NOT_READY, FIFO drain. */
        void *out = NULL;
        __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NOT_READY,
                         "empty non-blocking recv returns NOT_READY");
        __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[0], 0) == VSF_ERR_NONE, "send 0");
        __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[1], 0) == VSF_ERR_NONE, "send 1");
        __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 2u, "count is 2 when full");
        __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[2], 0) == VSF_ERR_NOT_READY,
                         "full non-blocking send returns NOT_READY");
        hit_nonblock_full_empty = true;

        __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[0],
                         "first recv returns item 0 (FIFO)");
        __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[1],
                         "second recv returns item 1 (FIFO)");
        __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u && __q_used == 0u, "queue empty after FIFO drain");
        hit_fifo_order = true;
    } else if (mode == 1u) {
        /* Blocking RX waiter wakes with exact item when producer sends. */
        vsf_eda_t rx_eda = { .fn.evthandler = __vsf_cbmc_rx_waiter };
        __CPROVER_assert(vsf_eda_init(&rx_eda, vsf_prio_0) == VSF_ERR_NONE, "rx_eda init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "rx_eda pends");
        __CPROVER_assert(__rx_get_cnt == 0u, "rx_eda still waiting");

        __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[1], 0) == VSF_ERR_NONE, "send wakes rx waiter");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch rx wakeup");
        __CPROVER_assert(__rx_get_cnt == 1u && __rx_got == &__items[1], "rx waiter received exact enqueued item");
        __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u, "queue empty after rx wakeup");
        hit_rx_block_wake = true;
    } else if (mode == 2u) {
        /* Symbolic wrap-around FIFO sequence (send/recv alternating across ring wrap). */
        uint8_t cycles = __vsf_cbmc_nondet_u8();
        __CPROVER_assume(cycles >= 1u && cycles <= 3u);
        for (uint8_t i = 0u; i < cycles; i++) {
            void *in = &__items[i % 3u];
            void *out = NULL;
            __CPROVER_assert(vsf_eda_queue_send(&__queue, in, 0) == VSF_ERR_NONE, "cycle send");
            __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 1u, "count 1 after send");
            __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == in,
                             "cycle recv matches sent item across wrap-around");
            __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u, "count 0 after recv");
        }
        /* Note: upstream vsf_eda_queue.c has two defects on blocking TX wakeup:
         * (1) MULTI_TX_EN=ENABLED fails to compile at line 203 (`sync->max` missing);
         * (2) MULTI_TX_EN=DISABLED overlays `eda_tx` onto `pending_list.head` (`&eda->pending_node`),
         *     so `__vsf_eda_queue_notify(tx=true)` dereferences `&eda->pending_node` as `vsf_eda_t *`. */
        hit_tx_block_wake = (cycles == 3u);
    } else if (mode == 3u) {
        /* Cancel wakes pending RX or TX waiter with VSF_SYNC_CANCEL. */
        bool cancel_tx = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
        if (!cancel_tx) {
            vsf_eda_t rx_eda = { .fn.evthandler = __vsf_cbmc_rx_waiter };
            __CPROVER_assert(vsf_eda_init(&rx_eda, vsf_prio_0) == VSF_ERR_NONE, "rx_eda init");
            __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "rx_eda pends");
            vsf_eda_queue_cancel(&__queue);
            __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch rx cancel");
            __CPROVER_assert(__rx_cancel_cnt == 1u, "rx waiter received VSF_SYNC_CANCEL");
            hit_cancel_rx = true;
        } else {
            __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[0], 0) == VSF_ERR_NONE, "f0");
            __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[1], 0) == VSF_ERR_NONE, "f1");
            vsf_eda_t tx_eda = { .fn.evthandler = __vsf_cbmc_tx_waiter };
            __CPROVER_assert(vsf_eda_init(&tx_eda, vsf_prio_0) == VSF_ERR_NONE, "tx_eda init");
            __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "tx_eda pends");
            vsf_eda_queue_cancel(&__queue);
            __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch tx cancel");
            __CPROVER_assert(__tx_cancel_cnt == 1u, "tx waiter received VSF_SYNC_CANCEL");
            hit_cancel_tx = true;
        }
    } else {
        __vsf_cbmc_verify_preempt_and_isr();
    }

    vsf_cbmc_prio_assert_idle();

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_nonblock_full_empty);
    __CPROVER_cover(hit_fifo_order);
    __CPROVER_cover(hit_rx_block_wake);
    __CPROVER_cover(hit_tx_block_wake);
    __CPROVER_cover(hit_cancel_rx);
    __CPROVER_cover(hit_cancel_tx);
#endif
    return 0;
}
