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

#include "vsf_test_hal_spec_timer.h"

#if VSF_HAL_USE_TIMER == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_timer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_enable_disable_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_overflow_irq_and_mask_isolation[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_IRQ_DISABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_timer_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini) },
    { "overflow_irq_and_mask_isolation", __steps_overflow_irq_and_mask_isolation, (uint16_t)dimof(__steps_overflow_irq_and_mask_isolation) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_timer_isr(void *target_ptr, vsf_timer_t *dev_ptr, vsf_timer_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, false);
}

static vsf_err_t __vsf_hal_spec_timer_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    vsf_timer_t *dev = (vsf_timer_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_INIT: {
        vsf_timer_cfg_t cfg = { .period = 1000u, .freq = 1000000u, .isr = { __vsf_hal_spec_timer_isr, state, vsf_arch_prio_0 } };
        return vsf_timer_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_timer_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_timer_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_timer_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: vsf_timer_irq_enable(dev, (vsf_timer_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_timer_irq_disable(dev, (vsf_timer_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_timer_ops = {
    .periph_name   = "timer",
    .exec_step     = __vsf_hal_spec_timer_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_timer = {
    .name       = "hal_spec_timer",
    .tags       = "module,hal,spec,timer",
    .cap_req    = "hal.timer",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_timer_cases),
    .run_fn     = __vsf_test_hal_spec_timer_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_timer);

static void __vsf_test_hal_spec_timer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.timer", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_timer_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_timer_ops, dev, &__vsf_hal_spec_timer_cases[case_idx]);
}

#endif /* VSF_HAL_USE_TIMER == ENABLED */
