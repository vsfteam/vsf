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

#include "vsf_test_hal_spec_i2c.h"

#if VSF_HAL_USE_I2C == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_i2c_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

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

static const vsf_spec_step_t __steps_master_request_complete_and_busy_clear[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_error_nack_releases_ownership[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_INJECT_ERR_EVENT(2),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_master_rx_length_boundaries_1_2_3_fifo[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_INIT(100000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    /* Seed peer/mock slave buffer with 33B pattern before Master RX boundary sweep */
    VSF_SPEC_STEP_START_XFER(33, 0), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_BUSY(0),
    /* Classic I2C hardware state-machine branches (1B / 2B / >=3B) + FIFO boundaries (7/8/9, 15/16/17, 31/32/33B) */
    VSF_SPEC_STEP_START_XFER(1, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(1),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(2, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(2),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(3, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(3),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(7, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(7),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(8, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(8),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(9, 1),  VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(9),  VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(15, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(15), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(16, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(16), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(17, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(17), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(31, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(31), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(32, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(32), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_START_XFER(33, 1), VSF_SPEC_STEP_EXPECT_ERR(0), VSF_SPEC_STEP_EXPECT_CPL_EVENT(1), VSF_SPEC_STEP_WAIT_CB(200, 0u), VSF_SPEC_STEP_EXPECT_DATA(33), VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_dirty_config_reinit_isolation[] = {
    /* Configure Fast Mode (400kHz), enable/disable/fini, then re-init at Standard Mode (100kHz) */
    VSF_SPEC_STEP_INIT(400000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
    VSF_SPEC_STEP_INIT(100000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_negative_null_and_invalid_args[] = {
    VSF_SPEC_STEP_CUSTOM(10, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
};

static const vsf_spec_case_t __vsf_hal_spec_i2c_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini) },
    { "master_request_complete_and_busy_clear", __steps_master_request_complete_and_busy_clear, (uint16_t)dimof(__steps_master_request_complete_and_busy_clear) },
    { "error_nack_releases_ownership", __steps_error_nack_releases_ownership, (uint16_t)dimof(__steps_error_nack_releases_ownership) },
    { "master_rx_length_boundaries_1_2_3_fifo", __steps_master_rx_length_boundaries_1_2_3_fifo, (uint16_t)dimof(__steps_master_rx_length_boundaries_1_2_3_fifo) },
    { "dirty_config_reinit_isolation", __steps_dirty_config_reinit_isolation, (uint16_t)dimof(__steps_dirty_config_reinit_isolation) },
    { "negative_null_and_invalid_args", __steps_negative_null_and_invalid_args, (uint16_t)dimof(__steps_negative_null_and_invalid_args) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_i2c_isr(void *target_ptr, vsf_i2c_t *dev_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_i2c_irq_mask_t terminal = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE
                                | VSF_I2C_IRQ_MASK_MASTER_ERR
                                | VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, (irq_mask & terminal) != 0);
}

static void __vsf_hal_spec_i2c_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)
{
    vsf_i2c_t *dev = (vsf_i2c_t *)inst_ptr;
    if (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) {
        uint_fast16_t cnt = vsf_i2c_slave_get_transferred_count(dev);
        if (state->last_read_len > 0u) {
            state->rx_len = (uint32_t)cnt;
            state->actual_rx_cnt = (uint32_t)cnt;
        } else {
            state->actual_tx_cnt = (uint32_t)cnt;
        }
        return;
    }
    uint_fast16_t cnt = vsf_i2c_master_get_transferred_count(dev);
    if (state->last_read_len > 0u) {
        state->rx_len = (uint32_t)cnt;
        state->actual_rx_cnt = (uint32_t)cnt;
    } else {
        state->actual_tx_cnt = (uint32_t)cnt;
    }
}

static vsf_err_t __vsf_hal_spec_i2c_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_i2c_t *dev = (vsf_i2c_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_CAP_CHECK: {
        vsf_i2c_capability_t cap = vsf_i2c_capability(dev);
        if ((step->arg1 != 0u) && (cap.irq_mask == 0u)) {
            *skip_reason = "cap:i2c";
        }
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_INIT: {
        long param_clk = vsf_test_param_get_int("clock_hz", 0L);
        uint32_t clk_hz = (param_clk > 0L) ? (uint32_t)param_clk : ((step->arg1 > 0u) ? step->arg1 : 100000u);
        long param_addr = vsf_test_param_get_int("addr", 0L);
        uint16_t saddr = (param_addr > 0L) ? (uint16_t)param_addr : ((state->custom_buf[0] != 0u) ? (uint16_t)state->custom_buf[0] : 0x50u);
        state->clock_hz = clk_hz;
        state->custom_buf[0] = (uint8_t)saddr;
        vsf_i2c_mode_t spd = (clk_hz >= 400000u) ? VSF_I2C_SPEED_FAST_MODE : VSF_I2C_SPEED_STANDARD_MODE;
        vsf_i2c_mode_t dir = (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? VSF_I2C_MODE_SLAVE : VSF_I2C_MODE_MASTER;
        vsf_i2c_cfg_t cfg = { .mode = dir | spd | VSF_I2C_ADDR_7_BITS, .clock_hz = clk_hz, .slave_addr = saddr, .isr = { __vsf_hal_spec_i2c_isr, state, vsf_arch_prio_0 } };
        return vsf_i2c_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_i2c_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_i2c_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_i2c_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: {
        vsf_i2c_irq_mask_t m = (vsf_i2c_irq_mask_t)step->arg1;
        if (step->arg1 == 0u) {
            vsf_i2c_capability_t cap = vsf_i2c_capability(dev);
            if (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) {
                m = (vsf_i2c_irq_mask_t)(cap.irq_mask & VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE);
            } else {
                m = (vsf_i2c_irq_mask_t)(cap.irq_mask & (VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR));
            }
        }
        vsf_i2c_irq_enable(dev, m);
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_i2c_irq_disable(dev, (vsf_i2c_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER: uint16_t addr = (state->custom_buf[0] != 0u) ? (uint16_t)state->custom_buf[0] : 0x50u;
        state->tx_len = step->arg0;
        if (step->arg1 == 0u) {
            state->last_read_len = 0u;
            return vsf_i2c_master_request(dev, addr, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, (uint_fast16_t)step->arg0, (step->arg0 > 0u) ? state->tx_buf : NULL);
        } else if (step->arg1 == 1u) {
            state->last_read_len = step->arg0;
            if (step->arg0 > 0u) { memset(state->rx_buf, 0, step->arg0); }
            return vsf_i2c_master_request(dev, addr, VSF_I2C_CMD_READ | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, (uint_fast16_t)step->arg0, (step->arg0 > 0u) ? state->rx_buf : NULL);
        } else if (step->arg1 == 2u) {
            state->last_read_len = step->arg0;
            if (step->arg0 > 0u) { memset(state->rx_buf, 0, step->arg0); }
            return vsf_i2c_slave_request(dev, false, (uint_fast16_t)step->arg0, state->rx_buf);
        } else if (step->arg1 == 3u) {
            state->last_read_len = 0u;
            return vsf_i2c_slave_request(dev, true, (uint_fast16_t)step->arg0, state->tx_buf);
        } else if (step->arg1 == 4u) {
            state->last_read_len = 0u;
            return vsf_i2c_master_request(dev, addr, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START, (uint_fast16_t)step->arg0, (step->arg0 > 0u) ? state->tx_buf : NULL);
        } else if (step->arg1 == 5u) {
            state->last_read_len = step->arg0;
            if (step->arg0 > 0u) { memset(state->rx_buf, 0, step->arg0); }
            return vsf_i2c_master_request(dev, addr, VSF_I2C_CMD_READ | VSF_I2C_CMD_RESTART | VSF_I2C_CMD_STOP, (uint_fast16_t)step->arg0, (step->arg0 > 0u) ? state->rx_buf : NULL);
        }
        return VSF_ERR_INVALID_PARAMETER;
    case VSF_SPEC_OP_CANCEL: return VSF_ERR_NONE;
    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_i2c_status(dev).is_busy;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CUSTOM:
        if ((step->arg0 == 1u) && !vsf_spec_is_mock(state->spec_runner) && (vsf_test_param_get_int("peer", 0L) == 0L)) {
            *skip_reason = "no_peer";
        } else if (step->arg0 == 2u) {
            state->armed_ts_us = vsf_test_uptime_us();
            if (state->runner != NULL) {
                const char *txn = vsf_test_param_get("txn", NULL);
                if ((txn != NULL) && (txn[0] != '\0')) {
                    VSF_TEST_STEP("armed", "role=%s hz=%lu addr=0x%02x txn=%s",
                                  (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? "slave" : "master",
                                  (unsigned long)state->clock_hz, (unsigned)state->custom_buf[0], txn);
                } else {
                    VSF_TEST_STEP("armed", "role=%s hz=%lu addr=0x%02x",
                                  (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? "slave" : "master",
                                  (unsigned long)state->clock_hz, (unsigned)state->custom_buf[0]);
                }
            }
        } else if (step->arg0 == 3u) {
            if ((step->arg1 == 0u) || (step->arg1 > VSF_SPEC_BUF_SIZE)) {
                return VSF_ERR_INVALID_PARAMETER;
            }
            memset(state->rx_buf, 0, step->arg1);
            state->last_read_len = step->arg1;
            return vsf_i2c_slave_request(dev, false, (uint_fast16_t)step->arg1, state->rx_buf);
        } else if ((step->arg0 == 4u) || (step->arg0 == 6u)) {
            uint32_t exp_mask = step->arg1;
            if (exp_mask == 1u) {
                exp_mask = (step->arg0 == 6u) ? (uint32_t)VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK
                                              : (uint32_t)VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
            } else if (exp_mask == 2u) {
                exp_mask = (uint32_t)VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE;
            }
            if ((state->cb_mask_accum & exp_mask) != exp_mask) {
                return VSF_ERR_FAIL;
            }
            if ((step->arg0 == 6u) && ((state->cb_mask_accum & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) != 0u)) {
                return VSF_ERR_FAIL;
            }
            state->cb_cnt = 0u;
            state->cb_mask_accum = 0u;
            state->evt_head = 0u;
            state->evt_tail = 0u;
            state->evt_count = 0u;
            state->xfer_active = 0u;
        } else if (step->arg0 == 5u) {
            state->custom_buf[0] = (uint8_t)(step->arg1 & 0x7Fu);
        } else if (step->arg0 == 7u) {
            if (step->arg1 == 0u) {
                state->cb_cnt = 0u;
                state->cb_mask_accum = 0u;
                state->evt_head = 0u;
                state->evt_tail = 0u;
                state->evt_count = 0u;
                state->xfer_active = 0u;
            } else if ((state->cb_mask_accum & step->arg1) != step->arg1) {
                return VSF_ERR_FAIL;
            }
        } else if (step->arg0 == 8u) {
            if ((step->arg1 == 0u) || (step->arg1 > VSF_SPEC_BUF_SIZE)) {
                return VSF_ERR_INVALID_PARAMETER;
            }
            if (memcmp(state->rx_buf, state->rx_expect_buf, step->arg1) != 0) {
                return VSF_ERR_FAIL;
            }
            state->rx_len = step->arg1;
            state->actual_rx_cnt = step->arg1;
        } else if (step->arg0 == 9u) {
            uint16_t addr = (state->custom_buf[0] != 0u) ? (uint16_t)state->custom_buf[0] : 0x50u;
            uint32_t mode = (step->arg1 >> 16) & 0xFFu;
            uint16_t len = (uint16_t)(step->arg1 & 0xFFFFu);
            if (len > VSF_SPEC_BUF_SIZE) {
                return VSF_ERR_INVALID_PARAMETER;
            }
            vsf_i2c_cmd_t cmd = VSF_I2C_CMD_7_BITS;
            uint8_t *buf = NULL;
            if (mode == 0u) {
                cmd |= VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP;
                buf = (len > 0u) ? state->tx_buf : NULL;
                state->last_read_len = 0u;
                state->tx_len = len;
            } else if (mode == 1u) {
                cmd |= VSF_I2C_CMD_READ | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP;
                if (len > 0u) {
                    memset(state->rx_buf, 0, len);
                    buf = state->rx_buf;
                }
                state->last_read_len = len;
                state->tx_len = len;
            } else if (mode == 4u) {
                cmd |= VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START;
                buf = (len > 0u) ? state->tx_buf : NULL;
                state->last_read_len = 0u;
                state->tx_len = len;
            } else if (mode == 5u) {
                cmd |= VSF_I2C_CMD_READ | VSF_I2C_CMD_RESTART | VSF_I2C_CMD_STOP;
                if (len > 0u) {
                    memset(state->rx_buf, 0, len);
                    buf = state->rx_buf;
                }
                state->last_read_len = len;
                state->tx_len = len;
            } else {
                return VSF_ERR_INVALID_PARAMETER;
            }
            vsf_i2c_cmd_t cur_cmd = 0;
            uint_fast16_t offset = 0u;
            uint64_t t0 = vsf_test_uptime_us();
            fsm_rt_t rt = vsf_i2c_master_fifo_transfer(dev, addr, cmd, len, buf, &cur_cmd, &offset);
            while (rt == fsm_rt_on_going) {
                if ((vsf_test_uptime_us() - t0) > 1000000ULL) {
                    return VSF_ERR_NOT_READY;
                }
                rt = vsf_i2c_master_fifo_transfer(dev, addr, cmd, len, buf, &cur_cmd, &offset);
            }
            if (rt != fsm_rt_cpl) {
                return VSF_ERR_FAIL;
            }
            if ((offset != len) || (cur_cmd != cmd)) {
                return VSF_ERR_FAIL;
            }
            if ((mode == 1u) || (mode == 5u)) {
                state->rx_len = (uint32_t)offset;
                state->actual_rx_cnt = (uint32_t)offset;
            } else {
                state->actual_tx_cnt = (uint32_t)offset;
            }
        } else if (step->arg0 == 10u) {
#if (VSF_TEST_CFG_ASSERT_TRAP == ENABLED) && (VSF_TEST_CFG_LONGJMP == ENABLED)
            vsf_i2c_cfg_t cfg = {
                .mode = VSF_I2C_MODE_MASTER | VSF_I2C_SPEED_STANDARD_MODE | VSF_I2C_ADDR_7_BITS,
                .clock_hz = 100000u,
                .slave_addr = 0x50u,
                .isr = { __vsf_hal_spec_i2c_isr, state, vsf_arch_prio_0 },
            };
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_i2c_init(NULL, &cfg));
            VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(state->runner, vsf_i2c_init(dev, NULL));
            return VSF_ERR_NONE;
#else
            *skip_reason = "assert_trap_required";
            return VSF_ERR_NONE;
#endif
        }
        return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_i2c_ops = {
    .periph_name   = "i2c",
    .exec_step     = __vsf_hal_spec_i2c_exec,
    .sync_xfer_cnt = __vsf_hal_spec_i2c_sync_cnt,
};

const vsf_test_suite_t vsf_test_hal_spec_i2c = {
    .name       = "hal_spec_i2c",
    .tags       = "module,hal,spec,i2c",
    .cap_req    = "hal.i2c",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_i2c_cases),
    .run_fn     = __vsf_test_hal_spec_i2c_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_i2c);

static void __vsf_test_hal_spec_i2c_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.i2c", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_i2c_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_i2c_ops, dev, &__vsf_hal_spec_i2c_cases[case_idx]);
}

#if !defined(VSF_TEST_HAL_SPEC_I2C_LINK_ENABLE) || VSF_TEST_HAL_SPEC_I2C_LINK_ENABLE
static const vsf_spec_step_t __steps_i2c_link_100k_master_write[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_CUSTOM(5, 0x42u),
    VSF_SPEC_STEP_INIT(100000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_TX_CNT(8),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_i2c_link_400k_master_write[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_CUSTOM(5, 0x42u),
    VSF_SPEC_STEP_INIT(400000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_TX_CNT(8),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_i2c_link_repeated_start[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_CUSTOM(5, 0x42u),
    VSF_SPEC_STEP_INIT(100000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    VSF_SPEC_STEP_START_XFER(4, 4),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_TX_CNT(4),
    VSF_SPEC_STEP_START_XFER(4, 5),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_DATA(4),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_i2c_link_nack_and_recovery[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_CUSTOM(5, 0x43u),
    VSF_SPEC_STEP_INIT(100000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    VSF_SPEC_STEP_START_XFER(0, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_INJECT_ERR_EVENT(2),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_CUSTOM(6, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(5, 0x42u),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_TX_CNT(8),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_i2c_link_cases[] = {
    { "i2c_link_100k_master_write", __steps_i2c_link_100k_master_write, (uint16_t)dimof(__steps_i2c_link_100k_master_write) },
    { "i2c_link_400k_master_write", __steps_i2c_link_400k_master_write, (uint16_t)dimof(__steps_i2c_link_400k_master_write) },
    { "i2c_link_repeated_start", __steps_i2c_link_repeated_start, (uint16_t)dimof(__steps_i2c_link_repeated_start) },
    { "i2c_link_nack_and_recovery", __steps_i2c_link_nack_and_recovery, (uint16_t)dimof(__steps_i2c_link_nack_and_recovery) },
};

static void __vsf_test_hal_spec_i2c_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

const vsf_test_suite_t vsf_test_hal_spec_i2c_link = {
    .name       = "hal_spec_i2c_link",
    .tags       = "module,hal,spec,i2c,link",
    .cap_req    = "hal.i2c.link",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_i2c_link_cases),
    .run_fn     = __vsf_test_hal_spec_i2c_link_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_i2c_link);

static void __vsf_test_hal_spec_i2c_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.i2c.link", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_i2c_link_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_i2c_ops, dev, &__vsf_hal_spec_i2c_link_cases[case_idx]);
}
#endif

#endif /* VSF_HAL_USE_I2C == ENABLED */
