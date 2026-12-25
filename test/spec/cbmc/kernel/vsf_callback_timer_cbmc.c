/* @cbmc-json {"name": "vsf_callback_timer", "group": "kernel", "sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_KERNEL=1", "-DVSF_CBMC_USE_TIMER=1", "-DVSF_CBMC_USE_CALLBACK_TIMER=1", "-std=gnu11"], "unwind": 2, "cfg": "core", "lower_plooc": true} */
/* Direct-link CBMC proof for PR #373 (real kernel/__eda/vsf_eda_timer.c via kernel/vsf_eda.c,
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c):
 * verifies that vsf_callback_timer_add_due_isr initializes timer_node, vsf_callback_timer_remove
 * skips non-member timq removal without corrupting active timers or stale links, and due == 0
 * never resurrects a cancelled timer inside __vsf_kernel_evthandler (VSF_KERNEL_EVT_CALLBACK_TIMER_ADD). */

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
static vsf_systimer_tick_t __mock_tick = 100u;

static vsf_callback_timer_t __timer_a;
static vsf_callback_timer_t __timer_b;
static vsf_callback_timer_t __timer_c;
static uint8_t __cb_a_count = 0u;
static uint8_t __cb_b_count = 0u;
static uint8_t __cb_c_count = 0u;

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

static void __on_cbmc_timer(vsf_callback_timer_t *timer)
{
    if (timer == &__timer_a) {
        __cb_a_count++;
    } else if (timer == &__timer_b) {
        __cb_b_count++;
    } else if (timer == &__timer_c) {
        __cb_c_count++;
    } else {
        __CPROVER_assert(false, "unexpected timer pointer");
    }
}

static void __vsf_cbmc_boot_kernel(void)
{
    __mock_tick = 100u;
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);

    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __evtq.node = __evtq_nodes;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
    __CPROVER_assert(vsf_kernel_start() == VSF_ERR_NONE, "vsf_kernel_start succeeds");
    __vsf_cbmc_dispatch_one();
}

static void __vsf_cbmc_test_isr_add_remove_race(void)
{
    __cb_a_count = 0u;
    __cb_b_count = 0u;

    __timer_a.on_timer = __on_cbmc_timer;
    __timer_b.on_timer = __on_cbmc_timer;
    vsf_dlist_node_t stale_node = { 0 };

    vsf_callback_timer_init(&__timer_a);
    vsf_callback_timer_init(&__timer_b);
    __CPROVER_assert(vsf_callback_timer_add_due(&__timer_a, 180u) == VSF_ERR_NONE, "add active timer_a");

    /* Simulate stale dirty links before vsf_callback_timer_add_due_isr initializes timer_node. */
    __timer_b.timer_node.prev = &stale_node;
    __timer_b.timer_node.next = &stale_node;

    __CPROVER_assert(vsf_callback_timer_add_due_isr(&__timer_b, 150u) == VSF_ERR_NONE, "isr add timer_b");
    __CPROVER_assert(__timer_b.due == 150u, "timer_b due armed");
    __CPROVER_assert(__timer_b.timer_node.prev == NULL && __timer_b.timer_node.next == NULL,
                     "add_due_isr resets timer_node links");

    /* Remove before VSF_KERNEL_EVT_CALLBACK_TIMER_ADD executes: must not corrupt timer_a or stale_node. */
    __CPROVER_assert(vsf_callback_timer_remove(&__timer_b) == VSF_ERR_NONE, "remove pending timer_b");
    __CPROVER_assert(__timer_b.due == 0u, "remove clears timer_b.due");
    __CPROVER_assert(stale_node.prev == NULL && stale_node.next == NULL,
                     "remove does not mutate stale_node links");
    __CPROVER_assert(__timer_a.due == 180u, "timer_a due preserved");
    __CPROVER_assert(__timer_a.timer_node.prev == NULL && __timer_a.timer_node.next == NULL,
                     "timer_a remains sole valid head in callback_timq");

    /* Dispatch queued VSF_KERNEL_EVT_CALLBACK_TIMER_ADD with now >= 0: due == 0 must not resurrect timer_b. */
    __mock_tick = 160u;
    __vsf_cbmc_dispatch_one();
    __CPROVER_assert(__timer_b.due == 0u && __cb_b_count == 0u, "cancelled timer_b not resurrected");

    /* Advance tick to 180: timer_a fires, timer_b never fires. */
    __mock_tick = 180u;
    vsf_systimer_on_tick();
    __vsf_cbmc_dispatch_one();
    __vsf_cbmc_dispatch_one();
    __CPROVER_assert(__cb_a_count == 1u, "active timer_a fires normally");
    __CPROVER_assert(__cb_b_count == 0u, "cancelled timer_b never fires");
}

static void __vsf_cbmc_test_isr_add_deliver_and_remove_idle(void)
{
    __cb_c_count = 0u;

    __timer_c.on_timer = __on_cbmc_timer;
    vsf_callback_timer_init(&__timer_c);
    __CPROVER_assert(vsf_callback_timer_remove(&__timer_c) == VSF_ERR_NONE, "remove idle timer is safe");

    __CPROVER_assert(vsf_callback_timer_add_due_isr(&__timer_c, 200u) == VSF_ERR_NONE, "isr add timer_c");
    __vsf_cbmc_dispatch_one();
    __CPROVER_assert(__timer_c.due == 200u, "VSF_KERNEL_EVT_CALLBACK_TIMER_ADD arms timer_c");

    __mock_tick = 200u;
    vsf_systimer_on_tick();
    __vsf_cbmc_dispatch_one();
    __vsf_cbmc_dispatch_one();
    __CPROVER_assert(__cb_c_count == 1u && __timer_c.due == 0u, "timer_c fires and clears due");
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    __vsf_cbmc_boot_kernel();

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario < 2u);
    if (scenario == 0u) {
        __vsf_cbmc_test_isr_add_remove_race();
    } else {
        __vsf_cbmc_test_isr_add_deliver_and_remove_idle();
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(scenario == 0u);
    __CPROVER_cover(scenario == 1u);
#endif
    return 0;
}
