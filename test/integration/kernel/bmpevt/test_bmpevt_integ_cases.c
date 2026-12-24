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

#include "bmpevt_integ_priv.h"

static struct {
    vsf_bmpevt_t evts;
    integ_waiter_t and_waiter;
    integ_waiter_t or_waiter;
} g_c0;

static struct {
    vsf_bmpevt_t evts;
    integ_waiter_t w0;
    integ_waiter_t w1;
    integ_waiter_t w2;
    integ_waiter_t c0;
    integ_waiter_t c1;
} g_c1;

static struct {
    vsf_bmpevt_t evts;
    integ_waiter_t t_short;
    integ_waiter_t t_long;
    integ_waiter_t w_imm;
} g_c2;

static struct {
    vsf_bmpevt_t evts_a;
    integ_waiter_t w0;
    integ_waiter_t w1;
    integ_waiter_t w_after;
    vsf_bmpevt_t evts_b;
    integ_waiter_t t0;
    integ_waiter_t t1;
    integ_waiter_t t_after;
} g_c3;

static struct {
    vsf_bmpevt_t evts;
    integ_waiter_t w0;
    integ_waiter_t w1;
    integ_waiter_t w_late;
    integ_waiter_t w_after;
} g_c4;

static vsf_err_t sim_adapter_init(vsf_bmpevt_adapter_t *pthis)
{
    integ_sim_adapter_t *a = (integ_sim_adapter_t *)pthis;
    a->init_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t sim_adapter_reset(vsf_bmpevt_adapter_t *pthis)
{
    integ_sim_adapter_t *a = (integ_sim_adapter_t *)pthis;
    a->reset_cnt++;
    return VSF_ERR_NONE;
}

static const vsf_bmpevt_adapter_op_t g_sim_adapter_op = {
    .init  = sim_adapter_init,
    .reset = sim_adapter_reset,
};

static integ_sim_adapter_t g_c5_adp0 = {
    .use_as__vsf_bmpevt_adapter_t = {
        .op   = &g_sim_adapter_op,
        .mask = EVT_BIT2,
    },
};

static integ_sim_adapter_t g_c5_adp31 = {
    .use_as__vsf_bmpevt_adapter_t = {
        .op   = &g_sim_adapter_op,
        .mask = EVT_BIT31,
    },
};

static vsf_bmpevt_adapter_sync_t g_c5_sync_adp = {
    .use_as__vsf_bmpevt_adapter_eda_t = {
        .use_as__vsf_bmpevt_adapter_t = {
            .op   = &vsf_eda_bmpevt_adapter_sync_op,
            .mask = EVT_BIT0,
        },
    },
};

static vsf_bmpevt_adapter_bmpevt_t g_c5_bridge = {
    .use_as__vsf_bmpevt_adapter_eda_t = {
        .use_as__vsf_bmpevt_adapter_t = {
            .op   = &vsf_eda_bmpevt_adapter_bmpevt_op,
            .mask = EVT_BIT0,
        },
    },
};

static struct {
    vsf_bmpevt_adapter_t *adapters32[32];
    vsf_bmpevt_t evts32;

    vsf_sync_t sync;
    vsf_bmpevt_adapter_t *sync_adapters[1];
    vsf_bmpevt_t evts_sync;
    integ_waiter_t sw0;
    integ_waiter_t sw1;

    vsf_bmpevt_t child;
    vsf_bmpevt_adapter_t *bridge_adapters[1];
    vsf_bmpevt_t parent;
    integ_waiter_t pw0;
    integ_waiter_t pw1;
} g_c5;

static void pre_timer_set_bit1(integ_waiter_t *ctx)
{
    vsf_bmpevt_t *evts = (vsf_bmpevt_t *)ctx->user_arg;
    vsf_eda_bmpevt_set(evts, EVT_BIT1);
}

void integ_step_case0(void)
{
    if (g_integ.step == 0u) {
        memset(&g_c0, 0, sizeof(g_c0));
        memset(&g_integ.res0, 0, sizeof(g_integ.res0));
        g_c0.evts.auto_reset = EVT_BIT0 | EVT_BIT1;
        VSF_ASSERT(vsf_eda_bmpevt_init(&g_c0.evts, 0u) == VSF_ERR_NONE);
        VSF_ASSERT(integ_start_waiter(&g_c0.and_waiter, &g_c0.evts,
                                      EVT_BIT0 | EVT_BIT1, VSF_BMPEVT_AND, -1, false) == 0);
        VSF_ASSERT(integ_start_waiter(&g_c0.or_waiter, &g_c0.evts,
                                      EVT_BIT2 | EVT_BIT3, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 1u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 1u) {
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c0.evts, EVT_BIT0) == VSF_ERR_NONE);
        g_integ.step = 2u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 2u) {
        g_integ.res0.early_and_get = g_c0.and_waiter.get_cnt;
        g_integ.res0.early_and_pending = g_c0.and_waiter.pending_cnt;
        g_integ.res0.early_and_done = g_c0.and_waiter.done;
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c0.evts, EVT_BIT1) == VSF_ERR_NONE);
        g_integ.step = 3u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 3u) {
        vsf_bmpevt_pender_t p0 = { .mask = EVT_BIT0, .op = VSF_BMPEVT_OR };
        vsf_bmpevt_pender_t p1 = { .mask = EVT_BIT1, .op = VSF_BMPEVT_OR };
        g_integ.res0.and_get = g_c0.and_waiter.get_cnt;
        g_integ.res0.and_done = g_c0.and_waiter.done;
        g_integ.res0.post_autoreset_b0 = vsf_eda_bmpevt_pend(&g_c0.evts, &p0, 0);
        g_integ.res0.post_autoreset_b1 = vsf_eda_bmpevt_pend(&g_c0.evts, &p1, 0);
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c0.evts, EVT_BIT2) == VSF_ERR_NONE);
        g_integ.step = 4u;
        vsf_teda_set_timer_ms(10u);
    } else {
        vsf_bmpevt_pender_t p2 = { .mask = EVT_BIT2, .op = VSF_BMPEVT_OR };
        g_integ.res0.or_get = g_c0.or_waiter.get_cnt;
        g_integ.res0.or_done = g_c0.or_waiter.done;
        g_integ.res0.b2_before_reset = vsf_eda_bmpevt_pend(&g_c0.evts, &p2, 0);
        VSF_ASSERT(vsf_eda_bmpevt_reset(&g_c0.evts, EVT_BIT2) == VSF_ERR_NONE);
        g_integ.res0.b2_after_reset = vsf_eda_bmpevt_pend(&g_c0.evts, &p2, 0);
        integ_finish_cmd();
    }
}

void integ_step_case1(void)
{
    if (g_integ.step == 0u) {
        memset(&g_c1, 0, sizeof(g_c1));
        memset(&g_integ.res1, 0, sizeof(g_integ.res1));
        VSF_ASSERT(vsf_eda_bmpevt_init(&g_c1.evts, 0u) == VSF_ERR_NONE);
        VSF_ASSERT(integ_start_waiter(&g_c1.w0, &g_c1.evts, EVT_BIT0, VSF_BMPEVT_OR, -1, false) == 0);
        VSF_ASSERT(integ_start_waiter(&g_c1.w1, &g_c1.evts, EVT_BIT1, VSF_BMPEVT_OR, -1, false) == 0);
        VSF_ASSERT(integ_start_waiter(&g_c1.w2, &g_c1.evts, EVT_BIT0, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 1u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 1u) {
        VSF_ASSERT(vsf_eda_bmpevt_cancel(&g_c1.evts, EVT_BIT1) == VSF_ERR_NONE);
        g_integ.step = 2u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 2u) {
        g_integ.res1.w0_cancel_mid = g_c1.w0.cancel_cnt;
        g_integ.res1.w0_done_mid = g_c1.w0.done;
        g_integ.res1.w1_cancel_mid = g_c1.w1.cancel_cnt;
        g_integ.res1.w1_done_mid = g_c1.w1.done;
        g_integ.res1.w2_cancel_mid = g_c1.w2.cancel_cnt;
        g_integ.res1.w2_done_mid = g_c1.w2.done;
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c1.evts, EVT_BIT0) == VSF_ERR_NONE);
        g_integ.step = 3u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 3u) {
        g_integ.res1.w0_get = g_c1.w0.get_cnt;
        g_integ.res1.w0_done = g_c1.w0.done;
        g_integ.res1.w2_get = g_c1.w2.get_cnt;
        g_integ.res1.w2_done = g_c1.w2.done;
        VSF_ASSERT(integ_start_waiter(&g_c1.c0, &g_c1.evts, EVT_BIT2, VSF_BMPEVT_OR, -1, false) == 0);
        VSF_ASSERT(integ_start_waiter(&g_c1.c1, &g_c1.evts, EVT_BIT3, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 4u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 4u) {
        VSF_ASSERT(vsf_eda_bmpevt_cancel(&g_c1.evts, EVT_BIT2 | EVT_BIT3) == VSF_ERR_NONE);
        g_integ.step = 5u;
        vsf_teda_set_timer_ms(10u);
    } else {
        g_integ.res1.c0_cancel = g_c1.c0.cancel_cnt;
        g_integ.res1.c0_done = g_c1.c0.done;
        g_integ.res1.c1_cancel = g_c1.c1.cancel_cnt;
        g_integ.res1.c1_done = g_c1.c1.done;
        integ_finish_cmd();
    }
}

void integ_step_case2(void)
{
    if (g_integ.step == 0u) {
        memset(&g_c2, 0, sizeof(g_c2));
        memset(&g_integ.res2, 0, sizeof(g_integ.res2));
        VSF_ASSERT(vsf_eda_bmpevt_init(&g_c2.evts, 0u) == VSF_ERR_NONE);
        VSF_ASSERT(integ_start_waiter(&g_c2.t_short, &g_c2.evts, EVT_BIT0, VSF_BMPEVT_OR,
                                      (vsf_timeout_tick_t)vsf_systimer_ms_to_tick(25u), false) == 0);
        VSF_ASSERT(integ_start_waiter(&g_c2.t_long, &g_c2.evts, EVT_BIT1, VSF_BMPEVT_OR,
                                      (vsf_timeout_tick_t)vsf_systimer_ms_to_tick(400u), false) == 0);
        g_integ.step = 1u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 1u) {
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c2.evts, EVT_BIT1) == VSF_ERR_NONE);
        g_integ.step = 2u;
        g_integ.retry_cnt = 0u;
        vsf_teda_set_timer_ms(35u);
    } else if (g_integ.step == 2u) {
        if ((!g_c2.t_short.done || !g_c2.t_long.done) && (g_integ.retry_cnt < 50u)) {
            g_integ.retry_cnt++;
            vsf_teda_set_timer_ms(10u);
            return;
        }
        vsf_bmpevt_pender_t p2 = { .mask = EVT_BIT2, .op = VSF_BMPEVT_OR };
        g_integ.res2.t_short_timeout = g_c2.t_short.timeout_cnt;
        g_integ.res2.t_short_get = g_c2.t_short.get_cnt;
        g_integ.res2.t_short_done = g_c2.t_short.done;
        g_integ.res2.t_long_get = g_c2.t_long.get_cnt;
        g_integ.res2.t_long_timeout = g_c2.t_long.timeout_cnt;
        g_integ.res2.t_long_done = g_c2.t_long.done;
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c2.evts, EVT_BIT2) == VSF_ERR_NONE);
        VSF_ASSERT(vsf_eda_bmpevt_cancel(&g_c2.evts, EVT_BIT2) == VSF_ERR_NONE);
        g_integ.res2.timeout0_cancelled_err = vsf_eda_bmpevt_pend(&g_c2.evts, &p2, 0);
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c2.evts, EVT_BIT3) == VSF_ERR_NONE);
        VSF_ASSERT(integ_start_waiter(&g_c2.w_imm, &g_c2.evts, EVT_BIT3, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 3u;
        vsf_teda_set_timer_ms(10u);
    } else {
        g_integ.res2.imm_pend_err = g_c2.w_imm.pend_err;
        g_integ.res2.imm_get = g_c2.w_imm.get_cnt;
        g_integ.res2.imm_done = g_c2.w_imm.done;
        integ_finish_cmd();
    }
}

void integ_step_case3(void)
{
    if (g_integ.step == 0u) {
        memset(&g_c3, 0, sizeof(g_c3));
        memset(&g_integ.res3, 0, sizeof(g_integ.res3));
        VSF_ASSERT(vsf_eda_bmpevt_init(&g_c3.evts_a, 0u) == VSF_ERR_NONE);
        VSF_ASSERT(integ_start_waiter(&g_c3.w0, &g_c3.evts_a, EVT_BIT0, VSF_BMPEVT_OR, -1, false) == 0);
        VSF_ASSERT(integ_start_waiter(&g_c3.w1, &g_c3.evts_a, EVT_BIT1, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 1u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 1u) {
        VSF_ASSERT(vsf_eda_bmpevt_cancel(&g_c3.evts_a, EVT_BIT0) == VSF_ERR_NONE);
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c3.evts_a, EVT_BIT1) == VSF_ERR_NONE);
        g_integ.step = 2u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 2u) {
        VSF_ASSERT(integ_start_waiter(&g_c3.w_after, &g_c3.evts_a, EVT_BIT1, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 3u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 3u) {
        g_integ.res3.w0_cancel = g_c3.w0.cancel_cnt;
        g_integ.res3.w0_done = g_c3.w0.done;
        g_integ.res3.w1_get = g_c3.w1.get_cnt;
        g_integ.res3.w1_done = g_c3.w1.done;
        g_integ.res3.w_after_pend_err = g_c3.w_after.pend_err;
        g_integ.res3.w_after_done = g_c3.w_after.done;

        VSF_ASSERT(vsf_eda_bmpevt_init(&g_c3.evts_b, 0u) == VSF_ERR_NONE);
        VSF_ASSERT(integ_start_waiter(&g_c3.t0, &g_c3.evts_b, EVT_BIT0, VSF_BMPEVT_OR,
                                      (vsf_timeout_tick_t)vsf_systimer_ms_to_tick(20u), false) == 0);
        g_c3.t0.on_pre_timer_poll = pre_timer_set_bit1;
        g_c3.t0.user_arg = &g_c3.evts_b;
        VSF_ASSERT(integ_start_waiter(&g_c3.t1, &g_c3.evts_b, EVT_BIT1, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 4u;
        g_integ.retry_cnt = 0u;
        vsf_teda_set_timer_ms(35u);
    } else if (g_integ.step == 4u) {
        if ((!g_c3.t0.done || !g_c3.t1.done) && (g_integ.retry_cnt < 50u)) {
            g_integ.retry_cnt++;
            vsf_teda_set_timer_ms(10u);
            return;
        }
        VSF_ASSERT(integ_start_waiter(&g_c3.t_after, &g_c3.evts_b, EVT_BIT1, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 5u;
        vsf_teda_set_timer_ms(10u);
    } else {
        g_integ.res3.t0_timeout = g_c3.t0.timeout_cnt;
        g_integ.res3.t0_done = g_c3.t0.done;
        g_integ.res3.t1_get = g_c3.t1.get_cnt;
        g_integ.res3.t1_done = g_c3.t1.done;
        g_integ.res3.t_after_pend_err = g_c3.t_after.pend_err;
        g_integ.res3.t_after_done = g_c3.t_after.done;
        integ_finish_cmd();
    }
}

void integ_step_case4(void)
{
    if (g_integ.step == 0u) {
        memset(&g_c4, 0, sizeof(g_c4));
        memset(&g_integ.res4, 0, sizeof(g_integ.res4));
        VSF_ASSERT(vsf_eda_bmpevt_init(&g_c4.evts, 0u) == VSF_ERR_NONE);
        VSF_ASSERT(integ_start_waiter(&g_c4.w0, &g_c4.evts, EVT_BIT0, VSF_BMPEVT_OR, -1, false) == 0);
        VSF_ASSERT(integ_start_waiter(&g_c4.w1, &g_c4.evts, EVT_BIT2, VSF_BMPEVT_OR, -1, false) == 0);
        VSF_ASSERT(integ_start_waiter(&g_c4.w_late, &g_c4.evts, EVT_BIT1, VSF_BMPEVT_OR, -1, true) == 0);
        g_integ.step = 1u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 1u) {
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c4.evts, EVT_BIT1) == VSF_ERR_NONE);
        VSF_ASSERT(vsf_eda_post_evt(&g_c4.w_late.teda.use_as__vsf_eda_t, VSF_EVT_USER) == VSF_ERR_NONE);
        g_integ.step = 2u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 2u) {
        g_integ.res4.w0_get_mid = g_c4.w0.get_cnt;
        g_integ.res4.w1_get_mid = g_c4.w1.get_cnt;
        g_integ.res4.w_late_pend_err = g_c4.w_late.pend_err;
        g_integ.res4.w_late_get = g_c4.w_late.get_cnt;
        g_integ.res4.w_late_done = g_c4.w_late.done;
        VSF_ASSERT(integ_start_waiter(&g_c4.w_after, &g_c4.evts, EVT_BIT1, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 3u;
        vsf_teda_set_timer_ms(10u);
    } else if (g_integ.step == 3u) {
        g_integ.res4.w_after_pend_err = g_c4.w_after.pend_err;
        g_integ.res4.w_after_done = g_c4.w_after.done;
        VSF_ASSERT(vsf_eda_bmpevt_cancel(&g_c4.evts, EVT_BIT0 | EVT_BIT2) == VSF_ERR_NONE);
        g_integ.step = 4u;
        vsf_teda_set_timer_ms(10u);
    } else {
        g_integ.res4.w0_cancel_end = g_c4.w0.cancel_cnt;
        g_integ.res4.w1_cancel_end = g_c4.w1.cancel_cnt;
        integ_finish_cmd();
    }
}

static void case5_init_all(void)
{
    memset(&g_c5, 0, sizeof(g_c5));
    memset(&g_integ.res5, 0, sizeof(g_integ.res5));

    g_c5_adp0.init_cnt = 0;
    g_c5_adp0.reset_cnt = 0;
    g_c5_adp31.init_cnt = 0;
    g_c5_adp31.reset_cnt = 0;
    g_c5.adapters32[0] = &g_c5_adp0.use_as__vsf_bmpevt_adapter_t;
    g_c5.adapters32[31] = &g_c5_adp31.use_as__vsf_bmpevt_adapter_t;
    g_c5.evts32.adapters = g_c5.adapters32;

    VSF_ASSERT(vsf_eda_bmpevt_init(&g_c5.evts32, 32u) == VSF_ERR_NONE);
    VSF_ASSERT(vsf_eda_bmpevt_set(&g_c5.evts32, EVT_BIT2 | EVT_BIT31) == VSF_ERR_NONE);
    VSF_ASSERT(vsf_eda_bmpevt_reset(&g_c5.evts32, EVT_BIT2 | EVT_BIT31) == VSF_ERR_NONE);
    g_integ.res5.adp0_init = g_c5_adp0.init_cnt;
    g_integ.res5.adp31_init = g_c5_adp31.init_cnt;
    g_integ.res5.adp0_reset = g_c5_adp0.reset_cnt;
    g_integ.res5.adp31_reset = g_c5_adp31.reset_cnt;

    VSF_ASSERT(vsf_eda_sync_init(&g_c5.sync, 0u, 1u | VSF_SYNC_MANUAL_RST) == VSF_ERR_NONE);
    g_c5_sync_adp.sync = &g_c5.sync;
    g_c5.sync_adapters[0] =
        &g_c5_sync_adp.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t;
    g_c5.evts_sync.auto_reset = EVT_BIT0;
    g_c5.evts_sync.adapters = g_c5.sync_adapters;
    VSF_ASSERT(vsf_eda_bmpevt_init(&g_c5.evts_sync, 1u) == VSF_ERR_NONE);
    VSF_ASSERT(integ_start_waiter(&g_c5.sw0, &g_c5.evts_sync, EVT_BIT0, VSF_BMPEVT_OR, -1, false) == 0);
}

static void case5_init_bridge(void)
{
    g_c5.child.auto_reset = EVT_BIT0;
    VSF_ASSERT(vsf_eda_bmpevt_init(&g_c5.child, 0u) == VSF_ERR_NONE);
    g_c5_bridge.bmpevt = &g_c5.child;
    g_c5_bridge.pender.mask = EVT_BIT0;
    g_c5_bridge.pender.op = VSF_BMPEVT_OR;
    g_c5.bridge_adapters[0] =
        &g_c5_bridge.use_as__vsf_bmpevt_adapter_eda_t.use_as__vsf_bmpevt_adapter_t;
    g_c5.parent.auto_reset = EVT_BIT0;
    g_c5.parent.adapters = g_c5.bridge_adapters;
    VSF_ASSERT(vsf_eda_bmpevt_init(&g_c5.parent, 1u) == VSF_ERR_NONE);
    VSF_ASSERT(integ_start_waiter(&g_c5.pw0, &g_c5.parent, EVT_BIT0, VSF_BMPEVT_OR, -1, false) == 0);
}

void integ_step_case5(void)
{
    if (g_integ.step == 0u) {
        case5_init_all();
        g_integ.step = 1u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 1u) {
        VSF_ASSERT(vsf_eda_sync_increase(&g_c5.sync) == VSF_ERR_NONE);
        g_integ.step = 2u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 2u) {
        g_integ.res5.sw0_get = g_c5.sw0.get_cnt;
        g_integ.res5.sw0_done = g_c5.sw0.done;
        VSF_ASSERT(integ_start_waiter(&g_c5.sw1, &g_c5.evts_sync, EVT_BIT0, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 3u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 3u) {
        g_integ.res5.sw1_before_get = g_c5.sw1.get_cnt;
        g_integ.res5.sw1_before_done = g_c5.sw1.done;
        VSF_ASSERT(vsf_eda_sync_increase(&g_c5.sync) == VSF_ERR_NONE);
        g_integ.step = 4u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 4u) {
        g_integ.res5.sw1_after_get = g_c5.sw1.get_cnt;
        g_integ.res5.sw1_after_done = g_c5.sw1.done;
        case5_init_bridge();
        g_integ.step = 5u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 5u) {
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c5.child, EVT_BIT0) == VSF_ERR_NONE);
        g_integ.step = 6u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 6u) {
        g_integ.res5.pw0_get = g_c5.pw0.get_cnt;
        g_integ.res5.pw0_done = g_c5.pw0.done;
        VSF_ASSERT(integ_start_waiter(&g_c5.pw1, &g_c5.parent, EVT_BIT0, VSF_BMPEVT_OR, -1, false) == 0);
        g_integ.step = 7u;
        vsf_teda_set_timer_ms(15u);
    } else if (g_integ.step == 7u) {
        VSF_ASSERT(vsf_eda_bmpevt_set(&g_c5.child, EVT_BIT0) == VSF_ERR_NONE);
        g_integ.step = 8u;
        vsf_teda_set_timer_ms(15u);
    } else {
        g_integ.res5.pw1_get = g_c5.pw1.get_cnt;
        g_integ.res5.pw1_done = g_c5.pw1.done;
        VSF_ASSERT(vsf_eda_bmpevt_cancel(&g_c5.child, EVT_BIT0) == VSF_ERR_NONE);
        integ_finish_cmd();
    }
}
