#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "./distbus_integ_host_stub.h"

#include <assert.h>

#define __DISTBUS_INTEG_PRIORITIES 2u
#define __DISTBUS_INTEG_EVT_NODES  512u

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);

static vsf_evtq_t __evtqs[__DISTBUS_INTEG_PRIORITIES];
static vsf_evt_node_t __evt_nodes[__DISTBUS_INTEG_EVT_NODES];
static vsf_evt_node_t *__free_evt_node;
static bool __runnable[__DISTBUS_INTEG_PRIORITIES];
static uint32_t __irq_depth = 0u;
static uint32_t __sched_depth = 0u;
static uint64_t __clock_tick = 1u;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)(__irq_depth++ != 0u);
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    assert(__irq_depth > 0u);
    __irq_depth--;
    assert((__irq_depth != 0u) == level);
    return level;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return (vsf_sched_lock_status_t)__sched_depth++;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    assert(__sched_depth == ((uint32_t)level + 1u));
    __sched_depth = (uint32_t)level;
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return (vsf_systimer_tick_t)__clock_tick;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return __clock_tick >= (uint64_t)due;
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)((time_us + 999u) / 1000u);
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    assert((uint32_t)priority < __DISTBUS_INTEG_PRIORITIES);
    return &__evtqs[priority];
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *evtq)
{
    return (vsf_prio_t)(evtq - __evtqs);
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *evtq, vsf_prio_t priority)
{
    VSF_UNUSED_PARAM(evtq);
    VSF_UNUSED_PARAM(priority);
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *evtq)
{
    VSF_UNUSED_PARAM(evtq);
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *evtq)
{
    __runnable[evtq - __evtqs] = true;
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = __free_evt_node;
    assert(node != NULL);
    __free_evt_node = node->use_as__vsf_slist_node_t.next;
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = __free_evt_node;
    __free_evt_node = node;
}

static void __pump_prio(uint32_t prio)
{
    uint32_t budget = 1024u;
    while (__runnable[prio]) {
        assert(budget-- > 0u);
        __runnable[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtqs[prio]);
        vsf_evtq_poll(&__evtqs[prio]);
        __vsf_set_cur_evtq(old);
        assert((__irq_depth == 0u) && (__sched_depth == 0u));
    }
}

void distbus_integ_host_pump(void)
{
    for (uint32_t pass = 0u; pass < 64u; pass++) {
        bool pumped = false;
        for (int32_t prio = (int32_t)__DISTBUS_INTEG_PRIORITIES - 1; prio >= 0; prio--) {
            if (__runnable[prio]) {
                __pump_prio((uint32_t)prio);
                pumped = true;
                break;
            }
        }
        if (!pumped) {
            break;
        }
    }
}

bool distbus_integ_host_run_until(bool (*done_fn)(void *ctx), void *ctx, uint32_t max_iters)
{
    for (uint32_t i = 0u; i < max_iters; i++) {
        if (done_fn(ctx)) {
            return true;
        }
        distbus_integ_host_pump();
        if (done_fn(ctx)) {
            return true;
        }
        bool any_runnable = false;
        for (uint32_t p = 0u; p < __DISTBUS_INTEG_PRIORITIES; p++) {
            if (__runnable[p]) {
                any_runnable = true;
                break;
            }
        }
        if (!any_runnable) {
            break;
        }
    }
    return done_fn(ctx);
}

void distbus_integ_host_boot(void)
{
    __irq_depth = 0u;
    __sched_depth = 0u;
    __clock_tick = 1u;
    __free_evt_node = NULL;
    for (uint32_t i = 0u; i < __DISTBUS_INTEG_EVT_NODES; i++) {
        __vsf_os_free_evt_node(&__evt_nodes[i]);
    }
    for (uint32_t p = 0u; p < __DISTBUS_INTEG_PRIORITIES; p++) {
        __runnable[p] = false;
        vsf_evtq_init(&__evtqs[p]);
    }
    const vsf_kernel_cfg_t cfg = { __DISTBUS_INTEG_PRIORITIES, __DISTBUS_INTEG_PRIORITIES };
    vsf_kernel_init(&cfg);
    assert(vsf_kernel_start() == VSF_ERR_NONE);
    distbus_integ_host_pump();
}
