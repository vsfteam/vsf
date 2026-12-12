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

#ifndef __VSF_SIM_EXTI_H__
#define __VSF_SIM_EXTI_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#include "./vsf_sim_bus_ipc.h"

#if VSF_HAL_USE_EXTI == ENABLED
#include "hal/driver/common/template/vsf_template_exti.h"
#endif

#if defined(__VSF_SIM_EXTI_CLASS_IMPLEMENT)
#define __VSF_CLASS_IMPLEMENT__
#elif defined(__VSF_SIM_EXTI_CLASS_INHERIT__)
#define __VSF_CLASS_INHERIT__
#endif
#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_SIM_EXTI_CHANNEL_COUNT 32u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_HAL_USE_EXTI == ENABLED

typedef struct vsf_sim_exti_stats_t {
    uint32_t edge_irq_count;
    uint32_t level_irq_count;
    uint32_t sw_trigger_count;
} vsf_sim_exti_stats_t;

// clang-format off
vsf_declare_class(vsf_sim_exti_t)

vsf_class(vsf_sim_exti_t) {
    public_member(
        vsf_exti_t vsf_exti;
    )
    private_member(
        vsf_sim_bus_ipc_t *bus;
        bool bound;
        bool initialized;
        bool has_sampled;
        vsf_exti_channel_mask_t enable_mask;
        vsf_exti_channel_mask_t status_mask;
        vsf_exti_channel_mask_t sw_pending_mask;
        vsf_exti_channel_mask_t last_sampled_level;
        vsf_exti_channel_cfg_t channels[VSF_SIM_EXTI_CHANNEL_COUNT];
        vsf_sim_exti_stats_t stats;
    )
};
// clang-format on

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_sim_exti_bind(vsf_sim_exti_t *exti_ptr, vsf_sim_bus_ipc_t *bus);
extern void vsf_sim_exti_poll(vsf_sim_exti_t *exti_ptr);
extern void vsf_sim_exti_stats_get(const vsf_sim_exti_t *exti_ptr, vsf_sim_exti_stats_t *stats_out);

#endif

#ifdef __cplusplus
}
#endif

#undef __VSF_SIM_EXTI_CLASS_IMPLEMENT
#undef __VSF_SIM_EXTI_CLASS_INHERIT__

#endif

#endif
