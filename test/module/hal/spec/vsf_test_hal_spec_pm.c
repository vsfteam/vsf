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

#include "vsf_test_hal_spec_pm.h"

#if VSF_HAL_USE_PM == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_pm_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_pm_capability_probe_contract[] = {
    VSF_SPEC_STEP_CAP_CHECK(0),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
};

static const vsf_spec_case_t __vsf_hal_spec_pm_cases[] = {
    { "pm_capability_probe_contract", __steps_pm_capability_probe_contract, (uint16_t)dimof(__steps_pm_capability_probe_contract) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static vsf_err_t __vsf_hal_spec_pm_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    VSF_UNUSED_PARAM(state);
    VSF_UNUSED_PARAM(step);
    VSF_UNUSED_PARAM(skip_reason);
    return (inst_ptr != NULL) ? VSF_ERR_NONE : VSF_ERR_INVALID_PTR;
}

const vsf_spec_ops_t vsf_test_hal_spec_pm_ops = {
    .periph_name   = "pm",
    .exec_step     = __vsf_hal_spec_pm_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_pm = {
    .name       = "hal_spec_pm",
    .tags       = "module,hal,spec,pm",
    .cap_req    = "hal.pm",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_pm_cases),
    .run_fn     = __vsf_test_hal_spec_pm_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_pm);

static void __vsf_test_hal_spec_pm_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.pm", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_pm_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_pm_ops, dev, &__vsf_hal_spec_pm_cases[case_idx]);
}

#endif /* VSF_HAL_USE_PM == ENABLED */
