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

static void __simbus_dual_i2c_isr(void *target_ptr, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(i2c_ptr);
    __simbus_dual_irq_log_record((vsf_simbus_dual_irq_log_t *)target_ptr, (uint32_t)irq_mask);
}

void __simbus_dual_i2c_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);

    vsf_simbus_dual_rig_t *rig = __simbus_dual_rig_alloc();
    vsf_i2c_t *master = &rig->i2c_a.vsf_i2c;
    vsf_i2c_t *slave = &rig->i2c_b.vsf_i2c;

    vsf_i2c_cfg_t mcfg = {
        .mode = VSF_I2C_MODE_MASTER | VSF_I2C_ADDR_7_BITS | VSF_I2C_SPEED_FAST_MODE,
        .clock_hz = 400000u,
        .isr = { .handler_fn = __simbus_dual_i2c_isr, .target_ptr = &rig->irq_a },
    };
    vsf_i2c_cfg_t scfg = {
        .mode = VSF_I2C_MODE_SLAVE | VSF_I2C_ADDR_7_BITS | VSF_I2C_SPEED_FAST_MODE,
        .clock_hz = 400000u,
        .slave_addr = 0x42u,
        .isr = { .handler_fn = __simbus_dual_i2c_isr, .target_ptr = &rig->irq_b },
    };
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_init(master, &mcfg));
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_init(slave, &scfg));
    while (vsf_i2c_enable(master) != fsm_rt_cpl) {
    }
    while (vsf_i2c_enable(slave) != fsm_rt_cpl) {
    }
    vsf_i2c_irq_enable(master, VSF_I2C_IRQ_ALL_BITS_MASK);
    vsf_i2c_irq_enable(slave, VSF_I2C_IRQ_ALL_BITS_MASK);

    /* 1. Normal Master Write & Master Read */
    uint8_t wr_tx[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
    uint8_t wr_rx[4] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_slave_request(slave, false, sizeof(wr_rx), wr_rx));
    VSF_TEST_ASSERT_ERR_NONE(
        vsf_i2c_master_request(master, 0x42u, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, 4u, wr_tx));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_i2c_poll(&rig->i2c_b, 50000ull);
        vsf_sim_i2c_poll(&rig->i2c_a, 50000ull);
        if (!vsf_i2c_status(master).is_busy) {
            break;
        }
    }
    VSF_TEST_ASSERT(!vsf_i2c_status(master).is_busy);
    VSF_TEST_ASSERT(memcmp(wr_tx, wr_rx, 4u) == 0);

    /* 2. Repeated-START via standard 2-step vsf_i2c_master_request (no STOP after seg1, RESTART+STOP on seg2) */
    memset(&rig->irq_a, 0, sizeof(rig->irq_a));
    memset(&rig->irq_b, 0, sizeof(rig->irq_b));
    uint8_t comb_tx[4] = { 0xCAu, 0xFEu, 0xBAu, 0xBEu };
    uint8_t comb_rx[4] = { 0 };
    uint8_t s_comb_rx[4] = { 0 };
    uint8_t s_comb_tx[4] = { 0x5Au, 0x5Bu, 0x5Cu, 0x5Du };
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_slave_request(slave, false, sizeof(s_comb_rx), s_comb_rx));
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_master_request(master, 0x42u, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START, 4u, comb_tx));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_i2c_poll(&rig->i2c_b, 50000ull);
        vsf_sim_i2c_poll(&rig->i2c_a, 50000ull);
        if (!vsf_i2c_status(master).is_busy) {
            break;
        }
    }
    VSF_TEST_ASSERT(!vsf_i2c_status(master).is_busy);
    VSF_TEST_ASSERT(vsf_i2c_master_get_transferred_count(master) == 4u);
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) != 0u);
    VSF_TEST_ASSERT((rig->irq_b.accum_mask & VSF_I2C_IRQ_MASK_SLAVE_STOP_DETECT) == 0u);
    VSF_TEST_ASSERT(memcmp(comb_tx, s_comb_rx, 4u) == 0);

    rig->irq_a.accum_mask = 0u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_slave_request(slave, true, sizeof(s_comb_tx), s_comb_tx));
    VSF_TEST_ASSERT_ERR_NONE(
        vsf_i2c_master_request(master, 0x42u, VSF_I2C_CMD_READ | VSF_I2C_CMD_RESTART | VSF_I2C_CMD_STOP, 4u, comb_rx));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_i2c_poll(&rig->i2c_b, 50000ull);
        vsf_sim_i2c_poll(&rig->i2c_a, 50000ull);
        if (!vsf_i2c_status(master).is_busy) {
            break;
        }
    }
    VSF_TEST_ASSERT(!vsf_i2c_status(master).is_busy);
    VSF_TEST_ASSERT(vsf_i2c_master_get_transferred_count(master) == 4u);
    VSF_TEST_ASSERT(memcmp(s_comb_tx, comb_rx, 4u) == 0);
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) != 0u);
    VSF_TEST_ASSERT((rig->irq_b.accum_mask & VSF_I2C_IRQ_MASK_SLAVE_START_OR_RESTART_DETECT) != 0u);
    VSF_TEST_ASSERT((rig->irq_b.accum_mask & VSF_I2C_IRQ_MASK_SLAVE_STOP_DETECT) != 0u);

    /* 3. Clock Stretching (within timeout -> completes; exceeding timeout -> timeout recovery) */
    memset(wr_rx, 0, sizeof(wr_rx));
    vsf_sim_i2c_set_clock_stretch(&rig->i2c_b, 200000ull);
    vsf_sim_i2c_set_timeout_ns(&rig->i2c_a, 5000000ull);
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_slave_request(slave, false, sizeof(wr_rx), wr_rx));
    VSF_TEST_ASSERT_ERR_NONE(
        vsf_i2c_master_request(master, 0x42u, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, 4u, wr_tx));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_i2c_poll(&rig->i2c_b, 100000ull);
        vsf_sim_i2c_poll(&rig->i2c_a, 100000ull);
        if (!vsf_i2c_status(master).is_busy) {
            break;
        }
    }
    VSF_TEST_ASSERT(!vsf_i2c_status(master).is_busy);
    VSF_TEST_ASSERT(memcmp(wr_tx, wr_rx, 4u) == 0);
    vsf_sim_i2c_stats_t s_stats = { 0 };
    vsf_sim_i2c_stats_get(&rig->i2c_b, &s_stats);
    VSF_TEST_ASSERT(s_stats.clock_stretch_count > 0u);

    /* 4. ADDR_NACK (0x43) + DATA_NACK (after 2 B) + clean bus recovery */
    memset(&rig->irq_a, 0, sizeof(rig->irq_a));
    VSF_TEST_ASSERT_ERR_NONE(
        vsf_i2c_master_request(master, 0x43u, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, 4u, wr_tx));
    vsf_sim_i2c_poll(&rig->i2c_a, 200000ull);
    VSF_TEST_ASSERT(!vsf_i2c_status(master).is_busy);
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK) != 0u);
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) == 0u);

    memset(&rig->irq_a, 0, sizeof(rig->irq_a));
    memset(wr_rx, 0, sizeof(wr_rx));
    vsf_sim_i2c_set_clock_stretch(&rig->i2c_b, 0ull);
    vsf_sim_i2c_inject_nack(&rig->i2c_b, false, 2u);
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_slave_request(slave, false, sizeof(wr_rx), wr_rx));
    VSF_TEST_ASSERT_ERR_NONE(
        vsf_i2c_master_request(master, 0x42u, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, 4u, wr_tx));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_i2c_poll(&rig->i2c_b, 50000ull);
        vsf_sim_i2c_poll(&rig->i2c_a, 50000ull);
        if (!vsf_i2c_status(master).is_busy) {
            break;
        }
    }
    VSF_TEST_ASSERT(!vsf_i2c_status(master).is_busy);
    VSF_TEST_ASSERT((rig->irq_a.accum_mask & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT) != 0u);
    VSF_TEST_ASSERT(vsf_i2c_master_get_transferred_count(master) == 2u);

    /* Recovery after NACK */
    vsf_sim_i2c_inject_nack(&rig->i2c_b, false, 0xFFFFu);
    memset(&rig->irq_a, 0, sizeof(rig->irq_a));
    memset(wr_rx, 0, sizeof(wr_rx));
    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_slave_request(slave, false, sizeof(wr_rx), wr_rx));
    VSF_TEST_ASSERT_ERR_NONE(
        vsf_i2c_master_request(master, 0x42u, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, 4u, wr_tx));
    for (uint32_t i = 0u; i < 20u; i++) {
        vsf_sim_i2c_poll(&rig->i2c_b, 50000ull);
        vsf_sim_i2c_poll(&rig->i2c_a, 50000ull);
        if (!vsf_i2c_status(master).is_busy) {
            break;
        }
    }
    VSF_TEST_ASSERT(!vsf_i2c_status(master).is_busy);
    VSF_TEST_ASSERT(vsf_i2c_master_get_transferred_count(master) == 4u);
    VSF_TEST_ASSERT(memcmp(wr_tx, wr_rx, 4u) == 0);

    while (vsf_i2c_disable(slave) != fsm_rt_cpl) {
    }
    while (vsf_i2c_disable(master) != fsm_rt_cpl) {
    }
    vsf_i2c_fini(slave);
    vsf_i2c_fini(master);
    __simbus_dual_rig_free(rig);
}

void __simbus_dual_i2c_itf_init(vsf_simbus_dual_rig_t *rig)
{
    vsf_i2c_cfg_t mc = { .mode = VSF_I2C_MODE_MASTER | VSF_I2C_ADDR_7_BITS, .clock_hz = 400000u };
    vsf_i2c_cfg_t sc = { .mode = VSF_I2C_MODE_SLAVE | VSF_I2C_ADDR_7_BITS, .clock_hz = 400000u, .slave_addr = 0x42u };
    vsf_i2c_init(&rig->i2c_a.vsf_i2c, &mc);
    vsf_i2c_init(&rig->i2c_b.vsf_i2c, &sc);
}

void __simbus_dual_i2c_itf_step(vsf_simbus_dual_itf_ctx_t *ctx, const char *op, const char *line)
{
    vsf_simbus_dual_rig_t *rig = ctx->rig;
    int a0 = 0, a1 = 0, a2 = 0;

    if (strcmp(op, "ENABLE") == 0) {
        while (vsf_i2c_enable(&rig->i2c_a.vsf_i2c) != fsm_rt_cpl) {
        }
        while (vsf_i2c_enable(&rig->i2c_b.vsf_i2c) != fsm_rt_cpl) {
        }
        vsf_sim_i2c_set_throttle(&rig->i2c_a, false);
        vsf_sim_i2c_set_timeout_ns(&rig->i2c_a, 500000ull);
    } else if (strcmp(op, "SLAVE_ARM_RX") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d", &a0);
        vsf_i2c_slave_request(&rig->i2c_b.vsf_i2c, false, (uint_fast16_t)a0, ctx->buf_b_rx);
    } else if (strcmp(op, "SLAVE_ARM_TX") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d", &a0);
        vsf_i2c_slave_request(&rig->i2c_b.vsf_i2c, true, (uint_fast16_t)a0, ctx->buf_b_tx);
    } else if (strcmp(op, "INJECT_ADDR_NACK") == 0) {
        vsf_sim_i2c_inject_nack(&rig->i2c_b, true, 0xFFFFu);
    } else if (strcmp(op, "INJECT_DATA_NACK") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d", &a0);
        vsf_sim_i2c_inject_nack(&rig->i2c_b, false, (uint16_t)a0);
    } else if (strcmp(op, "SET_STRETCH") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d", &a0);
        vsf_sim_i2c_set_clock_stretch(&rig->i2c_b, (uint64_t)a0);
    } else if (strcmp(op, "CLEAR_FAULTS") == 0) {
        vsf_sim_i2c_inject_nack(&rig->i2c_b, false, 0xFFFFu);
        vsf_sim_i2c_set_clock_stretch(&rig->i2c_b, 0ull);
    } else if (strcmp(op, "MASTER_WRITE") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d %d", &a0, &a1);
        ctx->comb_rx_len = 0u;
        vsf_i2c_master_request(&rig->i2c_a.vsf_i2c, (uint16_t)a0,
                               VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, (uint_fast16_t)a1,
                               ctx->buf_a_tx);
    } else if (strcmp(op, "MASTER_COMBINED") == 0) {
        sscanf(line, "TXN %*u %*s %*s %d %d %d", &a0, &a1, &a2);
        ctx->comb_addr = (uint16_t)a0;
        ctx->comb_tx_len = (uint16_t)a1;
        ctx->comb_rx_len = (uint16_t)a2;
        vsf_i2c_master_request(&rig->i2c_a.vsf_i2c, ctx->comb_addr, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START,
                               (uint_fast16_t)a1, ctx->buf_a_tx);
    } else if (strcmp(op, "POLL_SLAVE") == 0) {
        vsf_sim_i2c_poll(&rig->i2c_b, 200000ull);
    } else if (strcmp(op, "POLL_MASTER") == 0) {
        vsf_sim_i2c_poll(&rig->i2c_a, 600000ull);
        if ((ctx->comb_rx_len > 0u) && !vsf_i2c_status(&rig->i2c_a.vsf_i2c).is_busy) {
            uint16_t rx_len = ctx->comb_rx_len;
            ctx->comb_rx_len = 0u;
            if (vsf_i2c_master_get_transferred_count(&rig->i2c_a.vsf_i2c) == ctx->comb_tx_len) {
                vsf_i2c_master_request(&rig->i2c_a.vsf_i2c, ctx->comb_addr,
                                       VSF_I2C_CMD_READ | VSF_I2C_CMD_RESTART | VSF_I2C_CMD_STOP, (uint_fast16_t)rx_len,
                                       ctx->buf_a_rx);
            }
        }
    }
}
