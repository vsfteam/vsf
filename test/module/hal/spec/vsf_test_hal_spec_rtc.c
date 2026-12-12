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

#include "vsf_test_hal_spec_rtc.h"

#if VSF_HAL_USE_RTC == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_rtc_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_enable_disable_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_time_set_get_and_alarm_event[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_CUSTOM(1, 1700000000),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(2, 1700000000),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CAP_CHECK(1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_rtc_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini) },
    { "time_set_get_and_alarm_event", __steps_time_set_get_and_alarm_event, (uint16_t)dimof(__steps_time_set_get_and_alarm_event) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_rtc_isr(void *target_ptr, vsf_rtc_t *dev_ptr, vsf_rtc_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, false);
}

static vsf_err_t __vsf_hal_spec_rtc_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_rtc_t *dev = (vsf_rtc_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        if ((step->arg1 != 0u) && !vsf_spec_is_mock(state->spec_runner)) {
            (void)vsf_rtc_disable(dev);
            vsf_rtc_fini(dev);
            *skip_reason = "no_alarm_api";
        }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_INIT: {
        vsf_rtc_cfg_t cfg = { .isr = { __vsf_hal_spec_rtc_isr, state, vsf_arch_prio_0 } };
        return vsf_rtc_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_rtc_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_rtc_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_rtc_disable(dev));
    case VSF_SPEC_OP_CUSTOM: {
        if (step->arg0 == 1u) { return vsf_rtc_set_time(dev, (vsf_rtc_time_t)step->arg1, 0u); }
        vsf_rtc_time_t sec = 0u;
        vsf_rtc_time_t ms = 0u;
        vsf_err_t err = vsf_rtc_get_time(dev, &sec, &ms);
        if ((err == VSF_ERR_NONE) && (sec < (vsf_rtc_time_t)step->arg1)) { return VSF_ERR_FAIL; }
        return err;
    }
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_rtc_ops = {
    .periph_name   = "rtc",
    .exec_step     = __vsf_hal_spec_rtc_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_rtc = {
    .name       = "hal_spec_rtc",
    .tags       = "module,hal,spec,rtc",
    .cap_req    = "hal.rtc",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_rtc_cases),
    .run_fn     = __vsf_test_hal_spec_rtc_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_rtc);

static void __vsf_test_hal_spec_rtc_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.rtc", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_rtc_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_rtc_ops, dev, &__vsf_hal_spec_rtc_cases[case_idx]);
}

#endif /* VSF_HAL_USE_RTC == ENABLED */
