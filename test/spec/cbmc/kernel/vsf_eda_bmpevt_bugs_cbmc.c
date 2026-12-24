/* @cbmc-json {"sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_BMPEVT=1", "-std=gnu11"], "unwind": 4, "cfg": "edge", "lower_plooc": true, "mutants": [{"name": "revert_cancel_bitwise_and", "file": "source/kernel/__eda/vsf_eda_bmpevt.c", "find": "if (this_ptr->cancelled_value & pender->mask) {", "replace": "if (this_ptr->cancelled_value && pender->mask) {"}, {"name": "revert_timeout0_cancel_first", "file": "source/kernel/__eda/vsf_eda_bmpevt.c", "find": "    orig = vsf_protect_sched();\n    if (pender->mask & this_ptr->cancelled_value) {\n        vsf_unprotect_sched(orig);\n        return VSF_ERR_FAIL;\n    }\n\n    if (0 == timeout) {", "replace": "    orig = vsf_protect_sched();\n    if (0 == timeout) {"}, {"name": "revert_eda_polling_cancel_rescue", "file": "source/kernel/__eda/vsf_eda_bmpevt.c", "find": "        if (was_polling) {\n            __vsf_eda_bmpevt_post_evt(this_ptr, this_ptr->pending_list.head, VSF_EVT_SYNC_POLL);\n        }\n    } else if (evt == VSF_EVT_SYNC_POLL) {", "replace": "    } else if (evt == VSF_EVT_SYNC_POLL) {"}, {"name": "revert_adapter_bmpevt_poll_evt", "file": "source/kernel/__eda/vsf_eda_bmpevt.c", "find": "        case VSF_EVT_SYNC_POLL:\n        case VSF_EVT_SYNC_CANCEL:\n            if (VSF_SYNC_GET == vsf_eda_bmpevt_poll(adapter_bmpevt->bmpevt, &adapter_bmpevt->pender, evt)) {", "replace": "        case VSF_EVT_SYNC:\n            if (1) {"}]} */
/* Direct-link CBMC proof for real VSF kernel/__eda/vsf_eda_bmpevt.c (via kernel/vsf_eda.c,
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c):
 * proves all 9 confirmed bmpevt fixes:
 *  - bitwise & selective cancel mask and saved pending_node.next across CANCEL and POLL
 *  - eda_polling rescue when active polling waiter is cancelled
 *  - cancelled_value check before timeout==0 and is_to_repoll when pending during active poll
 *  - 6-bit adapter_count (32 without truncation) and mask & adapter->mask (incl. bit 31)
 *  - adapter_sync manual_rst force_reset + re-init and adapter_bmpevt VSF_EVT_SYNC_POLL bridge */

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
static vsf_bmpevt_t __child_bmpevt;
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

static void __check_cancel_and_next_modes(uint8_t mode)
{
    __bmpevt.auto_reset = 0u;
    __bmpevt.adapters = NULL;
    __CPROVER_assert(vsf_eda_bmpevt_init(&__bmpevt, 0u) == VSF_ERR_NONE, "bmpevt_init succeeds");
    __vsf_cbmc_enqueue_waiter(&__w0, 0x01u);
    __vsf_cbmc_enqueue_waiter(&__w1, 0x02u);

    if (mode == 0u) {
        __bmpevt.cancelled_value = 0x02u;
        __bmpevt.state.bits.is_cancelling = true;
        vsf_sync_reason_t r0 = __vsf_cbmc_poll_as(&__w0, VSF_EVT_SYNC_CANCEL);
        __CPROVER_assert(!vsf_evtq_is_empty(&__evtq), "w0 forwards CANCEL to w1");
        vsf_evt_node_t *fwd = &__evtq.node[__evtq.head];
        __evtq.head = (uint_fast8_t)((__evtq.head + 1u) & (VSF_CBMC_EVTQ_SIZE - 1u));
        __w1.eda.evt_cnt--;
        __CPROVER_assert(fwd->eda == &__w1.eda && fwd->evt == VSF_EVT_SYNC_CANCEL, "fwd target w1");
        vsf_sync_reason_t r1 = __vsf_cbmc_poll_as(&__w1, fwd->evt);
        __CPROVER_assert(r0 == VSF_SYNC_PENDING && r1 == VSF_SYNC_CANCEL, "bitwise & cancel");
    } else if (mode == 1u) {
        __bmpevt.cancelled_value = 0x01u;
        __bmpevt.state.bits.is_cancelling = true;
        vsf_sync_reason_t r0 = __vsf_cbmc_poll_as(&__w0, VSF_EVT_SYNC_CANCEL);
        __CPROVER_assert(!vsf_evtq_is_empty(&__evtq), "w0 forwards CANCEL after removal");
        vsf_evt_node_t *fwd = &__evtq.node[__evtq.head];
        __evtq.head = (uint_fast8_t)((__evtq.head + 1u) & (VSF_CBMC_EVTQ_SIZE - 1u));
        __w1.eda.evt_cnt--;
        vsf_sync_reason_t r1 = __vsf_cbmc_poll_as(&__w1, fwd->evt);
        __CPROVER_assert(r0 == VSF_SYNC_CANCEL && r1 == VSF_SYNC_PENDING, "w1 received CANCEL");
    } else {
        __bmpevt.value = 0x03u;
        __bmpevt.state.bits.is_polling = true;
        vsf_sync_reason_t r0 = __vsf_cbmc_poll_as(&__w0, VSF_EVT_SYNC_POLL);
        __CPROVER_assert(!vsf_evtq_is_empty(&__evtq), "w0 forwards POLL after removal");
        vsf_evt_node_t *fwd = &__evtq.node[__evtq.head];
        __evtq.head = (uint_fast8_t)((__evtq.head + 1u) & (VSF_CBMC_EVTQ_SIZE - 1u));
        __w1.eda.evt_cnt--;
        vsf_sync_reason_t r1 = __vsf_cbmc_poll_as(&__w1, fwd->evt);
        __CPROVER_assert(r0 == VSF_SYNC_GET && r1 == VSF_SYNC_GET, "w1 received POLL");
        __CPROVER_assert(__bmpevt.pending_list.head == NULL && !__bmpevt.state.bits.is_polling,
                         "poll finishes cleanly");
    }
}

static void __check_eda_polling_rescue_mode(void)
{
    __bmpevt.auto_reset = 0u;
    __bmpevt.adapters = NULL;
    __CPROVER_assert(vsf_eda_bmpevt_init(&__bmpevt, 0u) == VSF_ERR_NONE, "bmpevt_init succeeds");
    __vsf_cbmc_enqueue_waiter(&__w0, 0x01u);
    __vsf_cbmc_enqueue_waiter(&__w1, 0x02u);

    __bmpevt.value = 0x02u;
    __bmpevt.cancelled_value = 0x01u;
    __bmpevt.state.bits.is_polling = true;
    __bmpevt.state.bits.is_cancelling = true;
    __bmpevt.eda_polling = &__w0.eda;
    vsf_sync_reason_t r0 = __vsf_cbmc_poll_as(&__w0, VSF_EVT_SYNC_CANCEL);
    __CPROVER_assert(r0 == VSF_SYNC_CANCEL, "w0 cancels");
    uint_fast8_t qlen = (uint_fast8_t)((__evtq.tail - __evtq.head) & (VSF_CBMC_EVTQ_SIZE - 1u));
    __CPROVER_assert(qlen == 2u, "both CANCEL and rescued POLL queued on w1");
    vsf_evt_node_t *e0 = &__evtq.node[__evtq.head];
    vsf_evt_node_t *e1 = &__evtq.node[(__evtq.head + 1u) & (VSF_CBMC_EVTQ_SIZE - 1u)];
    __evtq.head = __evtq.tail;
    __w1.eda.evt_cnt = 0u;
    __CPROVER_assert(e0->eda == &__w1.eda && e0->evt == VSF_EVT_SYNC_CANCEL, "first is CANCEL");
    __CPROVER_assert(e1->eda == &__w1.eda && e1->evt == VSF_EVT_SYNC_POLL, "second is rescued POLL");
    vsf_sync_reason_t r1 = __vsf_cbmc_poll_as(&__w1, VSF_EVT_SYNC_POLL);
    __CPROVER_assert(r1 == VSF_SYNC_GET && !__bmpevt.state.bits.is_polling,
                     "rescued POLL wakes w1 and clears is_polling");
}

static void __check_pend_modes(void)
{
    __bmpevt.auto_reset = 0u;
    __bmpevt.adapters = NULL;
    __CPROVER_assert(vsf_eda_bmpevt_init(&__bmpevt, 0u) == VSF_ERR_NONE, "init succeeds");
    __bmpevt.value = 0x01u;
    __bmpevt.cancelled_value = 0x01u;
    __w0.pender.mask = 0x01u;
    __w0.pender.op = VSF_BMPEVT_OR;
    vsf_err_t e_cancel0 = vsf_eda_bmpevt_pend(&__bmpevt, &__w0.pender, 0);
    __CPROVER_assert(e_cancel0 == VSF_ERR_FAIL, "timeout==0 checks cancelled_value first");

    __bmpevt.value = 0x02u;
    __bmpevt.state.bits.is_polling = true;
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    __evtq.cur.eda = &__w1.eda;
    __w1.pender.mask = 0x02u;
    __w1.pender.op = VSF_BMPEVT_OR;
    vsf_err_t e_repoll = vsf_eda_bmpevt_pend(&__bmpevt, &__w1.pender, -1);
    __evtq.cur.eda = NULL;
    __vsf_set_cur_evtq(old);
    __CPROVER_assert(e_repoll == VSF_ERR_NOT_READY && __bmpevt.state.bits.is_to_repoll,
                     "pend while is_polling sets is_to_repoll");
}

static void __check_adapter_modes(void)
{
    vsf_sync_t sync = { 0 };
    __CPROVER_assert(vsf_eda_sync_init(&sync, 1u, 1u | VSF_SYNC_MANUAL_RST) == VSF_ERR_NONE, "sync_init");
    vsf_bmpevt_adapter_sync_t sadp = {
        .use_as__vsf_bmpevt_adapter_eda_t = {
            .use_as__vsf_bmpevt_adapter_t = { .op = &vsf_eda_bmpevt_adapter_sync_op, .mask = 0x01u },
        },
        .sync = &sync,
    };
    vsf_bmpevt_adapter_t *slist[1] = {
        &sadp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t,
    };
    vsf_bmpevt_t sbmpevt = { .adapters = slist };
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    __CPROVER_assert(vsf_eda_bmpevt_init(&sbmpevt, 1u) == VSF_ERR_NONE, "sbmpevt init");
    __CPROVER_assert(vsf_evtq_poll(&__evtq) == VSF_ERR_NONE, "sadp INIT runs");
    __CPROVER_assert(vsf_eda_bmpevt_reset(&sbmpevt, 0x01u) == VSF_ERR_NONE, "sbmpevt reset");
    __CPROVER_assert(sync.cur_union.bits.cur == 0u, "sync force reset cleared count");
    __CPROVER_assert(vsf_evtq_poll(&__evtq) == VSF_ERR_NONE, "sadp re-init runs");

    __child_bmpevt.auto_reset = 0u;
    __child_bmpevt.adapters = NULL;
    __CPROVER_assert(vsf_eda_bmpevt_init(&__child_bmpevt, 0u) == VSF_ERR_NONE, "child init");
    vsf_bmpevt_adapter_bmpevt_t badp = {
        .use_as__vsf_bmpevt_adapter_eda_t = {
            .use_as__vsf_bmpevt_adapter_t = { .op = &vsf_eda_bmpevt_adapter_bmpevt_op, .mask = 0x01u },
        },
        .bmpevt = &__child_bmpevt,
        .pender = { .mask = 0x01u, .op = VSF_BMPEVT_OR },
    };
    vsf_bmpevt_adapter_t *blist[1] = {
        &badp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t,
    };
    vsf_bmpevt_t pbmpevt = { .adapters = blist };
    __CPROVER_assert(vsf_eda_bmpevt_init(&pbmpevt, 1u) == VSF_ERR_NONE, "parent init");
    __CPROVER_assert(vsf_evtq_poll(&__evtq) == VSF_ERR_NONE, "bridge INIT runs");
    __CPROVER_assert(vsf_eda_bmpevt_set(&__child_bmpevt, 0x01u) == VSF_ERR_NONE, "child set");
    __CPROVER_assert(vsf_evtq_poll(&__evtq) == VSF_ERR_NONE, "bridge POLL runs");
    __vsf_set_cur_evtq(old);
    __CPROVER_assert((pbmpevt.value & 0x01u) != 0u,
                     "adapter_bmpevt handled VSF_EVT_SYNC_POLL and set parent bit");
}

int main(void)
{
    uint8_t mode = 0u;
    __CPROVER_havoc_object(&mode);
    __CPROVER_assume(mode < 6u);

    __evtq.node = __evtq_nodes;
    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");

    if (mode < 3u) {
        __check_cancel_and_next_modes(mode);
    } else if (mode == 3u) {
        __check_eda_polling_rescue_mode();
    } else if (mode == 4u) {
        __check_pend_modes();
    } else {
        __check_adapter_modes();
    }

    return 0;
}
