/* @cbmc cfg=core unwind=4 extra_args=-DVSF_CBMC_USE_KERNEL=1,-DVSF_CBMC_USE_TIMER=1 sources=source/kernel/vsf_eda.c,source/kernel/vsf_evtq_array.c,source/utilities/template/vsf_list.c */
/* Direct-link CBMC proof for real VSF kernel/__eda/vsf_eda_timer.c (via kernel/vsf_eda.c),
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c:
 * verifies systimer duration/elapsed wrap-around arithmetic, timer queue ascending-due
 * ordering across symbolic timers, timer cancellation, and due firing order. */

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

static uint8_t __fire_order[4];
static uint8_t __fire_cnt = 0u;
static uint8_t __fired_mask = 0u;
static vsf_systimer_tick_t __fired_due[4];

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

static uint64_t __vsf_cbmc_nondet_u64(void)
{
    uint64_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

typedef struct vsf_cbmc_teda_node_t {
    vsf_teda_t teda;
    uint8_t id;
} vsf_cbmc_teda_node_t;

static void __vsf_cbmc_teda_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_cbmc_teda_node_t *node = (vsf_cbmc_teda_node_t *)eda;
    if (evt == VSF_EVT_TIMER) {
        __CPROVER_assert(!eda->flag.state.is_timed, "is_timed cleared before VSF_EVT_TIMER dispatch");
        __CPROVER_assert(vsf_systimer_is_due(node->teda.due), "fired timer is actually due");
        __fired_due[__fire_cnt] = node->teda.due;
        __fire_order[__fire_cnt] = node->id;
        __fire_cnt++;
        __fired_mask |= (uint8_t)(1u << node->id);
    }
}

static void __vsf_cbmc_test_tick_firing(bool *hit_fire_all, bool *hit_fire_partial)
{
    /* 3. End-to-end tick firing via vsf_systimer_on_tick + vsf_evtq_poll with partial vs full due. */
    __mock_tick = 1000u;
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);

    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __evtq.node = __evtq_nodes;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
    __CPROVER_assert(vsf_kernel_start() == VSF_ERR_NONE, "vsf_kernel_start succeeds");

    vsf_cbmc_teda_node_t tasks[2] = { 0 };
    tasks[0].id = 0u;
    tasks[1].id = 1u;
    tasks[0].teda.use_as__vsf_eda_t.fn.evthandler = __vsf_cbmc_teda_handler;
    tasks[1].teda.use_as__vsf_eda_t.fn.evthandler = __vsf_cbmc_teda_handler;
    tasks[0].teda.use_as__vsf_eda_t.priority = vsf_prio_0;
    tasks[1].teda.use_as__vsf_eda_t.priority = vsf_prio_0;

    /* Enqueue later timer first (due=1005), earlier timer second (due=1002). */
    __CPROVER_assert(vsf_teda_set_timer_ex(&tasks[0].teda, 5u) == VSF_ERR_NONE, "set_timer 0 (due=1005)");
    __CPROVER_assert(vsf_teda_set_timer_ex(&tasks[1].teda, 2u) == VSF_ERR_NONE, "set_timer 1 (due=1002)");

    /* Clear kernel task's VSF_EVT_INIT slot so vsf_systimer_on_tick posts VSF_EVT_TIMER cleanly. */
    __evtq.head = __evtq.tail;
    __evtq.node[0].eda->evt_cnt = 0u;

    bool advance_all = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
    __mock_tick = advance_all ? 1006u : 1003u;
    vsf_systimer_on_tick();
    __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll dispatches due timers");

    if (advance_all) {
        __CPROVER_assert(__fire_cnt == 2u, "both timers fire when tick >= 1005");
        __CPROVER_assert(__fire_order[0] == 1u && __fire_order[1] == 0u,
                         "earlier due timer (id=1) fires before later due timer (id=0)");
        __CPROVER_assert(__fired_due[0] == 1002u && __fired_due[1] == 1005u, "fired due values are sorted");
        *hit_fire_all = true;
    } else {
        __CPROVER_assert(__fire_cnt == 1u && __fired_mask == 0x02u,
                         "only earlier due timer (id=1) fires at tick 1003");
        __CPROVER_assert(tasks[0].teda.use_as__vsf_eda_t.flag.state.is_timed,
                         "unexpired timer (id=0) remains armed");
        *hit_fire_partial = true;
    }
}

static bool __vsf_cbmc_test_timq_wrap(void)
{
    /* 4. Wrap-around timq_insert ordering across UINT64_MAX boundary. */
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

    vsf_cbmc_teda_node_t tasks[2] = { 0 };
    tasks[0].id = 0u;
    tasks[1].id = 1u;
    tasks[0].teda.use_as__vsf_eda_t.fn.evthandler = __vsf_cbmc_teda_handler;
    tasks[1].teda.use_as__vsf_eda_t.fn.evthandler = __vsf_cbmc_teda_handler;
    tasks[0].teda.use_as__vsf_eda_t.priority = vsf_prio_0;
    tasks[1].teda.use_as__vsf_eda_t.priority = vsf_prio_0;

    /* Insert post-wrap timer (id=0, small due) first, pre-wrap timer (id=1, near UINT64_MAX) second. */
    __CPROVER_assert(vsf_teda_set_timer_ex(&tasks[0].teda, d_post) == VSF_ERR_NONE, "set post-wrap timer");
    __CPROVER_assert(vsf_teda_set_timer_ex(&tasks[1].teda, d_pre) == VSF_ERR_NONE, "set pre-wrap timer");
    __CPROVER_assert(tasks[1].teda.due > tasks[0].teda.due, "raw due values straddle UINT64_MAX");
    __CPROVER_assert(tasks[1].teda.timer_node.next == &tasks[0].teda.timer_node,
                     "pre-wrap timer ordered ahead of post-wrap timer");
    __CPROVER_assert(__vsf_teda_cancel_timer(&tasks[1].teda) == VSF_ERR_NONE, "cancel pre-wrap timer");
    __CPROVER_assert(__vsf_teda_cancel_timer(&tasks[0].teda) == VSF_ERR_NONE, "cancel post-wrap timer");
    return true;
}

int main(void)
{
    uint8_t scenario = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(scenario < 4u);

    bool hit_wrap = false;
    bool hit_timq_wrap = false;
    bool hit_order_rev = false;
    bool hit_order_asc = false;
    bool hit_cancel = false;
    bool hit_fire_all = false;
    bool hit_fire_partial = false;

    if (scenario == 0u) {
        /* 1. Verify modular wrap-around safety of vsf_systimer_get_duration & vsf_systimer_get_elapsed. */
        uint64_t wrap_delta = __vsf_cbmc_nondet_u64();
        uint64_t pre_wrap_offset = __vsf_cbmc_nondet_u64();
        __CPROVER_assume(wrap_delta >= 1u && wrap_delta <= 1000u);
        __CPROVER_assume(pre_wrap_offset >= 1u && pre_wrap_offset <= 500u);

        vsf_systimer_tick_t from_tick = UINT64_MAX - pre_wrap_offset + 1u;
        vsf_systimer_tick_t to_tick = from_tick + wrap_delta;
        __CPROVER_assert(vsf_systimer_get_duration(from_tick, to_tick) == wrap_delta,
                         "get_duration computes exact delta across UINT64_MAX wrap-around");

        __mock_tick = to_tick;
        __CPROVER_assert(vsf_systimer_get_elapsed(from_tick) == wrap_delta,
                         "get_elapsed computes exact elapsed across UINT64_MAX wrap-around");
        hit_wrap = (to_tick < from_tick);
    } else if (scenario == 1u) {
        /* 2. Symbolic 3-timer insertion ordering & cancellation in real timq (no evtq poll needed). */
        __mock_tick = 1000u;
        vsf_kernel_cfg_t kcfg = { 0 };
        vsf_kernel_init(&kcfg);

        __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
        __evtq.node = __evtq_nodes;
        __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
        __CPROVER_assert(vsf_kernel_start() == VSF_ERR_NONE, "vsf_kernel_start succeeds");

        uint8_t d0 = __vsf_cbmc_nondet_u8();
        uint8_t d1 = __vsf_cbmc_nondet_u8();
        uint8_t d2 = __vsf_cbmc_nondet_u8();
        __CPROVER_assume(d0 >= 1u && d0 <= 10u);
        __CPROVER_assume(d1 >= 1u && d1 <= 10u);
        __CPROVER_assume(d2 >= 1u && d2 <= 10u);

        vsf_cbmc_teda_node_t tasks[3] = { 0 };
        uint8_t delays[3] = { d0, d1, d2 };
        for (uint8_t i = 0u; i < 3u; i++) {
            tasks[i].id = i;
            tasks[i].teda.use_as__vsf_eda_t.fn.evthandler = __vsf_cbmc_teda_handler;
            tasks[i].teda.use_as__vsf_eda_t.priority = vsf_prio_0;
            __CPROVER_assert(vsf_teda_set_timer_ex(&tasks[i].teda, delays[i]) == VSF_ERR_NONE, "set_timer succeeds");
            __CPROVER_assert(tasks[i].teda.use_as__vsf_eda_t.flag.state.is_timed, "is_timed set");
            __CPROVER_assert(tasks[i].teda.due == 1000u + delays[i], "due matches now + delay");
        }

        /* Verify timer_node dlist links preserve non-decreasing due order. */
        for (uint8_t i = 0u; i < 3u; i++) {
            if (tasks[i].teda.timer_node.next != NULL) {
                vsf_teda_t *nxt = vsf_container_of(tasks[i].teda.timer_node.next, vsf_teda_t, timer_node);
                __CPROVER_assert(tasks[i].teda.due <= nxt->due, "timq maintains ascending due order");
            }
        }

        uint8_t cancel_idx = __vsf_cbmc_nondet_u8();
        __CPROVER_assume(cancel_idx < 3u);
        __CPROVER_assert(__vsf_teda_cancel_timer(&tasks[cancel_idx].teda) == VSF_ERR_NONE, "cancel succeeds");
        __CPROVER_assert(!tasks[cancel_idx].teda.use_as__vsf_eda_t.flag.state.is_timed, "cancel clears is_timed");
        __CPROVER_assert(
            tasks[cancel_idx].teda.timer_node.next == NULL && tasks[cancel_idx].teda.timer_node.prev == NULL,
            "cancelled timer detached from timq");

        hit_order_rev = (d0 > d1 && d1 > d2);
        hit_order_asc = (d0 < d1 && d1 < d2);
        hit_cancel = (cancel_idx == 1u);
    } else if (scenario == 2u) {
        __vsf_cbmc_test_tick_firing(&hit_fire_all, &hit_fire_partial);
    } else {
        hit_timq_wrap = __vsf_cbmc_test_timq_wrap();
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_wrap);
    __CPROVER_cover(hit_timq_wrap);
    __CPROVER_cover(hit_order_rev);
    __CPROVER_cover(hit_order_asc);
    __CPROVER_cover(hit_cancel);
    __CPROVER_cover(hit_fire_all);
    __CPROVER_cover(hit_fire_partial);
#endif
    return 0;
}
