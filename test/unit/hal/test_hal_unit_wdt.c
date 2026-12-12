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
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_mockunit_wdt_t {
    vsf_wdt_t use_as__vsf_wdt_t;
} vsf_mockunit_wdt_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_unit_wdt_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ INCLUDES ======================================*/

#define VSF_WDT_CFG_IMP_PREFIX         vsf_mockunit
#define VSF_WDT_CFG_IMP_UPCASE_PREFIX  VSF_MOCKUNIT
#define VSF_WDT_CFG_IMP_EXTERN_OP      DISABLED
#define VSF_WDT_CFG_REIMPLEMENT_API_CAPABILITY DISABLED
#define VSF_WDT_CFG_REIMPLEMENT_API_CTRL ENABLED
#define VSF_WDT_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#include "hal/driver/common/wdt/wdt_template.inc"

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_unit_wdt = {
    .name       = "hal_unit_wdt",
    .tags       = "unit,hal,wdt",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_unit_wdt_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_unit_wdt);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_unit_wdt_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    vsf_mockunit_wdt_t dev;
    memset(&dev, 0, sizeof(dev));
    vsf_wdt_capability_t cap = vsf_mockunit_wdt_capability(&dev);
    VSF_TEST_ASSERT(sizeof(vsf_wdt_t) > 0u);
    VSF_TEST_ASSERT(sizeof(cap) > 0u);
    VSF_TEST_ASSERT_EQ((uint32_t)cap.support_early_wakeup, 1u);
    VSF_TEST_ASSERT_EQ((uint32_t)cap.support_reset_cpu, 1u);
}
