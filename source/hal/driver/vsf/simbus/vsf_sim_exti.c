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

#define __VSF_SIM_EXTI_CLASS_IMPLEMENT
#include "./vsf_sim_exti.h"

#if VSF_HAL_USE_EXTI == ENABLED

#include <string.h>

/*============================ MACROS ========================================*/

#if VSF_EXTI_CFG_MULTI_CLASS == ENABLED
#undef __VSF_HAL_TEMPLATE_API
#define __VSF_HAL_TEMPLATE_API VSF_HAL_TEMPLATE_API_OP
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_sim_exti_dispatch(vsf_sim_exti_t *exti_ptr);
static vsf_err_t __vsf_sim_exti_init(vsf_sim_exti_t *exti_ptr);
static void __vsf_sim_exti_fini(vsf_sim_exti_t *exti_ptr);
static vsf_exti_status_t __vsf_sim_exti_status(vsf_sim_exti_t *exti_ptr);
static vsf_exti_capability_t __vsf_sim_exti_capability(vsf_sim_exti_t *exti_ptr);
static vsf_err_t __vsf_sim_exti_trigger(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask);
static vsf_err_t __vsf_sim_exti_config_channels(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask,
                                                vsf_exti_channel_cfg_t *cfg_ptr);
static vsf_err_t __vsf_sim_exti_irq_enable(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask);
static vsf_err_t __vsf_sim_exti_irq_disable(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask);
static vsf_exti_channel_mask_t __vsf_sim_exti_irq_clear(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask);
/* NULL-OK(param) param 按具体控制命令语义可为 NULL。 */
static vsf_err_t __vsf_sim_exti_ctrl(vsf_sim_exti_t *exti_ptr, vsf_exti_ctrl_t ctrl, void *param);

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_EXTI_CFG_MULTI_CLASS == ENABLED
static const vsf_exti_op_t __vsf_sim_exti_op = { VSF_EXTI_APIS(__vsf_sim_exti) };
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_sim_exti_dispatch(vsf_sim_exti_t *exti_ptr)
{
    vsf_exti_channel_mask_t active = exti_ptr->status_mask & exti_ptr->enable_mask;
    if (active == 0u) {
        return;
    }
    for (uint32_t ch = 0u; ch < VSF_SIM_EXTI_CHANNEL_COUNT; ch++) {
        vsf_exti_channel_mask_t bit = (vsf_exti_channel_mask_t)1u << ch;
        if ((active & bit) == 0u) {
            continue;
        }
        vsf_exti_channel_cfg_t *ch_cfg = &exti_ptr->channels[ch];
        exti_ptr->status_mask &= ~bit;
        if (ch_cfg->handler_fn != NULL) {
            ch_cfg->handler_fn(ch_cfg->target_ptr, &exti_ptr->vsf_exti, bit);
        }
    }
}

vsf_err_t vsf_sim_exti_bind(vsf_sim_exti_t *exti_ptr, vsf_sim_bus_ipc_t *bus)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    VSF_HAL_ASSERT(bus != NULL);
    if (bus->shm == NULL) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    memset(exti_ptr, 0, sizeof(*exti_ptr));
#if VSF_EXTI_CFG_MULTI_CLASS == ENABLED
    exti_ptr->vsf_exti.op = &__vsf_sim_exti_op;
#endif
    exti_ptr->bus = bus;
    exti_ptr->bound = true;
    return VSF_ERR_NONE;
}

void vsf_sim_exti_poll(vsf_sim_exti_t *exti_ptr)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    if (!exti_ptr->initialized) {
        return;
    }
    uint32_t level = 0u;
    if (exti_ptr->bound && (exti_ptr->bus != NULL) && (exti_ptr->bus->shm != NULL)) {
        if (vsf_sim_bus_ipc_lock(exti_ptr->bus) != VSF_ERR_NONE) {
            return;
        }
        level = exti_ptr->bus->shm->gpio.resolved_level;
        vsf_sim_bus_ipc_unlock(exti_ptr->bus);
    }
    uint32_t prev = exti_ptr->has_sampled ? (uint32_t)exti_ptr->last_sampled_level : level;
    for (uint32_t ch = 0u; ch < VSF_SIM_EXTI_CHANNEL_COUNT; ch++) {
        uint32_t bit = 1u << ch;
        bool is_sw = (exti_ptr->sw_pending_mask & (vsf_exti_channel_mask_t)bit) != 0u;
        if (is_sw) {
            exti_ptr->sw_pending_mask &= ~(vsf_exti_channel_mask_t)bit;
            exti_ptr->status_mask |= (vsf_exti_channel_mask_t)bit;
            continue;
        }
        bool prev_high = (prev & bit) != 0u;
        bool now_high = (level & bit) != 0u;
        vsf_exti_mode_t mode = exti_ptr->channels[ch].mode;
        bool edge_hit = false;
        bool level_hit = false;
        switch (mode) {
        case VSF_EXTI_MODE_RISING:
            edge_hit = exti_ptr->has_sampled && !prev_high && now_high;
            break;
        case VSF_EXTI_MODE_FALLING:
            edge_hit = exti_ptr->has_sampled && prev_high && !now_high;
            break;
        case VSF_EXTI_MODE_RISING_FALLING:
            edge_hit = exti_ptr->has_sampled && (prev_high != now_high);
            break;
        case VSF_EXTI_MODE_LOW_LEVEL:
            level_hit = !now_high;
            break;
        case VSF_EXTI_MODE_HIGH_LEVEL:
            level_hit = now_high;
            break;
        default:
            break;
        }
        if (edge_hit) {
            exti_ptr->status_mask |= (vsf_exti_channel_mask_t)bit;
            if ((exti_ptr->enable_mask & (vsf_exti_channel_mask_t)bit) != 0u) {
                exti_ptr->stats.edge_irq_count++;
            }
        } else if (level_hit) {
            exti_ptr->status_mask |= (vsf_exti_channel_mask_t)bit;
            if ((exti_ptr->enable_mask & (vsf_exti_channel_mask_t)bit) != 0u) {
                exti_ptr->stats.level_irq_count++;
            }
        }
    }
    exti_ptr->last_sampled_level = (vsf_exti_channel_mask_t)level;
    exti_ptr->has_sampled = true;
    __vsf_sim_exti_dispatch(exti_ptr);
}

void vsf_sim_exti_stats_get(const vsf_sim_exti_t *exti_ptr, vsf_sim_exti_stats_t *stats_out)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    VSF_HAL_ASSERT(stats_out != NULL);
    *stats_out = exti_ptr->stats;
}

static vsf_err_t __vsf_sim_exti_init(vsf_sim_exti_t *exti_ptr)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
#if VSF_EXTI_CFG_MULTI_CLASS == ENABLED
    exti_ptr->vsf_exti.op = &__vsf_sim_exti_op;
#endif
    exti_ptr->initialized = true;
    exti_ptr->status_mask = 0u;
    exti_ptr->sw_pending_mask = 0u;
    exti_ptr->has_sampled = false;
    if (exti_ptr->bound && (exti_ptr->bus != NULL) && (exti_ptr->bus->shm != NULL)) {
        if (vsf_sim_bus_ipc_lock(exti_ptr->bus) == VSF_ERR_NONE) {
            exti_ptr->last_sampled_level = (vsf_exti_channel_mask_t)exti_ptr->bus->shm->gpio.resolved_level;
            exti_ptr->has_sampled = true;
            vsf_sim_bus_ipc_unlock(exti_ptr->bus);
        }
    }
    return VSF_ERR_NONE;
}

static void __vsf_sim_exti_fini(vsf_sim_exti_t *exti_ptr)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    exti_ptr->initialized = false;
    exti_ptr->enable_mask = 0u;
    exti_ptr->status_mask = 0u;
    exti_ptr->sw_pending_mask = 0u;
}

static vsf_exti_status_t __vsf_sim_exti_status(vsf_sim_exti_t *exti_ptr)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    vsf_exti_status_t st = {
        .enable_mask = exti_ptr->enable_mask,
        .status_mask = exti_ptr->status_mask,
    };
    return st;
}

static vsf_exti_capability_t __vsf_sim_exti_capability(vsf_sim_exti_t *exti_ptr)
{
    VSF_UNUSED_PARAM(exti_ptr);
    vsf_exti_capability_t cap = {
        .support_level_trigger = 1u,
        .support_edge_trigger = 1u,
        .support_sw_trigger = 1u,
        .irq_num = 1u,
        .channel_mask = 0xFFFFFFFFu,
    };
    return cap;
}

static vsf_err_t __vsf_sim_exti_trigger(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    if (!exti_ptr->initialized) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    exti_ptr->sw_pending_mask |= channel_mask;
    exti_ptr->status_mask |= channel_mask;
    exti_ptr->stats.sw_trigger_count++;
    __vsf_sim_exti_dispatch(exti_ptr);
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_exti_config_channels(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask,
                                                vsf_exti_channel_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    if (channel_mask == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    for (uint32_t ch = 0u; ch < VSF_SIM_EXTI_CHANNEL_COUNT; ch++) {
        vsf_exti_channel_mask_t bit = (vsf_exti_channel_mask_t)1u << ch;
        if ((channel_mask & bit) != 0u) {
            exti_ptr->channels[ch] = *cfg_ptr;
        }
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_exti_irq_enable(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    exti_ptr->enable_mask |= channel_mask;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_sim_exti_irq_disable(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    exti_ptr->enable_mask &= ~channel_mask;
    return VSF_ERR_NONE;
}

static vsf_exti_channel_mask_t __vsf_sim_exti_irq_clear(vsf_sim_exti_t *exti_ptr, vsf_exti_channel_mask_t channel_mask)
{
    VSF_HAL_ASSERT(exti_ptr != NULL);
    vsf_exti_channel_mask_t prev = exti_ptr->status_mask & channel_mask;
    exti_ptr->status_mask &= ~channel_mask;
    return prev;
}

static vsf_err_t __vsf_sim_exti_ctrl(vsf_sim_exti_t *exti_ptr, vsf_exti_ctrl_t ctrl, void *param)
{
    VSF_UNUSED_PARAM(exti_ptr);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

#endif

#endif
