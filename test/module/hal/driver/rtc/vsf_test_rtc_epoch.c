/*============================ INCLUDES ======================================*/

#include "vsf_test_rtc_epoch.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_RTC_EPOCH_ENABLE == ENABLED) && (VSF_HAL_USE_RTC == ENABLED)

static const vsf_test_rtc_epoch_params_t __vsf_test_rtc_epoch_params[VSF_TEST_RTC_EPOCH_CASE_COUNT] = {
    VSF_TEST_RTC_EPOCH_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_rtc_epoch = {
    .name = "rtc_epoch",
    .tags = "hal,rtc,l1",
    .cap_req = "hal.rtc",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_RTC_EPOCH_CASE_COUNT,
    .params_stride = sizeof(vsf_test_rtc_epoch_params_t),
    .timeout_ms = VSF_TEST_RTC_EPOCH_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_rtc_epoch_params,
    .run_fn = vsf_test_rtc_epoch_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_rtc_epoch);

/*============================ IMPLEMENTATION ================================*/

void vsf_test_rtc_epoch_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_rtc_epoch_params_t *p = (const vsf_test_rtc_epoch_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_rtc_t *rtc = (vsf_rtc_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("RTC:EPOCH: start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_rtc_time_t set_seconds = VSF_TEST_RTC_EPOCH_SET_SECONDS;
    vsf_err_t err = vsf_rtc_set_time(rtc, set_seconds, 0);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("RTC:EPOCH: vsf_rtc_set_time failed (err=%d) (seconds=%llu ms=%u)" VSF_TRACE_CFG_LINEEND,
                             (int)err, (unsigned long long)set_seconds, (unsigned)0);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_rtc_enable(rtc)) {
    }

    vsf_rtc_time_t get_seconds = 0;
    vsf_rtc_time_t get_ms = VSF_TEST_RTC_EPOCH_MS_IRRELEVANT;
    err = vsf_rtc_get_time(rtc, &get_seconds, &get_ms);
    VSF_TEST_ASSERT_ERR_NONE(err);
    if (get_seconds != set_seconds) {
        VSF_TEST_TRACE_ERROR("RTC:EPOCH: seconds mismatch (set=%llu get=%llu)" VSF_TRACE_CFG_LINEEND,
                             (unsigned long long)set_seconds, (unsigned long long)get_seconds);
    }
    VSF_TEST_ASSERT(get_seconds == set_seconds);
    if (get_ms != 0) {
        VSF_TEST_TRACE_ERROR("RTC:EPOCH: ms not zero (%u)" VSF_TRACE_CFG_LINEEND, (unsigned)get_ms);
    }
    VSF_TEST_ASSERT(get_ms == 0);

    vsf_test_delay_ms(VSF_TEST_RTC_EPOCH_BUSY_WAIT_MS);

    vsf_rtc_time_t later_seconds;
    err = vsf_rtc_get_time(rtc, &later_seconds, NULL);
    VSF_TEST_ASSERT_ERR_NONE(err);
    if (later_seconds < set_seconds + 1) {
        VSF_TEST_TRACE_ERROR("RTC:EPOCH: time did not increment (%llu < %llu)" VSF_TRACE_CFG_LINEEND,
                             (unsigned long long)later_seconds, (unsigned long long)(set_seconds + 1));
    }
    VSF_TEST_ASSERT(later_seconds >= set_seconds + 1);

    err = vsf_rtc_get_time(rtc, &get_seconds, NULL);
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_TRACE_INFO("RTC:EPOCH: PASS (seconds=%llu)" VSF_TRACE_CFG_LINEEND, (unsigned long long)get_seconds);

    while (fsm_rt_cpl != vsf_rtc_disable(rtc)) {
    }
}

#endif /* (VSF_TEST_RTC_EPOCH_ENABLE == ENABLED) && (VSF_HAL_USE_RTC == ENABLED) */
/* EOF */
