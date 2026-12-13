/*============================ INCLUDES ======================================*/

#include "vsf_test_wdt_basic.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_WDT_BASIC_ENABLE == ENABLED) && (VSF_HAL_USE_WDT == ENABLED)

static const vsf_test_wdt_basic_params_t __vsf_test_wdt_basic_params[VSF_TEST_WDT_BASIC_CASE_COUNT] = {
    VSF_TEST_WDT_BASIC_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_wdt_basic = {
    .name = "wdt_basic",
    .tags = "hal,wdt,l1",
    .cap_req = "hal.wdt",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_WDT_BASIC_CASE_COUNT,
    .params_stride = sizeof(vsf_test_wdt_basic_params_t),
    .timeout_ms = VSF_TEST_WDT_BASIC_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_wdt_basic_params,
    .run_fn = vsf_test_wdt_basic_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_wdt_basic);

/*============================ IMPLEMENTATION ================================*/

void vsf_test_wdt_basic_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_wdt_basic_params_t *p = (const vsf_test_wdt_basic_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_wdt_t *wdt = (vsf_wdt_t *)test_inst->handle;

    VSF_TEST_TRACE_INFO("WDT:BASIC: start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_wdt_capability_t cap = vsf_wdt_capability(wdt);
    if (cap.support_reset_soc != VSF_TEST_WDT_BASIC_SUPPORT_RESET_SOC) {
        VSF_TEST_TRACE_ERROR("wdt_basic:support_reset_soc mismatch (expected=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_WDT_BASIC_SUPPORT_RESET_SOC, (unsigned)cap.support_reset_soc);
    }
    VSF_TEST_ASSERT(cap.support_reset_soc == VSF_TEST_WDT_BASIC_SUPPORT_RESET_SOC);
    if (cap.support_disable != VSF_TEST_WDT_BASIC_SUPPORT_DISABLE) {
        VSF_TEST_TRACE_ERROR("wdt_basic:support_disable mismatch (expected=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_WDT_BASIC_SUPPORT_DISABLE, (unsigned)cap.support_disable);
    }
    VSF_TEST_ASSERT(cap.support_disable == VSF_TEST_WDT_BASIC_SUPPORT_DISABLE);
    if (cap.max_timeout_ms != 0u) {
        VSF_TEST_ASSERT(cap.max_timeout_ms >= 500u);
    }

    VSF_TEST_TRACE_DEBUG("WDT:BASIC: vsf_wdt_init (max_ms=500)" VSF_TRACE_CFG_LINEEND);
    vsf_err_t err = vsf_wdt_init(wdt, &(vsf_wdt_cfg_t){
                                          .mode = VSF_TEST_WDT_BASIC_MODE,
                                          .max_ms = 500,
                                          .min_ms = 0,
                                      });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("WDT:BASIC: vsf_wdt_init failed (err=%d) (max_ms=%lu)" VSF_TRACE_CFG_LINEEND, (int)err,
                             (unsigned long)500);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_TRACE_DEBUG("WDT:BASIC: enable" VSF_TRACE_CFG_LINEEND);
    while (fsm_rt_cpl != vsf_wdt_enable(wdt)) {
    }

    for (uint8_t i = 0; i < p->feed_count; i++) {
        vsf_wdt_feed(wdt);
        VSF_TEST_TRACE_DEBUG("WDT:BASIC: feed %u" VSF_TRACE_CFG_LINEEND, i);
        vsf_test_delay_ms(VSF_TEST_WDT_BASIC_BUSY_WAIT_MS);
    }

#if VSF_TEST_WDT_BASIC_SUPPORT_DISABLE
    while (fsm_rt_cpl != vsf_wdt_disable(wdt)) {
    }
    vsf_wdt_fini(wdt);

    /* Warm re-init check: re-init + enable + feed + disable + fini must succeed cleanly. */
    err = vsf_wdt_init(wdt, &(vsf_wdt_cfg_t){
                                .mode = VSF_TEST_WDT_BASIC_MODE,
                                .max_ms = 500,
                                .min_ms = 0,
                            });
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_wdt_enable(wdt)) {
    }
    vsf_wdt_feed(wdt);
    while (fsm_rt_cpl != vsf_wdt_disable(wdt)) {
    }
    vsf_wdt_fini(wdt);
#endif

    VSF_TEST_TRACE_INFO("WDT:BASIC: PASS (feed_count=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)p->feed_count);
}

#endif /* (VSF_TEST_WDT_BASIC_ENABLE == ENABLED) && (VSF_HAL_USE_WDT == ENABLED) */
/* EOF */
