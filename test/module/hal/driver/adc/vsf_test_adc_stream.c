/*============================ INCLUDES ======================================*/

#include "vsf_test_adc_stream.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_ADC_STREAM_ENABLE == ENABLED) && (VSF_HAL_USE_ADC == ENABLED)

static const vsf_test_adc_stream_params_t __vsf_test_adc_stream_params[VSF_TEST_ADC_STREAM_CASE_COUNT] = {
    VSF_TEST_ADC_STREAM_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_adc_stream = {
    .name = "adc_stream",
    .tags = "hal,adc,l1",
    .cap_req = "hal.adc",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_ADC_STREAM_CASE_COUNT,
    .params_stride = sizeof(vsf_test_adc_stream_params_t),
    .timeout_ms = VSF_TEST_ADC_STREAM_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_adc_stream_params,
    .run_fn = vsf_test_adc_stream_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_adc_stream);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_adc_stream_data_t __vsf_test_adc_stream_data;

/*============================ IMPLEMENTATION ================================*/

static void __adc_isr(void *target_ptr, vsf_adc_t *adc_ptr, vsf_adc_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(adc_ptr);
    if (irq_mask & VSF_ADC_IRQ_MASK_CPL) {
        __vsf_test_adc_stream_data.completed = true;
    }
}

void vsf_test_adc_stream_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_adc_stream_params_t *p = (const vsf_test_adc_stream_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_adc_t *adc = (vsf_adc_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("adc_stream:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_adc_capability_t cap = vsf_adc_capability(adc);
    if (cap.max_data_bits != VSF_TEST_ADC_STREAM_EXPECTED_RESOLUTION_BITS) {
        VSF_TEST_TRACE_ERROR("adc_stream:max_data_bits mismatch (expected=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_ADC_STREAM_EXPECTED_RESOLUTION_BITS, (unsigned)cap.max_data_bits);
    }
    VSF_TEST_ASSERT(cap.max_data_bits == VSF_TEST_ADC_STREAM_EXPECTED_RESOLUTION_BITS);
    if (cap.channel_count < VSF_TEST_ADC_STREAM_MIN_CHANNEL_COUNT) {
        VSF_TEST_TRACE_ERROR("adc_stream:channel_count too low (min=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_ADC_STREAM_MIN_CHANNEL_COUNT, (unsigned)cap.channel_count);
    }
    VSF_TEST_ASSERT(cap.channel_count >= VSF_TEST_ADC_STREAM_MIN_CHANNEL_COUNT);

    vsf_adc_cfg_t cfg = {
        .mode     = VSF_TEST_ADC_STREAM_MODE,
        .isr      = {
            .handler_fn = __adc_isr,
            .target_ptr = NULL,
            .prio       = VSF_TEST_ADC_STREAM_PRIO,
        },
        .clock_hz = VSF_TEST_ADC_CLOCK_HZ,
    };
    vsf_err_t err = vsf_adc_init(adc, &cfg);
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_adc_enable(adc)) {
    }

    /* --- Test 1: Stream samples --- */
    __vsf_test_adc_stream_data.completed = false;

    vsf_adc_channel_cfg_t ch_cfg = {
        .channel = VSF_TEST_ADC_STREAM_CHANNEL,
        .mode = VSF_TEST_ADC_STREAM_CHANNEL_MODE,
        .sample_cycles = VSF_TEST_ADC_STREAM_SAMPLE_CYCLES,
    };
    err = vsf_adc_channel_config(adc, &ch_cfg, 1);
    VSF_TEST_ASSERT_ERR_NONE(err);

    uint16_t samples[VSF_TEST_ADC_STREAM_SAMPLE_COUNT] = { 0 };
    err = vsf_adc_channel_request(adc, samples, VSF_TEST_ADC_STREAM_SAMPLE_COUNT);
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_WAIT_UNTIL(__vsf_test_adc_stream_data.completed, VSF_TEST_ADC_STREAM_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_adc_stream_data.completed);

    for (uint32_t i = 0; i < VSF_TEST_ADC_STREAM_SAMPLE_COUNT; i++) {
        if (samples[i] > VSF_TEST_ADC_STREAM_MAX_SAMPLE) {
            VSF_TEST_TRACE_ERROR("adc_stream:sample[%u] out of range (value=0x%03x max=0x%03x)" VSF_TRACE_CFG_LINEEND,
                                 (unsigned)i, (unsigned)samples[i], (unsigned)VSF_TEST_ADC_STREAM_MAX_SAMPLE);
        }
        VSF_TEST_ASSERT(samples[i] <= VSF_TEST_ADC_STREAM_MAX_SAMPLE);
    }

    /* --- Test 2: Rapid fire 1-sample requests --- */
    for (uint32_t i = 0; i < VSF_TEST_ADC_STREAM_RAPID_COUNT; i++) {
        __vsf_test_adc_stream_data.completed = false;
        uint16_t single = 0;
        err = vsf_adc_channel_request(adc, &single, 1);
        VSF_TEST_ASSERT_ERR_NONE(err);

        VSF_TEST_WAIT_UNTIL(__vsf_test_adc_stream_data.completed, VSF_TEST_ADC_STREAM_RAPID_TIMEOUT_MS);
        VSF_TEST_ASSERT(__vsf_test_adc_stream_data.completed);
        if (single > VSF_TEST_ADC_STREAM_MAX_SAMPLE) {
            VSF_TEST_TRACE_ERROR(
                "adc_stream:rapid #%u sample out of range (value=0x%03x max=0x%03x)" VSF_TRACE_CFG_LINEEND, (unsigned)i,
                (unsigned)single, (unsigned)VSF_TEST_ADC_STREAM_MAX_SAMPLE);
        }
        VSF_TEST_ASSERT(single <= VSF_TEST_ADC_STREAM_MAX_SAMPLE);
    }

    VSF_TEST_TRACE_INFO("adc_stream:pass" VSF_TRACE_CFG_LINEEND);

    while (fsm_rt_cpl != vsf_adc_disable(adc)) {
    }
}

#endif /* (VSF_TEST_ADC_STREAM_ENABLE == ENABLED) && (VSF_HAL_USE_ADC == ENABLED) */
/* EOF */
