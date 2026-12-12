/*============================ INCLUDES ======================================*/

#include "vsf_test_rng_basic.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_RNG_BASIC_ENABLE == ENABLED) && (VSF_HAL_USE_RNG == ENABLED)

static const vsf_test_rng_basic_params_t __vsf_test_rng_basic_params[VSF_TEST_RNG_BASIC_CASE_COUNT] = {
    VSF_TEST_RNG_BASIC_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_rng_basic = {
    .name = "rng_basic",
    .tags = "hal,rng,l1",
    .cap_req = "hal.rng",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_RNG_BASIC_CASE_COUNT,
    .params_stride = sizeof(vsf_test_rng_basic_params_t),
    .timeout_ms = VSF_TEST_RNG_BASIC_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_rng_basic_params,
    .run_fn = vsf_test_rng_basic_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_rng_basic);

/*============================ IMPLEMENTATION ================================*/

void vsf_test_rng_basic_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_rng_basic_params_t *p = (const vsf_test_rng_basic_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_rng_t *rng = (vsf_rng_t *)test_inst->handle;

    VSF_TEST_TRACE_INFO("RNG:BASIC: start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_err_t err = vsf_rng_init(rng);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("RNG:BASIC: vsf_rng_init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    uint32_t buffer[VSF_TEST_RNG_BASIC_BUF_SIZE];
    uint8_t word_count = p->word_count > VSF_TEST_RNG_BASIC_BUF_SIZE ? VSF_TEST_RNG_BASIC_BUF_SIZE : p->word_count;

    err = vsf_rng_generate_request(rng, buffer, word_count, NULL, NULL);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR(
            "RNG:BASIC: vsf_rng_generate_request failed (err=%d) (word_count=%u)" VSF_TRACE_CFG_LINEEND, (int)err,
            (unsigned)word_count);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    bool all_zero = true;
    bool all_same = true;
    for (uint8_t i = 0; i < word_count; i++) {
        if (buffer[i] != 0) {
            all_zero = false;
        }
        if ((i > 0) && (buffer[i] != buffer[0])) {
            all_same = false;
        }
    }
    if (all_zero) {
        VSF_TEST_TRACE_ERROR("RNG:BASIC: all values are zero (word_count=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)word_count);
    }
    VSF_TEST_ASSERT(!all_zero);
    if (all_same) {
        VSF_TEST_TRACE_ERROR("RNG:BASIC: all values identical (0x%08lX)" VSF_TRACE_CFG_LINEEND,
                             (unsigned long)buffer[0]);
    }
    VSF_TEST_ASSERT(!all_same);

    VSF_TEST_TRACE_INFO("RNG:BASIC: PASS (word_count=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)word_count);
}

#endif /* (VSF_TEST_RNG_BASIC_ENABLE == ENABLED) && (VSF_HAL_USE_RNG == ENABLED) */
/* EOF */
