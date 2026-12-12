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

#ifndef __VSF_SIM_SPI_H__
#define __VSF_SIM_SPI_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#include "./vsf_sim_bus_ipc.h"

#if VSF_HAL_USE_SPI == ENABLED
#include "hal/driver/common/template/vsf_template_spi.h"
#endif

#if defined(__VSF_SIM_SPI_CLASS_IMPLEMENT)
#define __VSF_CLASS_IMPLEMENT__
#elif defined(__VSF_SIM_SPI_CLASS_INHERIT__)
#define __VSF_CLASS_INHERIT__
#endif
#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_HAL_USE_SPI == ENABLED

typedef struct vsf_sim_spi_stats_t {
    uint64_t tx_bytes;
    uint64_t rx_bytes;
    uint32_t tx_underrun_count;
    uint32_t rx_overflow_count;
    uint32_t nss_frame_count;
    uint32_t clock_cycles;
} vsf_sim_spi_stats_t;

// clang-format off
vsf_declare_class(vsf_sim_spi_t)

vsf_class(vsf_sim_spi_t) {
    public_member(
        vsf_spi_t vsf_spi;
    )
    private_member(
        vsf_sim_bus_ipc_t *bus;
        uint8_t channel;
        bool bound;
        bool initialized;
        bool enabled;
        bool throttle_enabled;
        bool cs_asserted;
        uint32_t last_nss_frame_seq;
        uint32_t last_seen_underruns;
        vsf_spi_cfg_t cfg;
        vsf_spi_irq_mask_t irq_mask;
        vsf_spi_irq_mask_t irq_pending;
        uint64_t local_time_ns;
        uint64_t prev_time_ns;
        uint64_t clk_next_ns;
        struct {
            uint8_t *out_buffer;
            uint8_t *in_buffer;
            uint32_t count;
            uint32_t transferred;
            uint32_t expect_nss_frame_seq;
            bool active;
            bool hw_cs_managed;
        } xfer;
        vsf_sim_spi_stats_t stats;
    )
};
// clang-format on

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_sim_spi_bind(vsf_sim_spi_t *spi_ptr, vsf_sim_bus_ipc_t *bus, uint8_t channel);
extern void vsf_sim_spi_set_throttle(vsf_sim_spi_t *spi_ptr, bool enabled);
extern void vsf_sim_spi_poll(vsf_sim_spi_t *spi_ptr, uint64_t delta_ns);
extern void vsf_sim_spi_stats_get(const vsf_sim_spi_t *spi_ptr, vsf_sim_spi_stats_t *stats_out);

#endif

#ifdef __cplusplus
}
#endif

#undef __VSF_SIM_SPI_CLASS_IMPLEMENT
#undef __VSF_SIM_SPI_CLASS_INHERIT__

#endif

#endif
