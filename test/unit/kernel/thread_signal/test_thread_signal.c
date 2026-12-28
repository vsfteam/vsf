#define __VSF_THREAD_CLASS_IMPLEMENT
#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

extern void vsf_kernel_unit_boot(void);
extern void vsf_kernel_unit_pump(void);

dcl_vsf_thread(unit_sig_thread_t)
def_vsf_thread(unit_sig_thread_t, 4096,
    features_used(
        mem_sharable()
        mem_nonsharable()
    )
    def_params(
        bool disable_initially;
        bool step1_done;
        bool step2_done;
        bool exited;
    )
)

static uint64_t __sig_mask;
static uint32_t __sig_calls;
static int __sig_last;

static void __on_signal(vsf_thread_t *thread, int sig)
{
    (void)thread;
    __sig_mask |= (1ULL << sig);
    __sig_calls++;
    __sig_last = sig;
}

implement_vsf_thread(unit_sig_thread_t)
{
    if (vsf_this.disable_initially) {
        vsf_thread_signal_ctrl(vsf_thread_get_cur(), false);
    }
    vsf_thread_wfe(VSF_EVT_USER);
    vsf_this.step1_done = true;

    vsf_thread_wfe(VSF_EVT_USER + 1);
    vsf_this.step2_done = true;
    vsf_this.exited = true;
}

static void __vsf_test_thread_signal_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* Idle thread receives vsf_thread_signal immediately via VSF_EVT_SIGNAL */
        vsf_kernel_unit_boot();
        static unit_sig_thread_t thr;
        memset(&thr, 0, sizeof(thr));
        __sig_mask = 0u;
        __sig_calls = 0u;
        __sig_last = -1;
        thr.sighandler = __on_signal;

        init_vsf_thread(unit_sig_thread_t, &thr, 0);
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_CTX(runner, !thr.param.step1_done);

        /* Thread is idle (evt_list empty): signal must be delivered immediately */
        vsf_thread_signal(&thr.use_as__vsf_thread_t, 3);
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __sig_calls, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __sig_last, 3);
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, __sig_mask, (1ULL << 3));
        VSF_TEST_ASSERT_CTX(runner, !thr.param.step1_done);

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&thr.use_as__vsf_eda_t, VSF_EVT_USER));
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&thr.use_as__vsf_eda_t, VSF_EVT_USER + 1));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_CTX(runner, thr.param.exited);
        __vsf_unit_thread_join(&thr.param.use_as__vsf_thread_cb_t.host_thread);
    } else if (case_idx == 1u) {
        /* Non-empty evt_list defers signal to sig_pending, flushed on next wait */
        vsf_kernel_unit_boot();
        static unit_sig_thread_t thr;
        memset(&thr, 0, sizeof(thr));
        __sig_mask = 0u;
        __sig_calls = 0u;
        __sig_last = -1;
        thr.sighandler = __on_signal;

        init_vsf_thread(unit_sig_thread_t, &thr, 0);
        vsf_kernel_unit_pump();

        /* Queue VSF_EVT_USER without pumping so evt_list is non-empty */
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&thr.use_as__vsf_eda_t, VSF_EVT_USER));
        vsf_thread_signal(&thr.use_as__vsf_thread_t, 5);
        vsf_kernel_unit_pump();

        VSF_TEST_ASSERT_CTX(runner, thr.param.step1_done);
        VSF_TEST_ASSERT_EQ_CTX(runner, __sig_calls, 1u);
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, __sig_mask, (1ULL << 5));

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&thr.use_as__vsf_eda_t, VSF_EVT_USER + 1));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_CTX(runner, thr.param.exited);
        __vsf_unit_thread_join(&thr.param.use_as__vsf_thread_cb_t.host_thread);
    } else if (case_idx == 2u) {
        /* Disabled signal: direct VSF_EVT_SIGNAL is recorded in sig_pending and wait continues */
        vsf_kernel_unit_boot();
        static unit_sig_thread_t thr;
        memset(&thr, 0, sizeof(thr));
        __sig_mask = 0u;
        __sig_calls = 0u;
        __sig_last = -1;
        thr.sighandler = __on_signal;
        thr.param.disable_initially = true;

        init_vsf_thread(unit_sig_thread_t, &thr, 0);
        vsf_kernel_unit_pump();

        vsf_thread_signal(&thr.use_as__vsf_thread_t, 2);
        VSF_TEST_ASSERT_ERR_NONE_CTX(
            runner,
            vsf_eda_post_evt_msg(&thr.use_as__vsf_eda_t, VSF_EVT_SIGNAL, (void *)(uintptr_t)4)
        );
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __sig_calls, 0u);
        VSF_TEST_ASSERT_CTX(runner, !thr.param.step1_done);

        /* Re-enable signals and wake wait with VSF_EVT_USER -> pending signals 2 and 4 fire */
        VSF_TEST_ASSERT_CTX(runner, !vsf_thread_signal_ctrl(&thr.use_as__vsf_thread_t, true));
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&thr.use_as__vsf_eda_t, VSF_EVT_USER));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_CTX(runner, thr.param.step1_done);
        VSF_TEST_ASSERT_EQ_CTX(runner, __sig_calls, 2u);
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, __sig_mask, (1ULL << 2) | (1ULL << 4));

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&thr.use_as__vsf_eda_t, VSF_EVT_USER + 1));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_CTX(runner, thr.param.exited);
        __vsf_unit_thread_join(&thr.param.use_as__vsf_thread_cb_t.host_thread);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_thread_signal_unit = {
    .name       = "kernel_thread_signal_unit",
    .tags       = "unit,kernel,thread",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_thread_signal_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_thread_signal_unit);
