/* @cbmc-json {"name": "vsf_teda_requeue", "group": "kernel", "sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_KERNEL=1", "-DVSF_CBMC_USE_TIMER=1"], "unwind": 2, "cfg": "core"} */
/* Direct-link CBMC proof for PR #361 (real kernel/vsf_eda.c, kernel/vsf_evtq_array.c,
 * and utilities/template/vsf_list.c):
 * verifies that when vsf_eda_post_evt(&teda->use_as__vsf_eda_t, VSF_EVT_TIMER) fails inside
 * __vsf_kernel_evthandler (because is_limitted && evt_cnt > 0), the timer is re-enqueued
 * at tick + 1 instead of dropping the timeout, and delivers VSF_SYNC_TIMEOUT once drained. */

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
static vsf_systimer_tick_t __mock_tick = 1000u;

static vsf_sync_t __sync;
static vsf_teda_t __waiter;
static uint8_t __timeout_seen = 0u;
static vsf_sync_reason_t __timeout_reason = VSF_SYNC_FAIL;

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

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return __mock_tick;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return (int64_t)(__mock_tick - due) >= 0;
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_set_cur_evtq")
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *evtq);
extern vsf_err_t vsf_kernel_start(void);

static void __vsf_cbmc_dispatch_one(void)
{
    __CPROVER_assert(!vsf_evtq_is_empty(&__evtq), "evtq has pending event");
    vsf_evt_node_t *node = &__evtq.node[__evtq.head];
    __evtq.head = (uint_fast8_t)((__evtq.head + 1u) & (VSF_CBMC_EVTQ_SIZE - 1u));
    vsf_eda_t *eda = node->eda;
    vsf_evt_t evt = node->evt;
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    __evtq.cur.eda = eda;
    __evtq.cur.evt = evt;
    __evtq.cur.msg = (uintptr_t)node->msg;
    eda->fn.evthandler(eda, evt);
    __evtq.cur.eda = NULL;
    __evtq.cur.evt = VSF_EVT_INVALID;
    __evtq.cur.msg = (uintptr_t)NULL;
    eda->evt_cnt--;
    __vsf_set_cur_evtq(old);
}

static void __vsf_cbmc_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_sync_decrease(&__sync, 10);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "waiter pends with timeout");
    } else if (evt == VSF_EVT_TIMER) {
        __timeout_reason = vsf_eda_sync_get_reason(&__sync, evt);
        __timeout_seen++;
    }
}

int main(void)
{
    __mock_tick = 1000u;
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);

    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __evtq.node = __evtq_nodes;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
    __CPROVER_assert(vsf_kernel_start() == VSF_ERR_NONE, "vsf_kernel_start succeeds");
    __vsf_cbmc_dispatch_one();

    __CPROVER_assert(vsf_eda_sync_init(&__sync, 0u, 1u) == VSF_ERR_NONE, "sync_init succeeds");
    __waiter.use_as__vsf_eda_t.fn.evthandler = __vsf_cbmc_waiter_handler;
    __waiter.use_as__vsf_eda_t.priority = vsf_prio_0;
    __CPROVER_assert(vsf_eda_init(&__waiter.use_as__vsf_eda_t, vsf_prio_0) == VSF_ERR_NONE, "waiter init");
    __vsf_cbmc_dispatch_one();
    __CPROVER_assert(__waiter.use_as__vsf_eda_t.flag.state.is_timed, "waiter timer is armed");
    __CPROVER_assert(__waiter.use_as__vsf_eda_t.flag.state.is_limitted, "waiter is_limitted set");
    __CPROVER_assert(__waiter.due == 1010u, "initial due is 1010");

    /* Tick becomes due while waiter holds a forced foreign event (evt_cnt == 1 && is_limitted),
     * causing vsf_eda_post_evt(VSF_EVT_TIMER) to fail inside __vsf_kernel_evthandler. */
    __mock_tick = 1012u;
    vsf_systimer_on_tick();
    __CPROVER_assert(__vsf_eda_post_evt_ex(&__waiter.use_as__vsf_eda_t, VSF_EVT_USER, true) == VSF_ERR_NONE,
                     "force-post foreign event onto waiter");
    __vsf_cbmc_dispatch_one();
    __CPROVER_assert(__waiter.use_as__vsf_eda_t.flag.state.is_timed,
                     "failed VSF_EVT_TIMER post re-arms timer instead of dropping");
    __CPROVER_assert(__waiter.due == 1013u, "requeued timer due is tick + 1");

    /* Drain foreign user event (waiter.evt_cnt -> 0), then advance tick to fire requeued timer. */
    __vsf_cbmc_dispatch_one();
    __CPROVER_assert(__waiter.use_as__vsf_eda_t.evt_cnt == 0u, "foreign event drained");
    __CPROVER_assert(__timeout_seen == 0u, "timer event not yet delivered");

    __mock_tick = 1013u;
    vsf_systimer_on_tick();
    __vsf_cbmc_dispatch_one();
    __vsf_cbmc_dispatch_one();
    __CPROVER_assert(__timeout_seen == 1u, "requeued VSF_EVT_TIMER delivered without dropping");
    __CPROVER_assert(__timeout_reason == VSF_SYNC_TIMEOUT, "waiter receives VSF_SYNC_TIMEOUT");
    __CPROVER_assert(!__waiter.use_as__vsf_eda_t.flag.state.is_timed, "timer disarmed after delivery");

    return 0;
}
