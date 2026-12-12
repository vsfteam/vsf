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

#include "vsf_test_hal_spec_dac.h"

#if VSF_HAL_USE_DAC == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_dac_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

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

static const vsf_spec_step_t __steps_irq_mask_and_cap_coherence[] = {
    VSF_SPEC_STEP_CAP_CHECK(1),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_DAC_IRQ_MASK_IDLE),
    VSF_SPEC_STEP_IRQ_DISABLE(VSF_DAC_IRQ_MASK_IDLE),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_channel_request_once_and_complete[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_DAC_IRQ_MASK_CPL),
    VSF_SPEC_STEP_START_XFER(4, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_dac_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini) },
    { "irq_mask_and_cap_coherence", __steps_irq_mask_and_cap_coherence, (uint16_t)dimof(__steps_irq_mask_and_cap_coherence) },
    { "channel_request_once_and_complete", __steps_channel_request_once_and_complete, (uint16_t)dimof(__steps_channel_request_once_and_complete) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_dac_isr(void *target_ptr, vsf_dac_t *dev_ptr, vsf_dac_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);
}

static vsf_err_t __vsf_hal_spec_dac_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_dac_t *dev = (vsf_dac_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        vsf_dac_capability_t cap = vsf_dac_capability(dev);
        if ((step->arg1 != 0u) && (cap.irq_mask == 0u)) {
            *skip_reason = "cap:dac";
        }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_INIT: {
        vsf_dac_cfg_t cfg = { .isr = { __vsf_hal_spec_dac_isr, state, vsf_arch_prio_0 } };
        return vsf_dac_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_dac_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_dac_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_dac_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: vsf_dac_irq_enable(dev, (vsf_dac_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_dac_irq_disable(dev, (vsf_dac_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER: state->tx_len = step->arg0;
        return vsf_dac_channel_request(dev, state->tx_buf, step->arg0);
    case VSF_SPEC_OP_CANCEL: return VSF_ERR_NONE;
    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_dac_status(dev).is_busy;
        return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_dac_ops = {
    .periph_name   = "dac",
    .exec_step     = __vsf_hal_spec_dac_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_dac = {
    .name       = "hal_spec_dac",
    .tags       = "module,hal,spec,dac",
    .cap_req    = "hal.dac",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_dac_cases),
    .run_fn     = __vsf_test_hal_spec_dac_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_dac);

static void __vsf_test_hal_spec_dac_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.dac", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_dac_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_dac_ops, dev, &__vsf_hal_spec_dac_cases[case_idx]);
}

#endif /* VSF_HAL_USE_DAC == ENABLED */
