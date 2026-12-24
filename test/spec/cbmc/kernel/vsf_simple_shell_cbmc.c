/* @cbmc-json {"sources": ["source/kernel/shell/simple/vsf_simple_bmpevt.c", "source/kernel/shell/simple/vsf_simple_task.c", "source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_SIMPLE_SHELL=1", "-std=gnu11"], "unwind": 2, "cfg": "edge", "lower_plooc": true} */
/* Direct-link CBMC proof for PR #388 (real kernel/shell/simple/vsf_simple_bmpevt.c,
 * kernel/shell/simple/vsf_simple_task.c, kernel/vsf_eda.c, kernel/vsf_evtq_array.c,
 * and utilities/template/vsf_list.c):
 * proves __vsf_bmpevt_wait_for forwards real evt and resets polling_state on timeout/cancel,
 * and __vsf_yield only exits WAIT_EVENT on VSF_EVT_YIELD. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

enum {
    VSF_CBMC_EVTQ_BITS = 3,
    VSF_CBMC_EVTQ_SIZE = 1u << VSF_CBMC_EVTQ_BITS,
};

static vsf_evt_node_t __evtq_nodes[VSF_CBMC_EVTQ_SIZE];
static vsf_evtq_t __evtq;
static vsf_systimer_tick_t __now_tick = 0u;
static vsf_bmpevt_t __bmpevt;
static vsf_bmpevt_pender_t __pender;
static vsf_teda_t __teda;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return __now_tick;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return __now_tick >= due;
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
extern vsf_err_t vsf_kernel_start(void);

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static vsf_sync_reason_t __call_wait_for_as(vsf_evt_t evt, int_fast32_t timeout)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    __evtq.cur.eda = &__teda.use_as__vsf_eda_t;
    __evtq.cur.evt = evt;
    vsf_sync_reason_t r = __vsf_bmpevt_wait_for(&__bmpevt, &__pender, timeout);
    __evtq.cur.eda = NULL;
    __evtq.cur.evt = VSF_EVT_INVALID;
    __vsf_set_cur_evtq(old);
    return r;
}

static vsf_evt_t __call_yield_as(vsf_evt_t evt)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    __evtq.cur.eda = &__teda.use_as__vsf_eda_t;
    __evtq.cur.evt = evt;
    vsf_evt_t r = __vsf_yield();
    __evtq.cur.eda = NULL;
    __evtq.cur.evt = VSF_EVT_INVALID;
    __vsf_set_cur_evtq(old);
    return r;
}

static void __init_kernel_and_eda(void)
{
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);
    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __evtq.node = __evtq_nodes;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init");
    __CPROVER_assert(vsf_kernel_start() == VSF_ERR_NONE, "kernel_start");
    /* Drain timer daemon VSF_EVT_INIT node. */
    __evtq.head = __evtq.tail;

    __bmpevt.auto_reset = 0x01u;
    __bmpevt.adapters = NULL;
    __CPROVER_assert(vsf_eda_bmpevt_init(&__bmpevt, 0u) == VSF_ERR_NONE, "bmpevt_init");
    __pender.mask = 0x01u;
    __pender.op = VSF_BMPEVT_AND;

    vsf_evtq_on_eda_init(&__teda.use_as__vsf_eda_t);
}

static void __verify_bmpevt_timeout_or_cancel(void)
{
    bool use_cancel = (__nondet_u8() & 1u) != 0u;
    vsf_eda_t *eda = &__teda.use_as__vsf_eda_t;

    vsf_sync_reason_t r0 = __call_wait_for_as(VSF_EVT_INIT, 10);
    __CPROVER_assert(r0 == VSF_SYNC_PENDING, "first wait_for pends");
    __CPROVER_assert(vsf_eda_polling_state_get(eda), "polling_state enters POLL");

    vsf_evt_t evt = use_cancel ? VSF_EVT_SYNC_CANCEL : VSF_EVT_TIMER;
    if (use_cancel) {
        __bmpevt.cancelled_value = 0x01u;
        __bmpevt.state.bits.is_cancelling = true;
    } else {
        __now_tick = 20u;
    }

    vsf_sync_reason_t r1 = __call_wait_for_as(evt, 10);
    __CPROVER_assert(r1 == (use_cancel ? VSF_SYNC_CANCEL : VSF_SYNC_TIMEOUT),
                     "wait_for passes real evt and returns TIMEOUT or CANCEL");
    __CPROVER_assert(!vsf_eda_polling_state_get(eda),
                     "polling_state resets to PEND after timeout or cancel");

    /* Verify second blocking wait starts cleanly from PEND state and gets bit on SYNC_POLL. */
    __bmpevt.cancelled_value = 0u;
    __bmpevt.state.bits.is_cancelling = false;
    __bmpevt.value = 0x01u;
    vsf_sync_reason_t r2 = __call_wait_for_as(VSF_EVT_USER, -1);
    __CPROVER_assert(r2 == VSF_SYNC_PENDING, "second wait enters PEND->POLL");
    __CPROVER_assert(vsf_eda_polling_state_get(eda), "polling_state enters POLL on second wait");
    vsf_sync_reason_t r3 = __call_wait_for_as(VSF_EVT_SYNC_POLL, -1);
    __CPROVER_assert(r3 == VSF_SYNC_GET, "second wait succeeds on SYNC_POLL");
    __CPROVER_assert(!vsf_eda_polling_state_get(eda), "polling_state resets to PEND");
}

static void __verify_bmpevt_neg_timeout_guard(void)
{
    vsf_eda_t *eda = &__teda.use_as__vsf_eda_t;
    __CPROVER_assert(__call_wait_for_as(VSF_EVT_INIT, -1) == VSF_SYNC_PENDING, "pend -1");
    __CPROVER_assert(vsf_eda_polling_state_get(eda), "polling_state POLL");

    __CPROVER_assert(__call_wait_for_as(VSF_EVT_USER, -1) == VSF_SYNC_PENDING,
                     "negative timeout ignores non-poll event");
    __CPROVER_assert(vsf_eda_polling_state_get(eda), "polling_state remains POLL");

    __bmpevt.value = 0x01u;
    __CPROVER_assert(__call_wait_for_as(VSF_EVT_SYNC_POLL, -1) == VSF_SYNC_GET,
                     "SYNC_POLL completes infinite wait");
    __CPROVER_assert(!vsf_eda_polling_state_get(eda), "polling_state resets to PEND");
}

static void __verify_yield_evt_check(void)
{
    vsf_eda_t *eda = &__teda.use_as__vsf_eda_t;
    vsf_evt_t stray = ((__nondet_u8() & 1u) != 0u) ? VSF_EVT_USER : VSF_EVT_TIMER;

    __CPROVER_assert(__call_yield_as(VSF_EVT_INIT) == VSF_EVT_NONE,
                     "initial __vsf_yield returns VSF_EVT_NONE");
    __CPROVER_assert(vsf_eda_polling_state_get(eda), "polling_state enters WAIT_EVENT");
    __CPROVER_assert(!vsf_evtq_is_empty(&__evtq), "yield enqueues VSF_EVT_YIELD");
    vsf_evt_node_t *q = &__evtq.node[__evtq.head];
    __CPROVER_assert(q->eda == eda && q->evt == VSF_EVT_YIELD, "queued VSF_EVT_YIELD");

    /* Stray non-yield event must NOT prematurely satisfy __vsf_yield. */
    __CPROVER_assert(__call_yield_as(stray) == VSF_EVT_NONE,
                     "non-yield event returns VSF_EVT_NONE");
    __CPROVER_assert(vsf_eda_polling_state_get(eda),
                     "polling_state stays WAIT_EVENT on non-yield event");

    /* Actual VSF_EVT_YIELD completes yield and clears polling_state. */
    __evtq.head = (uint_fast8_t)((__evtq.head + 1u) & (VSF_CBMC_EVTQ_SIZE - 1u));
    eda->evt_cnt--;
    __CPROVER_assert(__call_yield_as(VSF_EVT_YIELD) == VSF_EVT_YIELD,
                     "VSF_EVT_YIELD returns VSF_EVT_YIELD");
    __CPROVER_assert(!vsf_eda_polling_state_get(eda), "polling_state resets to YIELD");
}

int main(void)
{
    uint8_t mode = __nondet_u8();
    __CPROVER_assume(mode < 3u);
    __init_kernel_and_eda();

    if (mode == 0u) {
        __verify_bmpevt_timeout_or_cancel();
    } else if (mode == 1u) {
        __verify_bmpevt_neg_timeout_guard();
    } else {
        __verify_yield_evt_check();
    }
    return 0;
}
