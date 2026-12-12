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

#if (VSF_HAL_USE_I2S == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_i2s_stream_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_i2s_stream = {
    .name       = "hal_integ_i2s_stream",
    .tags       = "integration,hal,i2s",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_i2s_stream_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_i2s_stream);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_i2s_stream_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "i2s", 0u);
    VSF_TEST_ASSERT(dev0 != NULL);
    vsf_i2s_t *i2s = (vsf_i2s_t *)dev0;
    vsf_i2s_cfg_t cfg = { .mode = VSF_I2S_MODE_MASTER, .data_sample_rate = 48000u };
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2s_init(i2s, &cfg));
    while (fsm_rt_cpl != vsf_i2s_enable(i2s)) {}
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2s_tx_start(i2s));
    while (fsm_rt_cpl != vsf_i2s_disable(i2s)) {}
    vsf_i2s_fini(i2s);
}

#endif /* (VSF_HAL_USE_I2S == ENABLED) */
