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

#define __VSF_SIM_SPI_CLASS_IMPLEMENT
#include "./vsf_sim_spi.h"

#if VSF_HAL_USE_SPI == ENABLED

#include <string.h>

/*============================ MACROS ========================================*/

#if VSF_SPI_CFG_MULTI_CLASS == ENABLED
#undef __VSF_HAL_TEMPLATE_API
#define __VSF_HAL_TEMPLATE_API VSF_HAL_TEMPLATE_API_OP
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static bool __vsf_sim_spi_is_master(const vsf_sim_spi_t *spi_ptr);
static uint8_t __vsf_sim_spi_unit_bytes(vsf_spi_mode_t mode);
static uint64_t __vsf_sim_spi_ns_per_byte(uint32_t clock_hz);
static void __vsf_sim_spi_ring_reset(vsf_sim_bus_spi_ring_t *ring);
static void __vsf_sim_spi_ring_push(vsf_sim_bus_spi_ring_t *ring, uint8_t byte, uint32_t *overflow_out);
static bool __vsf_sim_spi_ring_pop(vsf_sim_bus_spi_ring_t *ring, uint8_t *byte_out);
static void __vsf_sim_spi_step_master(vsf_sim_spi_t *spi_ptr, bool *signal_peer_out);
static void __vsf_sim_spi_step_slave(vsf_sim_spi_t *spi_ptr);
static void __vsf_sim_spi_deliver_irq(vsf_sim_spi_t *spi_ptr);
static vsf_err_t __vsf_sim_spi_init(vsf_sim_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr);
static void __vsf_sim_spi_fini(vsf_sim_spi_t *spi_ptr);
static vsf_err_t __vsf_sim_spi_get_configuration(vsf_sim_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr);
static fsm_rt_t __vsf_sim_spi_enable(vsf_sim_spi_t *spi_ptr);
static fsm_rt_t __vsf_sim_spi_disable(vsf_sim_spi_t *spi_ptr);
static void __vsf_sim_spi_irq_enable(vsf_sim_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask);
static void __vsf_sim_spi_irq_disable(vsf_sim_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask);
static vsf_spi_irq_mask_t __vsf_sim_spi_irq_clear(vsf_sim_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask);
static vsf_spi_status_t __vsf_sim_spi_status(vsf_sim_spi_t *spi_ptr);
static vsf_spi_capability_t __vsf_sim_spi_capability(vsf_sim_spi_t *spi_ptr);
static vsf_err_t __vsf_sim_spi_cs_active(vsf_sim_spi_t *spi_ptr, uint_fast8_t index);
static vsf_err_t __vsf_sim_spi_cs_inactive(vsf_sim_spi_t *spi_ptr, uint_fast8_t index);
/* NULL-OK(out_buffer_ptr, out_offset_ptr, in_buffer_ptr, in_offset_ptr) 只读或只写时对应另一方向可为 NULL。 */
static void __vsf_sim_spi_fifo_transfer(vsf_sim_spi_t *spi_ptr, void *out_buffer_ptr, uint_fast32_t *out_offset_ptr,
                                        void *in_buffer_ptr, uint_fast32_t *in_offset_ptr, uint_fast32_t count);
/* NULL-OK(out_buffer_ptr, in_buffer_ptr) 只读或只写时对应另一方向可为 NULL。 */
static vsf_err_t __vsf_sim_spi_request_transfer(vsf_sim_spi_t *spi_ptr, void *out_buffer_ptr, void *in_buffer_ptr,
                                                uint_fast32_t count);
static vsf_err_t __vsf_sim_spi_cancel_transfer(vsf_sim_spi_t *spi_ptr);
/* NULL-OK(sent_count, received_count) 不需读取某方向计数时可为 NULL。 */
static void __vsf_sim_spi_get_transferred_count(vsf_sim_spi_t *spi_ptr, uint_fast32_t *sent_count,
                                                uint_fast32_t *received_count);
/* NULL-OK(param) param 按具体控制命令语义可为 NULL。 */
static vsf_err_t __vsf_sim_spi_ctrl(vsf_sim_spi_t *spi_ptr, vsf_spi_ctrl_t ctrl, void *param);

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_SPI_CFG_MULTI_CLASS == ENABLED
static const vsf_spi_op_t __vsf_sim_spi_op = { VSF_SPI_APIS(__vsf_sim_spi) };
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static bool __vsf_sim_spi_is_master(const vsf_sim_spi_t *spi_ptr)
{
    return (spi_ptr->cfg.mode & VSF_SPI_DIR_MODE_MASK) == VSF_SPI_MASTER;
}

static uint8_t __vsf_sim_spi_unit_bytes(vsf_spi_mode_t mode)
{
    switch (mode & VSF_SPI_DATASIZE_MASK) {
    case VSF_SPI_DATASIZE_16:
        return 2u;
    case VSF_SPI_DATASIZE_32:
        return 4u;
    default:
        return 1u;
    }
}

static uint64_t __vsf_sim_spi_ns_per_byte(uint32_t clock_hz)
{
    uint32_t clk = (clock_hz != 0u) ? clock_hz : 1000000u;
    uint64_t ns = 8000000000ull / clk;
    return (ns != 0ull) ? ns : 1ull;
}

static void __vsf_sim_spi_ring_reset(vsf_sim_bus_spi_ring_t *ring)
{
    ring->head = 0u;
    ring->tail = 0u;
    ring->count = 0u;
}

static void __vsf_sim_spi_ring_push(vsf_sim_bus_spi_ring_t *ring, uint8_t byte, uint32_t *overflow_out)
{
    if (ring->count >= VSF_SIM_BUS_HAL_CFG_SPI_WIRE_SIZE) {
        if (overflow_out != NULL) {
            (*overflow_out)++;
        }
        return;
    }
    ring->buf[ring->tail] = byte;
    ring->tail = (ring->tail + 1u) % VSF_SIM_BUS_HAL_CFG_SPI_WIRE_SIZE;
    ring->count++;
}

static bool __vsf_sim_spi_ring_pop(vsf_sim_bus_spi_ring_t *ring, uint8_t *byte_out)
{
    if (ring->count == 0u) {
        return false;
    }
    *byte_out = ring->buf[ring->head];
    ring->head = (ring->head + 1u) % VSF_SIM_BUS_HAL_CFG_SPI_WIRE_SIZE;
    ring->count--;
    return true;
}

static void __vsf_sim_spi_step_master(vsf_sim_spi_t *spi_ptr, bool *signal_peer_out)
{
    vsf_sim_bus_spi_wire_t *wire = &spi_ptr->bus->shm->spi[spi_ptr->channel];
    if (!spi_ptr->xfer.active) {
        return;
    }

    uint8_t unit_bytes = __vsf_sim_spi_unit_bytes(spi_ptr->cfg.mode);
    uint64_t ns_per_byte = __vsf_sim_spi_ns_per_byte(spi_ptr->cfg.clock_hz);
    uint32_t total_bytes = spi_ptr->xfer.count * unit_bytes;
    uint32_t done_bytes = spi_ptr->xfer.transferred * unit_bytes;

    if (spi_ptr->throttle_enabled && (spi_ptr->clk_next_ns < spi_ptr->prev_time_ns)) {
        spi_ptr->clk_next_ns = spi_ptr->prev_time_ns;
    }

    while (done_bytes < total_bytes) {
        if (spi_ptr->throttle_enabled && (spi_ptr->local_time_ns < spi_ptr->clk_next_ns)) {
            break;
        }
        uint8_t tx_b = (spi_ptr->xfer.out_buffer != NULL) ? spi_ptr->xfer.out_buffer[done_bytes] : 0xFFu;
        uint8_t rx_b = 0xFFu;
        if (!__vsf_sim_spi_ring_pop(&wire->miso, &rx_b)) {
            wire->slave_underrun_count++;
            spi_ptr->stats.tx_underrun_count++;
        }
        uint32_t mosi_ovf = 0u;
        __vsf_sim_spi_ring_push(&wire->mosi, tx_b, &mosi_ovf);
        if (mosi_ovf != 0u) {
            spi_ptr->stats.rx_overflow_count += mosi_ovf;
        }
        if (spi_ptr->xfer.in_buffer != NULL) {
            spi_ptr->xfer.in_buffer[done_bytes] = rx_b;
        }
        done_bytes++;
        wire->frame_clock_bytes++;
        spi_ptr->stats.tx_bytes++;
        spi_ptr->stats.rx_bytes++;
        spi_ptr->stats.clock_cycles += 8u;
        *signal_peer_out = true;

        if (spi_ptr->throttle_enabled) {
            spi_ptr->clk_next_ns += ns_per_byte;
        }
    }

    spi_ptr->xfer.transferred = done_bytes / unit_bytes;
    if (spi_ptr->xfer.transferred >= spi_ptr->xfer.count) {
        spi_ptr->xfer.active = false;
        if (spi_ptr->xfer.hw_cs_managed) {
            wire->nss_active = 0u;
            spi_ptr->cs_asserted = false;
            spi_ptr->xfer.hw_cs_managed = false;
            if ((wire->slave_ready == 0u) || (wire->slave_expect_seq <= wire->nss_frame_seq)) {
                __vsf_sim_spi_ring_reset(&wire->miso);
                if (wire->slave_ready == 0u) {
                    __vsf_sim_spi_ring_reset(&wire->mosi);
                }
            }
        }
        spi_ptr->irq_pending |= VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL;
    }
}

static void __vsf_sim_spi_step_slave(vsf_sim_spi_t *spi_ptr)
{
    vsf_sim_bus_spi_wire_t *wire = &spi_ptr->bus->shm->spi[spi_ptr->channel];
    if (wire->nss_frame_seq != spi_ptr->last_nss_frame_seq) {
        spi_ptr->last_nss_frame_seq = wire->nss_frame_seq;
        spi_ptr->stats.nss_frame_count++;
    }
    if (wire->slave_underrun_count != spi_ptr->last_seen_underruns) {
        uint32_t delta = wire->slave_underrun_count - spi_ptr->last_seen_underruns;
        spi_ptr->last_seen_underruns = wire->slave_underrun_count;
        spi_ptr->stats.tx_underrun_count += delta;
    }

    if (!spi_ptr->xfer.active) {
        return;
    }

    uint8_t unit_bytes = __vsf_sim_spi_unit_bytes(spi_ptr->cfg.mode);
    uint32_t total_bytes = spi_ptr->xfer.count * unit_bytes;
    uint32_t done_bytes = spi_ptr->xfer.transferred * unit_bytes;

    while ((done_bytes < total_bytes) && (wire->mosi.count > 0u)) {
        uint8_t mosi_b = 0u;
        (void)__vsf_sim_spi_ring_pop(&wire->mosi, &mosi_b);
        if (spi_ptr->xfer.in_buffer != NULL) {
            spi_ptr->xfer.in_buffer[done_bytes] = mosi_b;
        }
        done_bytes++;
        spi_ptr->stats.rx_bytes++;
    }

    spi_ptr->xfer.transferred = done_bytes / unit_bytes;
    bool nss_done = (wire->nss_active == 0u) && (wire->nss_frame_seq >= spi_ptr->xfer.expect_nss_frame_seq);
    if ((spi_ptr->xfer.transferred >= spi_ptr->xfer.count) || nss_done) {
        /* Preserve partial transferred count on early CS deassert, flush residual rings, notify. */
        if (nss_done) {
            __vsf_sim_spi_ring_reset(&wire->mosi);
            __vsf_sim_spi_ring_reset(&wire->miso);
        }
        spi_ptr->xfer.active = false;
        wire->slave_ready = 0u;
        spi_ptr->irq_pending |= VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL;
    }
}

static void __vsf_sim_spi_deliver_irq(vsf_sim_spi_t *spi_ptr)
{
    vsf_spi_irq_mask_t active = spi_ptr->irq_pending & spi_ptr->irq_mask;
    if ((active != 0) && (spi_ptr->cfg.isr.handler_fn != NULL)) {
        spi_ptr->irq_pending &= ~active;
        spi_ptr->cfg.isr.handler_fn(spi_ptr->cfg.isr.target_ptr, &spi_ptr->vsf_spi, active);
    }
}

vsf_err_t vsf_sim_spi_bind(vsf_sim_spi_t *spi_ptr, vsf_sim_bus_ipc_t *bus, uint8_t channel)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(bus != NULL);
    if (channel >= VSF_SIM_BUS_HAL_CFG_SPI_NUM) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    memset(spi_ptr, 0, sizeof(*spi_ptr));
#if VSF_SPI_CFG_MULTI_CLASS == ENABLED
    spi_ptr->vsf_spi.op = &__vsf_sim_spi_op;
#endif
    spi_ptr->bus = bus;
    spi_ptr->channel = channel;
    spi_ptr->bound = true;
    spi_ptr->throttle_enabled = true;
    return VSF_ERR_NONE;
}

void vsf_sim_spi_set_throttle(vsf_sim_spi_t *spi_ptr, bool enabled)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    spi_ptr->throttle_enabled = enabled;
}

void vsf_sim_spi_poll(vsf_sim_spi_t *spi_ptr, uint64_t delta_ns)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    if (!spi_ptr->bound || !spi_ptr->enabled || (spi_ptr->bus == NULL)) {
        return;
    }
    spi_ptr->prev_time_ns = spi_ptr->local_time_ns;
    spi_ptr->local_time_ns += delta_ns;

    if (vsf_sim_bus_ipc_lock(spi_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    bool signal_peer = false;
    if (__vsf_sim_spi_is_master(spi_ptr)) {
        __vsf_sim_spi_step_master(spi_ptr, &signal_peer);
    } else {
        __vsf_sim_spi_step_slave(spi_ptr);
    }
    vsf_sim_bus_ipc_unlock(spi_ptr->bus);

    if (signal_peer) {
        vsf_sim_bus_ipc_signal_peer(spi_ptr->bus);
    }
    __vsf_sim_spi_deliver_irq(spi_ptr);
}

void vsf_sim_spi_stats_get(const vsf_sim_spi_t *spi_ptr, vsf_sim_spi_stats_t *stats_out)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(stats_out != NULL);
    *stats_out = spi_ptr->stats;
}

static vsf_err_t __vsf_sim_spi_init(vsf_sim_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (!spi_ptr->bound) {
        return VSF_ERR_NOT_READY;
    }
    spi_ptr->cfg = *cfg_ptr;
    spi_ptr->initialized = true;
    return VSF_ERR_NONE;
}

static void __vsf_sim_spi_fini(vsf_sim_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    spi_ptr->enabled = false;
    spi_ptr->initialized = false;
    spi_ptr->xfer.active = false;
}

static vsf_err_t __vsf_sim_spi_get_configuration(vsf_sim_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (!spi_ptr->initialized) {
        return VSF_ERR_NOT_READY;
    }
    *cfg_ptr = spi_ptr->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t __vsf_sim_spi_enable(vsf_sim_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    spi_ptr->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t __vsf_sim_spi_disable(vsf_sim_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    spi_ptr->enabled = false;
    spi_ptr->xfer.active = false;
    return fsm_rt_cpl;
}

static void __vsf_sim_spi_irq_enable(vsf_sim_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    spi_ptr->irq_mask |= irq_mask;
}

static void __vsf_sim_spi_irq_disable(vsf_sim_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    spi_ptr->irq_mask &= ~irq_mask;
}

static vsf_spi_irq_mask_t __vsf_sim_spi_irq_clear(vsf_sim_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    vsf_spi_irq_mask_t prev = spi_ptr->irq_pending & irq_mask;
    spi_ptr->irq_pending &= ~irq_mask;
    return prev;
}

static vsf_spi_status_t __vsf_sim_spi_status(vsf_sim_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    return (vsf_spi_status_t){
        .is_busy = spi_ptr->xfer.active ? 1u : 0u,
    };
}

static vsf_spi_capability_t __vsf_sim_spi_capability(vsf_sim_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    return (vsf_spi_capability_t){
        .irq_mask = VSF_SPI_IRQ_ALL_BITS_MASK,
        .support_hardware_cs = 1u,
        .support_software_cs = 1u,
        .cs_count = 1u,
        .max_clock_hz = 24000000u,
        .min_clock_hz = 100000u,
    };
}

static vsf_err_t __vsf_sim_spi_cs_active(vsf_sim_spi_t *spi_ptr, uint_fast8_t index)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_UNUSED_PARAM(index);
    if (!spi_ptr->bound || !__vsf_sim_spi_is_master(spi_ptr)) {
        return VSF_ERR_NOT_SUPPORT;
    }
    vsf_err_t err = vsf_sim_bus_ipc_lock(spi_ptr->bus);
    if (err != VSF_ERR_NONE) {
        return err;
    }
    vsf_sim_bus_spi_wire_t *wire = &spi_ptr->bus->shm->spi[spi_ptr->channel];
    if (wire->nss_active == 0u) {
        if (wire->slave_ready == 0u) {
            __vsf_sim_spi_ring_reset(&wire->mosi);
            __vsf_sim_spi_ring_reset(&wire->miso);
        }
        wire->nss_frame_seq++;
        wire->frame_clock_bytes = 0u;
        spi_ptr->stats.nss_frame_count++;
    }
    wire->nss_active = 1u;
    spi_ptr->cs_asserted = true;
    vsf_sim_bus_ipc_unlock(spi_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(spi_ptr->bus);
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_spi_cs_inactive(vsf_sim_spi_t *spi_ptr, uint_fast8_t index)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_UNUSED_PARAM(index);
    if (!spi_ptr->bound || !__vsf_sim_spi_is_master(spi_ptr)) {
        return VSF_ERR_NOT_SUPPORT;
    }
    vsf_err_t err = vsf_sim_bus_ipc_lock(spi_ptr->bus);
    if (err != VSF_ERR_NONE) {
        return err;
    }
    vsf_sim_bus_spi_wire_t *wire = &spi_ptr->bus->shm->spi[spi_ptr->channel];
    wire->nss_active = 0u;
    spi_ptr->cs_asserted = false;
    if ((wire->slave_ready == 0u) || (wire->slave_expect_seq <= wire->nss_frame_seq)) {
        __vsf_sim_spi_ring_reset(&wire->miso);
        if (wire->slave_ready == 0u) {
            __vsf_sim_spi_ring_reset(&wire->mosi);
        }
    }
    bool terminated_active = spi_ptr->xfer.active;
    if (terminated_active) {
        spi_ptr->xfer.active = false;
        spi_ptr->xfer.hw_cs_managed = false;
        spi_ptr->irq_pending |= VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL;
    }
    vsf_sim_bus_ipc_unlock(spi_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(spi_ptr->bus);
    if (terminated_active) {
        __vsf_sim_spi_deliver_irq(spi_ptr);
    }
    return VSF_ERR_NONE;
}

/* NULL-OK(out_buffer_ptr, out_offset_ptr, in_buffer_ptr, in_offset_ptr) 只读或只写时对应另一方向可为 NULL。 */
static void __vsf_sim_spi_fifo_transfer(vsf_sim_spi_t *spi_ptr, void *out_buffer_ptr, uint_fast32_t *out_offset_ptr,
                                        void *in_buffer_ptr, uint_fast32_t *in_offset_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT((out_buffer_ptr != NULL) || (in_buffer_ptr != NULL));
    if (!spi_ptr->bound || !spi_ptr->enabled || (count == 0u)) {
        return;
    }

    uint8_t unit_bytes = __vsf_sim_spi_unit_bytes(spi_ptr->cfg.mode);
    uint_fast32_t out_off = (out_offset_ptr != NULL) ? *out_offset_ptr : 0u;
    uint_fast32_t in_off = (in_offset_ptr != NULL) ? *in_offset_ptr : 0u;
    uint8_t *out_bytes = (uint8_t *)out_buffer_ptr;
    uint8_t *in_bytes = (uint8_t *)in_buffer_ptr;

    if (vsf_sim_bus_ipc_lock(spi_ptr->bus) != VSF_ERR_NONE) {
        return;
    }
    vsf_sim_bus_spi_wire_t *wire = &spi_ptr->bus->shm->spi[spi_ptr->channel];

    if (__vsf_sim_spi_is_master(spi_ptr)) {
        uint_fast32_t cur = vsf_max(out_off, in_off);
        while (cur < count) {
            for (uint8_t b = 0u; b < unit_bytes; b++) {
                uint32_t byte_idx = (uint32_t)(cur * unit_bytes + b);
                uint8_t tx_b = (out_bytes != NULL) ? out_bytes[byte_idx] : 0xFFu;
                uint8_t rx_b = 0xFFu;
                if (!__vsf_sim_spi_ring_pop(&wire->miso, &rx_b)) {
                    wire->slave_underrun_count++;
                    spi_ptr->stats.tx_underrun_count++;
                }
                __vsf_sim_spi_ring_push(&wire->mosi, tx_b, &spi_ptr->stats.rx_overflow_count);
                if (in_bytes != NULL) {
                    in_bytes[byte_idx] = rx_b;
                }
                wire->frame_clock_bytes++;
                spi_ptr->stats.tx_bytes++;
                spi_ptr->stats.rx_bytes++;
                spi_ptr->stats.clock_cycles += 8u;
            }
            cur++;
        }
        if (out_offset_ptr != NULL) {
            *out_offset_ptr = cur;
        }
        if (in_offset_ptr != NULL) {
            *in_offset_ptr = cur;
        }
    } else {
        while ((out_bytes != NULL) && (out_off < count) &&
               (wire->miso.count + unit_bytes <= VSF_SIM_BUS_HAL_CFG_SPI_WIRE_SIZE)) {
            for (uint8_t b = 0u; b < unit_bytes; b++) {
                uint32_t byte_idx = (uint32_t)(out_off * unit_bytes + b);
                __vsf_sim_spi_ring_push(&wire->miso, out_bytes[byte_idx], NULL);
                spi_ptr->stats.tx_bytes++;
            }
            out_off++;
        }
        while ((in_bytes != NULL) && (in_off < count) && (wire->mosi.count >= unit_bytes)) {
            for (uint8_t b = 0u; b < unit_bytes; b++) {
                uint32_t byte_idx = (uint32_t)(in_off * unit_bytes + b);
                uint8_t rx_b = 0u;
                (void)__vsf_sim_spi_ring_pop(&wire->mosi, &rx_b);
                in_bytes[byte_idx] = rx_b;
                spi_ptr->stats.rx_bytes++;
            }
            in_off++;
        }
        if (out_offset_ptr != NULL) {
            *out_offset_ptr = out_off;
        }
        if (in_offset_ptr != NULL) {
            *in_offset_ptr = in_off;
        }
    }

    vsf_sim_bus_ipc_unlock(spi_ptr->bus);
    vsf_sim_bus_ipc_signal_peer(spi_ptr->bus);
}

/* NULL-OK(out_buffer_ptr, in_buffer_ptr) 只读或只写时对应另一方向可为 NULL。 */
static vsf_err_t __vsf_sim_spi_request_transfer(vsf_sim_spi_t *spi_ptr, void *out_buffer_ptr, void *in_buffer_ptr,
                                                uint_fast32_t count)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    if ((out_buffer_ptr == NULL) && (in_buffer_ptr == NULL) && (count != 0u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!spi_ptr->bound || !spi_ptr->enabled || spi_ptr->xfer.active) {
        return VSF_ERR_BUSY;
    }

    spi_ptr->xfer.out_buffer = (uint8_t *)out_buffer_ptr;
    spi_ptr->xfer.in_buffer = (uint8_t *)in_buffer_ptr;
    spi_ptr->xfer.count = (uint32_t)count;
    spi_ptr->xfer.transferred = 0u;
    spi_ptr->xfer.active = true;
    spi_ptr->xfer.hw_cs_managed = false;
    spi_ptr->xfer.expect_nss_frame_seq = 0u;

    if (vsf_sim_bus_ipc_lock(spi_ptr->bus) != VSF_ERR_NONE) {
        spi_ptr->xfer.active = false;
        return VSF_ERR_IO;
    }
    vsf_sim_bus_spi_wire_t *wire = &spi_ptr->bus->shm->spi[spi_ptr->channel];

    if (__vsf_sim_spi_is_master(spi_ptr)) {
        if ((spi_ptr->cfg.mode & VSF_SPI_CS_MODE_MASK) == VSF_SPI_CS_HARDWARE_MODE) {
            if (wire->nss_active == 0u) {
                if (wire->slave_ready == 0u) {
                    __vsf_sim_spi_ring_reset(&wire->mosi);
                    __vsf_sim_spi_ring_reset(&wire->miso);
                }
                wire->nss_frame_seq++;
                wire->frame_clock_bytes = 0u;
                spi_ptr->stats.nss_frame_count++;
            }
            wire->nss_active = 1u;
            spi_ptr->cs_asserted = true;
            spi_ptr->xfer.hw_cs_managed = true;
        }
        bool signal_peer = false;
        __vsf_sim_spi_step_master(spi_ptr, &signal_peer);
        vsf_sim_bus_ipc_unlock(spi_ptr->bus);
        if (signal_peer) {
            vsf_sim_bus_ipc_signal_peer(spi_ptr->bus);
        }
        __vsf_sim_spi_deliver_irq(spi_ptr);
    } else {
        if ((wire->nss_active == 0u) && (wire->slave_ready == 0u)) {
            __vsf_sim_spi_ring_reset(&wire->mosi);
        }
        __vsf_sim_spi_ring_reset(&wire->miso);
        uint32_t expect_seq = ((wire->nss_active != 0u) && (wire->frame_clock_bytes == 0u))
                                  ? wire->nss_frame_seq
                                  : (wire->nss_frame_seq + 1u);
        wire->slave_expect_seq = expect_seq;
        spi_ptr->xfer.expect_nss_frame_seq = expect_seq;
        uint8_t unit_bytes = __vsf_sim_spi_unit_bytes(spi_ptr->cfg.mode);
        uint32_t total_bytes = spi_ptr->xfer.count * unit_bytes;
        for (uint32_t i = 0u; i < total_bytes; i++) {
            uint8_t b = (spi_ptr->xfer.out_buffer != NULL) ? spi_ptr->xfer.out_buffer[i] : 0xFFu;
            __vsf_sim_spi_ring_push(&wire->miso, b, NULL);
            spi_ptr->stats.tx_bytes++;
        }
        wire->slave_ready = 1u;
        __vsf_sim_spi_step_slave(spi_ptr);
        vsf_sim_bus_ipc_unlock(spi_ptr->bus);
        vsf_sim_bus_ipc_signal_peer(spi_ptr->bus);
        __vsf_sim_spi_deliver_irq(spi_ptr);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_spi_cancel_transfer(vsf_sim_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    if (!__vsf_sim_spi_is_master(spi_ptr) && spi_ptr->bound && spi_ptr->xfer.active &&
        (vsf_sim_bus_ipc_lock(spi_ptr->bus) == VSF_ERR_NONE)) {
        vsf_sim_bus_spi_wire_t *wire = &spi_ptr->bus->shm->spi[spi_ptr->channel];
        uint32_t total_bytes = spi_ptr->xfer.count * __vsf_sim_spi_unit_bytes(spi_ptr->cfg.mode);
        if ((wire->mosi.count > 0u) || (wire->miso.count < total_bytes)) {
            vsf_sim_bus_ipc_unlock(spi_ptr->bus);
            return VSF_ERR_BUSY;
        }
        __vsf_sim_spi_ring_reset(&wire->miso);
        wire->slave_ready = 0u;
        vsf_sim_bus_ipc_unlock(spi_ptr->bus);
    }
    spi_ptr->xfer.active = false;
    return VSF_ERR_NONE;
}

/* NULL-OK(sent_count, received_count) 不需读取某方向计数时可为 NULL。 */
static void __vsf_sim_spi_get_transferred_count(vsf_sim_spi_t *spi_ptr, uint_fast32_t *sent_count,
                                                uint_fast32_t *received_count)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    if (sent_count != NULL) {
        *sent_count = spi_ptr->xfer.transferred;
    }
    if (received_count != NULL) {
        *received_count = spi_ptr->xfer.transferred;
    }
}

/* NULL-OK(param) param 按具体控制命令语义可为 NULL。 */
static vsf_err_t __vsf_sim_spi_ctrl(vsf_sim_spi_t *spi_ptr, vsf_spi_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

#endif

#endif
