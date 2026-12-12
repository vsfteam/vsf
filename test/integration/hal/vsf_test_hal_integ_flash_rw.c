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

#if (VSF_HAL_USE_FLASH == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_flash_rw_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_flash_rw = {
    .name       = "hal_integ_flash_rw",
    .tags       = "integration,hal,flash",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_flash_rw_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_flash_rw);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_flash_rw_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "flash", 0u);
    VSF_TEST_ASSERT(dev0 != NULL);
    vsf_flash_t *flash = (vsf_flash_t *)dev0;
    vsf_flash_cfg_t cfg = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_flash_init(flash, &cfg));
    while (fsm_rt_cpl != vsf_flash_enable(flash)) {}
    uint8_t wr[16] = { 0xA5u, 0x5Au, 0x01u, 0x02u };
    uint8_t rd[16] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_flash_erase_one_sector(flash, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_flash_write_one_sector(flash, 0u, wr, sizeof(wr)));
    VSF_TEST_ASSERT_ERR_NONE(vsf_flash_read_one_sector(flash, 0u, rd, sizeof(rd)));
    VSF_TEST_ASSERT_MEM_EQ(rd, wr, sizeof(wr));
    while (fsm_rt_cpl != vsf_flash_disable(flash)) {}
    vsf_flash_fini(flash);
}

#endif /* (VSF_HAL_USE_FLASH == ENABLED) */
