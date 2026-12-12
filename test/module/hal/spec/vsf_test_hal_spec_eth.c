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

#include "vsf_test_hal_spec_eth.h"

#if VSF_HAL_USE_ETH == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_eth_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_enable_disable_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_frame_tx_rx_and_irq_isolation[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_ETH_IRQ_MASK_RX_AVAILABLE | VSF_ETH_IRQ_MASK_TX_COMPLETE),
    VSF_SPEC_STEP_START_XFER(32, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_IRQ_DISABLE(VSF_ETH_IRQ_MASK_RX_AVAILABLE | VSF_ETH_IRQ_MASK_TX_COMPLETE),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_eth_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini) },
    { "frame_tx_rx_and_irq_isolation", __steps_frame_tx_rx_and_irq_isolation, (uint16_t)dimof(__steps_frame_tx_rx_and_irq_isolation) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_eth_isr(void *target_ptr, vsf_eth_t *dev_ptr, vsf_eth_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);
}

static vsf_err_t __vsf_hal_spec_eth_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_eth_t *dev = (vsf_eth_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        vsf_eth_capability_t cap = vsf_eth_capability(dev);
        if ((step->arg1 != 0u) && (cap.support_irq_mask == 0u)) {
            *skip_reason = "cap:eth";
        }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_INIT: {
        vsf_eth_cfg_t cfg = { .mode = (vsf_eth_mode_t)step->arg1, .isr = { __vsf_hal_spec_eth_isr, state, vsf_arch_prio_0 } };
        return vsf_eth_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_eth_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_eth_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_eth_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: vsf_eth_irq_enable(dev, (vsf_eth_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_eth_irq_disable(dev, (vsf_eth_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER: state->tx_len = step->arg0;
        vsf_eth_send_buf_desc_t desc = { .payload = state->tx_buf, .len = step->arg0 };
        return vsf_eth_send_request(dev, &desc);
    case VSF_SPEC_OP_CANCEL: return VSF_ERR_NONE;
    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_eth_status(dev).use_as__vsf_peripheral_status_t.is_busy;
        return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_eth_ops = {
    .periph_name   = "eth",
    .exec_step     = __vsf_hal_spec_eth_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_eth = {
    .name       = "hal_spec_eth",
    .tags       = "module,hal,spec,eth",
    .cap_req    = "hal.eth",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_eth_cases),
    .run_fn     = __vsf_test_hal_spec_eth_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_eth);

static void __vsf_test_hal_spec_eth_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.eth", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_eth_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_eth_ops, dev, &__vsf_hal_spec_eth_cases[case_idx]);
}

#endif /* VSF_HAL_USE_ETH == ENABLED */
