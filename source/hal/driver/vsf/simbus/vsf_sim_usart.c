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

#define __VSF_SIM_USART_CLASS_IMPLEMENT
#include "./vsf_sim_usart.h"

#if VSF_HAL_USE_USART == ENABLED

#include <string.h>

/*============================ MACROS ========================================*/

#if VSF_USART_CFG_MULTI_CLASS == ENABLED
#undef __VSF_HAL_TEMPLATE_API
#define __VSF_HAL_TEMPLATE_API VSF_HAL_TEMPLATE_API_OP
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static uint64_t __vsf_sim_usart_ns_per_byte(const vsf_usart_cfg_t *cfg);
static void __vsf_sim_usart_update_rts(vsf_sim_usart_t *usart_ptr);
static void __vsf_sim_usart_flush_tx_to_wire(vsf_sim_usart_t *usart_ptr);
static void __vsf_sim_usart_pull_wire_to_rx(vsf_sim_usart_t *usart_ptr);
static void __vsf_sim_usart_deliver_irq(vsf_sim_usart_t *usart_ptr);
static vsf_err_t __vsf_sim_usart_init(vsf_sim_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr);
static void __vsf_sim_usart_fini(vsf_sim_usart_t *usart_ptr);
static vsf_err_t __vsf_sim_usart_get_configuration(vsf_sim_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr);
static fsm_rt_t __vsf_sim_usart_enable(vsf_sim_usart_t *usart_ptr);
static fsm_rt_t __vsf_sim_usart_disable(vsf_sim_usart_t *usart_ptr);
static vsf_usart_capability_t __vsf_sim_usart_capability(vsf_sim_usart_t *usart_ptr);
static void __vsf_sim_usart_irq_enable(vsf_sim_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask);
static void __vsf_sim_usart_irq_disable(vsf_sim_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask);
static vsf_usart_irq_mask_t __vsf_sim_usart_irq_clear(vsf_sim_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask);
static vsf_usart_status_t __vsf_sim_usart_status(vsf_sim_usart_t *usart_ptr);
static uint_fast32_t __vsf_sim_usart_rxfifo_get_data_count(vsf_sim_usart_t *usart_ptr);
static uint_fast32_t __vsf_sim_usart_rxfifo_read(vsf_sim_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count);
static uint_fast32_t __vsf_sim_usart_txfifo_get_free_count(vsf_sim_usart_t *usart_ptr);
static uint_fast32_t __vsf_sim_usart_txfifo_write(vsf_sim_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count);
static vsf_err_t __vsf_sim_usart_request_rx(vsf_sim_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count);
static vsf_err_t __vsf_sim_usart_request_tx(vsf_sim_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count);
static vsf_err_t __vsf_sim_usart_cancel_rx(vsf_sim_usart_t *usart_ptr);
static vsf_err_t __vsf_sim_usart_cancel_tx(vsf_sim_usart_t *usart_ptr);
static int_fast32_t __vsf_sim_usart_get_rx_count(vsf_sim_usart_t *usart_ptr);
static int_fast32_t __vsf_sim_usart_get_tx_count(vsf_sim_usart_t *usart_ptr);
static vsf_err_t __vsf_sim_usart_ctrl(vsf_sim_usart_t *usart_ptr, vsf_usart_ctrl_t ctrl, void *param);

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_USART_CFG_MULTI_CLASS == ENABLED
static const vsf_usart_op_t __vsf_sim_usart_op = { VSF_USART_APIS(__vsf_sim_usart) };
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static uint64_t __vsf_sim_usart_ns_per_byte(const vsf_usart_cfg_t *cfg)
{
    uint32_t baud = (cfg->baudrate != 0u) ? cfg->baudrate : 115200u;
    uint8_t data_bits = vsf_usart_mode_to_data_bits(cfg->mode);
    if (data_bits == 0u) {
        data_bits = 8u;
    }
    uint32_t parity_bits = ((cfg->mode & VSF_USART_PARITY_MASK) != VSF_USART_NO_PARITY) ? 1u : 0u;
    uint32_t stop_bits = ((cfg->mode & VSF_USART_STOPBIT_MASK) == VSF_USART_2_STOPBIT) ? 2u : 1u;
    uint64_t total_bits = 1ull + (uint64_t)data_bits + (uint64_t)parity_bits + (uint64_t)stop_bits;
    uint64_t ns = (total_bits * 1000000000ull) / baud;
    return (ns != 0ull) ? ns : 1ull;
}

static bool __vsf_sim_usart_rts_enabled(const vsf_sim_usart_t *usart_ptr)
{
    uint32_t hw = usart_ptr->cfg.mode & VSF_USART_HWCONTROL_MASK;
    return (hw == VSF_USART_RTS_HWCONTROL) || (hw == VSF_USART_RTS_CTS_HWCONTROL);
}

static bool __vsf_sim_usart_cts_enabled(const vsf_sim_usart_t *usart_ptr)
{
    uint32_t hw = usart_ptr->cfg.mode & VSF_USART_HWCONTROL_MASK;
    return (hw == VSF_USART_CTS_HWCONTROL) || (hw == VSF_USART_RTS_CTS_HWCONTROL);
}

static void __vsf_sim_usart_update_rts(vsf_sim_usart_t *usart_ptr)
{
    if (!usart_ptr->bound || (usart_ptr->bus == NULL) || (usart_ptr->bus->shm == NULL)) {
        return;
    }
    uint8_t side = usart_ptr->bus->side;
    vsf_sim_bus_usart_dir_t *dir = &usart_ptr->bus->shm->usart[usart_ptr->channel].dir[side];
    bool ready = usart_ptr->enabled && (usart_ptr->rx_count < usart_ptr->rx_rts_threshold);
    if (__vsf_sim_usart_rts_enabled(usart_ptr)) {
        dir->rts_ready = ready ? 1u : 0u;
    } else {
        dir->rts_ready = 1u;
    }
    if (usart_ptr->single_wire_flow_ctrl) {
        dir->single_wire_pause = ready ? 0u : 1u;
    } else {
        dir->single_wire_pause = 0u;
    }
}

static bool __vsf_sim_usart_tx_allowed(vsf_sim_usart_t *usart_ptr, vsf_sim_bus_usart_dir_t *peer_dir)
{
    if (__vsf_sim_usart_cts_enabled(usart_ptr)) {
        bool cts_now = (peer_dir->rts_ready != 0u);
        if (cts_now != usart_ptr->last_cts_ready) {
            usart_ptr->last_cts_ready = cts_now;
            usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_CTS;
        }
        if (!cts_now) {
            usart_ptr->stats.cts_pause_count++;
            return false;
        }
    }
    if (usart_ptr->single_wire_flow_ctrl && (peer_dir->single_wire_pause != 0u)) {
        usart_ptr->stats.single_wire_pause_count++;
        return false;
    }
    return true;
}

static bool __vsf_sim_usart_try_push_tx_byte(vsf_sim_usart_t *usart_ptr, vsf_sim_bus_usart_dir_t *out_dir,
                                             uint8_t byte, uint64_t ns_per_byte)
{
    if (usart_ptr->throttle_enabled && (usart_ptr->local_time_ns < usart_ptr->tx_next_ns)) {
        return false;
    }
    if (out_dir->corrupt_next_count > 0u) {
        byte ^= out_dir->corrupt_xor_mask;
        out_dir->corrupt_next_count--;
    }

    out_dir->buf[out_dir->tail] = byte;
    out_dir->tail = (out_dir->tail + 1u) % VSF_SIM_BUS_HAL_CFG_USART_WIRE_SIZE;
    out_dir->count++;
    usart_ptr->stats.tx_bytes++;

    if (usart_ptr->throttle_enabled) {
        usart_ptr->tx_next_ns += ns_per_byte;
    }
    return true;
}

static void __vsf_sim_usart_flush_tx_to_wire(vsf_sim_usart_t *usart_ptr)
{
    uint8_t side = usart_ptr->bus->side;
    uint8_t peer = (uint8_t)(1u - side);
    vsf_sim_bus_usart_wire_t *wire = &usart_ptr->bus->shm->usart[usart_ptr->channel];
    vsf_sim_bus_usart_dir_t *out_dir = &wire->dir[side];
    vsf_sim_bus_usart_dir_t *peer_dir = &wire->dir[peer];
    uint64_t ns_per_byte = __vsf_sim_usart_ns_per_byte(&usart_ptr->cfg);

    if (!__vsf_sim_usart_tx_allowed(usart_ptr, peer_dir)) {
        return;
    }

    if (usart_ptr->throttle_enabled && (usart_ptr->tx_next_ns < usart_ptr->prev_time_ns)) {
        usart_ptr->tx_next_ns = usart_ptr->prev_time_ns;
    }

    while ((usart_ptr->tx_count > 0u) && (out_dir->count < VSF_SIM_BUS_HAL_CFG_USART_WIRE_SIZE)) {
        if (!__vsf_sim_usart_try_push_tx_byte(usart_ptr, out_dir, usart_ptr->tx_fifo[usart_ptr->tx_head],
                                              ns_per_byte)) {
            break;
        }
        usart_ptr->tx_head = (uint16_t)((usart_ptr->tx_head + 1u) % VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE);
        usart_ptr->tx_count--;
    }

    if (usart_ptr->tx_req.active) {
        while ((usart_ptr->tx_req.transferred < usart_ptr->tx_req.count) &&
               (out_dir->count < VSF_SIM_BUS_HAL_CFG_USART_WIRE_SIZE)) {
            if (!__vsf_sim_usart_try_push_tx_byte(usart_ptr, out_dir,
                                                  usart_ptr->tx_req.buffer[usart_ptr->tx_req.transferred],
                                                  ns_per_byte)) {
                break;
            }
            usart_ptr->tx_req.transferred++;
        }
        if (usart_ptr->tx_req.transferred >= usart_ptr->tx_req.count) {
            usart_ptr->tx_req.active = false;
            usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_TX_CPL;
        }
    }

    if (usart_ptr->tx_count == 0u) {
        usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_TX;
    }
}

static void __vsf_sim_usart_pull_wire_to_rx(vsf_sim_usart_t *usart_ptr)
{
    uint8_t side = usart_ptr->bus->side;
    uint8_t peer = (uint8_t)(1u - side);
    vsf_sim_bus_usart_dir_t *in_dir = &usart_ptr->bus->shm->usart[usart_ptr->channel].dir[peer];

    if (in_dir->inject_frame_err > 0u) {
        in_dir->inject_frame_err--;
        usart_ptr->stats.frame_err_count++;
        usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_FRAME_ERR;
    }
    if (in_dir->inject_parity_err > 0u) {
        in_dir->inject_parity_err--;
        usart_ptr->stats.parity_err_count++;
        usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_PARITY_ERR;
    }
    if ((in_dir->break_pending > 0u) || (in_dir->break_seq != usart_ptr->last_peer_break_seq)) {
        if (in_dir->break_pending > 0u) {
            in_dir->break_pending--;
        }
        usart_ptr->last_peer_break_seq = in_dir->break_seq;
        usart_ptr->stats.break_err_count++;
        usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_BREAK_ERR;
    }

    bool flow_ctrl = __vsf_sim_usart_rts_enabled(usart_ptr) || usart_ptr->single_wire_flow_ctrl;
    bool rx_received = false;
    while (in_dir->count > 0u) {
        if (flow_ctrl && !usart_ptr->rx_req.active && (usart_ptr->rx_count >= usart_ptr->rx_fifo_depth)) {
            break;
        }
        uint8_t byte = in_dir->buf[in_dir->head];
        in_dir->head = (in_dir->head + 1u) % VSF_SIM_BUS_HAL_CFG_USART_WIRE_SIZE;
        in_dir->count--;

        if (usart_ptr->rx_req.active && (usart_ptr->rx_req.transferred < usart_ptr->rx_req.count)) {
            usart_ptr->rx_req.buffer[usart_ptr->rx_req.transferred++] = byte;
            usart_ptr->stats.rx_bytes++;
            rx_received = true;
            if (usart_ptr->rx_req.transferred >= usart_ptr->rx_req.count) {
                usart_ptr->rx_req.active = false;
                usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_RX_CPL;
            }
            continue;
        }

        if (usart_ptr->rx_count >= usart_ptr->rx_fifo_depth) {
            usart_ptr->stats.rx_overflow_count++;
            usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR;
            continue;
        }

        uint16_t tail = (uint16_t)((usart_ptr->rx_head + usart_ptr->rx_count) % VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE);
        usart_ptr->rx_fifo[tail] = byte;
        usart_ptr->rx_count++;
        usart_ptr->stats.rx_bytes++;
        rx_received = true;
    }

    if (rx_received && (usart_ptr->rx_count > 0u)) {
        usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_RX;
    }
}

static void __vsf_sim_usart_deliver_irq(vsf_sim_usart_t *usart_ptr)
{
    vsf_usart_irq_mask_t active = usart_ptr->irq_pending & usart_ptr->irq_mask;
    if ((active != 0) && (usart_ptr->cfg.isr.handler_fn != NULL)) {
        usart_ptr->irq_pending &= ~active;
        usart_ptr->cfg.isr.handler_fn(usart_ptr->cfg.isr.target_ptr, &usart_ptr->vsf_usart, active);
    }
}

vsf_err_t vsf_sim_usart_bind(vsf_sim_usart_t *usart_ptr, vsf_sim_bus_ipc_t *bus, uint8_t channel)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_HAL_ASSERT(bus != NULL);
    if (channel >= VSF_SIM_BUS_HAL_CFG_USART_NUM) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    memset(usart_ptr, 0, sizeof(*usart_ptr));
#if VSF_USART_CFG_MULTI_CLASS == ENABLED
    usart_ptr->vsf_usart.op = &__vsf_sim_usart_op;
#endif
    usart_ptr->bus = bus;
    usart_ptr->channel = channel;
    usart_ptr->bound = true;
    usart_ptr->throttle_enabled = true;
    usart_ptr->last_cts_ready = true;
    usart_ptr->rx_fifo_depth = VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE;
    usart_ptr->tx_fifo_depth = VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE;
    usart_ptr->rx_rts_threshold = (uint16_t)(VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE - 8u);
    if (bus->shm != NULL) {
        uint8_t peer = (uint8_t)(1u - bus->side);
        usart_ptr->last_peer_break_seq = bus->shm->usart[channel].dir[peer].break_seq;
    }
    return VSF_ERR_NONE;
}

void vsf_sim_usart_set_throttle(vsf_sim_usart_t *usart_ptr, bool enabled)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->throttle_enabled = enabled;
}

void vsf_sim_usart_set_fifo_depth(vsf_sim_usart_t *usart_ptr, uint16_t rx_depth, uint16_t tx_depth)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    if ((rx_depth > 0u) && (rx_depth <= VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE)) {
        usart_ptr->rx_fifo_depth = rx_depth;
        usart_ptr->rx_rts_threshold = (rx_depth > 4u) ? (uint16_t)(rx_depth - 4u) : rx_depth;
    }
    if ((tx_depth > 0u) && (tx_depth <= VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE)) {
        usart_ptr->tx_fifo_depth = tx_depth;
    }
}

void vsf_sim_usart_set_single_wire_flow_ctrl(vsf_sim_usart_t *usart_ptr, bool enabled)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->single_wire_flow_ctrl = enabled;
}

void vsf_sim_usart_inject_bitflip(vsf_sim_usart_t *usart_ptr, uint32_t byte_count, uint8_t xor_mask)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    if (!usart_ptr->bound || (usart_ptr->bus == NULL)) {
        return;
    }
    if (vsf_sim_bus_ipc_lock(usart_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    uint8_t side = usart_ptr->bus->side;
    vsf_sim_bus_usart_dir_t *out_dir = &usart_ptr->bus->shm->usart[usart_ptr->channel].dir[side];
    out_dir->corrupt_next_count = byte_count;
    out_dir->corrupt_xor_mask = xor_mask;
    vsf_sim_bus_ipc_unlock(usart_ptr->bus);
}

void vsf_sim_usart_inject_error(vsf_sim_usart_t *usart_ptr, uint8_t frame_err_count, uint8_t parity_err_count)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    if (!usart_ptr->bound || (usart_ptr->bus == NULL)) {
        return;
    }
    if (vsf_sim_bus_ipc_lock(usart_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    uint8_t side = usart_ptr->bus->side;
    vsf_sim_bus_usart_dir_t *out_dir = &usart_ptr->bus->shm->usart[usart_ptr->channel].dir[side];
    out_dir->inject_frame_err = frame_err_count;
    out_dir->inject_parity_err = parity_err_count;
    vsf_sim_bus_ipc_unlock(usart_ptr->bus);
}

void vsf_sim_usart_poll(vsf_sim_usart_t *usart_ptr, uint64_t delta_ns)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    if (!usart_ptr->bound || !usart_ptr->enabled || (usart_ptr->bus == NULL)) {
        return;
    }
    usart_ptr->prev_time_ns = usart_ptr->local_time_ns;
    usart_ptr->local_time_ns += delta_ns;

    bool restarted = false;
    bool alive = vsf_sim_bus_ipc_check_peer(usart_ptr->bus, &restarted);
    if (!alive && usart_ptr->peer_connected) {
        usart_ptr->peer_connected = false;
        usart_ptr->stats.peer_disconnect_count++;
    } else if (alive) {
        usart_ptr->peer_connected = true;
    }
    if (restarted) {
        usart_ptr->stats.peer_restart_count++;
    }

    if (vsf_sim_bus_ipc_lock(usart_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    uint64_t before_tx = usart_ptr->stats.tx_bytes;
    __vsf_sim_usart_update_rts(usart_ptr);
    __vsf_sim_usart_flush_tx_to_wire(usart_ptr);
    __vsf_sim_usart_pull_wire_to_rx(usart_ptr);
    __vsf_sim_usart_update_rts(usart_ptr);
    bool sent_any = (usart_ptr->stats.tx_bytes != before_tx);
    vsf_sim_bus_ipc_unlock(usart_ptr->bus);

    if (sent_any) {
        vsf_sim_bus_ipc_signal_peer(usart_ptr->bus);
    }
    __vsf_sim_usart_deliver_irq(usart_ptr);
}

void vsf_sim_usart_stats_get(const vsf_sim_usart_t *usart_ptr, vsf_sim_usart_stats_t *stats_out)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_HAL_ASSERT(stats_out != NULL);
    *stats_out = usart_ptr->stats;
}

static vsf_err_t __vsf_sim_usart_init(vsf_sim_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (!usart_ptr->bound) {
        return VSF_ERR_NOT_READY;
    }
    usart_ptr->cfg = *cfg_ptr;
    usart_ptr->initialized = true;
    usart_ptr->peer_connected = vsf_sim_bus_ipc_peer_alive(usart_ptr->bus);
    if (vsf_sim_bus_ipc_lock(usart_ptr->bus) == VSF_ERR_NONE) {
        uint8_t side = usart_ptr->bus->side;
        usart_ptr->bus->shm->usart[usart_ptr->channel].dir[side].baudrate = cfg_ptr->baudrate;
        __vsf_sim_usart_update_rts(usart_ptr);
        vsf_sim_bus_ipc_unlock(usart_ptr->bus);
    }
    return VSF_ERR_NONE;
}

static void __vsf_sim_usart_fini(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->enabled = false;
    usart_ptr->initialized = false;
    usart_ptr->tx_req.active = false;
    usart_ptr->rx_req.active = false;
}

static vsf_err_t __vsf_sim_usart_get_configuration(vsf_sim_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (!usart_ptr->initialized) {
        return VSF_ERR_NOT_READY;
    }
    *cfg_ptr = usart_ptr->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t __vsf_sim_usart_enable(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->enabled = true;
    if (usart_ptr->bound && (vsf_sim_bus_ipc_lock(usart_ptr->bus) == VSF_ERR_NONE)) {
        __vsf_sim_usart_update_rts(usart_ptr);
        vsf_sim_bus_ipc_unlock(usart_ptr->bus);
    }
    return fsm_rt_cpl;
}

static fsm_rt_t __vsf_sim_usart_disable(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->enabled = false;
    usart_ptr->tx_req.active = false;
    usart_ptr->rx_req.active = false;
    if (usart_ptr->bound && (vsf_sim_bus_ipc_lock(usart_ptr->bus) == VSF_ERR_NONE)) {
        __vsf_sim_usart_update_rts(usart_ptr);
        vsf_sim_bus_ipc_unlock(usart_ptr->bus);
    }
    return fsm_rt_cpl;
}

static vsf_usart_capability_t __vsf_sim_usart_capability(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    return (vsf_usart_capability_t){
        .irq_mask = VSF_USART_IRQ_ALL_BITS_MASK,
        .max_baudrate = 12000000u,
        .min_baudrate = 1200u,
        .txfifo_depth = (uint8_t)vsf_min(usart_ptr->tx_fifo_depth, 255u),
        .rxfifo_depth = (uint8_t)vsf_min(usart_ptr->rx_fifo_depth, 255u),
        .max_data_bits = 9u,
        .min_data_bits = 5u,
        .support_rx_timeout = 1u,
        .support_send_break = 1u,
        .support_set_and_clear_break = 1u,
        .support_sync_clock = 0u,
    };
}

static void __vsf_sim_usart_irq_enable(vsf_sim_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->irq_mask |= irq_mask;
}

static void __vsf_sim_usart_irq_disable(vsf_sim_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->irq_mask &= ~irq_mask;
}

static vsf_usart_irq_mask_t __vsf_sim_usart_irq_clear(vsf_sim_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    vsf_usart_irq_mask_t prev = usart_ptr->irq_pending & irq_mask;
    usart_ptr->irq_pending &= ~irq_mask;
    return prev;
}

static vsf_usart_status_t __vsf_sim_usart_status(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    vsf_usart_status_t status = { 0 };
    status.is_tx_busy = (usart_ptr->tx_req.active || (usart_ptr->tx_count > 0u)) ? 1u : 0u;
    status.is_rx_busy = usart_ptr->rx_req.active ? 1u : 0u;
    status.is_busy = (status.is_tx_busy || status.is_rx_busy) ? 1u : 0u;
    status.break_sent = usart_ptr->break_active ? 1u : 0u;
    status.tx_fifo_level = (uint32_t)vsf_min(usart_ptr->tx_count, 255u);
    status.rx_fifo_level = (uint32_t)vsf_min(usart_ptr->rx_count, 255u);
    return status;
}

static uint_fast32_t __vsf_sim_usart_rxfifo_get_data_count(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    return usart_ptr->rx_count;
}

static uint_fast32_t __vsf_sim_usart_rxfifo_read(vsf_sim_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);
    if (count == 0u) {
        return 0u;
    }
    uint8_t *dst = (uint8_t *)buffer_ptr;
    uint_fast32_t n = vsf_min(count, (uint_fast32_t)usart_ptr->rx_count);
    for (uint_fast32_t i = 0u; i < n; i++) {
        dst[i] = usart_ptr->rx_fifo[usart_ptr->rx_head];
        usart_ptr->rx_head = (uint16_t)((usart_ptr->rx_head + 1u) % VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE);
        usart_ptr->rx_count--;
    }
    if ((n > 0u) && usart_ptr->bound && (vsf_sim_bus_ipc_lock(usart_ptr->bus) == VSF_ERR_NONE)) {
        uint8_t prev_rts = usart_ptr->bus->shm->usart[usart_ptr->channel].dir[usart_ptr->bus->side].rts_ready;
        __vsf_sim_usart_update_rts(usart_ptr);
        uint8_t now_rts = usart_ptr->bus->shm->usart[usart_ptr->channel].dir[usart_ptr->bus->side].rts_ready;
        vsf_sim_bus_ipc_unlock(usart_ptr->bus);
        if ((prev_rts == 0u) && (now_rts != 0u)) {
            vsf_sim_bus_ipc_signal_peer(usart_ptr->bus);
        }
    }
    return n;
}

static uint_fast32_t __vsf_sim_usart_txfifo_get_free_count(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    return (usart_ptr->tx_count < usart_ptr->tx_fifo_depth) ? (usart_ptr->tx_fifo_depth - usart_ptr->tx_count) : 0u;
}

static uint_fast32_t __vsf_sim_usart_txfifo_write(vsf_sim_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);
    if ((count == 0u) || !usart_ptr->enabled) {
        return 0u;
    }
    const uint8_t *src = (const uint8_t *)buffer_ptr;
    uint_fast32_t free_cnt = __vsf_sim_usart_txfifo_get_free_count(usart_ptr);
    uint_fast32_t n = vsf_min(count, free_cnt);
    for (uint_fast32_t i = 0u; i < n; i++) {
        uint16_t tail = (uint16_t)((usart_ptr->tx_head + usart_ptr->tx_count) % VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE);
        usart_ptr->tx_fifo[tail] = src[i];
        usart_ptr->tx_count++;
    }
    return n;
}

static vsf_err_t __vsf_sim_usart_request_rx(vsf_sim_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);
    if (count == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!usart_ptr->enabled || usart_ptr->rx_req.active) {
        return VSF_ERR_BUSY;
    }
    usart_ptr->rx_req.buffer = (uint8_t *)buffer_ptr;
    usart_ptr->rx_req.count = (uint32_t)count;
    usart_ptr->rx_req.transferred = 0u;
    usart_ptr->rx_req.active = true;

    if (usart_ptr->rx_count > 0u) {
        uint_fast32_t take = __vsf_sim_usart_rxfifo_read(usart_ptr, usart_ptr->rx_req.buffer, count);
        usart_ptr->rx_req.transferred = (uint32_t)take;
        if (usart_ptr->rx_req.transferred >= usart_ptr->rx_req.count) {
            usart_ptr->rx_req.active = false;
            usart_ptr->irq_pending |= VSF_USART_IRQ_MASK_RX_CPL;
        }
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_usart_request_tx(vsf_sim_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);
    if (count == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!usart_ptr->enabled || usart_ptr->tx_req.active) {
        return VSF_ERR_BUSY;
    }
    usart_ptr->tx_req.buffer = (uint8_t *)buffer_ptr;
    usart_ptr->tx_req.count = (uint32_t)count;
    usart_ptr->tx_req.transferred = 0u;
    usart_ptr->tx_req.active = true;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_usart_cancel_rx(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->rx_req.active = false;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_usart_cancel_tx(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    usart_ptr->tx_req.active = false;
    return VSF_ERR_NONE;
}

static int_fast32_t __vsf_sim_usart_get_rx_count(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    return (int_fast32_t)usart_ptr->rx_req.transferred;
}

static int_fast32_t __vsf_sim_usart_get_tx_count(vsf_sim_usart_t *usart_ptr)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    return (int_fast32_t)usart_ptr->tx_req.transferred;
}

/* NULL-OK(param) param 按具体控制命令语义可为 NULL。 */
static vsf_err_t __vsf_sim_usart_ctrl(vsf_sim_usart_t *usart_ptr, vsf_usart_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(usart_ptr != NULL);
    VSF_UNUSED_PARAM(param);
    switch (ctrl) {
    case VSF_USART_CTRL_SEND_BREAK:
    case VSF_USART_CTRL_SET_BREAK: {
        bool emit_break = (ctrl == VSF_USART_CTRL_SEND_BREAK) || !usart_ptr->break_active;
        usart_ptr->break_active = (ctrl == VSF_USART_CTRL_SET_BREAK);
        if (emit_break && usart_ptr->bound && (usart_ptr->bus != NULL)) {
            if (vsf_sim_bus_ipc_lock(usart_ptr->bus) != VSF_ERR_NONE) {
                return VSF_ERR_IO;
            }
            uint8_t side = usart_ptr->bus->side;
            vsf_sim_bus_usart_dir_t *out_dir = &usart_ptr->bus->shm->usart[usart_ptr->channel].dir[side];
            out_dir->break_seq++;
            if (out_dir->break_pending < 0xFFu) {
                out_dir->break_pending++;
            }
            vsf_sim_bus_ipc_unlock(usart_ptr->bus);
            vsf_sim_bus_ipc_signal_peer(usart_ptr->bus);
        }
        return VSF_ERR_NONE;
    }
    case VSF_USART_CTRL_CLEAR_BREAK:
        usart_ptr->break_active = false;
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

#endif

#endif
