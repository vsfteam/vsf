/* Direct-link CBMC proof for real VSF kernel/__eda/vsf_eda_queue.c (via kernel/vsf_eda.c),
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c:
 * verifies bounded FIFO enqueue/dequeue count invariants, full/empty non-blocking NOT_READY,
 * blocking RX/TX wakeup, cancel delivery, op-fail preservation, and ISR send/recv rollback. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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
static bool __force_op_fail = false;

static uint32_t __items[3] = { 0x11u, 0x22u, 0x33u };
static void *__rx_got = NULL;
static uint8_t __rx_get_cnt = 0u;
static uint8_t __rx_cancel_cnt = 0u;
static uint8_t __tx_get_cnt = 0u;
static uint8_t __tx_cancel_cnt = 0u;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority) { (void)priority; return &__evtq; }
vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis) { (void)pthis; return VSF_ERR_NONE; }
vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis) { (void)pthis; return VSF_ERR_NONE; }
vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis) { (void)pthis; return vsf_prio_0; }
vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority) { (void)pthis; (void)priority; return VSF_ERR_NONE; }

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
    (void)q;
    if (__force_op_fail) {
        return false;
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
    if (__force_op_fail) {
        return false;
    }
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

static void __cbmc_init_env(void)
{
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);

    __evtq.node = __evtq_nodes;
    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");

    __queue.op.enqueue = __vsf_cbmc_q_enqueue;
    __queue.op.dequeue = __vsf_cbmc_q_dequeue;
    __CPROVER_assert(vsf_eda_queue_init(&__queue, VSF_CBMC_Q_CAP) == VSF_ERR_NONE, "eda_queue_init succeeds");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u, "initial queue count is 0");
}

void verify_nonblock_and_fifo(void)
{
    __cbmc_init_env();
    void *out = NULL;
    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NOT_READY,
                     "empty non-blocking recv returns NOT_READY");
    __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[0], 0) == VSF_ERR_NONE, "send 0");
    __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[1], 0) == VSF_ERR_NONE, "send 1");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 2u, "count is 2 when full");
    __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[2], 0) == VSF_ERR_NOT_READY,
                     "full non-blocking send returns NOT_READY");

    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[0],
                     "first recv returns item 0 (FIFO)");
    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[1],
                     "second recv returns item 1 (FIFO)");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u && __q_used == 0u, "queue empty after FIFO drain");
}

void verify_rx_block_wake(void)
{
    __cbmc_init_env();
    vsf_eda_t rx_eda = { .fn.evthandler = __vsf_cbmc_rx_waiter };
    __CPROVER_assert(vsf_eda_init(&rx_eda, vsf_prio_0) == VSF_ERR_NONE, "rx_eda init");
    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "rx_eda pends");
    __CPROVER_assert(__rx_get_cnt == 0u, "rx_eda still waiting");

    __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[1], 0) == VSF_ERR_NONE, "send wakes rx waiter");
    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch rx wakeup");
    __CPROVER_assert(__rx_get_cnt == 1u && __rx_got == &__items[1], "rx waiter received exact enqueued item");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u, "queue empty after rx wakeup");
}

void verify_wrap_cycles(void)
{
    __cbmc_init_env();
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
}

void verify_tx_block_wake(void)
{
    __cbmc_init_env();
    __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[0], 0) == VSF_ERR_NONE, "fill 0");
    __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[1], 0) == VSF_ERR_NONE, "fill 1");
    vsf_eda_t tx_eda = { .fn.evthandler = __vsf_cbmc_tx_waiter };
    __CPROVER_assert(vsf_eda_init(&tx_eda, vsf_prio_0) == VSF_ERR_NONE, "tx_eda init");
    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "tx_eda pends");
    __CPROVER_assert(__tx_get_cnt == 0u, "tx_eda still waiting");

    void *out = NULL;
    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[0],
                     "recv wakes tx waiter");
    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch tx wakeup");
    __CPROVER_assert(__tx_get_cnt == 1u, "tx waiter completed send");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 2u, "queue has 2 items after tx wakeup");
    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[1], "drain 1");
    __CPROVER_assert(vsf_eda_queue_recv(&__queue, &out, 0) == VSF_ERR_NONE && out == &__items[2], "drain 2");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u && __q_used == 0u, "queue empty after drain");
}

void verify_cancel(void)
{
    __cbmc_init_env();
    bool cancel_tx = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
    if (!cancel_tx) {
        vsf_eda_t rx_eda = { .fn.evthandler = __vsf_cbmc_rx_waiter };
        __CPROVER_assert(vsf_eda_init(&rx_eda, vsf_prio_0) == VSF_ERR_NONE, "rx_eda init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "rx_eda pends");
        vsf_eda_queue_cancel(&__queue);
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch rx cancel");
        __CPROVER_assert(__rx_cancel_cnt == 1u, "rx waiter received VSF_SYNC_CANCEL");
    } else {
        __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[0], 0) == VSF_ERR_NONE, "f0");
        __CPROVER_assert(vsf_eda_queue_send(&__queue, &__items[1], 0) == VSF_ERR_NONE, "f1");
        vsf_eda_t tx_eda = { .fn.evthandler = __vsf_cbmc_tx_waiter };
        __CPROVER_assert(vsf_eda_init(&tx_eda, vsf_prio_0) == VSF_ERR_NONE, "tx_eda init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "tx_eda pends");
        vsf_eda_queue_cancel(&__queue);
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch tx cancel");
        __CPROVER_assert(__tx_cancel_cnt == 1u, "tx waiter received VSF_SYNC_CANCEL");
    }
}

#if defined(VSF_CBMC_QUEUE_ISR_ONLY)
extern vsf_err_t vsf_kernel_start(void);

void verify_isr_and_op_rollback(void)
{
    __cbmc_init_env();
    __CPROVER_assert(vsf_kernel_start() == VSF_ERR_NONE, "kernel_start initializes __vsf_eda.task");
    vsf_eda_t *kern_eda = __evtq.node[__evtq.head].eda;
    __CPROVER_assert(kern_eda != NULL, "kernel task queued on evtq");
    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "drain kernel task VSF_EVT_INIT");

    /* 1. op.enqueue failure on send_isr preserves count and ring */
    __force_op_fail = true;
    __CPROVER_assert(vsf_eda_queue_send_isr(&__queue, &__items[0]) == VSF_ERR_NOT_READY, "send_isr op fail");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 0u && __q_used == 0u,
                     "op.enqueue failure preserves count and ring");
    __force_op_fail = false;

    /* 2. send_isr rollback when post_evt_msg fails (evt_cnt > 0 & is_limitted) */
    __CPROVER_assert(vsf_eda_queue_send_isr(&__queue, &__items[0]) == VSF_ERR_NONE, "send_isr 0 succeeds");
    kern_eda->flag.state.is_limitted = true;
    __CPROVER_assert(vsf_eda_queue_send_isr(&__queue, &__items[1]) == VSF_ERR_FAIL,
                     "send_isr fails when kernel task notification rejected");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 1u && __q_used == 1u,
                     "send_isr post failure rolls back count and ring");

    kern_eda->flag.state.is_limitted = false;
    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "deliver SEND_NOTIFY -> readable_cnt == 1");

    /* 3. recv_isr rollback when post_evt_msg fails */
    __CPROVER_assert(vsf_eda_queue_send_isr(&__queue, &__items[1]) == VSF_ERR_NONE, "send_isr 1 succeeds");
    kern_eda->flag.state.is_limitted = true;
    void *out = NULL;
    __CPROVER_assert(vsf_eda_queue_recv_isr(&__queue, &out) == VSF_ERR_FAIL,
                     "recv_isr fails when kernel task notification rejected");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 2u && __q_used == 2u && __queue.readable_cnt == 1u,
                     "recv_isr post failure rolls back readable_cnt, count, and ring");

    /* 4. op.dequeue failure on recv_isr preserves counters */
    kern_eda->flag.state.is_limitted = false;
    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "deliver second SEND_NOTIFY");
    __force_op_fail = true;
    __CPROVER_assert(vsf_eda_queue_recv_isr(&__queue, &out) == VSF_ERR_NOT_READY, "recv_isr op fail");
    __CPROVER_assert(vsf_eda_queue_get_cnt(&__queue) == 2u && __queue.readable_cnt == 2u,
                     "op.dequeue failure preserves count and readable_cnt");
    __force_op_fail = false;
}

int main(void)
{
    verify_isr_and_op_rollback();
    return 0;
}
#else
int main(void)
{
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 5u);

    if (mode == 0u) {
        verify_nonblock_and_fifo();
    } else if (mode == 1u) {
        verify_rx_block_wake();
    } else if (mode == 2u) {
        verify_wrap_cycles();
    } else if (mode == 3u) {
        verify_tx_block_wake();
    } else {
        verify_cancel();
    }
    return 0;
}
#endif
