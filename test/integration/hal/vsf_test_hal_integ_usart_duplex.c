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

#if (VSF_HAL_USE_USART == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_usart_duplex_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_usart_duplex = {
    .name       = "hal_integ_usart_duplex",
    .tags       = "integration,hal,usart",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_usart_duplex_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_usart_duplex);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_usart_duplex_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "usart", 0u);
    void *dev1 = vsf_spec_find_inst(runner, "usart", 1u);
    VSF_TEST_ASSERT(dev0 != NULL);
    VSF_TEST_ASSERT(dev1 != NULL);
    vsf_usart_t *u0 = (vsf_usart_t *)dev0;
    vsf_usart_t *u1 = (vsf_usart_t *)dev1;
    vsf_usart_cfg_t cfg = { .mode = VSF_USART_8_BIT_LENGTH, .baudrate = 115200u };
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_init(u0, &cfg));
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_init(u1, &cfg));
    while (fsm_rt_cpl != vsf_usart_enable(u0)) {}
    while (fsm_rt_cpl != vsf_usart_enable(u1)) {}
    uint8_t msg[4] = { 'V', 'S', 'F', '!' };
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_request_tx(u0, msg, sizeof(msg)));
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_cancel_tx(u0));
    while (fsm_rt_cpl != vsf_usart_disable(u1)) {}
    while (fsm_rt_cpl != vsf_usart_disable(u0)) {}
    vsf_usart_fini(u1);
    vsf_usart_fini(u0);
}

#endif /* (VSF_HAL_USE_USART == ENABLED) */
