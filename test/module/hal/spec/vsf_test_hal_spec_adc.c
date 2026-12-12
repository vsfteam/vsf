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

#include "vsf_test_hal_spec_adc.h"

#if VSF_HAL_USE_ADC == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_adc_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_enable_disable_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_cap_and_irq_mask_isolation[] = {
    VSF_SPEC_STEP_CAP_CHECK(1),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_ADC_IRQ_MASK_CPL),
    VSF_SPEC_STEP_IRQ_DISABLE(VSF_ADC_IRQ_MASK_CPL),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_channel_request_complete_and_reinit[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_ADC_IRQ_MASK_CPL),
    VSF_SPEC_STEP_START_XFER(4, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_adc_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini) },
    { "cap_and_irq_mask_isolation", __steps_cap_and_irq_mask_isolation, (uint16_t)dimof(__steps_cap_and_irq_mask_isolation) },
    { "channel_request_complete_and_reinit", __steps_channel_request_complete_and_reinit, (uint16_t)dimof(__steps_channel_request_complete_and_reinit) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_adc_isr(void *target_ptr, vsf_adc_t *dev_ptr, vsf_adc_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);
}

static vsf_err_t __vsf_hal_spec_adc_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_adc_t *dev = (vsf_adc_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        vsf_adc_capability_t cap = vsf_adc_capability(dev);
        if ((step->arg1 != 0u) && (cap.irq_mask == 0u)) {
            *skip_reason = "cap:adc";
        }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_INIT: {
        vsf_adc_cfg_t cfg = { .mode = (vsf_adc_mode_t)step->arg1, .isr = { __vsf_hal_spec_adc_isr, state, vsf_arch_prio_0 }, .clock_hz = 1000000u };
        return vsf_adc_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_adc_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_adc_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_adc_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: vsf_adc_irq_enable(dev, (vsf_adc_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_adc_irq_disable(dev, (vsf_adc_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER: state->tx_len = step->arg0;
        return vsf_adc_channel_request(dev, state->rx_buf, step->arg0);
    case VSF_SPEC_OP_CANCEL: return VSF_ERR_NONE;
    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_adc_status(dev).is_busy;
        return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_adc_ops = {
    .periph_name   = "adc",
    .exec_step     = __vsf_hal_spec_adc_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_adc = {
    .name       = "hal_spec_adc",
    .tags       = "module,hal,spec,adc",
    .cap_req    = "hal.adc",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_adc_cases),
    .run_fn     = __vsf_test_hal_spec_adc_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_adc);

static void __vsf_test_hal_spec_adc_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.adc", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_adc_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_adc_ops, dev, &__vsf_hal_spec_adc_cases[case_idx]);
}

#endif /* VSF_HAL_USE_ADC == ENABLED */
