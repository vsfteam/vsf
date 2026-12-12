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

#if (VSF_HAL_USE_SDIO == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_sdio_cmd_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_sdio_cmd = {
    .name       = "hal_integ_sdio_cmd",
    .tags       = "integration,hal,sdio",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_sdio_cmd_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_sdio_cmd);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_sdio_cmd_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "sdio", 0u);
    VSF_TEST_ASSERT(dev0 != NULL);
    vsf_sdio_t *sdio = (vsf_sdio_t *)dev0;
    vsf_sdio_cfg_t cfg = { .mode = SDIO_MODE_HOST };
    VSF_TEST_ASSERT_ERR_NONE(vsf_sdio_init(sdio, &cfg));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sdio_set_clock(sdio, 400000u, false));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sdio_set_bus_width(sdio, 4u));
    uint8_t buf[16] = { 0 };
    vsf_sdio_req_t req = { .cmd = 0u, .arg = 0u, .op = 0u, .block_size_bits = 9u, .buffer = buf, .count = sizeof(buf) };
    VSF_TEST_ASSERT_ERR_NONE(vsf_sdio_host_request(sdio, &req));
    vsf_sdio_fini(sdio);
}

#endif /* (VSF_HAL_USE_SDIO == ENABLED) */
