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

#include "vsf_test_hal_spec_gpio.h"

#if VSF_HAL_USE_GPIO == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_gpio_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_capability_probe[] = {
    VSF_SPEC_STEP_CAP_CHECK(1),
};

static const vsf_spec_step_t __steps_direction_write_read_mask_confine[] = {
    VSF_SPEC_STEP_CAP_CHECK(1),
    VSF_SPEC_STEP_CUSTOM(1, 5),
    VSF_SPEC_STEP_CUSTOM(2, 1),
    VSF_SPEC_STEP_EXPECT_DATA(1),
};

static const vsf_spec_step_t __steps_toggle_and_clear_semantics[] = {
    VSF_SPEC_STEP_CUSTOM(1, 3),
    VSF_SPEC_STEP_CUSTOM(2, 1),
    VSF_SPEC_STEP_CUSTOM(3, 3),
    VSF_SPEC_STEP_EXPECT_DATA(2),
};

static const vsf_spec_case_t __vsf_hal_spec_gpio_cases[] = {
    { "capability_probe", __steps_capability_probe, (uint16_t)dimof(__steps_capability_probe) },
    { "direction_write_read_mask_confine", __steps_direction_write_read_mask_confine, (uint16_t)dimof(__steps_direction_write_read_mask_confine) },
    { "toggle_and_clear_semantics", __steps_toggle_and_clear_semantics, (uint16_t)dimof(__steps_toggle_and_clear_semantics) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static vsf_err_t __vsf_hal_spec_gpio_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_gpio_t *dev = (vsf_gpio_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        vsf_gpio_capability_t cap = vsf_gpio_capability(dev);
        if ((step->arg1 != 0u) && (cap.pin_count == 0u)) { *skip_reason = "cap:gpio"; }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_CUSTOM:
        if (!vsf_spec_is_mock(state->spec_runner)) {
            *skip_reason = "no_loopback";
            return VSF_ERR_NONE;
        }
        if (step->arg0 == 1u) {
            vsf_gpio_set_output(dev, (vsf_gpio_pin_mask_t)step->arg1);
        } else if (step->arg0 == 2u) {
            vsf_gpio_write(dev, 0x05u, (vsf_gpio_pin_mask_t)step->arg1);
            vsf_gpio_pin_mask_t rd = vsf_gpio_read(dev);
            state->rx_len = ((rd & 0x05u) == (step->arg1 & 0x05u)) ? 1u : 0u;
            state->rx_buf[0] = state->tx_buf[0];
        } else if (step->arg0 == 3u) {
            vsf_gpio_toggle(dev, (vsf_gpio_pin_mask_t)step->arg1);
            vsf_gpio_clear(dev, 0x02u);
            vsf_gpio_pin_mask_t rd = vsf_gpio_read(dev);
            state->rx_len = ((rd & 0x02u) == 0u) ? 2u : 0u;
            state->rx_buf[0] = state->tx_buf[0];
            state->rx_buf[1] = state->tx_buf[1];
        }
        return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_gpio_ops = {
    .periph_name   = "gpio",
    .exec_step     = __vsf_hal_spec_gpio_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_gpio = {
    .name       = "hal_spec_gpio",
    .tags       = "module,hal,spec,gpio",
    .cap_req    = "hal.gpio",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_gpio_cases),
    .run_fn     = __vsf_test_hal_spec_gpio_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_gpio);

static void __vsf_test_hal_spec_gpio_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.gpio", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_gpio_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_gpio_ops, dev, &__vsf_hal_spec_gpio_cases[case_idx]);
}

#endif /* VSF_HAL_USE_GPIO == ENABLED */
