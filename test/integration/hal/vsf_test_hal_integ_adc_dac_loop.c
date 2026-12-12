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

#if (VSF_HAL_USE_ADC == ENABLED) && (VSF_HAL_USE_DAC == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_adc_dac_loop_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_adc_dac_loop = {
    .name       = "hal_integ_adc_dac_loop",
    .tags       = "integration,hal,adc,dac",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_adc_dac_loop_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_adc_dac_loop);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_adc_dac_loop_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "adc", 0u);
    void *dev1 = vsf_spec_find_inst(runner, "dac", 0u);
    VSF_TEST_ASSERT(dev0 != NULL);
    VSF_TEST_ASSERT(dev1 != NULL);
    vsf_adc_t *adc = (vsf_adc_t *)dev0;
    vsf_dac_t *dac = (vsf_dac_t *)dev1;
    vsf_adc_cfg_t acfg = { .clock_hz = 1000000u };
    vsf_dac_cfg_t dcfg = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_adc_init(adc, &acfg));
    VSF_TEST_ASSERT_ERR_NONE(vsf_dac_init(dac, &dcfg));
    while (fsm_rt_cpl != vsf_dac_enable(dac)) {}
    while (fsm_rt_cpl != vsf_adc_enable(adc)) {}
    uint16_t sample[4] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_adc_channel_request(adc, sample, 4u));
    while (fsm_rt_cpl != vsf_adc_disable(adc)) {}
    while (fsm_rt_cpl != vsf_dac_disable(dac)) {}
    vsf_dac_fini(dac);
    vsf_adc_fini(adc);
}

#endif /* (VSF_HAL_USE_ADC == ENABLED) && (VSF_HAL_USE_DAC == ENABLED) */
