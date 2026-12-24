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

extern void __vsf_kernel_os_start(void);
extern void __vsf_kernel_os_run_priority(vsf_prio_t priority);

bmpevt_integ_state_t g_integ;

void bmpevt_integ_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "BMPEVT_INTEG ASSERT FAIL %s:%d: %s\n", file, line, expr);
    fflush(stderr);
    abort();
}

bool vsf_driver_init(void)
{
    return true;
}

int __vsf_arch_trace(int level, const char *format, ...)
{
    (void)level;
    (void)format;
    return 0;
}

static void integ_lock(void)
{
#ifdef __WIN__
    EnterCriticalSection(&g_integ.lock);
#else
    pthread_mutex_lock(&g_integ.lock);
#endif
}

static void integ_unlock(void)
{
#ifdef __WIN__
    LeaveCriticalSection(&g_integ.lock);
#else
    pthread_mutex_unlock(&g_integ.lock);
#endif
}

static void integ_sleep_ms(uint32_t ms)
{
#ifdef __WIN__
    Sleep(ms);
#else
    usleep((useconds_t)ms * 1000u);
#endif
}

static void waiter_try_pend(integ_waiter_t *ctx)
{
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
}

static void waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    integ_waiter_t *ctx = (integ_waiter_t *)eda;
    if (evt == VSF_EVT_INIT) {
        if (!ctx->defer_until_user_evt) {
            waiter_try_pend(ctx);
        }
        return;
    }
    if (evt == VSF_EVT_USER) {
        waiter_try_pend(ctx);
        return;
    }
    if ((evt == VSF_EVT_SYNC_POLL) || (evt == VSF_EVT_SYNC_CANCEL) || (evt == VSF_EVT_TIMER)) {
        if ((evt == VSF_EVT_TIMER) && (ctx->on_pre_timer_poll != NULL)) {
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

int integ_start_waiter(integ_waiter_t *ctx, vsf_bmpevt_t *bmpevt, uint32_t mask,
                       uint8_t op, vsf_timeout_tick_t timeout, bool defer_user_evt)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->bmpevt = bmpevt;
    ctx->pender.mask = mask;
    ctx->pender.op = op;
    ctx->timeout = timeout;
    ctx->defer_until_user_evt = defer_user_evt;
    ctx->pend_err = VSF_ERR_BUG;

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = waiter_evthandler,
        .priority      = vsf_prio_0,
    };
    return (vsf_eda_start(&ctx->teda.use_as__vsf_eda_t, &cfg) == VSF_ERR_NONE) ? 0 : 1;
}

void integ_finish_cmd(void)
{
    integ_lock();
    g_integ.active_cmd = BMPEVT_CMD_NONE;
    g_integ.cmd_pending = false;
    g_integ.cmd_ack = true;
    integ_unlock();
    g_integ.step = 0u;
    g_integ.retry_cnt = 0u;
    vsf_teda_set_timer_ms(2u);
}

static void coord_dispatch_cmd(bmpevt_cmd_t cmd)
{
    switch (cmd) {
    case BMPEVT_CMD_AND_OR_AUTORESET:
        integ_step_case0();
        break;
    case BMPEVT_CMD_SELECTIVE_CANCEL:
        integ_step_case1();
        break;
    case BMPEVT_CMD_REAL_TIMER_CANCEL0:
        integ_step_case2();
        break;
    case BMPEVT_CMD_POLLING_RESCUE:
        integ_step_case3();
        break;
    case BMPEVT_CMD_PEND_WHILE_POLLING:
        integ_step_case4();
        break;
    case BMPEVT_CMD_ADAPTERS_AND_BRIDGE:
        integ_step_case5();
        break;
    default:
        integ_finish_cmd();
        break;
    }
}

static void coord_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        integ_lock();
        g_integ.booted = true;
        integ_unlock();
        vsf_teda_set_timer_ms(2u);
        return;
    }
    if (evt == VSF_EVT_TIMER) {
        bmpevt_cmd_t cmd = BMPEVT_CMD_NONE;
        bool pending = false;

        integ_lock();
        cmd = g_integ.active_cmd;
        pending = g_integ.cmd_pending;
        if (cmd == BMPEVT_CMD_QUIT) {
            g_integ.stopped = true;
        }
        integ_unlock();

        if (cmd == BMPEVT_CMD_QUIT) {
            return;
        }
        if (pending && (cmd != BMPEVT_CMD_NONE)) {
            coord_dispatch_cmd(cmd);
        } else {
            vsf_teda_set_timer_ms(2u);
        }
    }
}

static void integ_kernel_loop(void)
{
    __vsf_kernel_os_start();
    g_integ.coord.fn.evthandler = coord_evthandler;
    vsf_err_t err = vsf_teda_init(&g_integ.coord, vsf_prio_0);
    VSF_ASSERT(err == VSF_ERR_NONE);

    for (;;) {
        integ_lock();
        bool stopped = g_integ.stopped;
        integ_unlock();
        if (stopped) {
            break;
        }
        __vsf_kernel_os_run_priority(vsf_prio_0);
        integ_lock();
        stopped = g_integ.stopped;
        integ_unlock();
        if (stopped) {
            break;
        }
        vsf_arch_sleep(0);
    }
}

#ifdef __WIN__
static DWORD WINAPI integ_kernel_thread(LPVOID param) { (void)param; integ_kernel_loop(); return 0; }
#else
static void *integ_kernel_thread(void *param) { (void)param; integ_kernel_loop(); return NULL; }
#endif

static void integ_ensure_booted(void)
{
    if (g_integ.booted) {
        return;
    }
    memset(&g_integ, 0, sizeof(g_integ));

#ifdef __WIN__
    InitializeCriticalSection(&g_integ.lock);
    g_integ.thread = CreateThread(NULL, 0, integ_kernel_thread, NULL, 0, NULL);
    VSF_ASSERT(g_integ.thread != NULL);
#else
    pthread_mutex_init(&g_integ.lock, NULL);
    int rc = pthread_create(&g_integ.thread, NULL, integ_kernel_thread, NULL);
    VSF_ASSERT(rc == 0);
#endif

    for (uint32_t i = 0u; i < 2000u; i++) {
        integ_lock();
        bool booted = g_integ.booted;
        integ_unlock();
        if (booted) {
            return;
        }
        integ_sleep_ms(1u);
    }
    VSF_ASSERT(false);
}

static bool integ_run_cmd_sync(bmpevt_cmd_t cmd)
{
    integ_ensure_booted();
    integ_lock();
    g_integ.active_cmd = cmd;
    g_integ.cmd_ack = false;
    g_integ.cmd_pending = true;
    integ_unlock();

    for (uint32_t i = 0u; i < 5000u; i++) {
        integ_lock();
        bool ack = g_integ.cmd_ack;
        integ_unlock();
        if (ack) {
            return true;
        }
        integ_sleep_ms(2u);
    }
    return false;
}

void bmpevt_integ_shutdown(void)
{
    if (!g_integ.booted) {
        return;
    }
    integ_lock();
    g_integ.active_cmd = BMPEVT_CMD_QUIT;
    integ_unlock();
    vsf_arch_wakeup();

    for (uint32_t i = 0u; i < 1000u; i++) {
        integ_lock();
        bool stopped = g_integ.stopped;
        integ_unlock();
        if (stopped) {
            break;
        }
        integ_sleep_ms(2u);
    }

#ifdef __WIN__
    WaitForSingleObject(g_integ.thread, 2000u);
    CloseHandle(g_integ.thread);
    g_integ.thread = NULL;
    DeleteCriticalSection(&g_integ.lock);
#else
    pthread_join(g_integ.thread, NULL);
    pthread_mutex_destroy(&g_integ.lock);
#endif
    g_integ.booted = false;
}

static void verify_case0_and_or_autoreset(vsf_test_ctx_t *ctx)
{
    VSF_TEST_ASSERT_CTX(ctx, integ_run_cmd_sync(BMPEVT_CMD_AND_OR_AUTORESET));
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.early_and_get, 0);
    VSF_TEST_ASSERT_CTX(ctx, g_integ.res0.early_and_pending >= 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.early_and_done, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.and_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.and_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.post_autoreset_b0, VSF_ERR_NOT_READY);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.post_autoreset_b1, VSF_ERR_NOT_READY);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.or_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.or_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.b2_before_reset, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res0.b2_after_reset, VSF_ERR_NOT_READY);
}

static void verify_case1_selective_cancel(vsf_test_ctx_t *ctx)
{
    VSF_TEST_ASSERT_CTX(ctx, integ_run_cmd_sync(BMPEVT_CMD_SELECTIVE_CANCEL));
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w0_cancel_mid, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w0_done_mid, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w1_cancel_mid, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w1_done_mid, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w2_cancel_mid, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w2_done_mid, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w0_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w0_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w2_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.w2_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.c0_cancel, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.c0_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.c1_cancel, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res1.c1_done, 1);
}

static void verify_case2_real_timer_and_cancel0(vsf_test_ctx_t *ctx)
{
    VSF_TEST_ASSERT_CTX(ctx, integ_run_cmd_sync(BMPEVT_CMD_REAL_TIMER_CANCEL0));
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.t_short_timeout, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.t_short_get, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.t_short_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.t_long_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.t_long_timeout, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.t_long_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.timeout0_cancelled_err, VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.imm_pend_err, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.imm_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res2.imm_done, 1);
}

static void verify_case3_polling_rescue(vsf_test_ctx_t *ctx)
{
    VSF_TEST_ASSERT_CTX(ctx, integ_run_cmd_sync(BMPEVT_CMD_POLLING_RESCUE));
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.w0_cancel, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.w0_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.w1_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.w1_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.w_after_pend_err, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.w_after_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.t0_timeout, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.t0_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.t1_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.t1_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.t_after_pend_err, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res3.t_after_done, 1);
}

static void verify_case4_pend_while_polling(vsf_test_ctx_t *ctx)
{
    VSF_TEST_ASSERT_CTX(ctx, integ_run_cmd_sync(BMPEVT_CMD_PEND_WHILE_POLLING));
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w0_get_mid, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w1_get_mid, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w_late_pend_err, VSF_ERR_NOT_READY);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w_late_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w_late_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w_after_pend_err, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w_after_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w0_cancel_end, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res4.w1_cancel_end, 1);
}

static void verify_case5_adapters_and_bridge(vsf_test_ctx_t *ctx)
{
    VSF_TEST_ASSERT_CTX(ctx, integ_run_cmd_sync(BMPEVT_CMD_ADAPTERS_AND_BRIDGE));
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.adp0_init, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.adp31_init, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.adp0_reset, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.adp31_reset, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.sw0_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.sw0_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.sw1_before_get, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.sw1_before_done, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.sw1_after_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.sw1_after_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.pw0_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.pw0_done, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.pw1_get, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_integ.res5.pw1_done, 1);
}

static void __test_bmpevt_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx,
                                    const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0:
        verify_case0_and_or_autoreset(ctx);
        break;
    case 1:
        verify_case1_selective_cancel(ctx);
        break;
    case 2:
        verify_case2_real_timer_and_cancel0(ctx);
        break;
    case 3:
        verify_case3_polling_rescue(ctx);
        break;
    case 4:
        verify_case4_pend_while_polling(ctx);
        break;
    case 5:
        verify_case5_adapters_and_bridge(ctx);
        break;
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_kernel_bmpevt_integ = {
    .name          = "kernel.integration.bmpevt",
    .tags          = "integration,kernel,bmpevt",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 6u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_bmpevt_integ_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_bmpevt_integ);
