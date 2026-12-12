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

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#define __VSF_SIM_I2C_CLASS_IMPLEMENT
#include "./vsf_sim_i2c.h"

#if VSF_HAL_USE_I2C == ENABLED

#include <string.h>

/*============================ MACROS ========================================*/

#define __VSF_SIM_I2C_DEFAULT_TIMEOUT_NS 25000000ull
#if VSF_I2C_CFG_MULTI_CLASS == ENABLED
#undef __VSF_HAL_TEMPLATE_API
#define __VSF_HAL_TEMPLATE_API VSF_HAL_TEMPLATE_API_OP
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static bool __vsf_sim_i2c_is_master(const vsf_sim_i2c_t *i2c_ptr);
static uint32_t __vsf_sim_i2c_effective_hz(const vsf_i2c_cfg_t *cfg);
static uint64_t __vsf_sim_i2c_xfer_ns(const vsf_i2c_cfg_t *cfg, uint16_t byte_count);
static void __vsf_sim_i2c_step_master(vsf_sim_i2c_t *i2c_ptr, bool *signal_peer_out);
static void __vsf_sim_i2c_step_slave(vsf_sim_i2c_t *i2c_ptr, bool *signal_peer_out);
static void __vsf_sim_i2c_deliver_irq(vsf_sim_i2c_t *i2c_ptr);
static vsf_err_t __vsf_sim_i2c_init(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_cfg_t *cfg_ptr);
static void __vsf_sim_i2c_fini(vsf_sim_i2c_t *i2c_ptr);
static vsf_err_t __vsf_sim_i2c_get_configuration(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_cfg_t *cfg_ptr);
static fsm_rt_t __vsf_sim_i2c_enable(vsf_sim_i2c_t *i2c_ptr);
static fsm_rt_t __vsf_sim_i2c_disable(vsf_sim_i2c_t *i2c_ptr);
static void __vsf_sim_i2c_irq_enable(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask);
static void __vsf_sim_i2c_irq_disable(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask);
static vsf_i2c_status_t __vsf_sim_i2c_status(vsf_sim_i2c_t *i2c_ptr);
static vsf_i2c_capability_t __vsf_sim_i2c_capability(vsf_sim_i2c_t *i2c_ptr);
static fsm_rt_t __vsf_sim_i2c_master_fifo_transfer(vsf_sim_i2c_t *i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd,
                                                   uint_fast16_t count, uint8_t *buffer_ptr, vsf_i2c_cmd_t *cur_cmd_ptr,
                                                   uint_fast16_t *offset_ptr);
static vsf_err_t __vsf_sim_i2c_master_request(vsf_sim_i2c_t *i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd,
                                              uint_fast16_t count, uint8_t *buffer_ptr);
static uint_fast16_t __vsf_sim_i2c_master_get_transferred_count(vsf_sim_i2c_t *i2c_ptr);
static uint_fast16_t __vsf_sim_i2c_slave_fifo_transfer(vsf_sim_i2c_t *i2c_ptr, bool transmit_or_receive,
                                                       uint_fast16_t count, uint8_t *buffer_ptr);
static vsf_err_t __vsf_sim_i2c_slave_request(vsf_sim_i2c_t *i2c_ptr, bool transmit_or_receive, uint_fast16_t count,
                                             uint8_t *buffer_ptr);
static uint_fast16_t __vsf_sim_i2c_slave_get_transferred_count(vsf_sim_i2c_t *i2c_ptr);
/* NULL-OK(param) param 按具体控制命令语义可为 NULL。 */
static vsf_err_t __vsf_sim_i2c_ctrl(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_ctrl_t ctrl, void *param);
static vsf_i2c_irq_mask_t __vsf_sim_i2c_irq_clear(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask);

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_I2C_CFG_MULTI_CLASS == ENABLED
static const vsf_i2c_op_t __vsf_sim_i2c_op = { VSF_I2C_APIS(__vsf_sim_i2c) };
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static bool __vsf_sim_i2c_is_master(const vsf_sim_i2c_t *i2c_ptr)
{
    return (i2c_ptr->cfg.mode & VSF_I2C_MODE_MASK) == VSF_I2C_MODE_MASTER;
}

static uint32_t __vsf_sim_i2c_effective_hz(const vsf_i2c_cfg_t *cfg)
{
    if (cfg->clock_hz != 0u) {
        return cfg->clock_hz;
    }
    switch (cfg->mode & VSF_I2C_SPEED_MASK) {
    case VSF_I2C_SPEED_FAST_MODE:
        return 400000u;
    case VSF_I2C_SPEED_FAST_MODE_PLUS:
        return 1000000u;
    case VSF_I2C_SPEED_HIGH_SPEED_MODE:
        return 3400000u;
    default:
        return 100000u;
    }
}

static uint64_t __vsf_sim_i2c_xfer_ns(const vsf_i2c_cfg_t *cfg, uint16_t byte_count)
{
    uint32_t hz = __vsf_sim_i2c_effective_hz(cfg);
    uint64_t bits = 9ull * (uint64_t)(byte_count + 1u);
    uint64_t ns = (bits * 1000000000ull) / hz;
    return (ns != 0ull) ? ns : 1ull;
}

static void __vsf_sim_i2c_step_master(vsf_sim_i2c_t *i2c_ptr, bool *signal_peer_out)
{
    vsf_sim_bus_i2c_wire_t *wire = &i2c_ptr->bus->shm->i2c[i2c_ptr->channel];
    if (!i2c_ptr->master_xfer.active) {
        return;
    }

    if (!i2c_ptr->master_xfer.dispatched) {
        if ((wire->slave_present == 0u) || (wire->slave_addr != i2c_ptr->master_xfer.address) ||
            (wire->force_addr_nack != 0u)) {
            if (i2c_ptr->throttle_enabled &&
                (i2c_ptr->local_time_ns < i2c_ptr->master_xfer.start_ns + __vsf_sim_i2c_xfer_ns(&i2c_ptr->cfg, 0u))) {
                return;
            }
            i2c_ptr->master_xfer.transferred = 0u;
            i2c_ptr->master_xfer.active = false;
            i2c_ptr->stats.addr_nack_count++;
            i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
            return;
        }

        wire->address = i2c_ptr->master_xfer.address;
        wire->is_read = ((i2c_ptr->master_xfer.cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ) ? 1u : 0u;
        wire->has_start = ((i2c_ptr->master_xfer.cmd & VSF_I2C_CMD_START) != 0) ? 1u : 0u;
        wire->has_restart = ((i2c_ptr->master_xfer.cmd & VSF_I2C_CMD_RESTART) != 0) ? 1u : 0u;
        wire->has_stop = ((i2c_ptr->master_xfer.cmd & VSF_I2C_CMD_STOP) != 0) ? 1u : 0u;
        wire->count = i2c_ptr->master_xfer.count;
        wire->acked_count = 0u;
        wire->addr_acked = 1u;
        wire->clock_hz = __vsf_sim_i2c_effective_hz(&i2c_ptr->cfg);
        if ((wire->is_read == 0u) && (wire->count > 0u)) {
            memcpy(wire->tx_buf, i2c_ptr->master_xfer.buffer, wire->count);
        }
        wire->state = VSF_SIM_BUS_I2C_WIRE_REQ_PENDING;
        i2c_ptr->master_xfer.dispatched = true;
        *signal_peer_out = true;
        return;
    }

    if (wire->state == VSF_SIM_BUS_I2C_WIRE_DONE) {
        if (i2c_ptr->throttle_enabled && (i2c_ptr->local_time_ns < i2c_ptr->master_xfer.complete_ns)) {
            return;
        }
        if (wire->addr_acked == 0u) {
            i2c_ptr->master_xfer.transferred = 0u;
            i2c_ptr->master_xfer.active = false;
            wire->state = VSF_SIM_BUS_I2C_WIRE_IDLE;
            i2c_ptr->stats.addr_nack_count++;
            i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
            return;
        }
        uint16_t acked = wire->acked_count;
        if ((wire->is_read != 0u) && (acked > 0u)) {
            memcpy(i2c_ptr->master_xfer.buffer, wire->rx_buf, acked);
            i2c_ptr->stats.rx_bytes += acked;
            i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_RX;
        } else if (wire->is_read == 0u) {
            i2c_ptr->stats.tx_bytes += acked;
        }
        wire->state = VSF_SIM_BUS_I2C_WIRE_IDLE;
        if (wire->is_read != 0u) {
            i2c_ptr->stats.rx_transactions++;
        } else {
            i2c_ptr->stats.tx_transactions++;
        }

        if (acked < i2c_ptr->master_xfer.count) {
            i2c_ptr->master_xfer.transferred = acked;
            i2c_ptr->master_xfer.active = false;
            i2c_ptr->stats.data_nack_count++;
            i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
        } else {
            i2c_ptr->master_xfer.transferred = acked;
            i2c_ptr->master_xfer.active = false;
            i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
            if (wire->has_stop != 0u) {
                i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT;
            }
        }
        return;
    }

    if ((i2c_ptr->timeout_ns != 0ull) &&
        ((i2c_ptr->local_time_ns - i2c_ptr->master_xfer.start_ns) >= i2c_ptr->timeout_ns)) {
        wire->state = VSF_SIM_BUS_I2C_WIRE_IDLE;
        wire->stretch_active = 0u;
        wire->timeout_count++;
        i2c_ptr->master_xfer.transferred = wire->acked_count;
        i2c_ptr->master_xfer.active = false;
        i2c_ptr->stats.timeout_count++;
        i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
    }
}

static void __vsf_sim_i2c_step_slave(vsf_sim_i2c_t *i2c_ptr, bool *signal_peer_out)
{
    vsf_sim_bus_i2c_wire_t *wire = &i2c_ptr->bus->shm->i2c[i2c_ptr->channel];
    if ((wire->state != VSF_SIM_BUS_I2C_WIRE_REQ_PENDING) && (wire->state != VSF_SIM_BUS_I2C_WIRE_STRETCHING)) {
        return;
    }

    if (wire->address != i2c_ptr->cfg.slave_addr) {
        return;
    }

    if (wire->state == VSF_SIM_BUS_I2C_WIRE_REQ_PENDING) {
        if ((wire->has_start != 0u) || (wire->has_restart != 0u)) {
            i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_SLAVE_START_OR_RESTART_DETECT;
        }
        if (i2c_ptr->stretch_duration_ns != 0ull) {
            wire->state = VSF_SIM_BUS_I2C_WIRE_STRETCHING;
            wire->stretch_active = 1u;
            wire->stretch_until_ns = i2c_ptr->local_time_ns + i2c_ptr->stretch_duration_ns;
            i2c_ptr->stats.clock_stretch_count++;
            return;
        }
    }

    if (wire->state == VSF_SIM_BUS_I2C_WIRE_STRETCHING) {
        if (i2c_ptr->local_time_ns < wire->stretch_until_ns) {
            return;
        }
        wire->stretch_active = 0u;
        wire->state = VSF_SIM_BUS_I2C_WIRE_REQ_PENDING;
    }

    bool expect_tx = (wire->is_read != 0u);
    uint16_t slave_cap = 0u;
    uint8_t *slave_buf = NULL;
    if (expect_tx) {
        if (!i2c_ptr->slave_tx.active) {
            return;
        }
        slave_cap = i2c_ptr->slave_tx.count;
        slave_buf = i2c_ptr->slave_tx.buffer;
    } else {
        if (!i2c_ptr->slave_rx.active) {
            return;
        }
        slave_cap = i2c_ptr->slave_rx.count;
        slave_buf = i2c_ptr->slave_rx.buffer;
    }

    uint16_t max_bytes = vsf_min(wire->count, slave_cap);
    if (wire->force_data_nack_after < max_bytes) {
        max_bytes = wire->force_data_nack_after;
    }
    if (expect_tx) {
        if (max_bytes > 0u) {
            memcpy(wire->rx_buf, slave_buf, max_bytes);
            i2c_ptr->stats.tx_bytes += max_bytes;
        }
        i2c_ptr->slave_tx.transferred = max_bytes;
        i2c_ptr->slave_tx.active = false;
        i2c_ptr->last_slave_tx = true;
        i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_SLAVE_TX;
    } else {
        if (max_bytes > 0u) {
            memcpy(slave_buf, wire->tx_buf, max_bytes);
            i2c_ptr->stats.rx_bytes += max_bytes;
        }
        i2c_ptr->slave_rx.transferred = max_bytes;
        i2c_ptr->slave_rx.active = false;
        i2c_ptr->last_slave_tx = false;
        i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_SLAVE_RX;
    }

    wire->acked_count = max_bytes;
    wire->state = VSF_SIM_BUS_I2C_WIRE_DONE;
    i2c_ptr->stats.rx_transactions++;
    i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE;
    if (wire->has_stop != 0u) {
        i2c_ptr->irq_pending |= VSF_I2C_IRQ_MASK_SLAVE_STOP_DETECT;
    }
    *signal_peer_out = true;
}

static void __vsf_sim_i2c_deliver_irq(vsf_sim_i2c_t *i2c_ptr)
{
    vsf_i2c_irq_mask_t active = i2c_ptr->irq_pending & i2c_ptr->irq_mask;
    if ((active != 0) && (i2c_ptr->cfg.isr.handler_fn != NULL)) {
        i2c_ptr->irq_pending &= ~active;
        i2c_ptr->cfg.isr.handler_fn(i2c_ptr->cfg.isr.target_ptr, &i2c_ptr->vsf_i2c, active);
    }
}

vsf_err_t vsf_sim_i2c_bind(vsf_sim_i2c_t *i2c_ptr, vsf_sim_bus_ipc_t *bus, uint8_t channel)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(bus != NULL);
    if (channel >= VSF_SIM_BUS_HAL_CFG_I2C_NUM) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    memset(i2c_ptr, 0, sizeof(*i2c_ptr));
#if VSF_I2C_CFG_MULTI_CLASS == ENABLED
    i2c_ptr->vsf_i2c.op = &__vsf_sim_i2c_op;
#endif
    i2c_ptr->bus = bus;
    i2c_ptr->channel = channel;
    i2c_ptr->bound = true;
    i2c_ptr->throttle_enabled = true;
    i2c_ptr->timeout_ns = __VSF_SIM_I2C_DEFAULT_TIMEOUT_NS;
    return VSF_ERR_NONE;
}

void vsf_sim_i2c_set_throttle(vsf_sim_i2c_t *i2c_ptr, bool enabled)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    i2c_ptr->throttle_enabled = enabled;
}

void vsf_sim_i2c_set_timeout_ns(vsf_sim_i2c_t *i2c_ptr, uint64_t timeout_ns)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    i2c_ptr->timeout_ns = timeout_ns;
}

void vsf_sim_i2c_set_clock_stretch(vsf_sim_i2c_t *i2c_ptr, uint64_t stretch_ns)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    i2c_ptr->stretch_duration_ns = stretch_ns;
}

void vsf_sim_i2c_inject_nack(vsf_sim_i2c_t *i2c_ptr, bool addr_nack, uint16_t data_nack_after)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    if (!i2c_ptr->bound || (i2c_ptr->bus == NULL)) {
        return;
    }
    if (vsf_sim_bus_ipc_lock(i2c_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    vsf_sim_bus_i2c_wire_t *wire = &i2c_ptr->bus->shm->i2c[i2c_ptr->channel];
    wire->force_addr_nack = addr_nack ? 1u : 0u;
    wire->force_data_nack_after = data_nack_after;
    vsf_sim_bus_ipc_unlock(i2c_ptr->bus);
}

void vsf_sim_i2c_poll(vsf_sim_i2c_t *i2c_ptr, uint64_t delta_ns)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    if (!i2c_ptr->bound || !i2c_ptr->enabled || (i2c_ptr->bus == NULL)) {
        return;
    }
    i2c_ptr->local_time_ns += delta_ns;

    if (vsf_sim_bus_ipc_lock(i2c_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    bool signal_peer = false;
    if (__vsf_sim_i2c_is_master(i2c_ptr)) {
        __vsf_sim_i2c_step_master(i2c_ptr, &signal_peer);
    } else {
        __vsf_sim_i2c_step_slave(i2c_ptr, &signal_peer);
    }
    vsf_sim_bus_ipc_unlock(i2c_ptr->bus);

    if (signal_peer) {
        vsf_sim_bus_ipc_signal_peer(i2c_ptr->bus);
    }
    __vsf_sim_i2c_deliver_irq(i2c_ptr);
}

void vsf_sim_i2c_stats_get(const vsf_sim_i2c_t *i2c_ptr, vsf_sim_i2c_stats_t *stats_out)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(stats_out != NULL);
    *stats_out = i2c_ptr->stats;
}

static vsf_err_t __vsf_sim_i2c_init(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (!i2c_ptr->bound) {
        return VSF_ERR_NOT_READY;
    }
    i2c_ptr->cfg = *cfg_ptr;
    i2c_ptr->initialized = true;
    if (!__vsf_sim_i2c_is_master(i2c_ptr) && (vsf_sim_bus_ipc_lock(i2c_ptr->bus) == VSF_ERR_NONE)) {
        vsf_sim_bus_i2c_wire_t *wire = &i2c_ptr->bus->shm->i2c[i2c_ptr->channel];
        wire->slave_addr = (uint16_t)cfg_ptr->slave_addr;
        wire->slave_present = 1u;
        vsf_sim_bus_ipc_unlock(i2c_ptr->bus);
    }
    return VSF_ERR_NONE;
}

static void __vsf_sim_i2c_fini(vsf_sim_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    if (i2c_ptr->bound && !__vsf_sim_i2c_is_master(i2c_ptr) && (vsf_sim_bus_ipc_lock(i2c_ptr->bus) == VSF_ERR_NONE)) {
        i2c_ptr->bus->shm->i2c[i2c_ptr->channel].slave_present = 0u;
        vsf_sim_bus_ipc_unlock(i2c_ptr->bus);
    }
    i2c_ptr->enabled = false;
    i2c_ptr->initialized = false;
    i2c_ptr->master_xfer.active = false;
    i2c_ptr->slave_tx.active = false;
    i2c_ptr->slave_rx.active = false;
}

static vsf_err_t __vsf_sim_i2c_get_configuration(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (!i2c_ptr->initialized) {
        return VSF_ERR_NOT_READY;
    }
    *cfg_ptr = i2c_ptr->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t __vsf_sim_i2c_enable(vsf_sim_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    i2c_ptr->enabled = true;
    if (!__vsf_sim_i2c_is_master(i2c_ptr) && i2c_ptr->bound && (vsf_sim_bus_ipc_lock(i2c_ptr->bus) == VSF_ERR_NONE)) {
        i2c_ptr->bus->shm->i2c[i2c_ptr->channel].slave_present = 1u;
        vsf_sim_bus_ipc_unlock(i2c_ptr->bus);
    }
    return fsm_rt_cpl;
}

static fsm_rt_t __vsf_sim_i2c_disable(vsf_sim_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    i2c_ptr->enabled = false;
    i2c_ptr->master_xfer.active = false;
    i2c_ptr->slave_tx.active = false;
    i2c_ptr->slave_rx.active = false;
    if (!__vsf_sim_i2c_is_master(i2c_ptr) && i2c_ptr->bound && (vsf_sim_bus_ipc_lock(i2c_ptr->bus) == VSF_ERR_NONE)) {
        i2c_ptr->bus->shm->i2c[i2c_ptr->channel].slave_present = 0u;
        vsf_sim_bus_ipc_unlock(i2c_ptr->bus);
    }
    return fsm_rt_cpl;
}

static void __vsf_sim_i2c_irq_enable(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    i2c_ptr->irq_mask |= irq_mask;
}

static void __vsf_sim_i2c_irq_disable(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    i2c_ptr->irq_mask &= ~irq_mask;
}

static vsf_i2c_status_t __vsf_sim_i2c_status(vsf_sim_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    bool busy = __vsf_sim_i2c_is_master(i2c_ptr) ? i2c_ptr->master_xfer.active
                                                 : (i2c_ptr->slave_tx.active || i2c_ptr->slave_rx.active);
    return (vsf_i2c_status_t){
        .is_busy = busy ? 1u : 0u,
    };
}

static vsf_i2c_capability_t __vsf_sim_i2c_capability(vsf_sim_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    return (vsf_i2c_capability_t){
        .irq_mask = VSF_I2C_IRQ_ALL_BITS_MASK,
        .support_no_start = 1u,
        .support_no_stop = 1u,
        .support_restart = 1u,
        .max_transfer_size = VSF_SIM_BUS_HAL_CFG_I2C_BUF_SIZE,
        .min_transfer_size = 0u,
    };
}

/* NULL-OK(buffer_ptr) count 为 0 时（纯地址探测）buffer_ptr 可为 NULL。 */
static fsm_rt_t __vsf_sim_i2c_master_fifo_transfer(vsf_sim_i2c_t *i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd,
                                                   uint_fast16_t count, uint8_t *buffer_ptr, vsf_i2c_cmd_t *cur_cmd_ptr,
                                                   uint_fast16_t *offset_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_HAL_ASSERT(cur_cmd_ptr != NULL);
    VSF_HAL_ASSERT(offset_ptr != NULL);
    if ((*offset_ptr == 0u) && !i2c_ptr->master_xfer.active) {
        vsf_err_t err = __vsf_sim_i2c_master_request(i2c_ptr, address, cmd, count, buffer_ptr);
        if (err != VSF_ERR_NONE) {
            return fsm_rt_err;
        }
        *cur_cmd_ptr = cmd;
    }
    vsf_sim_i2c_poll(i2c_ptr, 0u);
    *offset_ptr = i2c_ptr->master_xfer.transferred;
    if (i2c_ptr->master_xfer.active) {
        return fsm_rt_on_going;
    }
    if ((i2c_ptr->irq_pending & VSF_I2C_IRQ_MASK_MASTER_ERR) != 0) {
        return fsm_rt_err;
    }
    return fsm_rt_cpl;
}

/* NULL-OK(buffer_ptr) count 为 0 时（纯地址探测）buffer_ptr 可为 NULL。 */
static vsf_err_t __vsf_sim_i2c_master_request(vsf_sim_i2c_t *i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd,
                                              uint_fast16_t count, uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    if ((count > VSF_SIM_BUS_HAL_CFG_I2C_BUF_SIZE) || ((count > 0u) && (buffer_ptr == NULL))) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!i2c_ptr->bound || !i2c_ptr->enabled || !__vsf_sim_i2c_is_master(i2c_ptr) || i2c_ptr->master_xfer.active) {
        return VSF_ERR_BUSY;
    }
    i2c_ptr->master_xfer.address = address;
    i2c_ptr->master_xfer.cmd = cmd;
    i2c_ptr->master_xfer.count = (uint16_t)count;
    i2c_ptr->master_xfer.transferred = 0u;
    i2c_ptr->master_xfer.buffer = buffer_ptr;
    i2c_ptr->master_xfer.start_ns = i2c_ptr->local_time_ns;
    i2c_ptr->master_xfer.complete_ns = i2c_ptr->local_time_ns + __vsf_sim_i2c_xfer_ns(&i2c_ptr->cfg, (uint16_t)count);
    i2c_ptr->master_xfer.dispatched = false;
    i2c_ptr->master_xfer.active = true;

    if (vsf_sim_bus_ipc_lock(i2c_ptr->bus) == VSF_ERR_NONE) {
        bool signal_peer = false;
        __vsf_sim_i2c_step_master(i2c_ptr, &signal_peer);
        vsf_sim_bus_ipc_unlock(i2c_ptr->bus);
        if (signal_peer) {
            vsf_sim_bus_ipc_signal_peer(i2c_ptr->bus);
        }
        __vsf_sim_i2c_deliver_irq(i2c_ptr);
    }
    return VSF_ERR_NONE;
}

static uint_fast16_t __vsf_sim_i2c_master_get_transferred_count(vsf_sim_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    return i2c_ptr->master_xfer.transferred;
}

/* NULL-OK(buffer_ptr) count 为 0 时 buffer_ptr 可为 NULL。 */
static uint_fast16_t __vsf_sim_i2c_slave_fifo_transfer(vsf_sim_i2c_t *i2c_ptr, bool transmit_or_receive,
                                                       uint_fast16_t count, uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    vsf_err_t err = __vsf_sim_i2c_slave_request(i2c_ptr, transmit_or_receive, count, buffer_ptr);
    if (err != VSF_ERR_NONE) {
        return 0u;
    }
    vsf_sim_i2c_poll(i2c_ptr, 0u);
    return transmit_or_receive ? i2c_ptr->slave_tx.transferred : i2c_ptr->slave_rx.transferred;
}

/* NULL-OK(buffer_ptr) count 为 0 时 buffer_ptr 可为 NULL。 */
static vsf_err_t __vsf_sim_i2c_slave_request(vsf_sim_i2c_t *i2c_ptr, bool transmit_or_receive, uint_fast16_t count,
                                             uint8_t *buffer_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    if ((count > VSF_SIM_BUS_HAL_CFG_I2C_BUF_SIZE) || ((count > 0u) && (buffer_ptr == NULL))) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    bool dir_busy = transmit_or_receive ? i2c_ptr->slave_tx.active : i2c_ptr->slave_rx.active;
    if (!i2c_ptr->bound || !i2c_ptr->enabled || __vsf_sim_i2c_is_master(i2c_ptr) || dir_busy) {
        return VSF_ERR_BUSY;
    }
    if (transmit_or_receive) {
        i2c_ptr->slave_tx.count = (uint16_t)count;
        i2c_ptr->slave_tx.transferred = 0u;
        i2c_ptr->slave_tx.buffer = buffer_ptr;
        i2c_ptr->slave_tx.active = true;
    } else {
        i2c_ptr->slave_rx.count = (uint16_t)count;
        i2c_ptr->slave_rx.transferred = 0u;
        i2c_ptr->slave_rx.buffer = buffer_ptr;
        i2c_ptr->slave_rx.active = true;
    }

    if (vsf_sim_bus_ipc_lock(i2c_ptr->bus) == VSF_ERR_NONE) {
        bool signal_peer = false;
        __vsf_sim_i2c_step_slave(i2c_ptr, &signal_peer);
        vsf_sim_bus_ipc_unlock(i2c_ptr->bus);
        if (signal_peer) {
            vsf_sim_bus_ipc_signal_peer(i2c_ptr->bus);
        }
        __vsf_sim_i2c_deliver_irq(i2c_ptr);
    }
    return VSF_ERR_NONE;
}

static uint_fast16_t __vsf_sim_i2c_slave_get_transferred_count(vsf_sim_i2c_t *i2c_ptr)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    return i2c_ptr->last_slave_tx ? i2c_ptr->slave_tx.transferred : i2c_ptr->slave_rx.transferred;
}

/* NULL-OK(param) param 按具体控制命令语义可为 NULL。 */
static vsf_err_t __vsf_sim_i2c_ctrl(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static vsf_i2c_irq_mask_t __vsf_sim_i2c_irq_clear(vsf_sim_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(i2c_ptr != NULL);
    vsf_i2c_irq_mask_t prev = i2c_ptr->irq_pending & irq_mask;
    i2c_ptr->irq_pending &= ~irq_mask;
    return prev;
}

#endif

#endif
