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

#if (VSF_HAL_USE_SPI == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_spi_master_slave_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_spi_master_slave = {
    .name       = "hal_integ_spi_master_slave",
    .tags       = "integration,hal,spi",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_spi_master_slave_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_spi_master_slave);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_spi_master_slave_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "spi", 0u);
    void *dev1 = vsf_spec_find_inst(runner, "spi", 1u);
    VSF_TEST_ASSERT(dev0 != NULL);
    VSF_TEST_ASSERT(dev1 != NULL);
    vsf_spi_t *master = (vsf_spi_t *)dev0;
    vsf_spi_t *slave = (vsf_spi_t *)dev1;
    vsf_spi_cfg_t mcfg = { .mode = VSF_SPI_MASTER | VSF_SPI_DATASIZE_8, .clock_hz = 1000000u };
    vsf_spi_cfg_t scfg = { .mode = VSF_SPI_SLAVE | VSF_SPI_DATASIZE_8, .clock_hz = 1000000u };
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_init(master, &mcfg));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_init(slave, &scfg));
    while (fsm_rt_cpl != vsf_spi_enable(master)) {}
    while (fsm_rt_cpl != vsf_spi_enable(slave)) {}
    uint8_t tx[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    uint8_t rx[8] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_request_transfer(master, tx, rx, sizeof(tx)));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cancel_transfer(master));
    while (fsm_rt_cpl != vsf_spi_disable(slave)) {}
    while (fsm_rt_cpl != vsf_spi_disable(master)) {}
    vsf_spi_fini(slave);
    vsf_spi_fini(master);
}

#endif /* (VSF_HAL_USE_SPI == ENABLED) */
