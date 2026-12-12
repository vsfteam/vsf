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

#include "vsf_test_hal_spec_sdio.h"

#if VSF_HAL_USE_SDIO == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_sdio_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_clock_width_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(1, 400000),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(2, 4),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_host_request_complete_and_irq_mask[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_IRQ_ENABLE(SDIO_IRQ_MASK_HOST_RESP_DONE),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_IRQ_DISABLE(SDIO_IRQ_MASK_HOST_RESP_DONE),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_sdio_cases[] = {
    { "lifecycle_init_clock_width_fini", __steps_lifecycle_init_clock_width_fini, (uint16_t)dimof(__steps_lifecycle_init_clock_width_fini) },
    { "host_request_complete_and_irq_mask", __steps_host_request_complete_and_irq_mask, (uint16_t)dimof(__steps_host_request_complete_and_irq_mask) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_sdio_isr(void *target_ptr, vsf_sdio_t *dev_ptr, vsf_sdio_irq_mask_t irq_mask, vsf_sdio_reqsts_t status, uint32_t resp[4])
{
    VSF_UNUSED_PARAM(dev_ptr);
    VSF_UNUSED_PARAM(status);
    VSF_UNUSED_PARAM(resp);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);
}

static vsf_err_t __vsf_hal_spec_sdio_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    vsf_sdio_t *dev = (vsf_sdio_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_INIT: {
        vsf_sdio_cfg_t cfg = { .mode = SDIO_MODE_HOST, .isr = { __vsf_hal_spec_sdio_isr, state, vsf_arch_prio_0 } };
        return vsf_sdio_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_sdio_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_ENABLE: vsf_sdio_irq_enable(dev, (vsf_sdio_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_sdio_irq_disable(dev, (vsf_sdio_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER: {
        state->tx_len = step->arg0;
        vsf_sdio_req_t req = { .cmd = 0u, .arg = 0u, .op = 0u, .block_size_bits = 9u, .buffer = state->rx_buf, .count = step->arg0 };
        return vsf_sdio_host_request(dev, &req);
    }
    case VSF_SPEC_OP_CUSTOM:
        if (step->arg0 == 1u) { return vsf_sdio_set_clock(dev, step->arg1, false); }
        return vsf_sdio_set_bus_width(dev, (uint8_t)step->arg1);
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_sdio_ops = {
    .periph_name   = "sdio",
    .exec_step     = __vsf_hal_spec_sdio_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_sdio = {
    .name       = "hal_spec_sdio",
    .tags       = "module,hal,spec,sdio",
    .cap_req    = "hal.sdio",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_sdio_cases),
    .run_fn     = __vsf_test_hal_spec_sdio_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_sdio);

static void __vsf_test_hal_spec_sdio_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.sdio", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_sdio_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_sdio_ops, dev, &__vsf_hal_spec_sdio_cases[case_idx]);
}

#endif /* VSF_HAL_USE_SDIO == ENABLED */
