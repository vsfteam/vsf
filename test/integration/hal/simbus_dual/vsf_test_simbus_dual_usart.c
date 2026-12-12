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

#include "vsf_test_simbus_dual_common.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __simbus_dual_usart_isr(void *target_ptr, vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(usart_ptr);
    __simbus_dual_irq_log_record((vsf_simbus_dual_irq_log_t *)target_ptr, (uint32_t)irq_mask);
}

void __simbus_dual_usart_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);

    vsf_simbus_dual_rig_t *rig = __simbus_dual_rig_alloc();
    vsf_usart_t *ua = &rig->usart_a.vsf_usart;
    vsf_usart_t *ub = &rig->usart_b.vsf_usart;

    vsf_usart_cfg_t cfg_a = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY | VSF_USART_TX_ENABLE |
                VSF_USART_RX_ENABLE | VSF_USART_RTS_CTS_HWCONTROL,
        .baudrate = 115200u,
        .isr = { .handler_fn = __simbus_dual_usart_isr, .target_ptr = &rig->irq_a },
    };
    vsf_usart_cfg_t cfg_b = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY | VSF_USART_TX_ENABLE |
                VSF_USART_RX_ENABLE | VSF_USART_RTS_CTS_HWCONTROL,
        .baudrate = 115200u,
        .isr = { .handler_fn = __simbus_dual_usart_isr, .target_ptr = &rig->irq_b },
    };
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_init(ua, &cfg_a));
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_init(ub, &cfg_b));
    while (vsf_usart_enable(ua) != fsm_rt_cpl) {
    }
    while (vsf_usart_enable(ub) != fsm_rt_cpl) {
    }
    vsf_usart_irq_enable(ua, VSF_USART_IRQ_ALL_BITS_MASK);
    vsf_usart_irq_enable(ub, VSF_USART_IRQ_ALL_BITS_MASK);

    /* 1. Full-duplex TX/RX */
    uint8_t tx_a[8] = { 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H' };
    uint8_t tx_b[8] = { '1', '2', '3', '4', '5', '6', '7', '8' };
    uint8_t rx_a[8] = { 0 };
    uint8_t rx_b[8] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_request_rx(ua, rx_a, sizeof(rx_a)));
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_request_rx(ub, rx_b, sizeof(rx_b)));
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_request_tx(ua, tx_a, sizeof(tx_a)));
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_request_tx(ub, tx_b, sizeof(tx_b)));
    for (uint32_t i = 0u; i < 40u; i++) {
        vsf_sim_usart_poll(&rig->usart_a, 100000ull);
        vsf_sim_usart_poll(&rig->usart_b, 100000ull);
    }
    VSF_TEST_ASSERT(memcmp(tx_a, rx_b, sizeof(tx_a)) == 0);
    VSF_TEST_ASSERT(memcmp(tx_b, rx_a, sizeof(tx_b)) == 0);
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & (VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL)) ==
                    (VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL));
    VSF_TEST_ASSERT((rig->irq_b.accum_mask & (VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL)) ==
                    (VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL));

    /* 2. Cross-side SEND_BREAK (A -> B and B -> A) */
    memset(&rig->irq_a, 0, sizeof(rig->irq_a));
    memset(&rig->irq_b, 0, sizeof(rig->irq_b));
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_ctrl(ua, VSF_USART_CTRL_SEND_BREAK, NULL));
    vsf_sim_usart_poll(&rig->usart_b, 100000ull);
    VSF_TEST_ASSERT((rig->irq_b.accum_mask & VSF_USART_IRQ_MASK_BREAK_ERR) != 0u);

    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_ctrl(ub, VSF_USART_CTRL_SEND_BREAK, NULL));
    vsf_sim_usart_poll(&rig->usart_a, 100000ull);
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & VSF_USART_IRQ_MASK_BREAK_ERR) != 0u);

    /* 3. Frame & Parity error injection */
    memset(&rig->irq_b, 0, sizeof(rig->irq_b));
    vsf_sim_usart_inject_error(&rig->usart_a, 1u, 1u);
    vsf_sim_usart_poll(&rig->usart_b, 100000ull);
    VSF_TEST_ASSERT((rig->irq_b.accum_mask & (VSF_USART_IRQ_MASK_FRAME_ERR | VSF_USART_IRQ_MASK_PARITY_ERR)) ==
                    (VSF_USART_IRQ_MASK_FRAME_ERR | VSF_USART_IRQ_MASK_PARITY_ERR));
    vsf_sim_usart_stats_t b_stats = { 0 };
    vsf_sim_usart_stats_get(&rig->usart_b, &b_stats);
    VSF_TEST_ASSERT((b_stats.break_err_count == 1u) && (b_stats.frame_err_count == 1u) &&
                    (b_stats.parity_err_count == 1u));

    /* 4. Subsequent frame recovery after Break + Frame/Parity errors */
    uint8_t rec_a[4] = { 0x55u, 0xAAu, 0x33u, 0xCCu };
    uint8_t rec_b[4] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_request_rx(ub, rec_b, sizeof(rec_b)));
    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_request_tx(ua, rec_a, sizeof(rec_a)));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_usart_poll(&rig->usart_a, 100000ull);
        vsf_sim_usart_poll(&rig->usart_b, 100000ull);
    }
    VSF_TEST_ASSERT(memcmp(rec_a, rec_b, sizeof(rec_a)) == 0);

    while (vsf_usart_disable(ub) != fsm_rt_cpl) {
    }
    while (vsf_usart_disable(ua) != fsm_rt_cpl) {
    }
    vsf_usart_fini(ub);
    vsf_usart_fini(ua);
    __simbus_dual_rig_free(rig);
}

void __simbus_dual_usart_itf_init(vsf_simbus_dual_rig_t *rig)
{
    vsf_usart_cfg_t uc = { .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY |
                                   VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE | VSF_USART_RTS_CTS_HWCONTROL,
                           .baudrate = 115200u };
    vsf_usart_init(&rig->usart_a.vsf_usart, &uc);
    vsf_usart_init(&rig->usart_b.vsf_usart, &uc);
}

void __simbus_dual_usart_itf_step(vsf_simbus_dual_itf_ctx_t *ctx, const char *peer, const char *op, const char *line)
{
    vsf_simbus_dual_rig_t *rig = ctx->rig;
    int a0 = 0;

    if (strcmp(op, "ENABLE") == 0) {
        while (vsf_usart_enable(&rig->usart_a.vsf_usart) != fsm_rt_cpl) {
        }
        while (vsf_usart_enable(&rig->usart_b.vsf_usart) != fsm_rt_cpl) {
        }
        vsf_sim_usart_set_fifo_depth(&rig->usart_a, 16u, 16u);
        vsf_sim_usart_set_fifo_depth(&rig->usart_b, 16u, 16u);
    } else if (strcmp(op, "ARM_RX") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d", &a0);
        if (strcmp(peer, "A") == 0) {
            vsf_usart_request_rx(&rig->usart_a.vsf_usart, ctx->buf_a_rx, (uint_fast32_t)a0);
        } else {
            vsf_usart_request_rx(&rig->usart_b.vsf_usart, ctx->buf_b_rx, (uint_fast32_t)a0);
        }
    } else if (strcmp(op, "START_TX") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d", &a0);
        if (strcmp(peer, "A") == 0) {
            vsf_usart_request_tx(&rig->usart_a.vsf_usart, ctx->buf_a_tx, (uint_fast32_t)a0);
        } else {
            vsf_usart_request_tx(&rig->usart_b.vsf_usart, ctx->buf_b_tx, (uint_fast32_t)a0);
        }
    } else if (strcmp(op, "SEND_BREAK") == 0) {
        vsf_usart_ctrl(&rig->usart_a.vsf_usart, VSF_USART_CTRL_SEND_BREAK, NULL);
    } else if (strcmp(op, "INJECT_FRAME_ERR") == 0) {
        vsf_sim_usart_inject_error(&rig->usart_a, 1u, 0u);
    } else if (strcmp(op, "INJECT_PARITY_ERR") == 0) {
        vsf_sim_usart_inject_error(&rig->usart_a, 0u, 1u);
    } else if (strcmp(op, "DRAIN_FIFO") == 0) {
        uint8_t tmp[16];
        vsf_usart_rxfifo_read(&rig->usart_b.vsf_usart, tmp, sizeof(tmp));
    } else if (strcmp(op, "POLL") == 0) {
        if (strcmp(peer, "A") == 0) {
            vsf_sim_usart_poll(&rig->usart_a, 200000ull);
        } else {
            vsf_sim_usart_poll(&rig->usart_b, 200000ull);
        }
    }
}
