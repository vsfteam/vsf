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

/*
 * Implemented capabilities (AT32F43X independent WDT):
 * - init/fini, get_configuration, enable, feed, capability
 * - Reset mode (CPU/SOC reset) with programmable divider (/4../256) and 12-bit reload
 *
 * Unimplemented / hardware limitations:
 * - disable(): AT32 WDT cannot be disabled once started (returns fsm_rt_err,
 *   capability.support_disable = 0)
 * - early_wakeup: no early wakeup interrupt on independent WDT
 *   (capability.support_early_wakeup = 0)
 * - min_ms window / ctrl(): not supported on independent WDT
 */

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_WDT == ENABLED

#include "hal/vsf_hal.h"

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_WDT_CFG_MULTI_CLASS
#   define VSF_HW_WDT_CFG_MULTI_CLASS           VSF_WDT_CFG_MULTI_CLASS
#endif

#define VSF_WDT_CFG_IMP_PREFIX                  vsf_hw
#define VSF_WDT_CFG_IMP_UPCASE_PREFIX           VSF_HW

/* AT32F43X WDT clock and register constants */
#define __VSF_HW_WDT_LICK_HZ                    40000U
#define __VSF_HW_WDT_CMD_UNLOCK                 0x5555U
#define __VSF_HW_WDT_CMD_RELOAD                 0xAAAAU
#define __VSF_HW_WDT_CMD_ENABLE                 0xCCCCU
#define __VSF_HW_WDT_STS_DIVF_BIT               (1UL << 0)  /* Divider sync busy */
#define __VSF_HW_WDT_STS_RLDF_BIT               (1UL << 1)  /* Reload sync busy */
#define __VSF_HW_WDT_DIV_MIN_VAL                4U
#define __VSF_HW_WDT_DIV_IDX_MAX                6U          /* /256 */
#define __VSF_HW_WDT_RLD_MAX                    0x0FFFU
#define __VSF_HW_WDT_MAX_TIMEOUT_MS             ((0x1000ULL * 256ULL * 1000ULL) / __VSF_HW_WDT_LICK_HZ)
#define __VSF_HW_WDT_SPIN_LIMIT                 1000000U

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) {
#if VSF_HW_WDT_CFG_MULTI_CLASS == ENABLED
    vsf_wdt_t                                   vsf_wdt;
#endif
    struct {
        wdt_type                                *reg;
    } hw;
    struct {
        vsf_wdt_cfg_t                           cfg;
    } state;
} VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static uint32_t __vsf_hw_wdt_calc_timeout(uint32_t timeout_ms, uint8_t *divider_out, uint16_t *reload_out)
{
    uint64_t ticks = ((uint64_t)timeout_ms * __VSF_HW_WDT_LICK_HZ + 999ULL) / 1000ULL;
    if (ticks == 0ULL) {
        ticks = 1ULL;
    }

    for (uint8_t div_idx = 0U; div_idx <= __VSF_HW_WDT_DIV_IDX_MAX; div_idx++) {
        uint32_t div_val = __VSF_HW_WDT_DIV_MIN_VAL << div_idx;
        uint64_t reload_cnt = (ticks + div_val - 1ULL) / div_val;
        if (reload_cnt == 0ULL) {
            reload_cnt = 1ULL;
        }
        if (reload_cnt <= (__VSF_HW_WDT_RLD_MAX + 1ULL)) {
            *divider_out = div_idx;
            *reload_out = (uint16_t)(reload_cnt - 1ULL);
            return (uint32_t)((reload_cnt * div_val * 1000ULL) / __VSF_HW_WDT_LICK_HZ);
        }
    }

    *divider_out = __VSF_HW_WDT_DIV_IDX_MAX;
    *reload_out = __VSF_HW_WDT_RLD_MAX;
    return (uint32_t)__VSF_HW_WDT_MAX_TIMEOUT_MS;
}

vsf_err_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_init)(
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) *wdt_ptr,
    vsf_wdt_cfg_t *cfg_ptr
) {
    // no reset / no clock gate: AT32 WDT has no CRM gate/reset and runs from LICK
    VSF_HAL_ASSERT(wdt_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    if ((cfg_ptr->mode & VSF_WDT_MODE_RESET_MASK) == VSF_WDT_MODE_RESET_NONE) {
        return VSF_ERR_NOT_SUPPORT;
    }
    if ((cfg_ptr->mode & VSF_WDT_MODE_EARLY_WAKEUP) != 0) {
        return VSF_ERR_NOT_SUPPORT;
    }
    if (cfg_ptr->max_ms == 0U) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    // cfg_ptr->min_ms intentionally unused: independent WDT has no window lower bound
    // cfg_ptr->isr intentionally unused: independent WDT generates hardware reset only

    CRM->ctrlsts_bit.licken = 1U;
    uint32_t spin = __VSF_HW_WDT_SPIN_LIMIT;
    // Spin-wait: LICK internal 40 kHz RC startup takes < 200 us
    while ((CRM->ctrlsts_bit.lickstbl == 0U) && (spin > 0U)) {
        spin--;
    }

    uint8_t divider = 0U;
    uint16_t reload = 0U;
    uint32_t actual_ms = __vsf_hw_wdt_calc_timeout(cfg_ptr->max_ms, &divider, &reload);

    wdt_type *reg = wdt_ptr->hw.reg;
    reg->cmd = __VSF_HW_WDT_CMD_UNLOCK;

    spin = __VSF_HW_WDT_SPIN_LIMIT;
    // Spin-wait: DIVF stays 1 for ~2 LICK cycles (< 50 us) when updating prescaler
    while (((reg->sts & __VSF_HW_WDT_STS_DIVF_BIT) != 0U) && (spin > 0U)) {
        spin--;
    }
    reg->div_bit.div = divider;

    spin = __VSF_HW_WDT_SPIN_LIMIT;
    // Spin-wait: RLDF stays 1 for ~2 LICK cycles (< 50 us) when updating reload
    while (((reg->sts & __VSF_HW_WDT_STS_RLDF_BIT) != 0U) && (spin > 0U)) {
        spin--;
    }
    reg->rld = reload;
    reg->cmd = __VSF_HW_WDT_CMD_RELOAD;

    wdt_ptr->state.cfg = *cfg_ptr;
    wdt_ptr->state.cfg.max_ms = actual_ms;
    wdt_ptr->state.cfg.min_ms = 0U;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_fini)(
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) *wdt_ptr
) {
    VSF_HAL_ASSERT(wdt_ptr != NULL);
    // Hardware WDT cannot be stopped once enabled
}

vsf_err_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_get_configuration)(
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) *wdt_ptr,
    vsf_wdt_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(wdt_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    *cfg_ptr = wdt_ptr->state.cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_enable)(
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) *wdt_ptr
) {
    VSF_HAL_ASSERT(wdt_ptr != NULL);

    wdt_ptr->hw.reg->cmd = __VSF_HW_WDT_CMD_ENABLE;
    wdt_ptr->hw.reg->cmd = __VSF_HW_WDT_CMD_RELOAD;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_disable)(
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) *wdt_ptr
) {
    VSF_HAL_ASSERT(wdt_ptr != NULL);
    // AT32 independent WDT cannot be disabled in hardware once enabled
    return fsm_rt_err;
}

void VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_feed)(
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) *wdt_ptr
) {
    VSF_HAL_ASSERT(wdt_ptr != NULL);
    wdt_ptr->hw.reg->cmd = __VSF_HW_WDT_CMD_RELOAD;
}

vsf_wdt_capability_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_capability)(
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) *wdt_ptr
) {
    VSF_HAL_ASSERT(wdt_ptr != NULL);
    return (vsf_wdt_capability_t) {
        .support_early_wakeup = 0,
        .support_reset_none   = 0,
        .support_reset_cpu    = 1,
        .support_reset_soc    = 1,
        .support_disable      = 0,
        .support_min_timeout  = 0,
        .max_timeout_ms       = (uint32_t)__VSF_HW_WDT_MAX_TIMEOUT_MS,
    };
}

vsf_err_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_ctrl)(
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) *wdt_ptr,
    vsf_wdt_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(wdt_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

/*============================ INCLUDES ======================================*/

#define VSF_WDT_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_WDT_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_WDT_CFG_REIMPLEMENT_API_CTRL              ENABLED

#define VSF_WDT_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t)                                \
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt, __IDX) = {                       \
        .hw = {                                                                 \
            .reg = VSF_MCONNECT(VSF_WDT_CFG_IMP_UPCASE_PREFIX, _WDT, __IDX,     \
                                _REG),                                          \
        },                                                                      \
        __HAL_OP};
#include "hal/driver/common/wdt/wdt_template.inc"

#endif /* VSF_HAL_USE_WDT == ENABLED */
/* EOF */
