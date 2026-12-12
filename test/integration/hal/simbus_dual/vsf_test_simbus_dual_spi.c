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

static void __simbus_dual_spi_isr(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(spi_ptr);
    __simbus_dual_irq_log_record((vsf_simbus_dual_irq_log_t *)target_ptr, (uint32_t)irq_mask);
}

void __simbus_dual_spi_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);

    vsf_simbus_dual_rig_t *rig = __simbus_dual_rig_alloc();
    vsf_spi_t *master = &rig->spi_a.vsf_spi;
    vsf_spi_t *slave = &rig->spi_b.vsf_spi;

    vsf_spi_cfg_t mcfg = {
        .mode = VSF_SPI_MASTER | VSF_SPI_MODE_0 | VSF_SPI_MSB_FIRST | VSF_SPI_DATASIZE_8 | VSF_SPI_CS_SOFTWARE_MODE,
        .clock_hz = 4000000u,
        .isr = { .handler_fn = __simbus_dual_spi_isr, .target_ptr = &rig->irq_a },
    };
    vsf_spi_cfg_t scfg = {
        .mode = VSF_SPI_SLAVE | VSF_SPI_MODE_0 | VSF_SPI_MSB_FIRST | VSF_SPI_DATASIZE_8 | VSF_SPI_CS_SOFTWARE_MODE,
        .clock_hz = 4000000u,
        .isr = { .handler_fn = __simbus_dual_spi_isr, .target_ptr = &rig->irq_b },
    };
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_init(master, &mcfg));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_init(slave, &scfg));
    while (vsf_spi_enable(master) != fsm_rt_cpl) {
    }
    while (vsf_spi_enable(slave) != fsm_rt_cpl) {
    }
    vsf_spi_irq_enable(master, VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL);
    vsf_spi_irq_enable(slave, VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL);

    /* 1. Normal full-duplex 8 B transfer */
    uint8_t m_tx[8] = { 0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u };
    uint8_t m_rx[8] = { 0 };
    uint8_t s_tx[8] = { 0xA0u, 0xA1u, 0xA2u, 0xA3u, 0xA4u, 0xA5u, 0xA6u, 0xA7u };
    uint8_t s_rx[8] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_request_transfer(slave, s_tx, s_rx, 8u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cs_active(master, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_request_transfer(master, m_tx, m_rx, 8u));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_spi_poll(&rig->spi_a, 2000ull);
        vsf_sim_spi_poll(&rig->spi_b, 2000ull);
    }
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cs_inactive(master, 0u));
    VSF_TEST_ASSERT(!vsf_spi_status(master).is_busy);
    VSF_TEST_ASSERT(!vsf_spi_status(slave).is_busy);
    VSF_TEST_ASSERT(memcmp(m_tx, s_rx, 8u) == 0);
    VSF_TEST_ASSERT(memcmp(s_tx, m_rx, 8u) == 0);

    uint_fast32_t m_sent = 0u, m_recv = 0u, s_sent = 0u, s_recv = 0u;
    vsf_spi_get_transferred_count(master, &m_sent, &m_recv);
    vsf_spi_get_transferred_count(slave, &s_sent, &s_recv);
    VSF_TEST_ASSERT((m_sent == 8u) && (m_recv == 8u));
    VSF_TEST_ASSERT((s_sent == 8u) && (s_recv == 8u));
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & VSF_SPI_IRQ_MASK_CPL) != 0u);
    VSF_TEST_ASSERT((rig->irq_b.accum_mask & VSF_SPI_IRQ_MASK_CPL) != 0u);

    /* 2. Slave not-ready underrun + orphan MOSI flush on cs_inactive */
    memset(m_rx, 0, sizeof(m_rx));
    uint_fast32_t out_off = 0u, in_off = 0u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cs_active(master, 0u));
    vsf_spi_fifo_transfer(master, m_tx, &out_off, m_rx, &in_off, 4u);
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cs_inactive(master, 0u));
    vsf_sim_spi_poll(&rig->spi_b, 2000ull);
    for (uint32_t i = 0u; i < 4u; i++) {
        VSF_TEST_ASSERT(m_rx[i] == 0xFFu);
    }
    vsf_sim_spi_stats_t s_stats = { 0 };
    vsf_sim_spi_stats_get(&rig->spi_b, &s_stats);
    VSF_TEST_ASSERT(s_stats.tx_underrun_count == 4u);
    VSF_TEST_ASSERT(rig->shm.spi[0].mosi.count == 0u);
    VSF_TEST_ASSERT(rig->shm.spi[0].miso.count == 0u);

    /* 3. Early CS deassert short-frame (3 of 8 bytes) on both sides */
    memset(&rig->irq_a, 0, sizeof(rig->irq_a));
    memset(&rig->irq_b, 0, sizeof(rig->irq_b));
    memset(m_rx, 0, sizeof(m_rx));
    memset(s_rx, 0, sizeof(s_rx));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_request_transfer(slave, s_tx, s_rx, 8u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cs_active(master, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_request_transfer(master, m_tx, m_rx, 8u));
    vsf_sim_spi_poll(&rig->spi_a, 2000ull);
    vsf_sim_spi_poll(&rig->spi_a, 2000ull);
    VSF_TEST_ASSERT(vsf_spi_status(master).is_busy);
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cs_inactive(master, 0u));
    VSF_TEST_ASSERT(!vsf_spi_status(master).is_busy);
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & (VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL)) ==
                    (VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL));
    vsf_spi_get_transferred_count(master, &m_sent, &m_recv);
    VSF_TEST_ASSERT((m_sent > 0u) && (m_sent < 8u) && (m_recv == m_sent));
    VSF_TEST_ASSERT(memcmp(s_tx, m_rx, m_sent) == 0);

    vsf_sim_spi_poll(&rig->spi_b, 2000ull);
    VSF_TEST_ASSERT(!vsf_spi_status(slave).is_busy);
    VSF_TEST_ASSERT((rig->irq_b.accum_mask & (VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL)) ==
                    (VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL));
    vsf_spi_get_transferred_count(slave, &s_sent, &s_recv);
    VSF_TEST_ASSERT((s_sent == m_sent) && (s_recv == m_sent));
    VSF_TEST_ASSERT(memcmp(m_tx, s_rx, s_recv) == 0);
    VSF_TEST_ASSERT(rig->shm.spi[0].mosi.count == 0u);
    VSF_TEST_ASSERT(rig->shm.spi[0].miso.count == 0u);

    /* 4. Clean full-duplex recovery frame immediately after short frame */
    uint8_t m_tx2[8] = { 0x50u, 0x51u, 0x52u, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u };
    uint8_t s_tx2[8] = { 0xC0u, 0xC1u, 0xC2u, 0xC3u, 0xC4u, 0xC5u, 0xC6u, 0xC7u };
    memset(m_rx, 0, sizeof(m_rx));
    memset(s_rx, 0, sizeof(s_rx));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_request_transfer(slave, s_tx2, s_rx, 8u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cs_active(master, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_request_transfer(master, m_tx2, m_rx, 8u));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_spi_poll(&rig->spi_a, 2000ull);
        vsf_sim_spi_poll(&rig->spi_b, 2000ull);
    }
    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cs_inactive(master, 0u));
    VSF_TEST_ASSERT(memcmp(m_tx2, s_rx, 8u) == 0);
    VSF_TEST_ASSERT(memcmp(s_tx2, m_rx, 8u) == 0);

    while (vsf_spi_disable(slave) != fsm_rt_cpl) {
    }
    while (vsf_spi_disable(master) != fsm_rt_cpl) {
    }
    vsf_spi_fini(slave);
    vsf_spi_fini(master);
    __simbus_dual_rig_free(rig);
}

void __simbus_dual_spi_itf_init(vsf_simbus_dual_rig_t *rig)
{
    vsf_spi_cfg_t mc = { .mode = VSF_SPI_MASTER | VSF_SPI_MODE_0 | VSF_SPI_DATASIZE_8 | VSF_SPI_CS_SOFTWARE_MODE,
                         .clock_hz = 4000000u };
    vsf_spi_cfg_t sc = { .mode = VSF_SPI_SLAVE | VSF_SPI_MODE_0 | VSF_SPI_DATASIZE_8 | VSF_SPI_CS_SOFTWARE_MODE,
                         .clock_hz = 4000000u };
    vsf_spi_init(&rig->spi_a.vsf_spi, &mc);
    vsf_spi_init(&rig->spi_b.vsf_spi, &sc);
}

void __simbus_dual_spi_itf_step(vsf_simbus_dual_itf_ctx_t *ctx, const char *op, const char *line)
{
    vsf_simbus_dual_rig_t *rig = ctx->rig;
    int a0 = 0;
    char s0[32] = { 0 };

    if (strcmp(op, "ENABLE") == 0) {
        while (vsf_spi_enable(&rig->spi_a.vsf_spi) != fsm_rt_cpl) {
        }
        while (vsf_spi_enable(&rig->spi_b.vsf_spi) != fsm_rt_cpl) {
        }
        vsf_sim_spi_set_throttle(&rig->spi_a, true);
    } else if (strcmp(op, "SLAVE_ARM") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d", &a0);
        vsf_spi_request_transfer(&rig->spi_b.vsf_spi, ctx->buf_b_tx, ctx->buf_b_rx, (uint_fast32_t)a0);
    } else if (strcmp(op, "CS_ACTIVE") == 0) {
        vsf_spi_cs_active(&rig->spi_a.vsf_spi, 0u);
    } else if (strcmp(op, "START_XFER") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d", &a0);
        vsf_spi_request_transfer(&rig->spi_a.vsf_spi, ctx->buf_a_tx, ctx->buf_a_rx, (uint_fast32_t)a0);
    } else if (strcmp(op, "POLL_MASTER") == 0) {
        vsf_sim_spi_poll(&rig->spi_a, 2000ull);
    } else if (strcmp(op, "POLL_SLAVE") == 0) {
        vsf_sim_spi_poll(&rig->spi_b, 2000ull);
    } else if (strcmp(op, "CS_INACTIVE") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d %31s", &a0, s0);
        vsf_spi_cs_inactive(&rig->spi_a.vsf_spi, 0u);
    } else if (strcmp(op, "SLAVE_END") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d %31s", &a0, s0);
        vsf_sim_spi_poll(&rig->spi_b, 2000ull);
    }
}
