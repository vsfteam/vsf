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

#include "vsf_test_hal_spec_exti.h"

#if VSF_HAL_USE_EXTI == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_exti_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_config_trigger_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(0x01u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(1, 1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_IRQ_DISABLE(0x01u),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_irq_mask_isolation_on_unmasked_trigger[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_IRQ_DISABLE(0x01u),
    VSF_SPEC_STEP_CUSTOM(1, 1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_EXPECT_CB(0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_warm_reinit_clears_stale_pending[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_IRQ_DISABLE(0x01u),
    VSF_SPEC_STEP_CUSTOM(1, 1),
    VSF_SPEC_STEP_FINI(),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(0x01u),
    VSF_SPEC_STEP_EXPECT_CB(0),
    VSF_SPEC_STEP_CUSTOM(1, 1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_IRQ_DISABLE(0x01u),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_exti_cases[] = {
    { "lifecycle_init_config_trigger_fini", __steps_lifecycle_init_config_trigger_fini, (uint16_t)dimof(__steps_lifecycle_init_config_trigger_fini) },
    { "irq_mask_isolation_on_unmasked_trigger", __steps_irq_mask_isolation_on_unmasked_trigger, (uint16_t)dimof(__steps_irq_mask_isolation_on_unmasked_trigger) },
    { "warm_reinit_clears_stale_pending", __steps_warm_reinit_clears_stale_pending, (uint16_t)dimof(__steps_warm_reinit_clears_stale_pending) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_exti_isr(void *target_ptr, vsf_exti_t *dev_ptr, vsf_exti_channel_mask_t ch_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)ch_mask, false);
}

static vsf_err_t __vsf_hal_spec_exti_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    vsf_exti_t *dev = (vsf_exti_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_INIT: {
        vsf_err_t err = vsf_exti_init(dev);
        if (err != VSF_ERR_NONE) { return err; }
        vsf_exti_channel_cfg_t ch_cfg = { .mode = VSF_EXTI_MODE_RISING, .handler_fn = __vsf_hal_spec_exti_isr, .target_ptr = state, .prio = vsf_arch_prio_0 };
        return vsf_exti_config_channels(dev, 1u, &ch_cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_exti_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_ENABLE: return vsf_exti_irq_enable(dev, (vsf_exti_channel_mask_t)step->arg1);
    case VSF_SPEC_OP_IRQ_DISABLE: return vsf_exti_irq_disable(dev, (vsf_exti_channel_mask_t)step->arg1);
    case VSF_SPEC_OP_CUSTOM: return vsf_exti_trigger(dev, (vsf_exti_channel_mask_t)step->arg1);
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_exti_ops = {
    .periph_name   = "exti",
    .exec_step     = __vsf_hal_spec_exti_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_exti = {
    .name       = "hal_spec_exti",
    .tags       = "module,hal,spec,exti",
    .cap_req    = "hal.exti",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_exti_cases),
    .run_fn     = __vsf_test_hal_spec_exti_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_exti);

static void __vsf_test_hal_spec_exti_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.exti", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_exti_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_exti_ops, dev, &__vsf_hal_spec_exti_cases[case_idx]);
}

#endif /* VSF_HAL_USE_EXTI == ENABLED */
