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

#if (VSF_HAL_USE_DMA == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_dma_xfer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_dma_xfer = {
    .name       = "hal_integ_dma_xfer",
    .tags       = "integration,hal,dma",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_dma_xfer_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_dma_xfer);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_dma_xfer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "dma", 0u);
    VSF_TEST_ASSERT(dev0 != NULL);
    vsf_dma_t *dma = (vsf_dma_t *)dev0;
    vsf_dma_cfg_t cfg = { .prio = vsf_arch_prio_0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_init(dma, &cfg));
    vsf_dma_channel_hint_t hint = { .channel = 0, .prio = vsf_arch_prio_0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_acquire(dma, &hint));
    uint8_t src[8] = { 9, 8, 7, 6, 5, 4, 3, 2 };
    uint8_t dst[8] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_start(dma, (uint8_t)hint.channel, (vsf_dma_addr_t)src, (vsf_dma_addr_t)dst, sizeof(src)));
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_cancel(dma, (uint8_t)hint.channel));
    vsf_dma_channel_release(dma, (uint8_t)hint.channel);
    vsf_dma_fini(dma);
}

#endif /* (VSF_HAL_USE_DMA == ENABLED) */
