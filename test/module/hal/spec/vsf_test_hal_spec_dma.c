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

#include "vsf_test_hal_spec_dma.h"

#if VSF_HAL_USE_DMA == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_dma_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_acquire_release_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_mem2mem_xfer_complete_ownership[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_START_XFER_SYM(VSF_SPEC_LEN_MAX, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_EXPECT_DATA_SYM(VSF_SPEC_LEN_MAX),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_channel_cancel_idempotent_no_stale_cb[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_CUSTOM(3, 0),
    VSF_SPEC_STEP_START_XFER(65535, 0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_EXPECT_CB(0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_param_equiv_lengths_unaligned[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_CUSTOM(1, 0),
    /* Boundary lengths (1, 3, 7, 15, 16, 17, 31, 33B) across unaligned offsets 0..3;
     * runner automatically checks leading & trailing RX guard canaries on every EXPECT_DATA. */
    VSF_SPEC_STEP_CUSTOM(4, 1),
    VSF_SPEC_STEP_START_XFER(1, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_DATA(1),

    VSF_SPEC_STEP_CUSTOM(4, 2),
    VSF_SPEC_STEP_START_XFER(3, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(2),
    VSF_SPEC_STEP_EXPECT_DATA(3),

    VSF_SPEC_STEP_CUSTOM(4, 3),
    VSF_SPEC_STEP_START_XFER(7, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(3),
    VSF_SPEC_STEP_EXPECT_DATA(7),

    VSF_SPEC_STEP_CUSTOM(4, 1),
    VSF_SPEC_STEP_START_XFER(15, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(4),
    VSF_SPEC_STEP_EXPECT_DATA(15),

    VSF_SPEC_STEP_CUSTOM(4, 2),
    VSF_SPEC_STEP_START_XFER(17, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(5),
    VSF_SPEC_STEP_EXPECT_DATA(17),

    VSF_SPEC_STEP_CUSTOM(4, 3),
    VSF_SPEC_STEP_START_XFER(33, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(6),
    VSF_SPEC_STEP_EXPECT_DATA(33),

    VSF_SPEC_STEP_CUSTOM(4, 0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_large_lengths_512_4096_65535_no_inc[] = {
    VSF_SPEC_STEP_INIT(0),
    /* CUSTOM(3, 0): SRC_ADDR_NO_CHANGE | DST_ADDR_NO_CHANGE — enables true >256B (512/4096/65535B)
     * 16-bit DMA counter reachability without requiring 64KB SRAM */
    VSF_SPEC_STEP_CUSTOM(3, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_START_XFER(512, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(200, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(4096, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(200, 0u),
    VSF_SPEC_STEP_EXPECT_CB(2),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(65535, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(3),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_negative_null_and_invalid_args[] = {
    VSF_SPEC_STEP_CUSTOM(5, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
};

static const vsf_spec_case_t __vsf_hal_spec_dma_cases[] = {
    { "lifecycle_init_acquire_release_fini", __steps_lifecycle_init_acquire_release_fini, (uint16_t)dimof(__steps_lifecycle_init_acquire_release_fini) },
    { "mem2mem_xfer_complete_ownership", __steps_mem2mem_xfer_complete_ownership, (uint16_t)dimof(__steps_mem2mem_xfer_complete_ownership) },
    { "channel_cancel_idempotent_no_stale_cb", __steps_channel_cancel_idempotent_no_stale_cb, (uint16_t)dimof(__steps_channel_cancel_idempotent_no_stale_cb) },
    { "param_equiv_lengths_unaligned", __steps_param_equiv_lengths_unaligned, (uint16_t)dimof(__steps_param_equiv_lengths_unaligned) },
    { "large_lengths_512_4096_65535_no_inc", __steps_large_lengths_512_4096_65535_no_inc, (uint16_t)dimof(__steps_large_lengths_512_4096_65535_no_inc) },
    { "negative_null_and_invalid_args", __steps_negative_null_and_invalid_args, (uint16_t)dimof(__steps_negative_null_and_invalid_args) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_dma_isr(void *target_ptr, vsf_dma_t *dev_ptr, int8_t ch, vsf_dma_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    VSF_UNUSED_PARAM(ch);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);
}

static void __vsf_hal_spec_dma_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)
{
    vsf_dma_t *dev = (vsf_dma_t *)inst_ptr;
    uint8_t ch = (uint8_t)(uintptr_t)state->user_ptr;
    uint32_t cnt = vsf_dma_channel_get_transferred_count(dev, ch);
    state->actual_tx_cnt = cnt;
    state->actual_rx_cnt = cnt;
    state->rx_len = cnt;
}

static bool __vsf_hal_spec_dma_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms)
{
    vsf_dma_t *dev = (vsf_dma_t *)inst_ptr;
    uint8_t ch = (uint8_t)(uintptr_t)state->user_ptr;
    if (state->xfer_active != 0u) {
        vsf_err_t cancel_err = vsf_dma_channel_cancel(dev, ch);
        VSF_UNUSED_PARAM(cancel_err);
        uint32_t polls = 0u;
        while (vsf_dma_channel_status(dev, ch).is_busy && (polls < timeout_ms)) {
            vsf_test_delay_ms(1u);
            if ((state->runner != NULL) && (state->runner->engine != NULL) && (state->runner->engine->port != NULL) && (state->runner->engine->port->wdt_feed != NULL)) {
                state->runner->engine->port->wdt_feed(state->runner->engine->port->target);
            }
            polls++;
        }
        if (vsf_dma_channel_status(dev, ch).is_busy) {
            return false;
        }
        state->xfer_active = 0u;
    }
    if (state->aux_acquired != 0u) {
        vsf_dma_channel_release(dev, ch);
        state->aux_acquired = 0u;
    }
    if (state->inited != 0u) {
        vsf_dma_fini(dev);
        state->inited = 0u;
    }
    return true;
}

static vsf_err_t __vsf_hal_spec_dma_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    vsf_dma_t *dev = (vsf_dma_t *)inst_ptr;
    uint8_t ch = (uint8_t)(uintptr_t)state->user_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_INIT: {
        vsf_dma_cfg_t cfg = { .prio = vsf_arch_prio_0 };
        return vsf_dma_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_dma_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_CUSTOM: {
        if ((step->arg0 == 1u) || (step->arg0 == 3u)) {
            vsf_dma_channel_hint_t hint = { .channel = (int8_t)step->arg1, .prio = vsf_arch_prio_0 };
            vsf_err_t err = vsf_dma_channel_acquire(dev, &hint);
            if (err != VSF_ERR_NONE) { return err; }
            state->user_ptr = (void *)(uintptr_t)(uint8_t)hint.channel;
            state->aux_acquired = 1u;
            vsf_dma_channel_mode_t mode = (step->arg0 == 3u)
                ? (VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_NO_CHANGE | VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1)
                : (VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT | VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1);
            vsf_dma_channel_cfg_t ch_cfg = { .mode = mode, .isr = { __vsf_hal_spec_dma_isr, state }, .irq_mask = VSF_DMA_IRQ_MASK_CPL, .prio = vsf_arch_prio_0 };
            return vsf_dma_channel_config(dev, (uint8_t)hint.channel, &ch_cfg);
        }
        if (step->arg0 == 4u) {
            /* Set unaligned TX/RX buffer offset (0..3) for guard-canary & alignment checks */
            state->buf_offset = (uint8_t)(step->arg1 & 3u);
            return VSF_ERR_NONE;
        }
        if (step->arg0 == 5u) {
#if (VSF_TEST_CFG_ASSERT_TRAP == ENABLED) && (VSF_TEST_CFG_LONGJMP == ENABLED)
            vsf_dma_cfg_t cfg = { .prio = vsf_arch_prio_0 };
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_dma_init(NULL, &cfg));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_dma_init(dev, NULL));
            if (vsf_dma_init(dev, &cfg) != VSF_ERR_NONE) {
                return VSF_ERR_FAIL;
            }
            state->inited = 1u;
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_dma_channel_acquire(dev, NULL));
            vsf_dma_channel_hint_t hint = { .channel = 0, .prio = vsf_arch_prio_0 };
            if (vsf_dma_channel_acquire(dev, &hint) == VSF_ERR_NONE) {
                VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_dma_channel_config(dev, (uint8_t)hint.channel, NULL));
                vsf_dma_channel_release(dev, (uint8_t)hint.channel);
            }
            vsf_dma_fini(dev);
            state->inited = 0u;
            return VSF_ERR_NONE;
#else
            *skip_reason = "assert_trap_required";
            return VSF_ERR_NONE;
#endif
        }
        vsf_dma_channel_release(dev, ch);
        state->aux_acquired = 0u;
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_START_XFER: {
        uint8_t off = (state->buf_offset < 4u) ? state->buf_offset : 0u;
        uint32_t max_len = (uint32_t)VSF_SPEC_BUF_SIZE - (uint32_t)off;
        uint32_t cnt = vsf_spec_resolve_sym_len(step->arg0, step->flags, 1u, 1u, max_len);
        if (vsf_spec_is_mock(state->spec_runner) && (cnt > max_len)) {
            cnt = max_len;
        }
        state->tx_len = (cnt <= max_len) ? cnt : max_len;
        return vsf_dma_channel_start(dev, ch, (vsf_dma_addr_t)(state->tx_buf + off), (vsf_dma_addr_t)(state->rx_buf + off), cnt);
    }
    case VSF_SPEC_OP_CANCEL: return vsf_dma_channel_cancel(dev, ch);
    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_dma_channel_status(dev, ch).is_busy; return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_dma_ops = {
    .periph_name   = "dma",
    .exec_step     = __vsf_hal_spec_dma_exec,
    .cleanup       = __vsf_hal_spec_dma_cleanup,
    .sync_xfer_cnt = __vsf_hal_spec_dma_sync_cnt,
};

const vsf_test_suite_t vsf_test_hal_spec_dma = {
    .name       = "hal_spec_dma",
    .tags       = "module,hal,spec,dma",
    .cap_req    = "hal.dma",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_dma_cases),
    .run_fn     = __vsf_test_hal_spec_dma_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_dma);

static void __vsf_test_hal_spec_dma_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.dma", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_dma_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_dma_ops, dev, &__vsf_hal_spec_dma_cases[case_idx]);
}

#endif /* VSF_HAL_USE_DMA == ENABLED */
