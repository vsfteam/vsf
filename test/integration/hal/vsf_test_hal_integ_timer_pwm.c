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

#include "hal/driver/driver.h"
#include "component/test/vsf_test/vsf_spec_runner.h"

#if (VSF_HAL_USE_TIMER == ENABLED) && (VSF_HAL_USE_PWM == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_timer_pwm_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_timer_pwm = {
    .name       = "hal_integ_timer_pwm",
    .tags       = "integration,hal,timer,pwm",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_timer_pwm_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_timer_pwm);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_timer_pwm_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "timer", 0u);
    void *dev1 = vsf_spec_find_inst(runner, "pwm", 0u);
    VSF_TEST_ASSERT(dev0 != NULL);
    VSF_TEST_ASSERT(dev1 != NULL);
    vsf_timer_t *tmr = (vsf_timer_t *)dev0;
    vsf_pwm_t *pwm = (vsf_pwm_t *)dev1;
    vsf_timer_cfg_t tcfg = { .period = 1000u, .freq = 1000000u };
    vsf_pwm_cfg_t pcfg = { .freq = 10000u };
    VSF_TEST_ASSERT_ERR_NONE(vsf_timer_init(tmr, &tcfg));
    VSF_TEST_ASSERT_ERR_NONE(vsf_pwm_init(pwm, &pcfg));
    while (fsm_rt_cpl != vsf_timer_enable(tmr)) {}
    while (fsm_rt_cpl != vsf_pwm_enable(pwm)) {}
    VSF_TEST_ASSERT_ERR_NONE(vsf_pwm_set(pwm, 0u, 100u, 50u));
    while (fsm_rt_cpl != vsf_pwm_disable(pwm)) {}
    while (fsm_rt_cpl != vsf_timer_disable(tmr)) {}
    vsf_pwm_fini(pwm);
    vsf_timer_fini(tmr);
}

#endif /* (VSF_HAL_USE_TIMER == ENABLED) && (VSF_HAL_USE_PWM == ENABLED) */
