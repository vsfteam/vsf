/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "vsf_test_exti.h"

#if (VSF_TEST_EXTI_ENABLE == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED)

/*============================ MACROS ========================================*/

#define __VSF_TEST_EXTI_MAX_CHANNELS 64u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __exti_isr(void *target_ptr, vsf_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_test_exti_params_t __vsf_test_exti_params[VSF_TEST_EXTI_CASE_COUNT] = {
    VSF_TEST_EXTI_PARAMS_INIT,
};

static vsf_test_exti_data_t __vsf_test_exti_data;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_exti = {
    .name = "exti",
    .tags = "hal,exti,l0",
    .cap_req = "hal.exti",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_EXTI_CASE_COUNT,
    .params_stride = sizeof(vsf_test_exti_params_t),
    .timeout_ms = VSF_TEST_EXTI_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_exti_params,
    .run_fn = vsf_test_exti_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_exti);

/*============================ IMPLEMENTATION ================================*/

static void __exti_isr(void *target_ptr, vsf_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask)
{
    VSF_UNUSED_PARAM(exti_ptr);
    vsf_test_exti_data_t *data = (vsf_test_exti_data_t *)target_ptr;
    if (data != NULL) {
        data->last_mask |= channel_mask;
        data->irq_count++;
    }
}

static vsf_exti_channel_mask_t __find_first_channel(vsf_exti_channel_mask_t avail_mask,
                                                    vsf_exti_channel_mask_t exclude_mask)
{
    vsf_exti_channel_mask_t candidates = avail_mask & ~exclude_mask;
    uint32_t max_bits = (uint32_t)(sizeof(vsf_exti_channel_mask_t) * 8u);
    if (max_bits > __VSF_TEST_EXTI_MAX_CHANNELS) {
        max_bits = __VSF_TEST_EXTI_MAX_CHANNELS;
    }
    for (uint32_t bit = 0u; bit < max_bits; bit++) {
        vsf_exti_channel_mask_t mask = ((vsf_exti_channel_mask_t)1u) << bit;
        if ((candidates & mask) != 0u) {
            return mask;
        }
    }
    return 0u;
}

void vsf_test_exti_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_exti_params_t *p = (const vsf_test_exti_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_exti_t *exti = (vsf_exti_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("exti:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_exti_capability_t cap = vsf_exti_capability(exti);
    VSF_TEST_ASSERT(cap.channel_mask != 0u);
    VSF_TEST_ASSERT(cap.support_edge_trigger || cap.support_level_trigger);

    vsf_exti_channel_mask_t ch0_mask = 0u;
    long ch_param = vsf_test_param_get_int("channel", -1);
    if (ch_param >= 0) {
        uint32_t max_bits = (uint32_t)(sizeof(vsf_exti_channel_mask_t) * 8u);
        VSF_TEST_ASSERT((uint32_t)ch_param < max_bits);
        ch0_mask = ((vsf_exti_channel_mask_t)1u) << (uint32_t)ch_param;
        VSF_TEST_ASSERT((cap.channel_mask & ch0_mask) != 0u);
    } else {
        ch0_mask = __find_first_channel(cap.channel_mask, 0u);
    }
    VSF_TEST_ASSERT(ch0_mask != 0u);

    vsf_exti_channel_mask_t ch1_mask = __find_first_channel(cap.channel_mask, ch0_mask);
    vsf_exti_channel_mask_t all_mask = ch0_mask | ch1_mask;

    VSF_TEST_STEP("capability", "ch_mask=0x%llx edge=%u level=%u sw=%u", (unsigned long long)cap.channel_mask,
                  (unsigned)cap.support_edge_trigger, (unsigned)cap.support_level_trigger,
                  (unsigned)cap.support_sw_trigger);

    vsf_err_t err = vsf_exti_init(exti);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("exti:vsf_exti_init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    err = vsf_exti_irq_disable(exti, all_mask);
    VSF_TEST_ASSERT_ERR_NONE(err);

    vsf_exti_status_t st = vsf_exti_status(exti);
    VSF_TEST_ASSERT((st.enable_mask & all_mask) == 0u);

#ifdef VSF_EXTI_MODE_HIGH_LEVEL
    vsf_exti_mode_t init_mode = cap.support_edge_trigger ? VSF_EXTI_MODE_RISING : VSF_EXTI_MODE_HIGH_LEVEL;
#elif defined(VSF_EXTI_MODE_LOW_LEVEL)
    vsf_exti_mode_t init_mode = cap.support_edge_trigger ? VSF_EXTI_MODE_RISING : VSF_EXTI_MODE_LOW_LEVEL;
#else
    vsf_exti_mode_t init_mode = VSF_EXTI_MODE_RISING;
#endif
    vsf_exti_channel_cfg_t ch_cfg = {
        .mode = init_mode,
        .handler_fn = __exti_isr,
        .target_ptr = &__vsf_test_exti_data,
        .prio = VSF_TEST_EXTI_PRIO,
    };
    err = vsf_exti_config_channels(exti, all_mask, &ch_cfg);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("exti:vsf_exti_config_channels failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    if (!cap.support_sw_trigger) {
        (void)vsf_exti_irq_disable(exti, all_mask);
        vsf_exti_fini(exti);
        VSF_TEST_SKIP("exti sw_trigger unsupported");
        return;
    }

    __vsf_test_exti_data.irq_count = 0u;
    __vsf_test_exti_data.last_mask = 0u;

    err = vsf_exti_irq_enable(exti, ch0_mask);
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* Drain any hardware-latched pending event from an external line prior to this test. */
    vsf_test_delay_ms(2u);
    __vsf_test_exti_data.irq_count = 0u;
    __vsf_test_exti_data.last_mask = 0u;

    st = vsf_exti_status(exti);
    VSF_TEST_ASSERT((st.enable_mask & ch0_mask) == ch0_mask);
    if (ch1_mask != 0u) {
        VSF_TEST_ASSERT((st.enable_mask & ch1_mask) == 0u);
    }

    for (uint32_t i = 0u; i < 3u; i++) {
        err = vsf_exti_trigger(exti, ch0_mask);
        VSF_TEST_ASSERT_ERR_NONE(err);
        VSF_TEST_WAIT_UNTIL(__vsf_test_exti_data.irq_count == (i + 1u), VSF_TEST_EXTI_WAIT_MS);
        VSF_TEST_ASSERT((__vsf_test_exti_data.last_mask & ch0_mask) == ch0_mask);
        if (ch1_mask != 0u) {
            VSF_TEST_ASSERT((__vsf_test_exti_data.last_mask & ch1_mask) == 0u);
        }
    }

    uint32_t expected_count = 3u;
    if (cap.support_edge_trigger) {
        ch_cfg.mode = VSF_EXTI_MODE_FALLING;
        err = vsf_exti_config_channels(exti, ch0_mask, &ch_cfg);
        VSF_TEST_ASSERT_ERR_NONE(err);
        err = vsf_exti_trigger(exti, ch0_mask);
        VSF_TEST_ASSERT_ERR_NONE(err);
        expected_count++;
        VSF_TEST_WAIT_UNTIL(__vsf_test_exti_data.irq_count == expected_count, VSF_TEST_EXTI_WAIT_MS);

        ch_cfg.mode = VSF_EXTI_MODE_RISING_FALLING;
        err = vsf_exti_config_channels(exti, ch0_mask, &ch_cfg);
        VSF_TEST_ASSERT_ERR_NONE(err);
        err = vsf_exti_trigger(exti, ch0_mask);
        VSF_TEST_ASSERT_ERR_NONE(err);
        expected_count++;
        VSF_TEST_WAIT_UNTIL(__vsf_test_exti_data.irq_count == expected_count, VSF_TEST_EXTI_WAIT_MS);
    }

    /* Isolation check 1: disabled sibling channel must not fire callback when triggered. */
    if (ch1_mask != 0u) {
        err = vsf_exti_trigger(exti, ch1_mask);
        VSF_TEST_ASSERT_ERR_NONE(err);
        vsf_test_delay_ms(5u);
        VSF_TEST_ASSERT_EQ(__vsf_test_exti_data.irq_count, expected_count);
        VSF_TEST_ASSERT((__vsf_test_exti_data.last_mask & ch1_mask) == 0u);
    }

    /* Isolation check 2: disabling ch0 must block further triggers from invoking callback. */
    err = vsf_exti_irq_disable(exti, ch0_mask);
    VSF_TEST_ASSERT_ERR_NONE(err);
    st = vsf_exti_status(exti);
    VSF_TEST_ASSERT((st.enable_mask & all_mask) == 0u);

    err = vsf_exti_trigger(exti, ch0_mask);
    VSF_TEST_ASSERT_ERR_NONE(err);
    vsf_test_delay_ms(5u);
    VSF_TEST_ASSERT_EQ(__vsf_test_exti_data.irq_count, expected_count);

    vsf_exti_fini(exti);

    /* Warm re-init check: stale pending flag latched while disabled must not fire on re-init. */
    __vsf_test_exti_data.irq_count = 0u;
    __vsf_test_exti_data.last_mask = 0u;
    err = vsf_exti_init(exti);
    VSF_TEST_ASSERT_ERR_NONE(err);
    err = vsf_exti_config_channels(exti, ch0_mask, &ch_cfg);
    VSF_TEST_ASSERT_ERR_NONE(err);
    err = vsf_exti_irq_enable(exti, ch0_mask);
    VSF_TEST_ASSERT_ERR_NONE(err);
    vsf_test_delay_ms(2u);
    VSF_TEST_ASSERT_EQ(__vsf_test_exti_data.irq_count, 0u);

    err = vsf_exti_trigger(exti, ch0_mask);
    VSF_TEST_ASSERT_ERR_NONE(err);
    VSF_TEST_WAIT_UNTIL(__vsf_test_exti_data.irq_count == 1u, VSF_TEST_EXTI_WAIT_MS);
    VSF_TEST_ASSERT((__vsf_test_exti_data.last_mask & ch0_mask) == ch0_mask);

    err = vsf_exti_irq_disable(exti, ch0_mask);
    VSF_TEST_ASSERT_ERR_NONE(err);
    vsf_exti_fini(exti);

    VSF_TEST_METRIC("exti_irqs", "%u", (unsigned)(expected_count + __vsf_test_exti_data.irq_count));
    VSF_TEST_TRACE_INFO("exti:pass (count=%u)" VSF_TRACE_CFG_LINEEND,
                        (unsigned)(expected_count + __vsf_test_exti_data.irq_count));
}

#endif /* (VSF_TEST_EXTI_ENABLE == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED) */
/* EOF */
