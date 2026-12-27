#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>

extern void vsf_kernel_unit_boot(void);
extern void vsf_kernel_unit_pump_prio(uint32_t prio);
extern void vsf_kernel_unit_tick_set(vsf_systimer_tick_t tick);
extern void vsf_kernel_unit_on_tick(void);

#define REG_Q_WAITER  0u
#define REG_Q_KERNEL  1u

static vsf_sync_t __sync;
static vsf_teda_t __waiter;
static vsf_sync_reason_t __reason;
static bool __reason_seen;
static uint32_t __foreign_seen;

static void __waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_sync_decrease(&__sync, 100);
        (void)err;
    } else if (evt == VSF_EVT_USER) {
        __foreign_seen++;
    } else if (evt == VSF_EVT_TIMER) {
        __reason = vsf_eda_sync_get_reason(&__sync, evt);
        __reason_seen = true;
    }
}

static void __vsf_test_eda_timer_requeue_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        vsf_kernel_unit_boot();
        __reason_seen = false;
        __reason = VSF_SYNC_FAIL;
        __foreign_seen = 0u;

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_sync_init(&__sync, 0, 1));
        vsf_kernel_unit_tick_set(1000u);

        vsf_eda_cfg_t cfg = { 0 };
        cfg.priority = REG_Q_WAITER;
        cfg.fn.evthandler = __waiter_evthandler;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_teda_start(&__waiter, &cfg));
        vsf_kernel_unit_pump_prio(REG_Q_WAITER);

        /* Foreign event makes waiter busy/non-empty so VSF_EVT_TIMER post fails when due */
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__waiter.use_as__vsf_eda_t, VSF_EVT_USER));

        /* Tick past due while foreign event is still pending on waiter */
        vsf_kernel_unit_tick_set(2200u);
        vsf_kernel_unit_on_tick();
        vsf_kernel_unit_pump_prio(REG_Q_KERNEL);

        /* Drain foreign event on waiter; timer must be requeued / set_due */
        vsf_kernel_unit_pump_prio(REG_Q_WAITER);
        VSF_TEST_ASSERT_EQ_CTX(runner, __foreign_seen, 1u);

        /* Next tick delivers the requeued VSF_EVT_TIMER -> VSF_SYNC_TIMEOUT */
        vsf_kernel_unit_tick_set(2300u);
        vsf_kernel_unit_on_tick();
        vsf_kernel_unit_pump_prio(REG_Q_KERNEL);
        vsf_kernel_unit_pump_prio(REG_Q_WAITER);

        VSF_TEST_ASSERT_CTX(runner, __reason_seen);
        VSF_TEST_ASSERT_EQ_CTX(runner, (int)__reason, (int)VSF_SYNC_TIMEOUT);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_eda_timer_requeue_unit = {
    .name       = "kernel_eda_timer_requeue_unit",
    .tags       = "unit,kernel,eda",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_eda_timer_requeue_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_eda_timer_requeue_unit);
