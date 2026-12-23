#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

extern void vsf_kernel_unit_boot(void);
extern void vsf_kernel_unit_pump(void);
extern void vsf_kernel_unit_pump_prio(uint32_t prio);
extern void vsf_kernel_unit_tick_set(vsf_systimer_tick_t tick);
extern void vsf_kernel_unit_tick_advance(vsf_systimer_tick_t delta);

/* --- Case 0: __vsf_bmpevt_wait_for timeout passes evt and resets polling_state --- */
static vsf_bmpevt_t __bmpevt;
static vsf_bmpevt_pender_t __pender;
static vsf_teda_t __bmp_eda;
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

/* --- Case 1: __vsf_yield ignores non-VSF_EVT_YIELD events --- */
static vsf_eda_t __yield_eda;
static uint32_t __yield_calls;
static uint32_t __yield_non_yield_rets;
static uint32_t __yield_done;

static void __yield_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if ((evt == VSF_EVT_INIT) || (evt == VSF_EVT_USER) || (evt == VSF_EVT_YIELD)) {
        __yield_calls++;
        vsf_evt_t res = __vsf_yield();
        if (res == VSF_EVT_NONE) {
            __yield_non_yield_rets++;
        } else if (res == VSF_EVT_YIELD) {
            __yield_done++;
        }
    }
}

static void __vsf_test_simple_shell_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        vsf_kernel_unit_boot();
        vsf_kernel_unit_tick_set(100u);

        memset(&__bmpevt, 0, sizeof(__bmpevt));
        __bmpevt.auto_reset = 0x01u;
        vsf_eda_bmpevt_init(&__bmpevt, 0);
        __pender.mask = 0x01u;
        __pender.op = VSF_BMPEVT_AND;

        memset(&__bmp_eda, 0, sizeof(__bmp_eda));
        __bmp_step = 0u;
        __bmp_reason1 = VSF_SYNC_FAIL;
        __bmp_reason2 = VSF_SYNC_FAIL;

        vsf_eda_cfg_t cfg = { 0 };
        cfg.priority = 0;
        cfg.fn.evthandler = __bmp_waiter_handler;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_teda_start(&__bmp_eda, &cfg));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __bmp_step, 0u);
        VSF_TEST_ASSERT_CTX(runner, vsf_eda_polling_state_get(&__bmp_eda.use_as__vsf_eda_t));

        /* Timeout expires: must pass VSF_EVT_TIMER -> VSF_SYNC_TIMEOUT and reset polling_state */
        vsf_kernel_unit_tick_advance(60u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __bmp_step, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, (int)__bmp_reason1, (int)VSF_SYNC_TIMEOUT);
        VSF_TEST_ASSERT_CTX(runner, !vsf_eda_polling_state_get(&__bmp_eda.use_as__vsf_eda_t));

        /* Next wait_for starts cleanly from PEND state and gets bit when set */
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__bmp_eda.use_as__vsf_eda_t, VSF_EVT_USER));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __bmp_step, 1u);

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_bmpevt_set(&__bmpevt, 0x01u));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __bmp_step, 2u);
        VSF_TEST_ASSERT_EQ_CTX(runner, (int)__bmp_reason2, (int)VSF_SYNC_GET);
    } else if (case_idx == 1u) {
        vsf_kernel_unit_boot();
        memset(&__yield_eda, 0, sizeof(__yield_eda));
        __yield_calls = 0u;
        __yield_non_yield_rets = 0u;
        __yield_done = 0u;

        vsf_eda_cfg_t cfg = { 0 };
        cfg.priority = 0;
        cfg.fn.evthandler = __yield_handler;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_start(&__yield_eda, &cfg));
        /* Notice __vsf_yield in INIT posts VSF_EVT_YIELD; enqueue VSF_EVT_USER after it?
         * Instead post VSF_EVT_USER before pumping or during INIT:
         * Even simpler: check polling_state after first poll if we use priority or post VSF_EVT_USER first?
         * Since vsf_eda_start posts VSF_EVT_INIT, after INIT runs, VSF_EVT_YIELD is queued.
         * Let us test __vsf_yield directly when polling_state is set by posting VSF_EVT_USER
         * while VSF_EVT_YIELD is not yet current event! */
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __yield_done, 1u);
        VSF_TEST_ASSERT_CTX(runner, !vsf_eda_polling_state_get(&__yield_eda));

        /* Manually set polling_state = true (simulating waiting for VSF_EVT_YIELD) and send VSF_EVT_USER */
        vsf_eda_polling_state_set(&__yield_eda, true);
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__yield_eda, VSF_EVT_USER));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __yield_done, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __yield_non_yield_rets, 2u);
        VSF_TEST_ASSERT_CTX(runner, vsf_eda_polling_state_get(&__yield_eda));

        /* Now send actual VSF_EVT_YIELD */
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__yield_eda, VSF_EVT_YIELD));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __yield_done, 2u);
        VSF_TEST_ASSERT_CTX(runner, !vsf_eda_polling_state_get(&__yield_eda));
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_simple_shell_unit = {
    .name       = "kernel_simple_shell_unit",
    .tags       = "unit,kernel,shell",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_simple_shell_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_simple_shell_unit);
