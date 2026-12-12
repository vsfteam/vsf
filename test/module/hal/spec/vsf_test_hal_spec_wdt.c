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

#include "vsf_test_hal_spec_wdt.h"

#if VSF_HAL_USE_WDT == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_wdt_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_enable_feed_disable_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CAP_CHECK(1),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_early_wakeup_event_callback[] = {
    VSF_SPEC_STEP_CAP_CHECK(2),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_wdt_cases[] = {
    { "lifecycle_init_enable_feed_disable_fini", __steps_lifecycle_init_enable_feed_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_feed_disable_fini) },
    { "early_wakeup_event_callback", __steps_early_wakeup_event_callback, (uint16_t)dimof(__steps_early_wakeup_event_callback) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_wdt_isr(void *target_ptr, vsf_wdt_t *dev_ptr)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, 1u, false);
}

static vsf_err_t __vsf_hal_spec_wdt_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_wdt_t *dev = (vsf_wdt_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        vsf_wdt_capability_t cap = vsf_wdt_capability(dev);
        if ((step->arg1 == 1u) && (cap.support_disable == 0u)) {
            fsm_rt_t rt = vsf_wdt_disable(dev);
            vsf_wdt_fini(dev);
            if (rt != fsm_rt_err) {
                return VSF_ERR_FAIL;
            }
            *skip_reason = "no_wdt_disable";
        } else if ((step->arg1 == 2u) && (cap.support_early_wakeup == 0u)) {
            *skip_reason = "no_early_wakeup";
        }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_INIT: {
        vsf_wdt_cfg_t cfg = {
            .mode   = VSF_WDT_MODE_NO_EARLY_WAKEUP | VSF_WDT_MODE_RESET_SOC,
            .max_ms = 500u,
            .isr    = { __vsf_hal_spec_wdt_isr, state, vsf_arch_prio_0 },
        };
        return vsf_wdt_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_wdt_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_wdt_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_wdt_disable(dev));
    case VSF_SPEC_OP_CUSTOM: vsf_wdt_feed(dev); return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_wdt_ops = {
    .periph_name   = "wdt",
    .exec_step     = __vsf_hal_spec_wdt_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_wdt = {
    .name       = "hal_spec_wdt",
    .tags       = "module,hal,spec,wdt",
    .cap_req    = "hal.wdt",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_wdt_cases),
    .run_fn     = __vsf_test_hal_spec_wdt_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_wdt);

static void __vsf_test_hal_spec_wdt_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.wdt", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_wdt_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_wdt_ops, dev, &__vsf_hal_spec_wdt_cases[case_idx]);
}

#endif /* VSF_HAL_USE_WDT == ENABLED */
