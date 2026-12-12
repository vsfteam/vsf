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

#ifndef __VSF_SIM_I2C_H__
#define __VSF_SIM_I2C_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#include "./vsf_sim_bus_ipc.h"

#if VSF_HAL_USE_I2C == ENABLED
#include "hal/driver/common/template/vsf_template_i2c.h"
#endif

#if defined(__VSF_SIM_I2C_CLASS_IMPLEMENT)
#define __VSF_CLASS_IMPLEMENT__
#elif defined(__VSF_SIM_I2C_CLASS_INHERIT__)
#define __VSF_CLASS_INHERIT__
#endif
#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_HAL_USE_I2C == ENABLED

typedef struct vsf_sim_i2c_stats_t {
    uint64_t tx_bytes;
    uint64_t rx_bytes;
    uint32_t tx_transactions;
    uint32_t rx_transactions;
    uint32_t addr_nack_count;
    uint32_t data_nack_count;
    uint32_t clock_stretch_count;
    uint32_t timeout_count;
} vsf_sim_i2c_stats_t;

// clang-format off
vsf_declare_class(vsf_sim_i2c_t)

vsf_class(vsf_sim_i2c_t) {
    public_member(
        vsf_i2c_t vsf_i2c;
    )
    private_member(
        vsf_sim_bus_ipc_t *bus;
        uint8_t channel;
        bool bound;
        bool initialized;
        bool enabled;
        bool throttle_enabled;
        vsf_i2c_cfg_t cfg;
        vsf_i2c_irq_mask_t irq_mask;
        vsf_i2c_irq_mask_t irq_pending;
        uint64_t local_time_ns;
        uint64_t timeout_ns;
        uint64_t stretch_duration_ns;
        struct {
            uint16_t address;
            vsf_i2c_cmd_t cmd;
            uint16_t count;
            uint16_t transferred;
            uint8_t *buffer;
            uint64_t start_ns;
            uint64_t complete_ns;
            bool active;
            bool dispatched;
        } master_xfer;
        struct {
            uint16_t count;
            uint16_t transferred;
            uint8_t *buffer;
            bool active;
        } slave_tx;
        struct {
            uint16_t count;
            uint16_t transferred;
            uint8_t *buffer;
            bool active;
        } slave_rx;
        bool last_slave_tx;
        vsf_sim_i2c_stats_t stats;
    )
};
// clang-format on

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_sim_i2c_bind(vsf_sim_i2c_t *i2c_ptr, vsf_sim_bus_ipc_t *bus, uint8_t channel);
extern void vsf_sim_i2c_set_throttle(vsf_sim_i2c_t *i2c_ptr, bool enabled);
extern void vsf_sim_i2c_set_timeout_ns(vsf_sim_i2c_t *i2c_ptr, uint64_t timeout_ns);
extern void vsf_sim_i2c_set_clock_stretch(vsf_sim_i2c_t *i2c_ptr, uint64_t stretch_ns);
extern void vsf_sim_i2c_inject_nack(vsf_sim_i2c_t *i2c_ptr, bool addr_nack, uint16_t data_nack_after);
extern void vsf_sim_i2c_poll(vsf_sim_i2c_t *i2c_ptr, uint64_t delta_ns);
extern void vsf_sim_i2c_stats_get(const vsf_sim_i2c_t *i2c_ptr, vsf_sim_i2c_stats_t *stats_out);

#endif

#ifdef __cplusplus
}
#endif

#undef __VSF_SIM_I2C_CLASS_IMPLEMENT
#undef __VSF_SIM_I2C_CLASS_INHERIT__

#endif

#endif
