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

#ifndef __VSF_SIM_USART_H__
#define __VSF_SIM_USART_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#include "./vsf_sim_bus_ipc.h"

#if VSF_HAL_USE_USART == ENABLED
#include "hal/driver/common/template/vsf_template_usart.h"
#endif

#if defined(__VSF_SIM_USART_CLASS_IMPLEMENT)
#define __VSF_CLASS_IMPLEMENT__
#elif defined(__VSF_SIM_USART_CLASS_INHERIT__)
#define __VSF_CLASS_INHERIT__
#endif
#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_HAL_USE_USART == ENABLED

typedef struct vsf_sim_usart_stats_t {
    uint64_t tx_bytes;
    uint64_t rx_bytes;
    uint32_t rx_overflow_count;
    uint32_t frame_err_count;
    uint32_t parity_err_count;
    uint32_t cts_pause_count;
    uint32_t single_wire_pause_count;
    uint32_t peer_disconnect_count;
    uint32_t peer_restart_count;
    uint32_t break_err_count;
} vsf_sim_usart_stats_t;

// clang-format off
vsf_declare_class(vsf_sim_usart_t)

vsf_class(vsf_sim_usart_t) {
    public_member(
        vsf_usart_t vsf_usart;
    )
    private_member(
        vsf_sim_bus_ipc_t *bus;
        uint8_t channel;
        bool bound;
        bool initialized;
        bool enabled;
        bool throttle_enabled;
        bool single_wire_flow_ctrl;
        bool break_active;
        bool last_cts_ready;
        bool peer_connected;
        uint16_t rx_fifo_depth;
        uint16_t tx_fifo_depth;
        uint16_t rx_rts_threshold;
        uint32_t last_peer_break_seq;
        vsf_usart_cfg_t cfg;
        vsf_usart_irq_mask_t irq_mask;
        vsf_usart_irq_mask_t irq_pending;
        uint64_t local_time_ns;
        uint64_t prev_time_ns;
        uint64_t tx_next_ns;
        uint8_t rx_fifo[VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE];
        uint16_t rx_head;
        uint16_t rx_count;
        uint8_t tx_fifo[VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE];
        uint16_t tx_head;
        uint16_t tx_count;
        struct {
            uint8_t *buffer;
            uint32_t count;
            uint32_t transferred;
            bool active;
        } tx_req;
        struct {
            uint8_t *buffer;
            uint32_t count;
            uint32_t transferred;
            bool active;
        } rx_req;
        vsf_sim_usart_stats_t stats;
    )
};
// clang-format on

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_sim_usart_bind(vsf_sim_usart_t *usart_ptr, vsf_sim_bus_ipc_t *bus, uint8_t channel);
extern void vsf_sim_usart_set_throttle(vsf_sim_usart_t *usart_ptr, bool enabled);
extern void vsf_sim_usart_set_fifo_depth(vsf_sim_usart_t *usart_ptr, uint16_t rx_depth, uint16_t tx_depth);
extern void vsf_sim_usart_set_single_wire_flow_ctrl(vsf_sim_usart_t *usart_ptr, bool enabled);
extern void vsf_sim_usart_inject_bitflip(vsf_sim_usart_t *usart_ptr, uint32_t byte_count, uint8_t xor_mask);
extern void vsf_sim_usart_inject_error(vsf_sim_usart_t *usart_ptr, uint8_t frame_err_count, uint8_t parity_err_count);
extern void vsf_sim_usart_poll(vsf_sim_usart_t *usart_ptr, uint64_t delta_ns);
extern void vsf_sim_usart_stats_get(const vsf_sim_usart_t *usart_ptr, vsf_sim_usart_stats_t *stats_out);

#endif

#ifdef __cplusplus
}
#endif

#undef __VSF_SIM_USART_CLASS_IMPLEMENT
#undef __VSF_SIM_USART_CLASS_INHERIT__

#endif

#endif
