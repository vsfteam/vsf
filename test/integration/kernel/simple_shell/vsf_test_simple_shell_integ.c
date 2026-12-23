#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"
#include "./vsf_test_simple_shell_integ.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_KERNEL == ENABLED)

#include <string.h>

/* Case 0: Real VSF timer + real evtq_list + real vsf_eda_bmpevt. */
static vsf_bmpevt_t __bmpevt;
static vsf_bmpevt_pender_t __pender;
static vsf_teda_t __bmp_teda;
static vsf_eda_t __setter_eda;
static uint32_t __bmp_step;
static vsf_sync_reason_t __bmp_reason1;
static vsf_sync_reason_t __bmp_reason2;

static void __bmp_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    (void)evt;
    vsf_sync_reason_t r;

    if (__bmp_step == 0u) {
        r = __vsf_bmpevt_wait_for(&__bmpevt, &__pender, 50);
        if (r != VSF_SYNC_PENDING) {
            __bmp_reason1 = r;
            __bmp_step = 1u;
        }
    } else if (__bmp_step == 1u) {
        r = __vsf_bmpevt_wait_for(&__bmpevt, &__pender, -1);
        if (r != VSF_SYNC_PENDING) {
            __bmp_reason2 = r;
            __bmp_step = 2u;
        }
    }
}

static void __bmp_setter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        (void)vsf_eda_bmpevt_set(&__bmpevt, 0x01u);
    }
}

/* Case 1: Real evtq FIFO delivers stray VSF_EVT_USER before VSF_EVT_YIELD. */
static vsf_eda_t __yield_eda;
static vsf_evt_t __yield_trace_evt[4];
static vsf_evt_t __yield_trace_ret[4];
static bool __yield_trace_poll[4];
static uint32_t __yield_trace_len;

static void __yield_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    if (evt == VSF_EVT_INIT) {
        /* Enqueue an async VSF_EVT_USER before __vsf_yield() posts VSF_EVT_YIELD. */
        (void)vsf_eda_post_evt(eda, VSF_EVT_USER);
    }
    if ((evt == VSF_EVT_INIT) || (evt == VSF_EVT_USER) || (evt == VSF_EVT_YIELD)) {
        vsf_evt_t ret = __vsf_yield();
        if (__yield_trace_len < 4u) {
            uint32_t idx = __yield_trace_len++;
            __yield_trace_evt[idx] = evt;
            __yield_trace_ret[idx] = ret;
            __yield_trace_poll[idx] = vsf_eda_polling_state_get(eda);
        }
    }
}

static void __run_bmpevt_timer_timeout_case(vsf_test_ctx_t *ctx)
{
    simple_shell_host_boot();
    simple_shell_host_tick_set(100u);

    memset(&__bmpevt, 0, sizeof(__bmpevt));
    __bmpevt.auto_reset = 0x01u;
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_bmpevt_init(&__bmpevt, 0u));
    __pender.mask = 0x01u;
    __pender.op = VSF_BMPEVT_AND;

    memset(&__bmp_teda, 0, sizeof(__bmp_teda));
    __bmp_step = 0u;
    __bmp_reason1 = VSF_SYNC_FAIL;
    __bmp_reason2 = VSF_SYNC_FAIL;

    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = vsf_prio_0;
    cfg.fn.evthandler = __bmp_waiter_handler;
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_teda_start(&__bmp_teda, &cfg));
    simple_shell_host_pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __bmp_step, 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_eda_polling_state_get(&__bmp_teda.use_as__vsf_eda_t));

    /* Advance past due=150 on real timer daemon: real VSF_EVT_TIMER must reset polling_state. */
    simple_shell_host_advance_ticks(40u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __bmp_step, 0u);
    simple_shell_host_advance_ticks(20u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __bmp_step, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)__bmp_reason1, (int)VSF_SYNC_TIMEOUT);
    VSF_TEST_ASSERT_CTX(ctx, !vsf_eda_polling_state_get(&__bmp_teda.use_as__vsf_eda_t));

    /* Second wait_for starts cleanly from PEND and wakes on real peer vsf_eda_bmpevt_set. */
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_post_evt(&__bmp_teda.use_as__vsf_eda_t, VSF_EVT_USER));
    simple_shell_host_pump();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __bmp_step, 1u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_eda_polling_state_get(&__bmp_teda.use_as__vsf_eda_t));

    memset(&__setter_eda, 0, sizeof(__setter_eda));
    vsf_eda_cfg_t scfg = { 0 };
    scfg.priority = vsf_prio_1;
    scfg.fn.evthandler = __bmp_setter_handler;
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__setter_eda, &scfg));
    simple_shell_host_pump();

    VSF_TEST_ASSERT_EQ_CTX(ctx, __bmp_step, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)__bmp_reason2, (int)VSF_SYNC_GET);
    VSF_TEST_ASSERT_CTX(ctx, !vsf_eda_polling_state_get(&__bmp_teda.use_as__vsf_eda_t));
}

static void __run_yield_stray_evt_case(vsf_test_ctx_t *ctx)
{
    simple_shell_host_boot();
    memset(&__yield_eda, 0, sizeof(__yield_eda));
    memset(__yield_trace_evt, 0, sizeof(__yield_trace_evt));
    memset(__yield_trace_ret, 0, sizeof(__yield_trace_ret));
    memset(__yield_trace_poll, 0, sizeof(__yield_trace_poll));
    __yield_trace_len = 0u;

    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = vsf_prio_0;
    cfg.fn.evthandler = __yield_handler;
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__yield_eda, &cfg));
    simple_shell_host_pump();

    VSF_TEST_ASSERT_EQ_CTX(ctx, __yield_trace_len, 3u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)__yield_trace_evt[0], (int)VSF_EVT_INIT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)__yield_trace_ret[0], (int)VSF_EVT_NONE);
    VSF_TEST_ASSERT_CTX(ctx, __yield_trace_poll[0]);

    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)__yield_trace_evt[1], (int)VSF_EVT_USER);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)__yield_trace_ret[1], (int)VSF_EVT_NONE);
    VSF_TEST_ASSERT_CTX(ctx, __yield_trace_poll[1]);

    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)__yield_trace_evt[2], (int)VSF_EVT_YIELD);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)__yield_trace_ret[2], (int)VSF_EVT_YIELD);
    VSF_TEST_ASSERT_CTX(ctx, !__yield_trace_poll[2]);
}

static void __vsf_test_simple_shell_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __run_bmpevt_timer_timeout_case(ctx);
    } else if (case_idx == 1u) {
        __run_yield_stray_evt_case(ctx);
    } else {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_simple_shell_integ = {
    .name       = "kernel_simple_shell_integ",
    .tags       = "integration,kernel,shell",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_simple_shell_integ_run,
};

#endif
