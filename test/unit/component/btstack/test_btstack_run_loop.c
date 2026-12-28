/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#define __VSF_EDA_CLASS_INHERIT__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"
#include "btstack_run_loop_vsf.h"

/*============================ MACROS ========================================*/

#if !defined(VSF_BTSTACK_CFG_TIMER_PROTECT) || (VSF_BTSTACK_CFG_TIMER_PROTECT == ENABLED)
#   define __BTSTACK_UNIT_EXPECT_PROTECT    1
#   define __BTSTACK_UNIT_SUITE_NAME        "btstack.run_loop.protected"
#else
#   define __BTSTACK_UNIT_EXPECT_PROTECT    0
#   define __BTSTACK_UNIT_SUITE_NAME        "btstack.run_loop.unprotected"
#endif

/*============================ TYPES =========================================*/

typedef struct {
    uint32_t now_ms;
    uint32_t tick_divisor_ms;

    vsf_eda_t *btstack_eda;
    uint32_t teda_init_cnt;
    uint32_t set_timer_cnt;
    uint32_t cancel_timer_cnt;
    uint32_t post_evt_cnt;

    bool timer_armed;
    vsf_systimer_tick_t last_timer_tick;
    vsf_evt_t last_posted_evt;
    uint32_t posted_timer_evt_cnt;

    uint32_t sched_lock_depth;
    uint32_t sched_lock_ops;
    uint32_t max_sched_lock_depth;
} btstack_loop_env_t;

typedef struct {
    btstack_timer_source_t ts;
    uint32_t call_cnt;
    uint32_t order_idx;
} test_timer_t;

typedef struct {
    const btstack_run_loop_t *rl;
    test_timer_t *victim_due;
    test_timer_t *injected_due;
    test_timer_t *injected_future;
    uint32_t fired_cnt;
} race_ctx_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_btstack_run_loop_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static btstack_loop_env_t __g_env;
static uint32_t __g_order_seq = 0u;
static uint32_t __g_order_log[8];

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_btstack_run_loop_suite = {
    .name       = __BTSTACK_UNIT_SUITE_NAME,
    .tags       = "unit,btstack,timer",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .timeout_ms = 5000u,
    .run_fn     = __vsf_test_btstack_run_loop_run,
};

VSF_TEST_SUITE_REGISTER(vsf_test_btstack_run_loop_suite);

/*============================ IMPLEMENTATION ================================*/

void vsf_btstack_unit_assert_fail(const char *expr, const char *file, int line)
{
    if (vsf_test_active() != NULL) {
        vsf_test_assert_fail(file, (uint32_t)line, "VSF_ASSERT", expr, "true", "false");
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

static void __env_reset(void)
{
    memset(&__g_env, 0, sizeof(__g_env));
    __g_env.tick_divisor_ms = 1u;
    __g_order_seq = 0u;
    memset(__g_order_log, 0, sizeof(__g_order_log));
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    vsf_sched_lock_status_t prev = (vsf_sched_lock_status_t)__g_env.sched_lock_depth;
    __g_env.sched_lock_depth++;
    __g_env.sched_lock_ops++;
    if (__g_env.sched_lock_depth > __g_env.max_sched_lock_depth) {
        __g_env.max_sched_lock_depth = __g_env.sched_lock_depth;
    }
    return prev;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    VSF_TEST_ASSERT_EQ(__g_env.sched_lock_depth, (uint32_t)level + 1u);
    __g_env.sched_lock_depth = (uint32_t)level;
}

vsf_systimer_tick_t vsf_systimer_get_tick(void)
{
    return (vsf_systimer_tick_t)__g_env.now_ms;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    if (__g_env.tick_divisor_ms > 1u) {
        return (vsf_systimer_tick_t)(time_ms / __g_env.tick_divisor_ms);
    }
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    VSF_UNUSED_PARAM(priority);
    VSF_UNUSED_PARAM(feature);
    __g_env.btstack_eda = pthis;
    __g_env.teda_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *pthis, vsf_systimer_tick_t tick)
{
    VSF_TEST_ASSERT(pthis != NULL);
    VSF_TEST_ASSERT(&pthis->use_as__vsf_eda_t == __g_env.btstack_eda);
#if __BTSTACK_UNIT_EXPECT_PROTECT
    VSF_TEST_ASSERT(__g_env.sched_lock_depth > 0u);
#else
    VSF_TEST_ASSERT_EQ(__g_env.sched_lock_depth, 0u);
#endif
    VSF_TEST_ASSERT(tick > 0u);
    __g_env.timer_armed = true;
    __g_env.last_timer_tick = tick;
    __g_env.set_timer_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *pthis)
{
    VSF_TEST_ASSERT(pthis != NULL);
    VSF_TEST_ASSERT(&pthis->use_as__vsf_eda_t == __g_env.btstack_eda);
#if __BTSTACK_UNIT_EXPECT_PROTECT
    VSF_TEST_ASSERT(__g_env.sched_lock_depth > 0u);
#else
    VSF_TEST_ASSERT_EQ(__g_env.sched_lock_depth, 0u);
#endif
    __g_env.timer_armed = false;
    __g_env.last_timer_tick = 0u;
    __g_env.cancel_timer_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    VSF_TEST_ASSERT(pthis != NULL);
    VSF_TEST_ASSERT(pthis == __g_env.btstack_eda);
#if __BTSTACK_UNIT_EXPECT_PROTECT
    VSF_TEST_ASSERT(__g_env.sched_lock_depth > 0u);
#else
    VSF_TEST_ASSERT_EQ(__g_env.sched_lock_depth, 0u);
#endif
    __g_env.post_evt_cnt++;
    __g_env.last_posted_evt = evt;
    if (evt == VSF_EVT_TIMER) {
        __g_env.posted_timer_evt_cnt++;
    }
    return VSF_ERR_NONE;
}

static void __dispatch_timer_evt(void)
{
    VSF_TEST_ASSERT(__g_env.btstack_eda != NULL);
    VSF_TEST_ASSERT(__g_env.btstack_eda->fn.evthandler != NULL);
    __g_env.btstack_eda->fn.evthandler(__g_env.btstack_eda, VSF_EVT_TIMER);
    VSF_TEST_ASSERT_EQ(__g_env.sched_lock_depth, 0u);
}

static void __record_timer_cb(btstack_timer_source_t *ts)
{
    VSF_TEST_ASSERT_EQ(__g_env.sched_lock_depth, 0u);
    test_timer_t *t = (test_timer_t *)ts->context;
    t->call_cnt++;
    VSF_TEST_ASSERT(__g_order_seq < (uint32_t)(sizeof(__g_order_log) / sizeof(__g_order_log[0])));
    __g_order_log[__g_order_seq++] = t->order_idx;
}

static void __race_mutating_cb(btstack_timer_source_t *ts)
{
    race_ctx_t *ctx = (race_ctx_t *)ts->context;

    /* Callback must execute with scheduler lock released */
    VSF_TEST_ASSERT_EQ(__g_env.sched_lock_depth, 0u);
    ctx->fired_cnt++;

    /* Mutate the list mid-dispatch: remove queued victim and inject a due + future timer */
    VSF_TEST_ASSERT(ctx->rl->remove_timer(&ctx->victim_due->ts));

    ctx->injected_due->ts.timeout = __g_env.now_ms;
    ctx->rl->add_timer(&ctx->injected_due->ts);

    ctx->rl->set_timer(&ctx->injected_future->ts, 40u);
    ctx->rl->add_timer(&ctx->injected_future->ts);
    VSF_TEST_ASSERT_EQ(__g_env.sched_lock_depth, 0u);
}

/*============================ TEST CASES ====================================*/

static void __case_timer_ordering_and_empty_cancel(vsf_test_ctx_t *tc)
{
    __env_reset();

    const btstack_run_loop_t *rl = btstack_run_loop_vsf_get_instance();
    VSF_TEST_ASSERT_CTX(tc, rl != NULL);
    rl->init();
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.teda_init_cnt, 1u);
    VSF_TEST_ASSERT_CTX(tc, __g_env.btstack_eda != NULL);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);

    __g_env.now_ms = 100u;

    test_timer_t t50 = { .order_idx = 50u };
    test_timer_t t10 = { .order_idx = 10u };
    test_timer_t t30 = { .order_idx = 30u };
    test_timer_t t20 = { .order_idx = 20u };

    t50.ts.process = __record_timer_cb;
    t50.ts.context = &t50;
    t10.ts.process = __record_timer_cb;
    t10.ts.context = &t10;
    t30.ts.process = __record_timer_cb;
    t30.ts.context = &t30;
    t20.ts.process = __record_timer_cb;
    t20.ts.context = &t20;

    rl->set_timer(&t50.ts, 50u); /* timeout = 151 (dur 51) */
    rl->set_timer(&t10.ts, 10u); /* timeout = 111 (dur 11) */
    rl->set_timer(&t30.ts, 30u); /* timeout = 131 (dur 31) */
    rl->set_timer(&t20.ts, 20u); /* timeout = 121 (dur 21) */

    rl->add_timer(&t50.ts);
    VSF_TEST_ASSERT_CTX(tc, __g_env.timer_armed);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_timer_tick, 51u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);

    rl->add_timer(&t10.ts);
    VSF_TEST_ASSERT_CTX(tc, __g_env.timer_armed);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_timer_tick, 11u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 2u);

    /* Non-head inserts must not re-arm hardware timer */
    rl->add_timer(&t30.ts);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_timer_tick, 11u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 2u);

    rl->add_timer(&t20.ts);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_timer_tick, 11u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 2u);

    /* Duplicate add must be ignored cleanly with lock policy respected */
    uint32_t locks_before = __g_env.sched_lock_ops;
    rl->add_timer(&t20.ts);
#if __BTSTACK_UNIT_EXPECT_PROTECT
    VSF_TEST_ASSERT_CTX(tc, __g_env.sched_lock_ops > locks_before);
#else
    VSF_TEST_ASSERT_EQ_CTX(tc, locks_before, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_ops, 0u);
#endif
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 2u);

    /* Removing non-head timer returns true without rearming */
    VSF_TEST_ASSERT_CTX(tc, rl->remove_timer(&t20.ts));
    VSF_TEST_ASSERT_CTX(tc, !rl->remove_timer(&t20.ts));
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_timer_tick, 11u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);

    /* Removing head timer cancels and rearms next earliest (t30: 131 - 100 = 31) */
    uint32_t cancels_before = __g_env.cancel_timer_cnt;
    VSF_TEST_ASSERT_CTX(tc, rl->remove_timer(&t10.ts));
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.cancel_timer_cnt, cancels_before + 1u);
    VSF_TEST_ASSERT_CTX(tc, __g_env.timer_armed);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_timer_tick, 31u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 3u);

    /* Removing t30 rearms t50 (151 - 100 = 51) */
    VSF_TEST_ASSERT_CTX(tc, rl->remove_timer(&t30.ts));
    VSF_TEST_ASSERT_CTX(tc, __g_env.timer_armed);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_timer_tick, 51u);

    /* Removing last timer must cancel pending timer and leave it disarmed */
    cancels_before = __g_env.cancel_timer_cnt;
    VSF_TEST_ASSERT_CTX(tc, rl->remove_timer(&t50.ts));
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.cancel_timer_cnt, cancels_before + 1u);
    VSF_TEST_ASSERT_CTX(tc, !__g_env.timer_armed);
    VSF_TEST_ASSERT_CTX(tc, !rl->remove_timer(&t50.ts));
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);
}

static void __case_zero_tick_and_past_timeout_posts_evt(vsf_test_ctx_t *tc)
{
    __env_reset();

    const btstack_run_loop_t *rl = btstack_run_loop_vsf_get_instance();
    rl->init();

    /* Configure systimer tick period = 10ms so duration 1..9ms converts to 0 ticks */
    __g_env.now_ms = 500u;
    __g_env.tick_divisor_ms = 10u;

    test_timer_t t_zero = { .order_idx = 1u };
    t_zero.ts.process = __record_timer_cb;
    t_zero.ts.context = &t_zero;

    /* set_timer(0) -> timeout = 501 (> now_ms=500), duration = 1 -> tick = 0 */
    rl->set_timer(&t_zero.ts, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, t_zero.ts.timeout, 501u);
    rl->add_timer(&t_zero.ts);

    VSF_TEST_ASSERT_CTX(tc, !__g_env.timer_armed);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.posted_timer_evt_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_posted_evt, VSF_EVT_TIMER);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);

    /* Deliver the posted VSF_EVT_TIMER at now=501 so t_zero expires */
    __g_env.now_ms = 501u;
    __dispatch_timer_evt();
    VSF_TEST_ASSERT_EQ_CTX(tc, t_zero.call_cnt, 1u);
    VSF_TEST_ASSERT_CTX(tc, !__g_env.timer_armed);

    /* Verify ts->timeout <= now triggers immediate VSF_EVT_TIMER without arming */
    test_timer_t t_past = { .order_idx = 2u };
    t_past.ts.process = __record_timer_cb;
    t_past.ts.context = &t_past;
    t_past.ts.timeout = 490u;
    rl->add_timer(&t_past.ts);

    VSF_TEST_ASSERT_CTX(tc, !__g_env.timer_armed);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.set_timer_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.posted_timer_evt_cnt, 2u);

    __dispatch_timer_evt();
    VSF_TEST_ASSERT_EQ_CTX(tc, t_past.call_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);
}

static void __case_dispatch_and_protect_policy(vsf_test_ctx_t *tc)
{
    __env_reset();

    const btstack_run_loop_t *rl = btstack_run_loop_vsf_get_instance();
    rl->init();
    __g_env.now_ms = 1000u;

    test_timer_t t_victim = { .order_idx = 99u };
    test_timer_t t_injected_due = { .order_idx = 2u };
    test_timer_t t_injected_future = { .order_idx = 3u };
    t_victim.ts.process = __record_timer_cb;
    t_victim.ts.context = &t_victim;
    t_injected_due.ts.process = __record_timer_cb;
    t_injected_due.ts.context = &t_injected_due;
    t_injected_future.ts.process = __record_timer_cb;
    t_injected_future.ts.context = &t_injected_future;

    race_ctx_t rctx = {
        .rl = rl,
        .victim_due = &t_victim,
        .injected_due = &t_injected_due,
        .injected_future = &t_injected_future,
        .fired_cnt = 0u,
    };

    btstack_timer_source_t t_head = {
        .process = __race_mutating_cb,
        .context = &rctx,
    };

    rl->set_timer(&t_head, 5u);     /* timeout = 1006 */
    rl->set_timer(&t_victim.ts, 6u); /* timeout = 1007 */
    rl->add_timer(&t_head);
    rl->add_timer(&t_victim.ts);

#if __BTSTACK_UNIT_EXPECT_PROTECT
    VSF_TEST_ASSERT_CTX(tc, __g_env.sched_lock_ops > 0u);
    VSF_TEST_ASSERT_CTX(tc, __g_env.max_sched_lock_depth >= 2u);
#else
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_ops, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.max_sched_lock_depth, 0u);
#endif

    __g_env.now_ms = 1010u;
    __dispatch_timer_evt();

    VSF_TEST_ASSERT_EQ_CTX(tc, rctx.fired_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(tc, t_victim.call_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, t_injected_due.call_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(tc, t_injected_future.call_cnt, 0u);
    VSF_TEST_ASSERT_CTX(tc, __g_env.timer_armed);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.last_timer_tick, 41u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);

    __g_env.now_ms = 1051u;
    __dispatch_timer_evt();
    VSF_TEST_ASSERT_EQ_CTX(tc, t_injected_future.call_cnt, 1u);
    VSF_TEST_ASSERT_CTX(tc, !__g_env.timer_armed);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_depth, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_order_seq, 2u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_order_log[0], 2u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_order_log[1], 3u);

#if __BTSTACK_UNIT_EXPECT_PROTECT
    VSF_TEST_ASSERT_CTX(tc, __g_env.sched_lock_ops > 0u);
#else
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.sched_lock_ops, 0u);
    VSF_TEST_ASSERT_EQ_CTX(tc, __g_env.max_sched_lock_depth, 0u);
#endif
}

static void __vsf_test_btstack_run_loop_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __case_timer_ordering_and_empty_cancel(tc);
        break;
    case 1u:
        __case_zero_tick_and_past_timeout_posts_evt(tc);
        break;
    case 2u:
        __case_dispatch_and_protect_policy(tc);
        break;
    default:
        VSF_TEST_ASSERT_CTX(tc, false);
        break;
    }
}
