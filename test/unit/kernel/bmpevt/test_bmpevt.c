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

#include "kernel/vsf_kernel.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern void vsf_kernel_unit_host_boot(void);
extern void vsf_kernel_unit_host_pump(void);
extern void vsf_kernel_unit_host_advance_ms(uint32_t ms);

#define TEST_ASSERT(cond, ...)                                                  \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL (%s:%d): ", __func__, __LINE__);              \
            fprintf(stderr, __VA_ARGS__);                                       \
            fprintf(stderr, "\n");                                              \
            return 1;                                                           \
        }                                                                       \
    } while (0)

#define EVT_BIT0        (1u << 0)
#define EVT_BIT1        (1u << 1)
#define EVT_BIT2        (1u << 2)
#define EVT_BIT3        (1u << 3)
#define EVT_BIT31       (1u << 31)

typedef struct waiter_ctx_t {
    vsf_teda_t teda;
    vsf_bmpevt_t *bmpevt;
    vsf_bmpevt_pender_t pender;
    vsf_timeout_tick_t timeout;
    vsf_err_t pend_err;
    int get_cnt;
    int cancel_cnt;
    int timeout_cnt;
    int pending_cnt;
    int done;
    vsf_sync_reason_t last_reason;
    void (*on_pre_timer_poll)(struct waiter_ctx_t *ctx);
    void *user_arg;
} waiter_ctx_t;

static void waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    waiter_ctx_t *ctx = (waiter_ctx_t *)eda;
    if (evt == VSF_EVT_INIT) {
        ctx->pend_err = vsf_eda_bmpevt_pend(ctx->bmpevt, &ctx->pender, ctx->timeout);
        if (ctx->pend_err == VSF_ERR_NONE) {
            ctx->get_cnt++;
            ctx->last_reason = VSF_SYNC_GET;
            ctx->done = 1;
            vsf_eda_return();
        } else if (ctx->pend_err != VSF_ERR_NOT_READY) {
            ctx->done = 1;
            vsf_eda_return();
        }
    } else if (evt == VSF_EVT_SYNC_POLL || evt == VSF_EVT_SYNC_CANCEL || evt == VSF_EVT_TIMER) {
        if (evt == VSF_EVT_TIMER && ctx->on_pre_timer_poll != NULL) {
            ctx->on_pre_timer_poll(ctx);
        }
        vsf_sync_reason_t r = vsf_eda_bmpevt_poll(ctx->bmpevt, &ctx->pender, evt);
        ctx->last_reason = r;
        if (r == VSF_SYNC_GET) {
            ctx->get_cnt++;
            ctx->done = 1;
            vsf_eda_return();
        } else if (r == VSF_SYNC_CANCEL) {
            ctx->cancel_cnt++;
            ctx->done = 1;
            vsf_eda_return();
        } else if (r == VSF_SYNC_TIMEOUT) {
            ctx->timeout_cnt++;
            ctx->done = 1;
            vsf_eda_return();
        } else if (r == VSF_SYNC_PENDING) {
            ctx->pending_cnt++;
        }
    }
}

static int start_waiter(waiter_ctx_t *ctx, vsf_bmpevt_t *bmpevt, uint32_t mask,
                        uint8_t op, vsf_timeout_tick_t timeout)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->bmpevt = bmpevt;
    ctx->pender.mask = mask;
    ctx->pender.op = op;
    ctx->timeout = timeout;
    ctx->pend_err = VSF_ERR_BUG;

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = waiter_evthandler,
        .priority      = vsf_prio_0,
    };
    return vsf_eda_start(&ctx->teda.use_as__vsf_eda_t, &cfg) == VSF_ERR_NONE ? 0 : 1;
}

typedef struct sim_adapter_t {
    implement(vsf_bmpevt_adapter_t)
    int init_cnt;
    int reset_cnt;
} sim_adapter_t;

static vsf_err_t sim_adapter_init(vsf_bmpevt_adapter_t *pthis)
{
    sim_adapter_t *a = (sim_adapter_t *)pthis;
    a->init_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t sim_adapter_reset(vsf_bmpevt_adapter_t *pthis)
{
    sim_adapter_t *a = (sim_adapter_t *)pthis;
    a->reset_cnt++;
    return VSF_ERR_NONE;
}

static const vsf_bmpevt_adapter_op_t g_sim_adapter_op = {
    .init  = sim_adapter_init,
    .reset = sim_adapter_reset,
};

typedef struct init_eda_ctx_t {
    vsf_eda_t eda;
    vsf_bmpevt_t *bmpevt;
    uint_fast8_t count;
    vsf_err_t err;
    int done;
} init_eda_ctx_t;

static void init_eda_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    init_eda_ctx_t *ctx = (init_eda_ctx_t *)eda;
    if (evt == VSF_EVT_INIT) {
        ctx->err = vsf_eda_bmpevt_init(ctx->bmpevt, ctx->count);
        ctx->done = 1;
        vsf_eda_return();
    }
}

static vsf_err_t bmpevt_init_in_eda(vsf_bmpevt_t *bmpevt, uint_fast8_t count)
{
    init_eda_ctx_t ctx = {
        .bmpevt = bmpevt,
        .count = count,
        .err = VSF_ERR_BUG,
    };
    vsf_eda_cfg_t cfg = {
        .fn.evthandler = init_eda_handler,
        .priority = vsf_prio_0,
    };
    if (vsf_eda_start(&ctx.eda, &cfg) != VSF_ERR_NONE) {
        return VSF_ERR_FAIL;
    }
    vsf_kernel_unit_host_pump();
    return ctx.done ? ctx.err : VSF_ERR_FAIL;
}

static int test_and_or_autoreset_and_manual_reset(void)
{
    vsf_bmpevt_t evts;
    memset(&evts, 0, sizeof(evts));
    evts.auto_reset = EVT_BIT0 | EVT_BIT1;
    TEST_ASSERT(vsf_eda_bmpevt_init(&evts, 0u) == VSF_ERR_NONE, "init failed");

    waiter_ctx_t and_waiter;
    TEST_ASSERT(start_waiter(&and_waiter, &evts, EVT_BIT0 | EVT_BIT1, VSF_BMPEVT_AND, -1) == 0,
                "start and_waiter failed");
    vsf_kernel_unit_host_pump();

    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT0) == VSF_ERR_NONE, "set(BIT0) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(and_waiter.get_cnt == 0 && and_waiter.pending_cnt >= 1 && and_waiter.done == 0,
                "AND waiter woke early");

    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT1) == VSF_ERR_NONE, "set(BIT1) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(and_waiter.get_cnt == 1 && and_waiter.done == 1, "AND waiter did not wake");

    vsf_bmpevt_pender_t p0 = { .mask = EVT_BIT0, .op = VSF_BMPEVT_OR };
    vsf_bmpevt_pender_t p1 = { .mask = EVT_BIT1, .op = VSF_BMPEVT_OR };
    TEST_ASSERT(vsf_eda_bmpevt_pend(&evts, &p0, 0) == VSF_ERR_NOT_READY, "BIT0 not auto-reset");
    TEST_ASSERT(vsf_eda_bmpevt_pend(&evts, &p1, 0) == VSF_ERR_NOT_READY, "BIT1 not auto-reset");

    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT2) == VSF_ERR_NONE, "set(BIT2) failed");
    vsf_bmpevt_pender_t p2 = { .mask = EVT_BIT2, .op = VSF_BMPEVT_OR };
    TEST_ASSERT(vsf_eda_bmpevt_pend(&evts, &p2, 0) == VSF_ERR_NONE, "BIT2 should be set");
    TEST_ASSERT(vsf_eda_bmpevt_reset(&evts, EVT_BIT2) == VSF_ERR_NONE, "reset(BIT2) failed");
    TEST_ASSERT(vsf_eda_bmpevt_pend(&evts, &p2, 0) == VSF_ERR_NOT_READY, "BIT2 should be cleared");

    return 0;
}

static int test_selective_cancel_and_next_traversal(void)
{
    vsf_bmpevt_t evts;
    memset(&evts, 0, sizeof(evts));
    TEST_ASSERT(vsf_eda_bmpevt_init(&evts, 0u) == VSF_ERR_NONE, "init failed");

    waiter_ctx_t w0, w1, w2;
    TEST_ASSERT(start_waiter(&w0, &evts, EVT_BIT0, VSF_BMPEVT_OR, -1) == 0, "start w0");
    TEST_ASSERT(start_waiter(&w1, &evts, EVT_BIT1, VSF_BMPEVT_OR, -1) == 0, "start w1");
    TEST_ASSERT(start_waiter(&w2, &evts, EVT_BIT0, VSF_BMPEVT_OR, -1) == 0, "start w2");
    vsf_kernel_unit_host_pump();

    /* Cancel BIT1: w1 cancels, while w0 and w2 (BIT0) stay pending */
    TEST_ASSERT(vsf_eda_bmpevt_cancel(&evts, EVT_BIT1) == VSF_ERR_NONE, "cancel(BIT1)");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w0.cancel_cnt == 0 && w0.done == 0, "w0 must NOT be cancelled by BIT1");
    TEST_ASSERT(w1.cancel_cnt == 1 && w1.done == 1, "w1 must be cancelled");
    TEST_ASSERT(w2.cancel_cnt == 0 && w2.done == 0, "w2 must NOT be cancelled by BIT1");

    /* Set BIT0: both w0 and trailing w2 wake (saved next across w0 removal in POLL) */
    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT0) == VSF_ERR_NONE, "set(BIT0)");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w0.get_cnt == 1 && w0.done == 1, "w0 should wake on BIT0");
    TEST_ASSERT(w2.get_cnt == 1 && w2.done == 1, "w2 should wake behind w0 on BIT0");

    /* Two waiters on BIT2,BIT3: cancel BIT2|BIT3 removes first and still forwards to second */
    waiter_ctx_t c0, c1;
    TEST_ASSERT(start_waiter(&c0, &evts, EVT_BIT2, VSF_BMPEVT_OR, -1) == 0, "start c0");
    TEST_ASSERT(start_waiter(&c1, &evts, EVT_BIT3, VSF_BMPEVT_OR, -1) == 0, "start c1");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(vsf_eda_bmpevt_cancel(&evts, EVT_BIT2 | EVT_BIT3) == VSF_ERR_NONE, "cancel(BIT2|BIT3)");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(c0.cancel_cnt == 1 && c0.done == 1, "c0 should cancel");
    TEST_ASSERT(c1.cancel_cnt == 1 && c1.done == 1, "c1 should cancel behind c0");

    return 0;
}

static int test_timeout0_cancelled_and_immediate_pend(void)
{
    vsf_bmpevt_t evts;
    memset(&evts, 0, sizeof(evts));
    TEST_ASSERT(vsf_eda_bmpevt_init(&evts, 0u) == VSF_ERR_NONE, "init failed");

    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT0) == VSF_ERR_NONE, "set(BIT0)");
    TEST_ASSERT(vsf_eda_bmpevt_cancel(&evts, EVT_BIT0) == VSF_ERR_NONE, "cancel(BIT0)");

    /* timeout == 0 on cancelled mask must return VSF_ERR_FAIL even when value has BIT0 */
    vsf_bmpevt_pender_t p0 = { .mask = EVT_BIT0, .op = VSF_BMPEVT_OR };
    TEST_ASSERT(vsf_eda_bmpevt_pend(&evts, &p0, 0) == VSF_ERR_FAIL,
                "timeout=0 pend on cancelled mask must fail");

    /* timeout != 0 when uncancelled BIT1 is already set returns VSF_ERR_NONE immediately */
    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT1) == VSF_ERR_NONE, "set(BIT1)");
    waiter_ctx_t w_imm;
    TEST_ASSERT(start_waiter(&w_imm, &evts, EVT_BIT1, VSF_BMPEVT_OR, -1) == 0, "start w_imm");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w_imm.pend_err == VSF_ERR_NONE && w_imm.get_cnt == 1 && w_imm.done == 1,
                "timeout=-1 immediate ready pend failed");

    return 0;
}

static int test_adapter_count32_and_mask_match(void)
{
    sim_adapter_t adp0 = {
        .use_as__vsf_bmpevt_adapter_t = { .op = &g_sim_adapter_op, .mask = EVT_BIT2 },
    };
    sim_adapter_t adp31 = {
        .use_as__vsf_bmpevt_adapter_t = { .op = &g_sim_adapter_op, .mask = EVT_BIT31 },
    };
    vsf_bmpevt_adapter_t *adapters[32];
    memset(adapters, 0, sizeof(adapters));
    adapters[0] = &adp0.use_as__vsf_bmpevt_adapter_t;
    adapters[31] = &adp31.use_as__vsf_bmpevt_adapter_t;

    vsf_bmpevt_t evts;
    memset(&evts, 0, sizeof(evts));
    evts.adapters = adapters;

    /* adapter_count = 32 must not truncate to 0 in 5-bit field */
    TEST_ASSERT(vsf_eda_bmpevt_init(&evts, 32u) == VSF_ERR_NONE, "init(32) failed");
    TEST_ASSERT(adp0.init_cnt == 1 && adp31.init_cnt == 1, "adp0/adp31 init missed");

    /* Reset matches adapter->mask (EVT_BIT2 at slot 0, EVT_BIT31 at slot 31), not (1 << i) */
    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT2 | EVT_BIT31) == VSF_ERR_NONE, "set failed");
    TEST_ASSERT(vsf_eda_bmpevt_reset(&evts, EVT_BIT2 | EVT_BIT31) == VSF_ERR_NONE, "reset failed");
    TEST_ASSERT(adp0.reset_cnt == 1 && adp31.reset_cnt == 1,
                "adp0/adp31 reset missed (%d,%d)", adp0.reset_cnt, adp31.reset_cnt);

    return 0;
}

static int test_adapter_sync_manual_rst_rearm(void)
{
    vsf_sync_t sync;
    memset(&sync, 0, sizeof(sync));
    TEST_ASSERT(vsf_eda_sync_init(&sync, 0u, 1u | VSF_SYNC_MANUAL_RST) == VSF_ERR_NONE,
                "sync_init failed");

    vsf_bmpevt_adapter_sync_t sync_adp = {
        .use_as__vsf_bmpevt_adapter_eda_t = {
            .use_as__vsf_bmpevt_adapter_t = {
                .op = &vsf_eda_bmpevt_adapter_sync_op,
                .mask = EVT_BIT0,
            },
        },
        .sync = &sync,
    };
    vsf_bmpevt_adapter_t *adapters[1] = {
        &sync_adp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t,
    };
    vsf_bmpevt_t evts;
    memset(&evts, 0, sizeof(evts));
    evts.auto_reset = EVT_BIT0;
    evts.adapters = adapters;

    TEST_ASSERT(bmpevt_init_in_eda(&evts, 1u) == VSF_ERR_NONE, "bmpevt_init failed");

    waiter_ctx_t w0;
    TEST_ASSERT(start_waiter(&w0, &evts, EVT_BIT0, VSF_BMPEVT_OR, -1) == 0, "start w0");
    vsf_kernel_unit_host_pump();

    TEST_ASSERT(vsf_eda_sync_increase(&sync) == VSF_ERR_NONE, "first sync_increase");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w0.get_cnt == 1 && w0.done == 1, "w0 should wake on first sync");

    /* auto_reset called __vsf_eda_bmpevt_adapter_sync_reset -> force_reset + re-init */
    waiter_ctx_t w1;
    TEST_ASSERT(start_waiter(&w1, &evts, EVT_BIT0, VSF_BMPEVT_OR, -1) == 0, "start w1");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w1.get_cnt == 0 && w1.done == 0, "w1 must wait because sync was force-reset");

    TEST_ASSERT(vsf_eda_sync_increase(&sync) == VSF_ERR_NONE, "second sync_increase");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w1.get_cnt == 1 && w1.done == 1, "w1 did not wake on second sync (adapter not re-armed)");

    return 0;
}

static int test_adapter_bmpevt_bridge(void)
{
    vsf_bmpevt_t child;
    memset(&child, 0, sizeof(child));
    child.auto_reset = EVT_BIT0;
    TEST_ASSERT(vsf_eda_bmpevt_init(&child, 0u) == VSF_ERR_NONE, "child init");

    vsf_bmpevt_adapter_bmpevt_t bridge = {
        .use_as__vsf_bmpevt_adapter_eda_t = {
            .use_as__vsf_bmpevt_adapter_t = {
                .op = &vsf_eda_bmpevt_adapter_bmpevt_op,
                .mask = EVT_BIT0,
            },
        },
        .bmpevt = &child,
        .pender = { .mask = EVT_BIT0, .op = VSF_BMPEVT_OR },
    };
    vsf_bmpevt_adapter_t *adapters[1] = {
        &bridge.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t,
    };
    vsf_bmpevt_t parent;
    memset(&parent, 0, sizeof(parent));
    parent.auto_reset = EVT_BIT0;
    parent.adapters = adapters;

    TEST_ASSERT(bmpevt_init_in_eda(&parent, 1u) == VSF_ERR_NONE, "parent init");

    waiter_ctx_t w0;
    TEST_ASSERT(start_waiter(&w0, &parent, EVT_BIT0, VSF_BMPEVT_OR, -1) == 0, "start w0");
    vsf_kernel_unit_host_pump();

    TEST_ASSERT(vsf_eda_bmpevt_set(&child, EVT_BIT0) == VSF_ERR_NONE, "child set");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w0.get_cnt == 1 && w0.done == 1, "parent waiter did not wake via bmpevt adapter");

    return 0;
}

static void pre_timer_set_bit1_hook(waiter_ctx_t *ctx)
{
    vsf_bmpevt_t *evts = (vsf_bmpevt_t *)ctx->user_arg;
    vsf_eda_bmpevt_set(evts, EVT_BIT1);
}

static int test_eda_polling_cancel_and_timer_rescue(void)
{
    /* Part A: VSF_EVT_SYNC_CANCEL arrives on active eda_polling waiter before its queued POLL */
    vsf_bmpevt_t evts;
    memset(&evts, 0, sizeof(evts));
    TEST_ASSERT(vsf_eda_bmpevt_init(&evts, 0u) == VSF_ERR_NONE, "init failed");

    waiter_ctx_t w0, w1;
    TEST_ASSERT(start_waiter(&w0, &evts, EVT_BIT0, VSF_BMPEVT_OR, -1) == 0, "start w0");
    TEST_ASSERT(start_waiter(&w1, &evts, EVT_BIT1, VSF_BMPEVT_OR, -1) == 0, "start w1");
    vsf_kernel_unit_host_pump();

    TEST_ASSERT(vsf_eda_bmpevt_cancel(&evts, EVT_BIT0) == VSF_ERR_NONE, "cancel(BIT0)");
    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT1) == VSF_ERR_NONE, "set(BIT1)");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w0.cancel_cnt == 1 && w0.done == 1, "w0 should cancel");
    TEST_ASSERT(w1.get_cnt == 1 && w1.done == 1, "w1 frozen after cancel on eda_polling");
    waiter_ctx_t w_after;
    TEST_ASSERT(start_waiter(&w_after, &evts, EVT_BIT1, VSF_BMPEVT_OR, -1) == 0, "start w_after");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w_after.pend_err == VSF_ERR_NONE && w_after.done == 1, "is_polling remained stuck");

    /* Part B: VSF_EVT_TIMER arrives on waiter while preemptive set(BIT1) sets eda_polling = &t0 */
    vsf_bmpevt_t tevts;
    memset(&tevts, 0, sizeof(tevts));
    TEST_ASSERT(vsf_eda_bmpevt_init(&tevts, 0u) == VSF_ERR_NONE, "tevts init failed");

    waiter_ctx_t t0, t1, t_after;
    TEST_ASSERT(start_waiter(&t0, &tevts, EVT_BIT0, VSF_BMPEVT_OR, 5) == 0, "start t0");
    t0.on_pre_timer_poll = pre_timer_set_bit1_hook;
    t0.user_arg = &tevts;
    TEST_ASSERT(start_waiter(&t1, &tevts, EVT_BIT1, VSF_BMPEVT_OR, -1) == 0, "start t1");
    vsf_kernel_unit_host_pump();

    vsf_kernel_unit_host_advance_ms(6u);
    TEST_ASSERT(t0.timeout_cnt == 1 && t0.done == 1, "t0 did not timeout");
    TEST_ASSERT(t1.get_cnt == 1 && t1.done == 1, "t1 frozen after timer on eda_polling");
    TEST_ASSERT(start_waiter(&t_after, &tevts, EVT_BIT1, VSF_BMPEVT_OR, -1) == 0, "start t_after");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(t_after.pend_err == VSF_ERR_NONE && t_after.done == 1, "timer left is_polling stuck");

    return 0;
}

static int test_pend_while_polling_repoll(void)
{
    vsf_bmpevt_t evts;
    memset(&evts, 0, sizeof(evts));
    TEST_ASSERT(vsf_eda_bmpevt_init(&evts, 0u) == VSF_ERR_NONE, "init failed");

    waiter_ctx_t w0, w_late;
    TEST_ASSERT(start_waiter(&w0, &evts, EVT_BIT0, VSF_BMPEVT_OR, -1) == 0, "start w0");
    vsf_kernel_unit_host_pump();

    /* Start polling via set(BIT1); before pumping, w_late pends on BIT1 while is_polling==true */
    TEST_ASSERT(vsf_eda_bmpevt_set(&evts, EVT_BIT1) == VSF_ERR_NONE, "set(BIT1)");
    TEST_ASSERT(start_waiter(&w_late, &evts, EVT_BIT1, VSF_BMPEVT_OR, -1) == 0, "start w_late");
    vsf_kernel_unit_host_pump();

    TEST_ASSERT(w0.get_cnt == 0 && w0.done == 0, "w0 must stay pending on BIT0");
    TEST_ASSERT(w_late.get_cnt == 1 && w_late.done == 1, "w_late must wake via repoll");
    waiter_ctx_t w_after;
    TEST_ASSERT(start_waiter(&w_after, &evts, EVT_BIT1, VSF_BMPEVT_OR, -1) == 0, "start w_after");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(w_after.pend_err == VSF_ERR_NONE && w_after.done == 1, "is_polling must clear after repoll");

    return 0;
}

int main(void)
{
    vsf_kernel_unit_host_boot();

    if (test_and_or_autoreset_and_manual_reset() != 0 ||
        test_selective_cancel_and_next_traversal() != 0 ||
        test_timeout0_cancelled_and_immediate_pend() != 0 ||
        test_adapter_count32_and_mask_match() != 0 ||
        test_adapter_sync_manual_rst_rearm() != 0 ||
        test_adapter_bmpevt_bridge() != 0 ||
        test_eda_polling_cancel_and_timer_rescue() != 0 ||
        test_pend_while_polling_repoll() != 0) {
        return 1;
    }

    printf("PASS: vsf_eda_bmpevt unit tests (all 9 defect regressions)\n");
    return 0;
}
