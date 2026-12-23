/* @cbmc-json {"name": "vsf_eda_bmpevt_bugs", "group": "kernel", "sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_BMPEVT=1", "-std=gnu11"], "unwind": 2, "cfg": "edge", "lower_plooc": true} */
/* Direct-link CBMC proof for PR #379 (real kernel/__eda/vsf_eda_bmpevt.c via kernel/vsf_eda.c,
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c):
 * proves bitwise & selective cancel mask check and saved pending_node.next traversal
 * across pender removal during VSF_EVT_SYNC_CANCEL and VSF_EVT_SYNC_POLL. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

enum {
    VSF_CBMC_EVTQ_BITS = 3,
    VSF_CBMC_EVTQ_SIZE = 1u << VSF_CBMC_EVTQ_BITS,
};

typedef struct vsf_cbmc_bmp_waiter_t {
    vsf_eda_t eda;
    vsf_bmpevt_pender_t pender;
} vsf_cbmc_bmp_waiter_t;

static vsf_evt_node_t __evtq_nodes[VSF_CBMC_EVTQ_SIZE];
static vsf_evtq_t __evtq;
static vsf_bmpevt_t __bmpevt;
static vsf_cbmc_bmp_waiter_t __w0;
static vsf_cbmc_bmp_waiter_t __w1;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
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

static void __vsf_cbmc_enqueue_waiter(vsf_cbmc_bmp_waiter_t *w, uint32_t mask)
{
    w->pender.mask = mask;
    w->pender.op = VSF_BMPEVT_OR;
    w->pender.eda_pending = &w->eda;
    vsf_evtq_on_eda_init(&w->eda);
    vsf_dlist_init_node(vsf_eda_t, pending_node, &w->eda);
    vsf_dlist_add_to_tail(vsf_eda_t, pending_node, &__bmpevt.pending_list, &w->eda);
}

static vsf_sync_reason_t __vsf_cbmc_poll_as(vsf_cbmc_bmp_waiter_t *w, vsf_evt_t evt)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    __evtq.cur.eda = &w->eda;
    __evtq.cur.evt = evt;
    vsf_sync_reason_t r = vsf_eda_bmpevt_poll(&__bmpevt, &w->pender, evt);
    __evtq.cur.eda = NULL;
    __evtq.cur.evt = VSF_EVT_INVALID;
    __vsf_set_cur_evtq(old);
    return r;
}

int main(void)
{
    uint8_t mode = 0u;
    __CPROVER_havoc_object(&mode);
    __CPROVER_assume(mode < 3u);

    __evtq.node = __evtq_nodes;
    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
    __bmpevt.auto_reset = 0u;
    __bmpevt.adapters = NULL;
    __CPROVER_assert(vsf_eda_bmpevt_init(&__bmpevt, 0u) == VSF_ERR_NONE, "bmpevt_init succeeds");

    __vsf_cbmc_enqueue_waiter(&__w0, 0x01u);
    __vsf_cbmc_enqueue_waiter(&__w1, 0x02u);

    vsf_evt_t evt = (mode == 2u) ? VSF_EVT_SYNC_POLL : VSF_EVT_SYNC_CANCEL;
    if (mode == 0u) {
        /* Selective cancel: cancelling bit 1 must NOT cancel waiter on bit 0. */
        __bmpevt.cancelled_value = 0x02u;
        __bmpevt.state.bits.is_cancelling = true;
    } else if (mode == 1u) {
        /* Matching cancel removes w0, yet still forwards VSF_EVT_SYNC_CANCEL via saved next to w1. */
        __bmpevt.cancelled_value = 0x01u;
        __bmpevt.state.bits.is_cancelling = true;
    } else {
        /* Matching poll removes w0, yet still forwards VSF_EVT_SYNC_POLL via saved next to w1. */
        __bmpevt.value = 0x03u;
        __bmpevt.state.bits.is_polling = true;
    }

    vsf_sync_reason_t r0 = __vsf_cbmc_poll_as(&__w0, evt);
    __CPROVER_assert(!vsf_evtq_is_empty(&__evtq), "w0 poll forwards event to trailing waiter w1");
    vsf_evt_node_t *fwd = &__evtq.node[__evtq.head];
    __evtq.head = (uint_fast8_t)((__evtq.head + 1u) & (VSF_CBMC_EVTQ_SIZE - 1u));
    __CPROVER_assert(fwd->eda == &__w1.eda && fwd->evt == evt,
                     "forwarded event targets w1 with matching evt");
    __w1.eda.evt_cnt--;
    __CPROVER_assert(vsf_evtq_is_empty(&__evtq), "only w1 was queued after w0");

    vsf_sync_reason_t r1 = __vsf_cbmc_poll_as(&__w1, fwd->evt);

    if (mode == 0u) {
        __CPROVER_assert(r0 == VSF_SYNC_PENDING, "bitwise & keeps non-matching w0 pending");
        __CPROVER_assert(r1 == VSF_SYNC_CANCEL, "matching w1 cancels cleanly");
        __CPROVER_assert(__bmpevt.pending_list.head == &__w0.eda.pending_node, "w0 stays head");
    } else if (mode == 1u) {
        __CPROVER_assert(r0 == VSF_SYNC_CANCEL, "w0 cancels cleanly");
        __CPROVER_assert(r1 == VSF_SYNC_PENDING,
                         "w1 receives forwarded VSF_EVT_SYNC_CANCEL after w0 removal");
        __CPROVER_assert(__bmpevt.pending_list.head == &__w1.eda.pending_node, "w1 stays head");
    } else {
        __CPROVER_assert(r0 == VSF_SYNC_GET, "w0 wakes cleanly");
        __CPROVER_assert(r1 == VSF_SYNC_GET,
                         "w1 receives forwarded VSF_EVT_SYNC_POLL after w0 removal");
        __CPROVER_assert(__bmpevt.pending_list.head == NULL, "pending_list empty");
    }

    return 0;
}
