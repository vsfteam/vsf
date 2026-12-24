/*============================ INCLUDES ======================================*/

#include "vsf_test_adc_oneshot.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_ADC_ONESHOT_ENABLE == ENABLED) && (VSF_HAL_USE_ADC == ENABLED)

static const vsf_test_adc_oneshot_params_t __vsf_test_adc_oneshot_params[VSF_TEST_ADC_ONESHOT_CASE_COUNT] = {
    VSF_TEST_ADC_ONESHOT_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_adc_oneshot = {
    .name = "adc_oneshot",
    .tags = "hal,adc,l1",
    .cap_req = "hal.adc",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_ADC_ONESHOT_CASE_COUNT,
    .params_stride = sizeof(vsf_test_adc_oneshot_params_t),
    .timeout_ms = VSF_TEST_ADC_ONESHOT_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_adc_oneshot_params,
    .run_fn = vsf_test_adc_oneshot_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_adc_oneshot);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_adc_oneshot_data_t __vsf_test_adc_oneshot_data;

/*============================ IMPLEMENTATION ================================*/

static void __adc_oneshot_isr(void *target_ptr, vsf_adc_t *adc_ptr, vsf_adc_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(adc_ptr);
    if (irq_mask & VSF_ADC_IRQ_MASK_CPL) {
        __vsf_test_adc_oneshot_data.completed = true;
    }
}

static uint16_t __adc_oneshot_sample_once(vsf_adc_t *adc, vsf_adc_channel_cfg_t *ch_cfg)
{
    uint16_t sample = 0;
    __vsf_test_adc_oneshot_data.completed = false;

    vsf_err_t err = vsf_adc_channel_request_once(adc, ch_cfg, &sample);
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* vsf_adc_channel_request_once is asynchronous: wait for VSF_ADC_IRQ_MASK_CPL
     * before reading the conversion result. */
    VSF_TEST_WAIT_UNTIL(__vsf_test_adc_oneshot_data.completed, VSF_TEST_ADC_ONESHOT_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_adc_oneshot_data.completed);

    return sample;
}

void vsf_test_adc_oneshot_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_adc_oneshot_params_t *p = (const vsf_test_adc_oneshot_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_adc_t *adc = (vsf_adc_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("adc_oneshot:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_adc_capability_t cap = vsf_adc_capability(adc);
    if (cap.max_data_bits != VSF_TEST_ADC_ONESHOT_EXPECTED_RESOLUTION_BITS) {
        VSF_TEST_TRACE_ERROR("adc_oneshot:max_data_bits mismatch (expected=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_ADC_ONESHOT_EXPECTED_RESOLUTION_BITS, (unsigned)cap.max_data_bits);
    }
    VSF_TEST_ASSERT(cap.max_data_bits == VSF_TEST_ADC_ONESHOT_EXPECTED_RESOLUTION_BITS);
    if (cap.channel_count < VSF_TEST_ADC_ONESHOT_MIN_CHANNEL_COUNT) {
        VSF_TEST_TRACE_ERROR("adc_oneshot:channel_count too low (min=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_ADC_ONESHOT_MIN_CHANNEL_COUNT, (unsigned)cap.channel_count);
    }
    VSF_TEST_ASSERT(cap.channel_count >= VSF_TEST_ADC_ONESHOT_MIN_CHANNEL_COUNT);

    vsf_adc_cfg_t cfg = {
        .mode = VSF_TEST_ADC_ONESHOT_MODE,
        .isr = {
            .handler_fn = __adc_oneshot_isr,
            .target_ptr = NULL,
            .prio = VSF_TEST_ADC_ONESHOT_PRIO,
        },
        .clock_hz = VSF_TEST_ADC_CLOCK_HZ,
    };
    vsf_err_t err = vsf_adc_init(adc, &cfg);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("adc_oneshot:vsf_adc_init failed (err=%d) (precision_bits=%u)" VSF_TRACE_CFG_LINEEND,
                             (int)err, (unsigned)cap.max_data_bits);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_adc_enable(adc)) {
    }
    vsf_adc_irq_enable(adc, VSF_ADC_IRQ_MASK_CPL);

    vsf_adc_channel_cfg_t ch_cfg = {
        .channel = VSF_TEST_ADC_ONESHOT_CHANNEL,
        .mode = VSF_TEST_ADC_ONESHOT_CHANNEL_MODE,
        .sample_cycles = VSF_TEST_ADC_ONESHOT_SAMPLE_CYCLES,
    };
    uint16_t sample = __adc_oneshot_sample_once(adc, &ch_cfg);

    uint32_t cap_max_sample = (cap.max_data_bits >= 32u) ? 0xFFFFFFFFu : ((1u << cap.max_data_bits) - 1u);
    if ((sample > VSF_TEST_ADC_ONESHOT_MAX_SAMPLE) || (sample > cap_max_sample)) {
        VSF_TEST_TRACE_ERROR("adc_oneshot:sample out of range (sample=0x%03x max=0x%03x cap_max=0x%lx)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)sample, (unsigned)VSF_TEST_ADC_ONESHOT_MAX_SAMPLE, (unsigned long)cap_max_sample);
    }
    VSF_TEST_ASSERT(sample <= VSF_TEST_ADC_ONESHOT_MAX_SAMPLE);
    VSF_TEST_ASSERT(sample <= cap_max_sample);

    vsf_adc_irq_disable(adc, VSF_ADC_IRQ_MASK_CPL);
    while (fsm_rt_cpl != vsf_adc_disable(adc)) {
    }
    vsf_adc_fini(adc);

    /* Warm re-init check: verify second init/enable/request cycle succeeds cleanly. */
    err = vsf_adc_init(adc, &cfg);
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_adc_enable(adc)) {
    }
    vsf_adc_irq_enable(adc, VSF_ADC_IRQ_MASK_CPL);
    uint16_t sample2 = __adc_oneshot_sample_once(adc, &ch_cfg);
    VSF_TEST_ASSERT(sample2 <= VSF_TEST_ADC_ONESHOT_MAX_SAMPLE);
    VSF_TEST_ASSERT(sample2 <= cap_max_sample);

    VSF_TEST_TRACE_INFO("adc_oneshot:pass sample=0x%03x sample2=0x%03x" VSF_TRACE_CFG_LINEEND,
                        (unsigned)sample, (unsigned)sample2);

    vsf_adc_irq_disable(adc, VSF_ADC_IRQ_MASK_CPL);
    while (fsm_rt_cpl != vsf_adc_disable(adc)) {
    }
    vsf_adc_fini(adc);
}

#endif /* (VSF_TEST_ADC_ONESHOT_ENABLE == ENABLED) && (VSF_HAL_USE_ADC == ENABLED) */
/* EOF */
