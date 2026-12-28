/* @cbmc-json {"name": "vsf_btstack_run_loop", "group": "component", "sources": ["source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c"], "flags": ["-Isource/component/3rd-party/btstack/port", "-Itest/unit/component/btstack/stubs", "-Itest/unit/component/btstack", "-DVSF_BTSTACK_CFG_TIMER_PROTECT=ENABLED", "-std=gnu11"], "unwind": 4, "cfg": "btstack", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c:
 * verifies empty-list teda timer cancel, 0-tick immediate VSF_EVT_TIMER post,
 * VSF_BTSTACK_CFG_TIMER_PROTECT scheduler-lock acquisition/balance, and list invariants. */

#define __VSF_EDA_CLASS_INHERIT__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kernel/vsf_kernel.h"
#include "component/3rd-party/btstack/port/btstack_run_loop_vsf.h"

static uint32_t __cbmc_now_ms = 1000u;
static uint32_t __cbmc_tick_div_ms = 1u;
static vsf_eda_t *__cbmc_btstack_eda = NULL;
static bool __cbmc_timer_armed = false;
static vsf_systimer_tick_t __cbmc_armed_tick = 0u;
static uint32_t __cbmc_posted_timer_evt_cnt = 0u;
static uint32_t __cbmc_sched_depth = 0u;
static uint32_t __cbmc_sched_ops = 0u;
static uint32_t __cbmc_cb_hits = 0u;

void __vsf_cbmc_btstack_assert_fail(const char *expr)
{
    (void)expr;
    __CPROVER_assert(0, "VSF_ASSERT triggered");
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    vsf_sched_lock_status_t prev = (vsf_sched_lock_status_t)__cbmc_sched_depth;
    __cbmc_sched_depth++;
    __cbmc_sched_ops++;
    return prev;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    __CPROVER_assert(__cbmc_sched_depth == (uint32_t)level + 1u, "sched unlock matches lock depth");
    __cbmc_sched_depth = (uint32_t)level;
}

vsf_systimer_tick_t vsf_systimer_get_tick(void)
{
    return (vsf_systimer_tick_t)__cbmc_now_ms;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (__cbmc_tick_div_ms > 1u) ? (vsf_systimer_tick_t)(time_ms / __cbmc_tick_div_ms)
                                     : (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __CPROVER_assert(pthis != NULL, "eda init non-null");
    __cbmc_btstack_eda = pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *pthis, vsf_systimer_tick_t tick)
{
    (void)pthis;
    __CPROVER_assert(tick > 0u, "vsf_teda_set_timer_ex requires tick > 0");
    __cbmc_timer_armed = true;
    __cbmc_armed_tick = tick;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *pthis)
{
    (void)pthis;
    __cbmc_timer_armed = false;
    __cbmc_armed_tick = 0u;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    __CPROVER_assert(pthis == __cbmc_btstack_eda, "post_evt targets btstack eda");
    if (evt == VSF_EVT_TIMER) {
        __cbmc_posted_timer_evt_cnt++;
    }
    return VSF_ERR_NONE;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return NULL;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __cbmc_timer_cb(btstack_timer_source_t *ts)
{
    __CPROVER_assert(ts != NULL, "timer cb non-null");
    __CPROVER_assert(__cbmc_sched_depth == 0u, "timer cb runs unlocked");
    __cbmc_cb_hits++;
}

static void __cbmc_dispatch_timer_evt(void)
{
    __CPROVER_assert((__cbmc_btstack_eda != NULL) && (__cbmc_btstack_eda->fn.evthandler != NULL),
                     "btstack eda evthandler initialized");
    __cbmc_btstack_eda->fn.evthandler(__cbmc_btstack_eda, VSF_EVT_TIMER);
}

static void __cbmc_init_timers(btstack_timer_source_t timers[2])
{
    for (uint32_t i = 0u; i < 2u; i++) {
        timers[i].item.next = NULL;
        timers[i].timeout = 0u;
        timers[i].process = __cbmc_timer_cb;
        timers[i].context = NULL;
    }
}

int main(void)
{
    const btstack_run_loop_t *rl = btstack_run_loop_vsf_get_instance();
    btstack_timer_source_t timers[2];
    __cbmc_init_timers(timers);

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 2u);

    rl->init();

    if (scenario == 0u) {
        /* 1. Empty-list cancel + timer_protect verification across add/remove. */
        uint8_t dur0 = __nondet_u8();
        uint8_t dur1 = __nondet_u8();
        __CPROVER_assume(dur0 <= 40u && dur1 <= 40u);

        rl->set_timer(&timers[0], dur0);
        uint32_t ops0 = __cbmc_sched_ops;
        rl->add_timer(&timers[0]);
        __CPROVER_assert(__cbmc_sched_ops > ops0, "add_timer acquires sched lock");
        __CPROVER_assert(__cbmc_sched_depth == 0u, "add_timer balances sched lock");
        __CPROVER_assert(__cbmc_timer_armed, "non-zero timer armed");

        rl->set_timer(&timers[1], dur1);
        rl->add_timer(&timers[1]);

        uint32_t ops1 = __cbmc_sched_ops;
        __CPROVER_assert(rl->remove_timer(&timers[0]), "remove_timer(0) succeeds");
        __CPROVER_assert(__cbmc_sched_ops > ops1, "remove_timer acquires sched lock");
        __CPROVER_assert(__cbmc_sched_depth == 0u, "remove_timer balances sched lock");
        __CPROVER_assert(__cbmc_timer_armed, "second timer keeps teda armed");

        __CPROVER_assert(rl->remove_timer(&timers[1]), "remove_timer(1) succeeds");
        __CPROVER_assert(!__cbmc_timer_armed, "removing last timer cancels pending teda timer");
    } else if (scenario == 1u) {
        /* 2. Sub-tick duration (ms_to_tick == 0) must post VSF_EVT_TIMER instead of arming 0 ticks. */
        __cbmc_tick_div_ms = 10u;
        uint8_t dur = __nondet_u8();
        __CPROVER_assume(dur <= 8u);
        rl->set_timer(&timers[0], dur);
        rl->add_timer(&timers[0]);
        __CPROVER_assert(!__cbmc_timer_armed, "0-tick duration must not arm teda timer");
        __CPROVER_assert(__cbmc_posted_timer_evt_cnt == 1u, "0-tick duration posts VSF_EVT_TIMER immediately");

        __cbmc_now_ms += 10u;
        __cbmc_dispatch_timer_evt();
        __CPROVER_assert(__cbmc_cb_hits == 1u, "0-tick timer dispatched");
        __CPROVER_assert(!__cbmc_timer_armed, "empty list after dispatch cancels teda timer");
    } else {
        /* 3. Sorted dispatch + protect around head pop + unlocked callback. */
        rl->set_timer(&timers[0], 20u);
        rl->set_timer(&timers[1], 5u);
        rl->add_timer(&timers[0]);
        rl->add_timer(&timers[1]);

        __cbmc_now_ms += 10u;
        uint32_t ops2 = __cbmc_sched_ops;
        __cbmc_dispatch_timer_evt();
        __CPROVER_assert(__cbmc_sched_ops > ops2, "evthandler acquires sched lock");
        __CPROVER_assert(__cbmc_sched_depth == 0u, "evthandler balances sched lock");
        __CPROVER_assert(__cbmc_cb_hits == 1u, "earlier timer dispatched first");
        __CPROVER_assert(__cbmc_timer_armed, "remaining future timer re-armed");

        __cbmc_now_ms += 20u;
        __cbmc_dispatch_timer_evt();
        __CPROVER_assert(__cbmc_cb_hits == 2u, "second timer dispatched");
        __CPROVER_assert(!__cbmc_timer_armed, "all timers drained cancels teda timer");
    }

    return 0;
}
