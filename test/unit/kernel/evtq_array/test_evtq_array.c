#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

extern void vsf_kernel_unit_boot(void);
extern void vsf_kernel_unit_pump(void);

static vsf_teda_t __eda;
static uint32_t __timer_seen;
static uint32_t __user_seen;
static uint32_t __user2_seen;
static void *__last_msg;
static bool __terminated;

static void __on_terminate(vsf_eda_t *eda)
{
    (void)eda;
    __terminated = true;
}

static void __eda_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    if (evt == VSF_EVT_USER) {
        __user_seen++;
        vsf_teda_cancel_timer();
    } else if (evt == (VSF_EVT_USER + 1)) {
        __user2_seen++;
        __last_msg = vsf_eda_get_cur_msg();
    } else if (evt == (VSF_EVT_USER + 2)) {
        vsf_evtq_clean_evt(VSF_EVT_NONE);
        vsf_eda_fini(eda);
    } else if (evt == VSF_EVT_TIMER) {
        __timer_seen++;
    }
    (void)eda;
}

static void __vsf_test_evtq_array_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* vsf_teda_cancel_timer -> vsf_evtq_clean_evt(VSF_EVT_TIMER) must decrement evt_cnt */
        vsf_kernel_unit_boot();
        memset(&__eda, 0, sizeof(__eda));
        __timer_seen = 0u;
        __user_seen = 0u;
        __user2_seen = 0u;
        __last_msg = (void *)(uintptr_t)0x1234u;

        vsf_eda_cfg_t cfg = { 0 };
        cfg.priority = 0;
        cfg.fn.evthandler = __eda_handler;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_teda_start(&__eda, &cfg));
        vsf_kernel_unit_pump();

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__eda.use_as__vsf_eda_t, VSF_EVT_USER));
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__eda.use_as__vsf_eda_t, VSF_EVT_TIMER));
        __eda.use_as__vsf_eda_t.flag.state.is_limitted = true;
        VSF_TEST_ASSERT_EQ_CTX(runner, __eda.use_as__vsf_eda_t.evt_cnt, 2u);

        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __user_seen, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __timer_seen, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __eda.use_as__vsf_eda_t.evt_cnt, 0u);

        /* Limited EDA must accept a new event when evt_cnt is properly decremented */
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__eda.use_as__vsf_eda_t, VSF_EVT_USER + 1));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __user2_seen, 1u);
        VSF_TEST_ASSERT_CTX(runner, __last_msg == NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __eda.use_as__vsf_eda_t.evt_cnt, 0u);
    } else if (case_idx == 1u) {
        /* vsf_evtq_clean_evt(VSF_EVT_NONE) followed by vsf_eda_fini terminates EDA */
        vsf_kernel_unit_boot();
        memset(&__eda, 0, sizeof(__eda));
        __timer_seen = 0u;
        __terminated = false;

        vsf_eda_cfg_t cfg = { 0 };
        cfg.priority = 0;
        cfg.fn.evthandler = __eda_handler;
        cfg.on_terminate = __on_terminate;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_teda_start(&__eda, &cfg));
        vsf_kernel_unit_pump();

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__eda.use_as__vsf_eda_t, VSF_EVT_USER + 2));
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__eda.use_as__vsf_eda_t, VSF_EVT_TIMER));
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&__eda.use_as__vsf_eda_t, VSF_EVT_TIMER));

        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __timer_seen, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __eda.use_as__vsf_eda_t.evt_cnt, 0u);
        VSF_TEST_ASSERT_CTX(runner, __terminated);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_evtq_array_unit = {
    .name       = "kernel_evtq_array_unit",
    .tags       = "unit,kernel,evtq",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_evtq_array_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_evtq_array_unit);
