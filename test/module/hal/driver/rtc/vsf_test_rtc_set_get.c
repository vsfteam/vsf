/*============================ INCLUDES ======================================*/

#include "vsf_test_rtc_set_get.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_RTC_SET_GET_ENABLE == ENABLED) && (VSF_HAL_USE_RTC == ENABLED)

static const vsf_test_rtc_set_get_params_t __vsf_test_rtc_set_get_params[VSF_TEST_RTC_SET_GET_CASE_COUNT] = {
    VSF_TEST_RTC_SET_GET_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_rtc_set_get = {
    .name = "rtc_set_get",
    .tags = "hal,rtc,l1",
    .cap_req = "hal.rtc",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_RTC_SET_GET_CASE_COUNT,
    .params_stride = sizeof(vsf_test_rtc_set_get_params_t),
    .timeout_ms = VSF_TEST_RTC_SET_GET_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_rtc_set_get_params,
    .run_fn = vsf_test_rtc_set_get_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_rtc_set_get);

/*============================ IMPLEMENTATION ================================*/

void vsf_test_rtc_set_get_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_rtc_set_get_params_t *p = (const vsf_test_rtc_set_get_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_rtc_t *rtc = (vsf_rtc_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("RTC:SET_GET: start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_rtc_capability_t cap = vsf_rtc_capability(rtc);
    if (!(cap.irq_mask & VSF_RTC_IRQ_MASK_ALARM)) {
        VSF_TEST_TRACE_ERROR("rtc_set_get:irq_mask missing ALARM (value=0x%x)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)cap.irq_mask);
    }
    VSF_TEST_ASSERT(cap.irq_mask & VSF_RTC_IRQ_MASK_ALARM);

    vsf_rtc_tm_t set_tm = {
        .tm_year = 2024,
        .tm_mon = 1,
        .tm_mday = 1,
        .tm_wday = 1,
        .tm_hour = 12,
        .tm_min = 0,
        .tm_sec = 0,
        .tm_ms = 0,
    };

    vsf_err_t err = vsf_rtc_set(rtc, &set_tm);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR(
            "RTC:SET_GET: vsf_rtc_set failed (err=%d) (year=%u mon=%u mday=%u hour=%u min=%u "
            "sec=%u)" VSF_TRACE_CFG_LINEEND,
            (int)err, (unsigned)set_tm.tm_year, (unsigned)set_tm.tm_mon, (unsigned)set_tm.tm_mday,
            (unsigned)set_tm.tm_hour, (unsigned)set_tm.tm_min, (unsigned)set_tm.tm_sec);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_rtc_enable(rtc)) {
    }

    vsf_test_delay_ms(VSF_TEST_RTC_SET_GET_BUSY_WAIT_MS);

    vsf_rtc_tm_t get_tm;
    err = vsf_rtc_get(rtc, &get_tm);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("RTC:SET_GET: vsf_rtc_get failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    if (get_tm.tm_year != 2024) {
        VSF_TEST_TRACE_ERROR("RTC:SET_GET: year mismatch (%u)" VSF_TRACE_CFG_LINEEND, (unsigned)get_tm.tm_year);
    }
    VSF_TEST_ASSERT(get_tm.tm_year == 2024);
    if (get_tm.tm_mon != 1) {
        VSF_TEST_TRACE_ERROR("RTC:SET_GET: month mismatch (%u)" VSF_TRACE_CFG_LINEEND, (unsigned)get_tm.tm_mon);
    }
    VSF_TEST_ASSERT(get_tm.tm_mon == 1);
    if (get_tm.tm_mday != 1) {
        VSF_TEST_TRACE_ERROR("RTC:SET_GET: day mismatch (%u)" VSF_TRACE_CFG_LINEEND, (unsigned)get_tm.tm_mday);
    }
    VSF_TEST_ASSERT(get_tm.tm_mday == 1);

    VSF_TEST_TRACE_INFO("RTC:SET_GET: PASS year=%u mon=%u day=%u hour=%u min=%u sec=%u" VSF_TRACE_CFG_LINEEND,
                        (unsigned)get_tm.tm_year, (unsigned)get_tm.tm_mon, (unsigned)get_tm.tm_mday,
                        (unsigned)get_tm.tm_hour, (unsigned)get_tm.tm_min, (unsigned)get_tm.tm_sec);

    while (fsm_rt_cpl != vsf_rtc_disable(rtc)) {
    }
}

#endif /* (VSF_TEST_RTC_SET_GET_ENABLE == ENABLED) && (VSF_HAL_USE_RTC == ENABLED) */
/* EOF */
