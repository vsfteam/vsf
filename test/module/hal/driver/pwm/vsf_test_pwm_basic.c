/*============================ INCLUDES ======================================*/

#include "vsf_test_pwm_basic.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_PWM_BASIC_ENABLE == ENABLED) && (VSF_HAL_USE_PWM == ENABLED)

static const vsf_test_pwm_basic_params_t __vsf_test_pwm_basic_params[VSF_TEST_PWM_BASIC_CASE_COUNT] = {
    VSF_TEST_PWM_BASIC_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_pwm_basic = {
    .name = "pwm_basic",
    .tags = "hal,pwm,l1",
    .cap_req = "hal.pwm",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_PWM_BASIC_CASE_COUNT,
    .params_stride = sizeof(vsf_test_pwm_basic_params_t),
    .timeout_ms = VSF_TEST_PWM_BASIC_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_pwm_basic_params,
    .run_fn = vsf_test_pwm_basic_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_pwm_basic);

/*============================ IMPLEMENTATION ================================*/

void vsf_test_pwm_basic_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_pwm_basic_params_t *p = (const vsf_test_pwm_basic_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_pwm_t *pwm = (vsf_pwm_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("PWM:BASIC: start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_pwm_capability_t cap = vsf_pwm_capability(pwm);
    if (cap.max_freq == 0) {
        VSF_TEST_TRACE_ERROR("pwm_basic:max_freq is 0 (value=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)cap.max_freq);
    }
    VSF_TEST_ASSERT(cap.max_freq > 0);
    if (cap.min_freq == 0) {
        VSF_TEST_TRACE_ERROR("pwm_basic:min_freq is 0 (value=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)cap.min_freq);
    }
    VSF_TEST_ASSERT(cap.min_freq > 0);
    VSF_TEST_ASSERT(cap.max_freq >= cap.min_freq);

    vsf_err_t err = vsf_pwm_init(pwm, &(vsf_pwm_cfg_t){
                                          .freq = VSF_TEST_PWM_BASIC_FREQ_HZ,
                                      });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("PWM:BASIC: vsf_pwm_init failed (err=%d) (freq=%lu)" VSF_TRACE_CFG_LINEEND, (int)err,
                             (unsigned long)VSF_TEST_PWM_BASIC_FREQ_HZ);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* Boundary duty checks: 0% and 100% duty must be accepted without error. */
    err = vsf_pwm_set(pwm, VSF_TEST_PWM_BASIC_CHANNEL, VSF_TEST_PWM_BASIC_PERIOD, 0u);
    VSF_TEST_ASSERT_ERR_NONE(err);
    err = vsf_pwm_set(pwm, VSF_TEST_PWM_BASIC_CHANNEL, VSF_TEST_PWM_BASIC_PERIOD, VSF_TEST_PWM_BASIC_PERIOD);
    VSF_TEST_ASSERT_ERR_NONE(err);

    err = vsf_pwm_set(pwm, VSF_TEST_PWM_BASIC_CHANNEL, VSF_TEST_PWM_BASIC_PERIOD, VSF_TEST_PWM_BASIC_DUTY);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("PWM:BASIC: vsf_pwm_set failed (err=%d) (ch=%u period=%u pulse=%u)" VSF_TRACE_CFG_LINEEND,
                             (int)err, (unsigned)VSF_TEST_PWM_BASIC_CHANNEL, (unsigned)VSF_TEST_PWM_BASIC_PERIOD,
                             (unsigned)VSF_TEST_PWM_BASIC_DUTY);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_pwm_enable(pwm)) {
    }

    vsf_test_delay_ms(VSF_TEST_PWM_BASIC_BUSY_WAIT_MS);

    uint32_t freq = vsf_pwm_get_freq(pwm);
    if (freq == 0) {
        VSF_TEST_TRACE_ERROR("PWM:BASIC: vsf_pwm_get_freq returned 0" VSF_TRACE_CFG_LINEEND);
    }
    VSF_TEST_ASSERT(freq > 0);

    while (fsm_rt_cpl != vsf_pwm_disable(pwm)) {
    }
    vsf_pwm_fini(pwm);

    /* Warm re-init check: verify second init/set/enable/disable/fini cycle succeeds cleanly. */
    err = vsf_pwm_init(pwm, &(vsf_pwm_cfg_t){
                                .freq = VSF_TEST_PWM_BASIC_FREQ_HZ,
                            });
    VSF_TEST_ASSERT_ERR_NONE(err);
    err = vsf_pwm_set(pwm, VSF_TEST_PWM_BASIC_CHANNEL, VSF_TEST_PWM_BASIC_PERIOD, VSF_TEST_PWM_BASIC_DUTY);
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_pwm_enable(pwm)) {
    }
    VSF_TEST_ASSERT(vsf_pwm_get_freq(pwm) > 0u);
    while (fsm_rt_cpl != vsf_pwm_disable(pwm)) {
    }
    vsf_pwm_fini(pwm);

    VSF_TEST_TRACE_INFO("PWM:BASIC: PASS (freq=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)freq);
}

#endif /* (VSF_TEST_PWM_BASIC_ENABLE == ENABLED) && (VSF_HAL_USE_PWM == ENABLED) */
/* EOF */
