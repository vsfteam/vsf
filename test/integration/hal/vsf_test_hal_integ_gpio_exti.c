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
#include "hal/driver/common/template/vsf_template_exti.h"
#include "component/test/vsf_test/vsf_spec_runner.h"

#if (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_gpio_exti_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_gpio_exti = {
    .name       = "hal_integ_gpio_exti",
    .tags       = "integration,hal,gpio,exti",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_gpio_exti_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_gpio_exti);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_gpio_exti_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    void *dev0 = vsf_spec_find_inst(runner, "gpio", 0u);
    void *dev1 = vsf_spec_find_inst(runner, "exti", 0u);
    VSF_TEST_ASSERT(dev0 != NULL);
    VSF_TEST_ASSERT(dev1 != NULL);
    vsf_gpio_t *gpio = (vsf_gpio_t *)dev0;
    vsf_exti_t *exti = (vsf_exti_t *)dev1;
    VSF_TEST_ASSERT_ERR_NONE(vsf_exti_init(exti));
    vsf_gpio_set_output(gpio, 0x01u);
    vsf_gpio_set(gpio, 0x01u);
    VSF_TEST_ASSERT_EQ(vsf_gpio_read(gpio) & 0x01u, 0x01u);
    VSF_TEST_ASSERT_ERR_NONE(vsf_exti_irq_enable(exti, 0x01u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_exti_trigger(exti, 0x01u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_exti_irq_disable(exti, 0x01u));
    vsf_exti_fini(exti);
}

#endif /* (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED) */
