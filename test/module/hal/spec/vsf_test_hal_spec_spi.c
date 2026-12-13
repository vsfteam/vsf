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

#include "vsf_test_hal_spec_spi.h"

#if VSF_HAL_USE_SPI == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_spi_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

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

static const vsf_spec_step_t __steps_request_transfer_complete[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_request_transfer_loopback_data[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_EXPECT_DATA(16),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_cancel_transfer_idempotent_no_stale_cb[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_EXPECT_CB(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_disable_inflight_reject_and_cancel_then_disable[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_DISABLE_ONCE(),
    VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_BUSY),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_boundary_lengths_1_3_15_17[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    /* 1 byte */
    VSF_SPEC_STEP_START_XFER(1, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    /* 3 bytes (odd, < 4B word) */
    VSF_SPEC_STEP_START_XFER(3, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(2),
    VSF_SPEC_STEP_EXPECT_TX_CNT(3),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    /* 15 bytes (non-4B-aligned tail & 16B FIFO - 1 boundary; TX-only rx=NULL) */
    VSF_SPEC_STEP_START_XFER(15, 1),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(3),
    VSF_SPEC_STEP_EXPECT_TX_CNT(15),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    /* 17 bytes (16B FIFO + 1 boundary; TX-only rx=NULL) */
    VSF_SPEC_STEP_START_XFER(17, 1),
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
    VSF_SPEC_STEP_CUSTOM(5, VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    /* Direct warm re-init without fini(): must clear stale irq_mask cleanly */
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const uint32_t __pool_spi_rand_len_1_65[] = { 1u, 65u, 1u };

static const vsf_spec_step_t __steps_seeded_random_lengths_1_to_65[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_SET_SEED(0x20261213u),
    VSF_SPEC_STEP_LOOP_BEGIN(16u),
    VSF_SPEC_STEP_RAND_RANGE(0u, 0u),
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_START_XFER, VSF_SPEC_FLAG_ARG0_REG, 0u, 1u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_TX_CNT, VSF_SPEC_FLAG_ARG0_REG, 0u, 0u),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_LOOP_END(),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_param_equiv_loopback_unaligned[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    /* buf_offset=1 (unaligned +1) with 7B (8B FIFO-1) */
    VSF_SPEC_STEP_CUSTOM(6, 1),
    VSF_SPEC_STEP_START_XFER(7, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_DATA(7),
    /* buf_offset=2 (unaligned +2) with 15B (16B FIFO-1 / 4B tail=3) */
    VSF_SPEC_STEP_CUSTOM(6, 2),
    VSF_SPEC_STEP_START_XFER(15, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_DATA(15),
    /* buf_offset=3 (unaligned +3) with 33B (32B line+1) */
    VSF_SPEC_STEP_CUSTOM(6, 3),
    VSF_SPEC_STEP_START_XFER(33, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_DATA(33),
    VSF_SPEC_STEP_CUSTOM(6, 0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_callback_reentrancy_chain[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    /* Arm 1 chained re-submission from inside CPL ISR callback */
    VSF_SPEC_STEP_CUSTOM(7, 1),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_CB(2),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_null_tx_rx_and_inplace_transfer[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    /* arg1=1: TX-only (rx=NULL, 15B), arg1=2: RX-only (tx=NULL, 16B), arg1=3: in-place (tx==rx, 16B) */
    VSF_SPEC_STEP_START_XFER(15, 1),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(15),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(16, 2),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(16, 3),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_dirty_config_reinit_isolation[] = {
    /* First configure non-default Mode 3 + LSB_FIRST, then fini and re-init default Mode 0 + MSB_FIRST */
    VSF_SPEC_STEP_CUSTOM(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_fifo_boundary_lengths_7_8_9_15_16_17_31_32_33[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_START_XFER(7, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(7),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(8, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(8),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(9, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(9),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(15, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(15), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(16, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(16), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(17, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(17), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(31, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(31), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(32, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(32), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(33, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(500, 0u), VSF_SPEC_STEP_EXPECT_TX_CNT(33), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_datasize_16bit_transfer[] = {
    VSF_SPEC_STEP_CUSTOM(9, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    /* 16-bit datasize: 8 frames (= 16 bytes) and 15 frames (= 30 bytes, TX-only) */
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(8),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(15, 1),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(15),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_rapid_cancel_race_and_recover[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    /* Hammer START_XFER -> immediate CANCEL -> clean recovery across 7B, 15B, 33B, 65B */
    VSF_SPEC_STEP_START_XFER(7, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_CANCEL(), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(15, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_CANCEL(), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(33, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_CANCEL(), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(65, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_CANCEL(), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_BUSY(0),
    /* Must still complete a normal transfer cleanly after rapid cancel storm */
    VSF_SPEC_STEP_START_XFER(16, 1),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_negative_fault_containment_inflight[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    /* Start valid transfer, then issue illegal DISABLE_ONCE while in-flight;
     * driver must reject/contain the fault without corrupting the active transfer. */
    VSF_SPEC_STEP_START_XFER(16, 1),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE_ONCE(),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, 0u),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_negative_null_and_invalid_args[] = {
    VSF_SPEC_STEP_CUSTOM(10, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
};

static const vsf_spec_case_t __vsf_hal_spec_spi_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini), 0u, NULL },
    { "request_transfer_complete", __steps_request_transfer_complete, (uint16_t)dimof(__steps_request_transfer_complete), 0u, NULL },
    { "request_transfer_loopback_data", __steps_request_transfer_loopback_data, (uint16_t)dimof(__steps_request_transfer_loopback_data), 0u, NULL },
    { "cancel_transfer_idempotent_no_stale_cb", __steps_cancel_transfer_idempotent_no_stale_cb, (uint16_t)dimof(__steps_cancel_transfer_idempotent_no_stale_cb), 0u, NULL },
    { "disable_inflight_reject_and_cancel_then_disable", __steps_disable_inflight_reject_and_cancel_then_disable, (uint16_t)dimof(__steps_disable_inflight_reject_and_cancel_then_disable), 0u, NULL },
    { "boundary_lengths_1_3_15_17", __steps_boundary_lengths_1_3_15_17, (uint16_t)dimof(__steps_boundary_lengths_1_3_15_17), 0u, NULL },
    { "idle_irq_clear_and_direct_reinit", __steps_idle_irq_clear_and_direct_reinit, (uint16_t)dimof(__steps_idle_irq_clear_and_direct_reinit), 0u, NULL },
    { "seeded_random_lengths_1_to_65", __steps_seeded_random_lengths_1_to_65, (uint16_t)dimof(__steps_seeded_random_lengths_1_to_65), (uint16_t)dimof(__pool_spi_rand_len_1_65), __pool_spi_rand_len_1_65 },
    { "param_equiv_loopback_unaligned", __steps_param_equiv_loopback_unaligned, (uint16_t)dimof(__steps_param_equiv_loopback_unaligned), 0u, NULL },
    { "callback_reentrancy_chain", __steps_callback_reentrancy_chain, (uint16_t)dimof(__steps_callback_reentrancy_chain), 0u, NULL },
    { "null_tx_rx_and_inplace_transfer", __steps_null_tx_rx_and_inplace_transfer, (uint16_t)dimof(__steps_null_tx_rx_and_inplace_transfer), 0u, NULL },
    { "dirty_config_reinit_isolation", __steps_dirty_config_reinit_isolation, (uint16_t)dimof(__steps_dirty_config_reinit_isolation), 0u, NULL },
    { "fifo_boundary_lengths_7_8_9_15_16_17_31_32_33", __steps_fifo_boundary_lengths_7_8_9_15_16_17_31_32_33, (uint16_t)dimof(__steps_fifo_boundary_lengths_7_8_9_15_16_17_31_32_33), 0u, NULL },
    { "datasize_16bit_transfer", __steps_datasize_16bit_transfer, (uint16_t)dimof(__steps_datasize_16bit_transfer), 0u, NULL },
    { "rapid_cancel_race_and_recover", __steps_rapid_cancel_race_and_recover, (uint16_t)dimof(__steps_rapid_cancel_race_and_recover), 0u, NULL },
    { "negative_fault_containment_inflight", __steps_negative_fault_containment_inflight, (uint16_t)dimof(__steps_negative_fault_containment_inflight), 0u, NULL },
    { "negative_null_and_invalid_args", __steps_negative_null_and_invalid_args, (uint16_t)dimof(__steps_negative_null_and_invalid_args), 0u, NULL },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_spi_isr(void *target_ptr, vsf_spi_t *dev_ptr, vsf_spi_irq_mask_t irq_mask)
{
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    if ((state != NULL) && (state->custom_buf[0] > 0u) && ((irq_mask & VSF_SPI_IRQ_MASK_CPL) != 0)) {
        state->custom_buf[0]--;
        vsf_spec_on_irq(state, (uint32_t)irq_mask, false);
        uint32_t off = (state->buf_offset < 4u) ? (uint32_t)state->buf_offset : 0u;
        (void)vsf_spi_request_transfer(dev_ptr, &state->tx_buf[off], &state->rx_buf[off], state->tx_len);
        return;
    }
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);
}

static void __vsf_hal_spec_spi_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)
{
    vsf_spi_t *dev = (vsf_spi_t *)inst_ptr;
    uint_fast32_t tx_cnt = 0u;
    uint_fast32_t rx_cnt = 0u;
    vsf_spi_get_transferred_count(dev, &tx_cnt, &rx_cnt);
    state->actual_tx_cnt = (uint32_t)tx_cnt;
    state->actual_rx_cnt = (uint32_t)rx_cnt;
    state->rx_len = (uint32_t)rx_cnt;
}

static vsf_err_t __vsf_hal_spec_spi_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_spi_t *dev = (vsf_spi_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        vsf_spi_capability_t cap = vsf_spi_capability(dev);
        if ((step->arg1 != 0u) && (cap.irq_mask == 0u)) {
            *skip_reason = "cap:spi";
        }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_INIT: {
        static const vsf_spi_mode_t __spi_modes[4] = { VSF_SPI_MODE_0, VSF_SPI_MODE_1, VSF_SPI_MODE_2, VSF_SPI_MODE_3 };
        uint32_t mode_idx = (state->spi_mode < 4u) ? state->spi_mode : 0u;
        vsf_spi_mode_t dir_mode = (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? VSF_SPI_SLAVE : VSF_SPI_MASTER;
        vsf_spi_mode_t cs_mode = (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? VSF_SPI_CS_HARDWARE_MODE : VSF_SPI_CS_SOFTWARE_MODE;
        vsf_spi_cfg_t cfg = { .mode = dir_mode | VSF_SPI_DATASIZE_8 | cs_mode | __spi_modes[mode_idx] | VSF_SPI_MSB_FIRST, .clock_hz = state->clock_hz, .isr = { __vsf_hal_spec_spi_isr, state, vsf_arch_prio_0 } };
        vsf_err_t err = vsf_spi_init(dev, &cfg);
        if ((err == VSF_ERR_NONE) && (state->role == (uint32_t)VSF_SPEC_ROLE_MASTER)) {
            vsf_spi_cfg_t actual_cfg = { 0 };
            if (vsf_spi_get_configuration(dev, &actual_cfg) == VSF_ERR_NONE) {
                VSF_TEST_METRIC("sck_hz", "%lu", (unsigned long)actual_cfg.clock_hz);
            }
        }
        return err;
    }
    case VSF_SPEC_OP_FINI: vsf_spi_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_spi_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_spi_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: {
        vsf_spi_irq_mask_t m = (step->arg1 != 0u) ? (vsf_spi_irq_mask_t)step->arg1 : VSF_SPI_IRQ_MASK_CPL;
        vsf_spi_irq_enable(dev, m);
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_spi_irq_disable(dev, (vsf_spi_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER: {
        uint32_t off = (state->buf_offset < 4u) ? (uint32_t)state->buf_offset : 0u;
        state->tx_len = step->arg0;
        void *tx_ptr = &state->tx_buf[off];
        void *rx_ptr = &state->rx_buf[off];
        if (step->arg1 == 1u) {
            rx_ptr = NULL;
        } else if (step->arg1 == 2u) {
            tx_ptr = NULL;
        } else if (step->arg1 == 3u) {
            tx_ptr = rx_ptr;
        }
        return vsf_spi_request_transfer(dev, tx_ptr, rx_ptr, step->arg0);
    }
    case VSF_SPEC_OP_CANCEL: return vsf_spi_cancel_transfer(dev);
    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_spi_status(dev).is_busy;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CUSTOM:
        if ((step->arg0 == 1u) && !vsf_spec_is_mock(state->spec_runner) && (state->loopback == 0u)) {
            *skip_reason = "no_loopback";
        } else if (step->arg0 == 5u) {
            return (vsf_spi_irq_clear(dev, (vsf_spi_irq_mask_t)step->arg1) == 0u) ? VSF_ERR_NONE : VSF_ERR_FAIL;
        } else if (step->arg0 == 6u) {
            state->buf_offset = (uint8_t)(step->arg1 & 3u);
        } else if (step->arg0 == 7u) {
            state->custom_buf[0] = (uint8_t)step->arg1;
        } else if (step->arg0 == 8u) {
            /* Dirty non-default config: Mode 3 + LSB_FIRST */
            vsf_spi_cfg_t cfg = {
                .mode = VSF_SPI_MASTER | VSF_SPI_DATASIZE_8 | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_MODE_3 | VSF_SPI_LSB_FIRST,
                .clock_hz = state->clock_hz,
                .isr = { __vsf_hal_spec_spi_isr, state, vsf_arch_prio_0 },
            };
            vsf_err_t err = vsf_spi_init(dev, &cfg);
            if (err == VSF_ERR_NONE) {
                state->inited = 1u;
            }
            return err;
        } else if (step->arg0 == 9u) {
            /* 16-bit datasize check (auto-skip if driver does not support 16-bit frames) */
            vsf_spi_cfg_t cfg = {
                .mode = VSF_SPI_MASTER | VSF_SPI_DATASIZE_16 | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_MODE_0 | VSF_SPI_MSB_FIRST,
                .clock_hz = state->clock_hz,
                .isr = { __vsf_hal_spec_spi_isr, state, vsf_arch_prio_0 },
            };
            vsf_err_t err = vsf_spi_init(dev, &cfg);
            if ((err == VSF_ERR_NOT_SUPPORT) || (err == VSF_ERR_INVALID_PARAMETER)) {
                *skip_reason = "no_16bit_datasize";
                return VSF_ERR_NONE;
            }
            if (err == VSF_ERR_NONE) {
                state->inited = 1u;
            }
            return err;
        } else if (step->arg0 == 10u) {
#if (VSF_TEST_CFG_ASSERT_TRAP == ENABLED) && (VSF_TEST_CFG_LONGJMP == ENABLED)
            vsf_spi_cfg_t cfg = {
                .mode = VSF_SPI_MASTER | VSF_SPI_DATASIZE_8 | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_MODE_0 | VSF_SPI_MSB_FIRST,
                .clock_hz = state->clock_hz,
                .isr = { __vsf_hal_spec_spi_isr, state, vsf_arch_prio_0 },
            };
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_spi_init(NULL, &cfg));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_spi_init(dev, NULL));
            if (vsf_spi_init(dev, &cfg) != VSF_ERR_NONE) {
                return VSF_ERR_FAIL;
            }
            state->inited = 1u;
            while (vsf_spi_enable(dev) == fsm_rt_on_going) { }
            state->enabled = 1u;
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_spi_request_transfer(NULL, state->tx_buf, state->rx_buf, 16u));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_spi_request_transfer(dev, NULL, NULL, 16u));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_spi_request_transfer(dev, state->tx_buf, state->rx_buf, 0u));
            while (vsf_spi_disable(dev) == fsm_rt_on_going) { }
            state->enabled = 0u;
            vsf_spi_fini(dev);
            state->inited = 0u;
            return VSF_ERR_NONE;
#else
            *skip_reason = "assert_trap_required";
            return VSF_ERR_NONE;
#endif
        } else if (step->arg0 == 2u) {
            if (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) {
#ifdef VSF_HW_SPI_CTRL_GET_SLAVE_ARMED
                bool armed = false;
                uint64_t t0_us = vsf_test_uptime_us();
                uint32_t polls = 0u;
                while (true) {
                    if ((vsf_spi_ctrl(dev, VSF_HW_SPI_CTRL_GET_SLAVE_ARMED, &armed) != VSF_ERR_NONE) || armed) {
                        break;
                    }
                    if (vsf_test_has_uptime()) {
                        if ((vsf_test_uptime_us() - t0_us) >= 200000ULL) {
                            break;
                        }
                    } else if (polls >= 200u) {
                        break;
                    }
                    vsf_test_delay_ms(1u);
                    if ((state->runner != NULL) && (state->runner->engine != NULL) &&
                        (state->runner->engine->port != NULL) && (state->runner->engine->port->wdt_feed != NULL)) {
                        state->runner->engine->port->wdt_feed(state->runner->engine->port->target);
                    }
                    polls++;
                }
                VSF_TEST_ASSERT(armed);
#endif
                state->armed_ts_us = vsf_test_uptime_us();
                const char *txn = vsf_test_param_get("txn", NULL);
                if ((txn != NULL) && (txn[0] != '\0')) {
                    VSF_TEST_STEP("armed", "role=slave mode=%lu txn=%s", (unsigned long)state->spi_mode, txn);
                } else {
                    VSF_TEST_STEP("armed", "role=slave mode=%lu", (unsigned long)state->spi_mode);
                }
            }
        } else if (step->arg0 == 3u) {
            if (state->role == (uint32_t)VSF_SPEC_ROLE_MASTER) {
                return vsf_spi_cs_active(dev, 0u);
            }
        } else if (step->arg0 == 4u) {
            if (state->role == (uint32_t)VSF_SPEC_ROLE_MASTER) {
                return vsf_spi_cs_inactive(dev, 0u);
            }
        }
        return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_spi_ops = {
    .periph_name   = "spi",
    .exec_step     = __vsf_hal_spec_spi_exec,
    .sync_xfer_cnt = __vsf_hal_spec_spi_sync_cnt,
};

const vsf_test_suite_t vsf_test_hal_spec_spi = {
    .name       = "hal_spec_spi",
    .tags       = "module,hal,spec,spi",
    .cap_req    = "hal.spi",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_spi_cases),
    .run_fn     = __vsf_test_hal_spec_spi_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_spi);

static void __vsf_test_hal_spec_spi_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.spi", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_spi_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_spi_ops, dev, &__vsf_hal_spec_spi_cases[case_idx]);
}

#if !defined(VSF_TEST_HAL_SPEC_SPI_LINK_ENABLE) || VSF_TEST_HAL_SPEC_SPI_LINK_ENABLE
static const vsf_spec_step_t __steps_spi_link_16b_duplex[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(3, 0),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(0, VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(4, 0),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_DATA(16),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_spi_link_7b_duplex[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(3, 0),
    VSF_SPEC_STEP_START_XFER(7, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(0, VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(4, 0),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(7),
    VSF_SPEC_STEP_EXPECT_DATA(7),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_spi_link_15b_duplex[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(3, 0),
    VSF_SPEC_STEP_START_XFER(15, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(0, VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(4, 0),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(15),
    VSF_SPEC_STEP_EXPECT_DATA(15),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_spi_link_33b_duplex[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(3, 0),
    VSF_SPEC_STEP_START_XFER(33, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(0, VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(4, 0),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(33),
    VSF_SPEC_STEP_EXPECT_DATA(33),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_spi_link_cases[] = {
    { "spi_link_16b_duplex", __steps_spi_link_16b_duplex, (uint16_t)dimof(__steps_spi_link_16b_duplex) },
    { "spi_link_7b_duplex", __steps_spi_link_7b_duplex, (uint16_t)dimof(__steps_spi_link_7b_duplex) },
    { "spi_link_15b_duplex", __steps_spi_link_15b_duplex, (uint16_t)dimof(__steps_spi_link_15b_duplex) },
    { "spi_link_33b_duplex", __steps_spi_link_33b_duplex, (uint16_t)dimof(__steps_spi_link_33b_duplex) },
};

static void __vsf_test_hal_spec_spi_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

const vsf_test_suite_t vsf_test_hal_spec_spi_link = {
    .name       = "hal_spec_spi_link",
    .tags       = "module,hal,spec,spi,link",
    .cap_req    = "hal.spi.link",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_spi_link_cases),
    .run_fn     = __vsf_test_hal_spec_spi_link_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_spi_link);

static void __vsf_test_hal_spec_spi_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.spi.link", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_spi_link_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_spi_ops, dev, &__vsf_hal_spec_spi_link_cases[case_idx]);
}
#endif

#endif /* VSF_HAL_USE_SPI == ENABLED */
