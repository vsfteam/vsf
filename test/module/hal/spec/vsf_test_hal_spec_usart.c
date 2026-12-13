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

#include "vsf_test_hal_spec_usart.h"

#if VSF_HAL_USE_USART == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_usart_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_enable_disable_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_request_tx_complete_and_cancel[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_boundary_lengths_1_3_15_17[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_START_XFER(1, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(3, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(2),
    VSF_SPEC_STEP_EXPECT_TX_CNT(3),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(15, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(3),
    VSF_SPEC_STEP_EXPECT_TX_CNT(15),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(17, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(4),
    VSF_SPEC_STEP_EXPECT_TX_CNT(17),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_idle_irq_clear_and_direct_reinit[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(99, VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const uint32_t __pool_usart_rand_len_1_65[] = { 1u, 65u, 1u };

static const vsf_spec_step_t __steps_seeded_random_lengths_1_to_65[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_SET_SEED(0x20261213u),
    VSF_SPEC_STEP_LOOP_BEGIN(16u),
    VSF_SPEC_STEP_RAND_RANGE(0u, 0u),
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_START_XFER, VSF_SPEC_FLAG_ARG0_REG, 0u, 0u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_TX_CNT, VSF_SPEC_FLAG_ARG0_REG, 0u, 0u),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_LOOP_END(),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_capability_baudrate_extremes[] = {
    VSF_SPEC_STEP_CUSTOM(98, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_dirty_config_reinit_isolation[] = {
    /* Dirty non-default config (EVEN parity + 2 stopbits + 9600 baud), then fini -> clean 8N1 115200 */
    VSF_SPEC_STEP_CUSTOM(97, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
    VSF_SPEC_STEP_INIT(115200u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_START_XFER(15, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(15),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_fifo_boundary_lengths_7_8_9_15_16_17_31_32_33[] = {
    VSF_SPEC_STEP_INIT(115200u),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_START_XFER(7, 0),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(7),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(8, 0),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(8),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(9, 0),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(9),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(15, 0), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(15), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(16, 0), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(16), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(17, 0), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(17), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(31, 0), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(31), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(32, 0), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(32), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(33, 0), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(33), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_negative_fault_containment_inflight[] = {
    VSF_SPEC_STEP_INIT(115200u),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL),
    /* Start valid 16B TX, attempt illegal concurrent TX re-entry while busy (must reject without
     * corrupting the in-flight transfer), then verify the original 16B TX completes cleanly. */
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(96, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_negative_null_and_invalid_args[] = {
    VSF_SPEC_STEP_CUSTOM(95, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
};

static const vsf_spec_case_t __vsf_hal_spec_usart_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini), 0u, NULL },
    { "request_tx_complete_and_cancel", __steps_request_tx_complete_and_cancel, (uint16_t)dimof(__steps_request_tx_complete_and_cancel), 0u, NULL },
    { "boundary_lengths_1_3_15_17", __steps_boundary_lengths_1_3_15_17, (uint16_t)dimof(__steps_boundary_lengths_1_3_15_17), 0u, NULL },
    { "idle_irq_clear_and_direct_reinit", __steps_idle_irq_clear_and_direct_reinit, (uint16_t)dimof(__steps_idle_irq_clear_and_direct_reinit), 0u, NULL },
    { "seeded_random_lengths_1_to_65", __steps_seeded_random_lengths_1_to_65, (uint16_t)dimof(__steps_seeded_random_lengths_1_to_65), (uint16_t)dimof(__pool_usart_rand_len_1_65), __pool_usart_rand_len_1_65 },
    { "capability_baudrate_extremes", __steps_capability_baudrate_extremes, (uint16_t)dimof(__steps_capability_baudrate_extremes), 0u, NULL },
    { "dirty_config_reinit_isolation", __steps_dirty_config_reinit_isolation, (uint16_t)dimof(__steps_dirty_config_reinit_isolation), 0u, NULL },
    { "fifo_boundary_lengths_7_8_9_15_16_17_31_32_33", __steps_fifo_boundary_lengths_7_8_9_15_16_17_31_32_33, (uint16_t)dimof(__steps_fifo_boundary_lengths_7_8_9_15_16_17_31_32_33), 0u, NULL },
    { "negative_fault_containment_inflight", __steps_negative_fault_containment_inflight, (uint16_t)dimof(__steps_negative_fault_containment_inflight), 0u, NULL },
    { "negative_null_and_invalid_args", __steps_negative_null_and_invalid_args, (uint16_t)dimof(__steps_negative_null_and_invalid_args), 0u, NULL },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_usart_isr(void *target_ptr, vsf_usart_t *dev_ptr, vsf_usart_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    bool clear_busy = true;
    if ((irq_mask & VSF_USART_IRQ_MASK_BREAK_ERR) != 0) {
        state->custom_buf[3]++;
    }
    if ((state->custom_buf[1] == 2u) && ((irq_mask & VSF_USART_IRQ_MASK_BREAK_ERR) == 0)) {
        if ((irq_mask & VSF_USART_IRQ_MASK_RX_CPL) != 0) {
            state->custom_buf[2] |= 1u;
        }
        if ((irq_mask & VSF_USART_IRQ_MASK_TX_CPL) != 0) {
            state->custom_buf[2] |= 2u;
        }
        clear_busy = ((state->custom_buf[2] & 3u) == 3u);
    }
    vsf_spec_on_irq(state, (uint32_t)irq_mask, clear_busy);
}

static void __vsf_hal_spec_usart_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)
{
    vsf_usart_t *dev = (vsf_usart_t *)inst_ptr;
    int_fast32_t tx_cnt = vsf_usart_get_tx_count(dev);
    int_fast32_t rx_cnt = vsf_usart_get_rx_count(dev);
    state->actual_tx_cnt = (tx_cnt >= 0) ? (uint32_t)tx_cnt : 0u;
    state->actual_rx_cnt = (rx_cnt >= 0) ? (uint32_t)rx_cnt : 0u;
    if ((state->last_read_len > 0u) || (state->custom_buf[1] == 1u) || (state->custom_buf[1] == 2u)) {
        state->rx_len = state->actual_rx_cnt;
    }
}

static vsf_err_t __vsf_hal_spec_usart_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_usart_t *dev = (vsf_usart_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        vsf_usart_capability_t cap = vsf_usart_capability(dev);
        if ((step->arg1 != 0u) && (cap.irq_mask == 0u)) {
            *skip_reason = "cap:usart";
        }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_INIT: {
        long param_baud = vsf_test_param_get_int("baudrate", 0L);
        uint32_t baud = (param_baud > 0L) ? (uint32_t)param_baud : ((step->arg1 > 0u) ? step->arg1 : 115200u);
        state->clock_hz = baud;
        state->custom_buf[0] = 0u;
        state->custom_buf[1] = 0u;
        state->custom_buf[2] = 0u;
        state->custom_buf[3] = 0u;
        vsf_usart_cfg_t cfg = { .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE, .baudrate = baud, .isr = { __vsf_hal_spec_usart_isr, state, vsf_arch_prio_0 } };
        return vsf_usart_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_usart_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_usart_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_usart_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: {
        vsf_usart_irq_mask_t m = (vsf_usart_irq_mask_t)step->arg1;
        if (step->arg1 == 0u) {
            vsf_usart_capability_t cap = vsf_usart_capability(dev);
            m = (vsf_usart_irq_mask_t)(cap.irq_mask & (VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_BREAK_ERR));
        }
        vsf_usart_irq_enable(dev, m);
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_usart_irq_disable(dev, (vsf_usart_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER: vsf_usart_capability_t cap = vsf_usart_capability(dev);
        uint32_t xlen = vsf_spec_resolve_sym_len(step->arg0, step->flags, cap.txfifo_depth, 1u, VSF_SPEC_BUF_SIZE);
        if (step->arg1 == 1u) {
            state->last_read_len = xlen;
            state->custom_buf[1] = 1u;
            state->custom_buf[2] = 0u;
            if (xlen > 0u) { memset(state->rx_buf, 0, xlen); }
            return vsf_usart_request_rx(dev, state->rx_buf, xlen);
        } else if (step->arg1 == 2u) {
            state->tx_len = xlen;
            state->custom_buf[1] = 2u;
            return vsf_usart_request_tx(dev, state->tx_buf, xlen);
        }
        state->tx_len = xlen;
        state->custom_buf[1] = 0u;
        return vsf_usart_request_tx(dev, state->tx_buf, xlen);
    case VSF_SPEC_OP_CANCEL: return vsf_usart_cancel_tx(dev);
    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_usart_status(dev).is_busy;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CUSTOM:
        if (step->arg0 == 95u) {
#if (VSF_TEST_CFG_ASSERT_TRAP == ENABLED) && (VSF_TEST_CFG_LONGJMP == ENABLED)
            vsf_usart_cfg_t cfg = {
                .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY
                      | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
                .baudrate = 115200u,
                .isr = { __vsf_hal_spec_usart_isr, state, vsf_arch_prio_0 },
            };
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_usart_init(NULL, &cfg));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_usart_init(dev, NULL));
            if (vsf_usart_init(dev, &cfg) != VSF_ERR_NONE) {
                return VSF_ERR_FAIL;
            }
            state->inited = 1u;
            while (vsf_usart_enable(dev) == fsm_rt_on_going) { }
            state->enabled = 1u;
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_usart_request_tx(NULL, state->tx_buf, 16u));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_usart_request_tx(dev, NULL, 16u));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_usart_request_rx(NULL, state->rx_buf, 16u));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_usart_request_rx(dev, NULL, 16u));
            while (vsf_usart_disable(dev) == fsm_rt_on_going) { }
            state->enabled = 0u;
            vsf_usart_fini(dev);
            state->inited = 0u;
            return VSF_ERR_NONE;
#else
            *skip_reason = "assert_trap_required";
            return VSF_ERR_NONE;
#endif
        }
        if (step->arg0 == 96u) {
            /* Illegal busy TX re-entry: must be rejected (err != VSF_ERR_NONE) without corrupting active TX */
            vsf_err_t re_err = vsf_usart_request_tx(dev, state->tx_buf, 8u);
            return (re_err != VSF_ERR_NONE) ? VSF_ERR_NONE : VSF_ERR_FAIL;
        }
        if (step->arg0 == 97u) {
            /* Dirty non-default config: EVEN parity + 2 stopbits + 9600 baud */
            vsf_usart_cfg_t cfg = {
                .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_2_STOPBIT | VSF_USART_EVEN_PARITY
                      | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
                .baudrate = 9600u,
                .isr = { __vsf_hal_spec_usart_isr, state, vsf_arch_prio_0 },
            };
            vsf_err_t err = vsf_usart_init(dev, &cfg);
            if (err == VSF_ERR_NONE) {
                state->inited = 1u;
            }
            return err;
        }
        if (step->arg0 == 98u) {
            vsf_usart_capability_t cap = vsf_usart_capability(dev);
            if ((cap.min_baudrate == 0u) || (cap.max_baudrate < cap.min_baudrate)) {
                return VSF_ERR_INVALID_RANGE;
            }
            vsf_usart_cfg_t cfg = {
                .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY
                      | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
                .baudrate = cap.min_baudrate,
                .isr = { __vsf_hal_spec_usart_isr, state, vsf_arch_prio_0 },
            };
            vsf_err_t err = vsf_usart_init(dev, &cfg);
            if (err != VSF_ERR_NONE) {
                return err;
            }
            vsf_usart_fini(dev);
            cfg.baudrate = cap.max_baudrate;
            return vsf_usart_init(dev, &cfg);
        }
        if (step->arg0 == 99u) {
            return (vsf_usart_irq_clear(dev, (vsf_usart_irq_mask_t)step->arg1) == 0u) ? VSF_ERR_NONE : VSF_ERR_FAIL;
        }
        if (step->arg0 == 1u) {
            vsf_usart_capability_t cap = vsf_usart_capability(dev);
            uint32_t rlen = (step->arg1 > 0u) ? step->arg1 : (uint32_t)cap.rxfifo_depth;
            if ((rlen == 0u) || (rlen > VSF_SPEC_BUF_SIZE)) {
                return VSF_ERR_INVALID_PARAMETER;
            }
            memset(state->rx_buf, 0, rlen);
            state->last_read_len = rlen;
            state->custom_buf[1] = 2u;
            state->custom_buf[2] = 0u;
            return vsf_usart_request_rx(dev, state->rx_buf, rlen);
        } else if (step->arg0 == 2u) {
            state->armed_ts_us = vsf_test_uptime_us();
            if (state->runner != NULL) {
                const char *txn = vsf_test_param_get("txn", NULL);
                if ((txn != NULL) && (txn[0] != '\0')) {
                    VSF_TEST_STEP("armed", "role=%s baud=%lu txn=%s",
                                  (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? "slave" : "master",
                                  (unsigned long)state->clock_hz, txn);
                } else {
                    VSF_TEST_STEP("armed", "role=%s baud=%lu",
                                  (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? "slave" : "master",
                                  (unsigned long)state->clock_hz);
                }
            }
        } else if (step->arg0 == 3u) {
            return vsf_usart_ctrl(dev, VSF_USART_CTRL_SEND_BREAK, NULL);
        } else if (step->arg0 == 4u) {
            uint8_t dummy[32];
            while (vsf_usart_rxfifo_read(dev, dummy, sizeof(dummy)) > 0u) {
            }
            state->cb_cnt = 0u;
            state->cb_mask_accum = 0u;
            state->evt_head = 0u;
            state->evt_tail = 0u;
            state->evt_count = 0u;
            state->xfer_active = 0u;
            state->custom_buf[2] = 0u;
            state->custom_buf[3] = 0u;
        } else if (step->arg0 == 5u) {
            uint32_t exp_mask = step->arg1;
            if (exp_mask == 1u) {
                exp_mask = (uint32_t)(VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL);
            } else if (exp_mask == 2u) {
                if (state->custom_buf[3] == 0u) {
                    return VSF_ERR_FAIL;
                }
                exp_mask = (uint32_t)VSF_USART_IRQ_MASK_BREAK_ERR;
            }
            if ((state->cb_mask_accum & exp_mask) != exp_mask) {
                return VSF_ERR_FAIL;
            }
        } else if (step->arg0 == 6u) {
            int_fast32_t rcnt = vsf_usart_get_rx_count(dev);
            if ((rcnt < 0) || ((uint32_t)rcnt != step->arg1) || (step->arg1 > VSF_SPEC_BUF_SIZE)) {
                return VSF_ERR_FAIL;
            }
            if (memcmp(state->rx_buf, state->rx_expect_buf, step->arg1) != 0) {
                return VSF_ERR_FAIL;
            }
            state->rx_len = (uint32_t)rcnt;
            state->actual_rx_cnt = (uint32_t)rcnt;
        } else if (step->arg0 == 7u) {
            uint32_t limit_ms = (step->arg1 > 0u) ? step->arg1 : 50u;
            uint64_t t0_us = vsf_test_uptime_us();
            uint32_t polls = 0u;
            while (vsf_usart_status(dev).is_tx_busy != 0u) {
                if (vsf_test_has_uptime()) {
                    if ((vsf_test_uptime_us() - t0_us) >= ((uint64_t)limit_ms * 1000ULL)) {
                        return VSF_ERR_FAIL;
                    }
                } else if (polls >= limit_ms) {
                    return VSF_ERR_FAIL;
                }
                vsf_test_delay_ms(1u);
                polls++;
            }
            state->busy = 0u;
        } else if (step->arg0 == 8u) {
            uint32_t limit_ms = (step->arg1 > 0u) ? step->arg1 : 1000u;
            uint64_t t0_us = vsf_test_uptime_us();
            uint32_t polls = 0u;
            while (state->custom_buf[3] == 0u) {
                if (vsf_test_has_uptime()) {
                    if ((vsf_test_uptime_us() - t0_us) >= ((uint64_t)limit_ms * 1000ULL)) {
                        return VSF_ERR_FAIL;
                    }
                } else if (polls >= limit_ms) {
                    return VSF_ERR_FAIL;
                }
                vsf_test_delay_ms(1u);
                if ((state->runner != NULL) && (state->runner->engine != NULL) &&
                    (state->runner->engine->port != NULL) && (state->runner->engine->port->wdt_feed != NULL)) {
                    state->runner->engine->port->wdt_feed(state->runner->engine->port->target);
                }
                polls++;
            }
        } else if (step->arg0 == 9u) {
            uint32_t limit_ms = (step->arg1 > 0u) ? step->arg1 : 2000u;
            uint32_t need = (uint32_t)(VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL);
            uint64_t t0_us = vsf_test_uptime_us();
            uint32_t polls = 0u;
            while ((state->cb_mask_accum & need) != need) {
                if (vsf_test_has_uptime()) {
                    if ((vsf_test_uptime_us() - t0_us) >= ((uint64_t)limit_ms * 1000ULL)) {
                        return VSF_ERR_FAIL;
                    }
                } else if (polls >= limit_ms) {
                    return VSF_ERR_FAIL;
                }
                vsf_test_delay_ms(1u);
                if ((state->runner != NULL) && (state->runner->engine != NULL) &&
                    (state->runner->engine->port != NULL) && (state->runner->engine->port->wdt_feed != NULL)) {
                    state->runner->engine->port->wdt_feed(state->runner->engine->port->target);
                }
                polls++;
            }
            if (state->evt_overflow != 0u) {
                return VSF_ERR_FAIL;
            }
            __vsf_hal_spec_usart_sync_cnt(dev, state);
            VSF_TEST_METRIC("tx_cnt", "%lu", (unsigned long)state->actual_tx_cnt);
            VSF_TEST_METRIC("rx_cnt", "%lu", (unsigned long)state->actual_rx_cnt);
            if ((state->armed_ts_us > 0u) && vsf_test_has_uptime()) {
                uint64_t elapsed_us = vsf_test_uptime_us() - state->armed_ts_us;
                VSF_TEST_METRIC("xfer_us", "%llu", (unsigned long long)elapsed_us);
                state->armed_ts_us = 0u;
            }
            state->evt_head = 0u;
            state->evt_tail = 0u;
            state->evt_count = 0u;
            state->busy = 0u;
            state->xfer_active = 0u;
        }
        return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_usart_ops = {
    .periph_name   = "usart",
    .exec_step     = __vsf_hal_spec_usart_exec,
    .sync_xfer_cnt = __vsf_hal_spec_usart_sync_cnt,
};

const vsf_test_suite_t vsf_test_hal_spec_usart = {
    .name       = "hal_spec_usart",
    .tags       = "module,hal,spec,usart",
    .cap_req    = "hal.usart",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_usart_cases),
    .run_fn     = __vsf_test_hal_spec_usart_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_usart);

static void __vsf_test_hal_spec_usart_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.usart", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_usart_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_usart_ops, dev, &__vsf_hal_spec_usart_cases[case_idx]);
}

#if !defined(VSF_TEST_HAL_SPEC_USART_LINK_ENABLE) || VSF_TEST_HAL_SPEC_USART_LINK_ENABLE
static const vsf_spec_step_t __steps_usart_link_115200_duplex[] = {
    VSF_SPEC_STEP_INIT(115200u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_BREAK_ERR),
    VSF_SPEC_STEP_CUSTOM(1, 16),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_START_XFER(16, 2),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_USART_IRQ_MASK_RX_CPL),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_CUSTOM(7, 50),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_DATA(16),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_usart_link_cases[] = {
    { "usart_link_115200_duplex", __steps_usart_link_115200_duplex, (uint16_t)dimof(__steps_usart_link_115200_duplex) },
};

static void __vsf_test_hal_spec_usart_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

const vsf_test_suite_t vsf_test_hal_spec_usart_link = {
    .name       = "hal_spec_usart_link",
    .tags       = "module,hal,spec,usart,link",
    .cap_req    = "hal.usart.link",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_usart_link_cases),
    .run_fn     = __vsf_test_hal_spec_usart_link_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_usart_link);

static void __vsf_test_hal_spec_usart_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.usart.link", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_usart_link_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_usart_ops, dev, &__vsf_hal_spec_usart_link_cases[case_idx]);
}
#endif

#endif /* VSF_HAL_USE_USART == ENABLED */
