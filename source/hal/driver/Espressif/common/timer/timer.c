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

#if VSF_HAL_USE_TIMER == ENABLED

#include "hal/vsf_hal.h"
#include "driver/gptimer.h"

/*
 * Hardware Capabilities:
 * - ESP32 GPTimer (Timer Group 0 & 1): up to 4 independent 64-bit hardware timers
 *   with APB_CLK (80 MHz) source and 16-bit prescaler.
 * Implemented Scope:
 * - init, fini, get_configuration, enable, disable, irq_enable, irq_disable,
 *   irq_clear, status, capability, set_period, get_counter, set_counter,
 *   and periodic overflow/alarm callback via gptimer_register_event_callbacks.
 * TODO Gaps:
 * - Hardware PWM / Output Compare / Input Capture / Encoder channel sub-modes
 *   (not exposed by ESP-IDF gptimer; use dedicated LEDC/MCPWM/PCNT drivers).
 */

/*============================ MACROS ========================================*/

#ifndef VSF_HW_TIMER_CFG_MULTI_CLASS
#define VSF_HW_TIMER_CFG_MULTI_CLASS VSF_TIMER_CFG_MULTI_CLASS
#endif

#define VSF_TIMER_CFG_IMP_PREFIX          vsf_hw
#define VSF_TIMER_CFG_IMP_UPCASE_PREFIX   VSF_HW

#define __VSF_HW_TIMER_SUPPORTED_IRQ_MASK VSF_TIMER_IRQ_MASK_OVERFLOW
#define __VSF_HW_TIMER_MIN_RESOLUTION_HZ  1250UL
#define __VSF_HW_TIMER_MAX_RESOLUTION_HZ  40000000UL

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) {
#if VSF_HW_TIMER_CFG_MULTI_CLASS == ENABLED
    vsf_timer_t vsf_timer;
#endif
    gptimer_handle_t handle;
    vsf_timer_cfg_t cfg;
    vsf_timer_irq_mask_t irq_mask;
    volatile uint32_t pending_irq;
    struct {
        bool is_initialized;
        bool is_enabled;
        bool is_started;
    } state;
} VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t);

/*============================ PROTOTYPES ====================================*/

static bool __vsf_hw_timer_on_alarm(gptimer_handle_t timer, const gptimer_alarm_event_data_t *edata, void *user_data);
static void __vsf_hw_timer_teardown(vsf_hw_timer_t *timer_ptr);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static bool __vsf_hw_timer_on_alarm(gptimer_handle_t timer, const gptimer_alarm_event_data_t *edata, void *user_data)
{
    VSF_UNUSED_PARAM(timer);
    VSF_UNUSED_PARAM(edata);
    vsf_hw_timer_t *timer_ptr = (vsf_hw_timer_t *)user_data;
    if (timer_ptr == NULL) {
        return false;
    }

    vsf_protect_t orig = vsf_protect_int();
    if ((timer_ptr->irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0) {
        timer_ptr->pending_irq |= VSF_TIMER_IRQ_MASK_OVERFLOW;
        if (timer_ptr->cfg.isr.handler_fn != NULL) {
            uintptr_t irq_state = vsf_hal_irq_enter();
            timer_ptr->cfg.isr.handler_fn(timer_ptr->cfg.isr.target_ptr, (vsf_timer_t *)timer_ptr,
                                          VSF_TIMER_IRQ_MASK_OVERFLOW);
            vsf_hal_irq_leave(irq_state);
        }
    }
    vsf_unprotect_int(orig);
    return false;
}

static void __vsf_hw_timer_teardown(vsf_hw_timer_t *timer_ptr)
{
    if (timer_ptr->handle != NULL) {
        if (timer_ptr->state.is_started) {
            (void)gptimer_stop(timer_ptr->handle);
            timer_ptr->state.is_started = false;
        }
        if (timer_ptr->state.is_enabled) {
            (void)gptimer_disable(timer_ptr->handle);
            timer_ptr->state.is_enabled = false;
        }
        (void)gptimer_del_timer(timer_ptr->handle);
        timer_ptr->handle = NULL;
    }
    timer_ptr->state.is_initialized = false;
    timer_ptr->irq_mask = 0u;
    timer_ptr->pending_irq = 0u;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                       _timer_init)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr,
                                    vsf_timer_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if ((cfg_ptr->freq < __VSF_HW_TIMER_MIN_RESOLUTION_HZ) || (cfg_ptr->freq > __VSF_HW_TIMER_MAX_RESOLUTION_HZ)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    __vsf_hw_timer_teardown(timer_ptr);

    gptimer_config_t gt_cfg = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = cfg_ptr->freq,
        .intr_priority = 0,
    };
    esp_err_t err = gptimer_new_timer(&gt_cfg, &timer_ptr->handle);
    if (err != ESP_OK) {
        timer_ptr->handle = NULL;
        if (err == ESP_ERR_INVALID_ARG) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        if ((err == ESP_ERR_NO_MEM) || (err == ESP_ERR_NOT_FOUND)) {
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }
        return VSF_ERR_FAIL;
    }

    gptimer_event_callbacks_t cbs = {
        .on_alarm = __vsf_hw_timer_on_alarm,
    };
    err = gptimer_register_event_callbacks(timer_ptr->handle, &cbs, timer_ptr);
    if (err != ESP_OK) {
        __vsf_hw_timer_teardown(timer_ptr);
        return VSF_ERR_FAIL;
    }

    err = gptimer_enable(timer_ptr->handle);
    if (err != ESP_OK) {
        __vsf_hw_timer_teardown(timer_ptr);
        return VSF_ERR_FAIL;
    }

    timer_ptr->cfg = *cfg_ptr;
    timer_ptr->state.is_enabled = true;
    timer_ptr->state.is_initialized = true;
    timer_ptr->state.is_started = false;
    timer_ptr->pending_irq = 0u;

    if (cfg_ptr->period > 0u) {
        gptimer_alarm_config_t alarm_cfg = {
            .alarm_count = (uint64_t)cfg_ptr->period,
            .reload_count = 0ULL,
            .flags.auto_reload_on_alarm = 1u,
        };
        if (gptimer_set_alarm_action(timer_ptr->handle, &alarm_cfg) != ESP_OK) {
            __vsf_hw_timer_teardown(timer_ptr);
            return VSF_ERR_FAIL;
        }
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_fini)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    __vsf_hw_timer_teardown(timer_ptr);
    timer_ptr->irq_mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                       _timer_get_configuration)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr,
                                                 vsf_timer_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = timer_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                      _timer_enable)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    if (!timer_ptr->state.is_initialized || (timer_ptr->handle == NULL)) {
        return fsm_rt_err;
    }
    if (!timer_ptr->state.is_started) {
        (void)gptimer_set_raw_count(timer_ptr->handle, 0ULL);
        if (timer_ptr->cfg.period > 0u) {
            gptimer_alarm_config_t alarm_cfg = {
                .alarm_count = (uint64_t)timer_ptr->cfg.period,
                .reload_count = 0ULL,
                .flags.auto_reload_on_alarm = 1u,
            };
            (void)gptimer_set_alarm_action(timer_ptr->handle, &alarm_cfg);
        }
        if (gptimer_start(timer_ptr->handle) != ESP_OK) {
            return fsm_rt_err;
        }
        timer_ptr->state.is_started = true;
    }
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                      _timer_disable)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    if (timer_ptr->state.is_started && (timer_ptr->handle != NULL)) {
        (void)gptimer_stop(timer_ptr->handle);
        timer_ptr->state.is_started = false;
    }
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                  _timer_irq_enable)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr,
                                     vsf_timer_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    vsf_protect_t orig = vsf_protect_int();
    timer_ptr->irq_mask |= (irq_mask & __VSF_HW_TIMER_SUPPORTED_IRQ_MASK);
    vsf_unprotect_int(orig);
}

void VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                  _timer_irq_disable)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr,
                                      vsf_timer_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    vsf_protect_t orig = vsf_protect_int();
    timer_ptr->irq_mask &= ~irq_mask;
    vsf_unprotect_int(orig);
}

vsf_timer_irq_mask_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                                  _timer_irq_clear)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr,
                                                    vsf_timer_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    vsf_protect_t orig = vsf_protect_int();
    uint32_t prev = timer_ptr->pending_irq & irq_mask;
    timer_ptr->pending_irq &= ~prev;
    vsf_unprotect_int(orig);
    return (vsf_timer_irq_mask_t)prev;
}

vsf_timer_status_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                                _timer_status)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    return (vsf_timer_status_t){
        .value = timer_ptr->state.is_started ? 1u : 0u,
    };
}

vsf_timer_capability_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                                    _timer_capability)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    return (vsf_timer_capability_t){
        .irq_mask = VSF_TIMER_IRQ_MASK_OVERFLOW,
        .timer_bitlen = 32u,
        .channel_cnt = 1u,
        .support_pwm = 0u,
        .support_output_compare = 0u,
        .support_input_capture = 0u,
        .support_one_pulse = 0u,
    };
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                       _timer_set_period)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr, uint32_t period)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    if (period == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    timer_ptr->cfg.period = period;
    if (timer_ptr->handle != NULL) {
        uint64_t cur_cnt = 0ULL;
        if ((gptimer_get_raw_count(timer_ptr->handle, &cur_cnt) == ESP_OK) && (cur_cnt >= (uint64_t)period)) {
            (void)gptimer_set_raw_count(timer_ptr->handle, 0ULL);
        }
        gptimer_alarm_config_t alarm_cfg = {
            .alarm_count = (uint64_t)period,
            .reload_count = 0ULL,
            .flags.auto_reload_on_alarm = 1u,
        };
        if (gptimer_set_alarm_action(timer_ptr->handle, &alarm_cfg) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
    }
    return VSF_ERR_NONE;
}

uint32_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                      _timer_get_counter)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    if (timer_ptr->handle == NULL) {
        return 0u;
    }
    uint64_t raw_cnt = 0ULL;
    if (gptimer_get_raw_count(timer_ptr->handle, &raw_cnt) != ESP_OK) {
        return 0u;
    }
    return (uint32_t)raw_cnt;
}

vsf_err_t VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX,
                       _timer_set_counter)(VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t) * timer_ptr, uint32_t value,
                                           vsf_timer_set_counter_mode_t mode)
{
    VSF_HAL_ASSERT(NULL != timer_ptr);
    VSF_UNUSED_PARAM(mode);
    if (timer_ptr->handle == NULL) {
        return VSF_ERR_NOT_READY;
    }
    return (gptimer_set_raw_count(timer_ptr->handle, (uint64_t)value) == ESP_OK) ? VSF_ERR_NONE : VSF_ERR_FAIL;
}

/*============================ INCLUDES ======================================*/

#define VSF_TIMER_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_STATUS            ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_GET_COUNTER       ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_SET_COUNTER       ENABLED

// clang-format off
#define VSF_TIMER_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer_t)                            \
    VSF_MCONNECT(VSF_TIMER_CFG_IMP_PREFIX, _timer, __IDX) = {                   \
        __HAL_OP};
// clang-format on

#include "hal/driver/common/timer/timer_template.inc"

#endif  // VSF_HAL_USE_TIMER
/* EOF */
