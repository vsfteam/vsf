/* @cbmc-json {"sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_list.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_KERNEL=1", "-DVSF_CBMC_USE_TIMER=1", "-DVSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY=ENABLED", "-std=gnu11"], "unwind": 3, "cfg": "core", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF kernel/__eda/vsf_eda_sync.c (via vsf_eda.c),
 * kernel/vsf_evtq_list.c, and utilities/template/vsf_list.c:
 * proves cross-EDA sync timeout arming when target !eda->is_ready under
 * __VSF_OS_CFG_EVTQ_LIST (vsf_teda_set_timer_ex vs deferred is_to_set_due). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

static vsf_evtq_t __evtq;
static vsf_evt_node_t __node_pool[2];
static bool __node_used[2];
static vsf_systimer_tick_t __mock_tick = 500u;
static vsf_sem_t __sem;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority) { (void)priority; return &__evtq; }
vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis) { (void)pthis; return VSF_ERR_NONE; }
vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis) { (void)pthis; return VSF_ERR_NONE; }
vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis) { (void)pthis; return vsf_prio_0; }
vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority) { (void)pthis; (void)priority; return VSF_ERR_NONE; }

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    for (uint32_t i = 0u; i < 2u; i++) {
        if (!__node_used[i]) {
            __node_used[i] = true;
            __node_pool[i].next = NULL;
            return &__node_pool[i];
        }
    }
    return NULL;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    for (uint32_t i = 0u; i < 2u; i++) {
        if (node == &__node_pool[i]) {
            __node_used[i] = false;
            return;
        }
    }
}

void vsf_kernel_err_report(enum vsf_kernel_error_t err)
{
    (void)err;
    __CPROVER_assert(false, "unexpected vsf_kernel_err_report");
}

vsf_systimer_tick_t vsf_systimer_get(void) { return __mock_tick; }
bool vsf_systimer_is_due(vsf_systimer_tick_t due) { return (int64_t)(__mock_tick - due) >= 0; }

static void __waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    (void)evt;
}

int main(void)
{
    uint8_t ready_flag;
    __CPROVER_havoc_object(&ready_flag);
    __CPROVER_assume(ready_flag < 2u);

    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
    __CPROVER_assert(vsf_eda_sem_init(&__sem, 0u, 1u) == VSF_ERR_NONE, "sem_init succeeds");

    vsf_teda_t waiter = { 0 };
    waiter.use_as__vsf_eda_t.fn.evthandler = __waiter_handler;
    waiter.use_as__vsf_eda_t.priority = vsf_prio_0;
    waiter.use_as__vsf_eda_t.is_ready = (ready_flag != 0u);

    __CPROVER_assert(
        vsf_eda_sync_decrease_ex(&__sem, 50, &waiter.use_as__vsf_eda_t) == VSF_ERR_NOT_READY,
        "sync pend returns NOT_READY");
    __CPROVER_assert(waiter.due == 550u, "due matches tick + timeout");

    if (ready_flag == 0u) {
        /* Idle target (!eda->is_ready) must arm timer directly via vsf_teda_set_timer_ex. */
        __CPROVER_assert(waiter.use_as__vsf_eda_t.flag.state.is_timed
                         && !waiter.use_as__vsf_eda_t.flag.state.is_to_set_due,
                         "idle target EDA (!is_ready) arms timer immediately");
        __CPROVER_assert(__vsf_teda_cancel_timer(&waiter) == VSF_ERR_NONE,
                         "armed timer is present in timq and cancels cleanly");
    } else {
        /* Running/ready target (eda->is_ready) must defer timer via is_to_set_due. */
        __CPROVER_assert(!waiter.use_as__vsf_eda_t.flag.state.is_timed
                         && waiter.use_as__vsf_eda_t.flag.state.is_to_set_due,
                         "ready target EDA defers timer via is_to_set_due");
    }
    return 0;
}
