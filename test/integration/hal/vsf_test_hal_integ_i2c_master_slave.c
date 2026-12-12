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

#if (VSF_HAL_USE_I2C == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_i2c_master_slave_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_i2c_master_slave = {
    .name       = "hal_integ_i2c_master_slave",
    .tags       = "integration,hal,i2c",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_i2c_master_slave_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_i2c_master_slave);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_i2c_master_slave_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "i2c", 0u);
    void *dev1 = vsf_spec_find_inst(runner, "i2c", 1u);
    VSF_TEST_ASSERT(dev0 != NULL);
    VSF_TEST_ASSERT(dev1 != NULL);
    vsf_i2c_t *master = (vsf_i2c_t *)dev0;
    vsf_i2c_t *slave = (vsf_i2c_t *)dev1;
    vsf_i2c_cfg_t mcfg = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 100000u };
    vsf_i2c_cfg_t scfg = { .mode = VSF_I2C_MODE_SLAVE, .clock_hz = 100000u, .slave_addr = 0x50u };
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_init(master, &mcfg));
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_init(slave, &scfg));
    while (fsm_rt_cpl != vsf_i2c_enable(master)) {}
    while (fsm_rt_cpl != vsf_i2c_enable(slave)) {}
    uint8_t buf[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_master_request(master, 0x50u, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, sizeof(buf), buf));
    while (fsm_rt_cpl != vsf_i2c_disable(slave)) {}
    while (fsm_rt_cpl != vsf_i2c_disable(master)) {}
    vsf_i2c_fini(slave);
    vsf_i2c_fini(master);
}

#endif /* (VSF_HAL_USE_I2C == ENABLED) */
