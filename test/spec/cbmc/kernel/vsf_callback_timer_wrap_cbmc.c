/* @cbmc-json {"name": "vsf_callback_timer_wrap", "group": "kernel", "sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_KERNEL=1", "-DVSF_CBMC_USE_TIMER=1", "-DVSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER=ENABLED"], "unwind": 4, "cfg": "core", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF vsf_callback_timq_insert wrap-around
 * ordering via source/kernel/__eda/vsf_eda_timer.c (through vsf_eda.c),
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c. */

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

extern vsf_err_t vsf_kernel_start(void);

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    uint8_t pre_wrap_offset = __vsf_cbmc_nondet_u8();
    uint8_t d_pre = __vsf_cbmc_nondet_u8();
    uint8_t d_post = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(pre_wrap_offset >= 2u && pre_wrap_offset <= 20u);
    __CPROVER_assume(d_pre >= 1u && d_pre < pre_wrap_offset);
    __CPROVER_assume(d_post >= pre_wrap_offset + 1u && d_post <= pre_wrap_offset + 20u);

    __mock_tick = UINT64_MAX - pre_wrap_offset + 1u;
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);

    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __evtq.node = __evtq_nodes;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
    __CPROVER_assert(vsf_kernel_start() == VSF_ERR_NONE, "vsf_kernel_start succeeds");

    vsf_callback_timer_t timers[2] = { 0 };
    vsf_callback_timer_init(&timers[0]);
    vsf_callback_timer_init(&timers[1]);

    /* Insert post-wrap timer (idx=0, small due) first, pre-wrap timer (idx=1, near UINT64_MAX) second. */
    __CPROVER_assert(vsf_callback_timer_add(&timers[0], d_post) == VSF_ERR_NONE, "add post-wrap cb timer");
    __CPROVER_assert(vsf_callback_timer_add(&timers[1], d_pre) == VSF_ERR_NONE, "add pre-wrap cb timer");
    __CPROVER_assert(timers[1].due > timers[0].due, "raw callback timer due values straddle UINT64_MAX");
    __CPROVER_assert(timers[1].timer_node.next == &timers[0].timer_node,
                     "pre-wrap callback timer ordered ahead of post-wrap callback timer");
    __CPROVER_assert(timers[0].timer_node.prev == &timers[1].timer_node,
                     "post-wrap callback timer prev points to pre-wrap callback timer");
    __CPROVER_assert(vsf_callback_timer_remove(&timers[1]) == VSF_ERR_NONE, "remove pre-wrap cb timer");
    __CPROVER_assert(vsf_callback_timer_remove(&timers[0]) == VSF_ERR_NONE, "remove post-wrap cb timer");
    return 0;
}
