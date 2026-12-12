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

#ifndef __VSF_SIM_GPIO_H__
#define __VSF_SIM_GPIO_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#include "./vsf_sim_bus_ipc.h"

#if VSF_HAL_USE_GPIO == ENABLED
#include "hal/driver/common/template/vsf_template_gpio.h"
#endif

#if defined(__VSF_SIM_GPIO_CLASS_IMPLEMENT)
#define __VSF_CLASS_IMPLEMENT__
#elif defined(__VSF_SIM_GPIO_CLASS_INHERIT__)
#define __VSF_CLASS_INHERIT__
#endif
#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_SIM_GPIO_PIN_COUNT 32u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_HAL_USE_GPIO == ENABLED

typedef struct vsf_sim_gpio_stats_t {
    uint32_t write_count;
    uint32_t exti_irq_count;
} vsf_sim_gpio_stats_t;

// clang-format off
vsf_declare_class(vsf_sim_gpio_t)

vsf_class(vsf_sim_gpio_t) {
    public_member(
        vsf_gpio_t vsf_gpio;
    )
    private_member(
        vsf_sim_bus_ipc_t *bus;
        bool bound;
        bool has_sampled;
        vsf_gpio_pin_mask_t last_sampled_level;
        vsf_gpio_pin_mask_t exti_enable_mask;
        vsf_gpio_pin_mask_t exti_pending_mask;
        vsf_gpio_cfg_t pin_cfg[VSF_SIM_GPIO_PIN_COUNT];
        vsf_gpio_exti_irq_cfg_t exti_irq_cfg;
        vsf_sim_gpio_stats_t stats;
    )
};
// clang-format on

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_sim_gpio_bind(vsf_sim_gpio_t *gpio_ptr, vsf_sim_bus_ipc_t *bus);
extern void vsf_sim_gpio_poll(vsf_sim_gpio_t *gpio_ptr);
extern void vsf_sim_gpio_inject_external(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask,
                                         vsf_gpio_pin_mask_t level_mask);
extern void vsf_sim_gpio_release_external(vsf_sim_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask);
extern void vsf_sim_gpio_stats_get(const vsf_sim_gpio_t *gpio_ptr, vsf_sim_gpio_stats_t *stats_out);

#endif

#ifdef __cplusplus
}
#endif

#undef __VSF_SIM_GPIO_CLASS_IMPLEMENT
#undef __VSF_SIM_GPIO_CLASS_INHERIT__

#endif

#endif
