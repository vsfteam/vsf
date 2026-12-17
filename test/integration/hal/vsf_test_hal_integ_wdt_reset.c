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

#if (VSF_HAL_USE_WDT == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_wdt_reset_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_wdt_reset = {
    .name       = "hal_integ_wdt_reset",
    .tags       = "integration,hal,wdt",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_wdt_reset_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_wdt_reset);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_wdt_reset_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "wdt", 0u);
    VSF_TEST_ASSERT(dev0 != NULL);
    vsf_wdt_t *wdt = (vsf_wdt_t *)dev0;
    vsf_wdt_cfg_t cfg = { .mode = VSF_WDT_MODE_NO_EARLY_WAKEUP, .max_ms = 500u };
    VSF_TEST_ASSERT_ERR_NONE(vsf_wdt_init(wdt, &cfg));
    while (fsm_rt_cpl != vsf_wdt_enable(wdt)) {}
    vsf_wdt_feed(wdt);
    if (vsf_wdt_capability(wdt).support_disable) {
        while (fsm_rt_cpl != vsf_wdt_disable(wdt)) {}
    }
    vsf_wdt_fini(wdt);
}

#endif /* (VSF_HAL_USE_WDT == ENABLED) */
