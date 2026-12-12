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

#if VSF_HAL_USE_WDT == ENABLED

#include "hal/vsf_hal.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"

/*
 * Hardware Capabilities:
 * - ESP-IDF Task Watchdog Timer (TWDT) backed by TG0 MWDT0, supporting multiple
 *   subscribed users with shared timeout supervision.
 * Implemented Scope:
 * - init, fini, get_configuration, enable, disable, capability, feed, and
 *   timeout/early-wakeup callback dispatch via esp_timer.
 * TODO Gaps:
 * - Hardware MWDT pre-warning interrupt is not directly exposed by esp_task_wdt;
 *   user ISR callback is dispatched via esp_timer without triggering SoC panic.
 */

/*============================ MACROS ========================================*/

#ifndef VSF_HW_WDT_CFG_MULTI_CLASS
#define VSF_HW_WDT_CFG_MULTI_CLASS VSF_WDT_CFG_MULTI_CLASS
#endif

#define VSF_WDT_CFG_IMP_PREFIX        vsf_hw
#define VSF_WDT_CFG_IMP_UPCASE_PREFIX VSF_HW

#define __VSF_HW_WDT_MAX_TIMEOUT_MS   60000UL
#define __VSF_HW_WDT_NOTIFY_DELAY_US  10000ULL

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) {
#if VSF_HW_WDT_CFG_MULTI_CLASS == ENABLED
    vsf_wdt_t vsf_wdt;
#endif
    vsf_wdt_cfg_t cfg;
    esp_task_wdt_user_handle_t twdt_user;
    esp_timer_handle_t notify_timer;
    struct {
        bool is_initialized;
        bool is_enabled;
        bool owns_twdt_init;
    } state;
} VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t);

/*============================ PROTOTYPES ====================================*/

static void __vsf_hw_wdt_notify_cb(void *arg);
static void __vsf_hw_wdt_teardown(vsf_hw_wdt_t *wdt_ptr);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_wdt_notify_cb(void *arg)
{
    vsf_hw_wdt_t *wdt_ptr = (vsf_hw_wdt_t *)arg;
    if ((wdt_ptr == NULL) || !wdt_ptr->state.is_enabled) {
        return;
    }
    if (wdt_ptr->cfg.isr.handler_fn != NULL) {
        wdt_ptr->cfg.isr.handler_fn(wdt_ptr->cfg.isr.target_ptr, (vsf_wdt_t *)wdt_ptr);
    }
}

static void __vsf_hw_wdt_teardown(vsf_hw_wdt_t *wdt_ptr)
{
    if (wdt_ptr->notify_timer != NULL) {
        (void)esp_timer_stop(wdt_ptr->notify_timer);
        (void)esp_timer_delete(wdt_ptr->notify_timer);
        wdt_ptr->notify_timer = NULL;
    }
    if (wdt_ptr->twdt_user != NULL) {
        (void)esp_task_wdt_delete_user(wdt_ptr->twdt_user);
        wdt_ptr->twdt_user = NULL;
    }
    if (wdt_ptr->state.owns_twdt_init) {
        (void)esp_task_wdt_deinit();
        wdt_ptr->state.owns_twdt_init = false;
    }
    wdt_ptr->state.is_enabled = false;
    wdt_ptr->state.is_initialized = false;
}

vsf_err_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_init)(VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) * wdt_ptr,
                                                          vsf_wdt_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != wdt_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if ((cfg_ptr->max_ms == 0u) || (cfg_ptr->max_ms > __VSF_HW_WDT_MAX_TIMEOUT_MS)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if ((cfg_ptr->mode & ~VSF_WDT_MODE_ALL_BITS_MASK) != 0) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    __vsf_hw_wdt_teardown(wdt_ptr);

    if (esp_task_wdt_status(NULL) == ESP_ERR_INVALID_STATE) {
        esp_task_wdt_config_t twdt_cfg = {
            .timeout_ms = cfg_ptr->max_ms,
            .idle_core_mask = 0u,
            .trigger_panic = false,
        };
        if (esp_task_wdt_init(&twdt_cfg) == ESP_OK) {
            wdt_ptr->state.owns_twdt_init = true;
        }
    }

    const esp_timer_create_args_t timer_args = {
        .callback = __vsf_hw_wdt_notify_cb,
        .arg = wdt_ptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "vsf_wdt",
        .skip_unhandled_events = false,
    };
    if (esp_timer_create(&timer_args, &wdt_ptr->notify_timer) != ESP_OK) {
        wdt_ptr->notify_timer = NULL;
        __vsf_hw_wdt_teardown(wdt_ptr);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    wdt_ptr->cfg = *cfg_ptr;
    wdt_ptr->state.is_initialized = true;
    wdt_ptr->state.is_enabled = false;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_fini)(VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) * wdt_ptr)
{
    VSF_HAL_ASSERT(NULL != wdt_ptr);
    __vsf_hw_wdt_teardown(wdt_ptr);
}

vsf_err_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX,
                       _wdt_get_configuration)(VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) * wdt_ptr,
                                               vsf_wdt_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != wdt_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = wdt_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_enable)(VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) * wdt_ptr)
{
    VSF_HAL_ASSERT(NULL != wdt_ptr);
    if (!wdt_ptr->state.is_initialized) {
        return fsm_rt_err;
    }

    if (wdt_ptr->twdt_user == NULL) {
        esp_err_t err = esp_task_wdt_add_user("vsf_hw_wdt", &wdt_ptr->twdt_user);
        if (err != ESP_OK) {
            wdt_ptr->twdt_user = NULL;
        }
    }

    wdt_ptr->state.is_enabled = true;
    if ((wdt_ptr->notify_timer != NULL) && (wdt_ptr->cfg.isr.handler_fn != NULL)) {
        uint64_t delay_us = (uint64_t)wdt_ptr->cfg.max_ms * 1000ULL;
        if (delay_us > __VSF_HW_WDT_NOTIFY_DELAY_US) {
            delay_us = __VSF_HW_WDT_NOTIFY_DELAY_US;
        }
        (void)esp_timer_stop(wdt_ptr->notify_timer);
        (void)esp_timer_start_once(wdt_ptr->notify_timer, delay_us);
    }
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_disable)(VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) * wdt_ptr)
{
    VSF_HAL_ASSERT(NULL != wdt_ptr);
    wdt_ptr->state.is_enabled = false;
    if (wdt_ptr->notify_timer != NULL) {
        (void)esp_timer_stop(wdt_ptr->notify_timer);
    }
    if (wdt_ptr->twdt_user != NULL) {
        (void)esp_task_wdt_delete_user(wdt_ptr->twdt_user);
        wdt_ptr->twdt_user = NULL;
    }
    return fsm_rt_cpl;
}

vsf_wdt_capability_t VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX,
                                  _wdt_capability)(VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) * wdt_ptr)
{
    VSF_HAL_ASSERT(NULL != wdt_ptr);
    return (vsf_wdt_capability_t){
        .support_early_wakeup = 1u,
        .support_reset_none = 1u,
        .support_reset_cpu = 1u,
        .support_reset_soc = 1u,
        .support_disable = 1u,
        .support_min_timeout = 0u,
        .max_timeout_ms = __VSF_HW_WDT_MAX_TIMEOUT_MS,
    };
}

void VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_feed)(VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t) * wdt_ptr)
{
    VSF_HAL_ASSERT(NULL != wdt_ptr);
    if (wdt_ptr->twdt_user != NULL) {
        (void)esp_task_wdt_reset_user(wdt_ptr->twdt_user);
    }
    if (wdt_ptr->notify_timer != NULL) {
        (void)esp_timer_stop(wdt_ptr->notify_timer);
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_WDT_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_WDT_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED

// clang-format off
#define VSF_WDT_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt_t)                                \
    VSF_MCONNECT(VSF_WDT_CFG_IMP_PREFIX, _wdt, __IDX) = {                       \
        __HAL_OP};
// clang-format on

#include "hal/driver/common/wdt/wdt_template.inc"

#endif  // VSF_HAL_USE_WDT
/* EOF */
