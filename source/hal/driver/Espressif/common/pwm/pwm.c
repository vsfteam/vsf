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

#if VSF_HAL_USE_PWM == ENABLED

#include "hal/vsf_hal.h"
#include "driver/ledc.h"
#include "esp_timer.h"
#include "soc/soc.h"

/*
 * Hardware Capabilities:
 * - ESP32 LEDC: 8 channels driven by 4 timers in low-speed/high-speed modes,
 *   up to 20-bit duty resolution.
 * Implemented Scope:
 * - init, fini, get_configuration, enable, disable, capability, set, get_freq,
 *   irq_enable, irq_disable, irq_clear, ctrl (VSF_HW_PWM_CTRL_SET_PINS), and
 *   one-shot wrap notification via esp_timer when VSF_PWM_IRQ_MASK_WRAP is armed.
 * TODO Gaps:
 * - Hardware LEDC peripheral has no native cycle-wrap interrupt; wrap IRQ is
 *   delivered via esp_timer (one-shot per enable/irq_enable cycle).
 */

/*============================ MACROS ========================================*/

#ifndef VSF_HW_PWM_CFG_MULTI_CLASS
#define VSF_HW_PWM_CFG_MULTI_CLASS VSF_PWM_CFG_MULTI_CLASS
#endif

#ifndef VSF_HW_PWM_CHANNEL_COUNT
#define VSF_HW_PWM_CHANNEL_COUNT 1
#endif

#define VSF_PWM_CFG_IMP_PREFIX        vsf_hw
#define VSF_PWM_CFG_IMP_UPCASE_PREFIX VSF_HW

#define __VSF_HW_PWM_MIN_FREQ_HZ      10UL
#define __VSF_HW_PWM_MAX_FREQ_HZ      40000000UL
#define __VSF_HW_PWM_WRAP_MIN_US      1000UL

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) {
#if VSF_HW_PWM_CFG_MULTI_CLASS == ENABLED
    vsf_pwm_t vsf_pwm;
#endif
    ledc_timer_t timer_num;
    ledc_channel_t channel_num;
    vsf_hw_pwm_pins_t pins;
    vsf_pwm_cfg_t cfg;
    vsf_pwm_irq_mask_t irq_mask;
    volatile uint32_t pending_irq;
    esp_timer_handle_t wrap_timer;
    struct {
        ledc_timer_bit_t resolution;
        uint32_t duty;
        uint32_t actual_freq;
    } hw;
    struct {
        bool is_initialized;
        bool is_enabled;
    } state;
} VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t);

/*============================ PROTOTYPES ====================================*/

static void __vsf_hw_pwm_wrap_cb(void *arg);
static void __vsf_hw_pwm_arm_wrap_timer(vsf_hw_pwm_t *pwm_ptr);
static void __vsf_hw_pwm_teardown(vsf_hw_pwm_t *pwm_ptr);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_pwm_wrap_cb(void *arg)
{
    vsf_hw_pwm_t *pwm_ptr = (vsf_hw_pwm_t *)arg;
    if (pwm_ptr == NULL) {
        return;
    }
    if (pwm_ptr->state.is_enabled && ((pwm_ptr->irq_mask & VSF_PWM_IRQ_MASK_WRAP) != 0)) {
        pwm_ptr->pending_irq |= VSF_PWM_IRQ_MASK_WRAP;
        if (pwm_ptr->cfg.isr.handler_fn != NULL) {
            pwm_ptr->cfg.isr.handler_fn(pwm_ptr->cfg.isr.target_ptr, (vsf_pwm_t *)pwm_ptr, VSF_PWM_IRQ_MASK_WRAP);
        }
    }
}

static void __vsf_hw_pwm_arm_wrap_timer(vsf_hw_pwm_t *pwm_ptr)
{
    if ((pwm_ptr->wrap_timer == NULL) || !pwm_ptr->state.is_enabled) {
        return;
    }
    if ((pwm_ptr->irq_mask & VSF_PWM_IRQ_MASK_WRAP) == 0) {
        return;
    }
    uint32_t freq = (pwm_ptr->hw.actual_freq > 0u) ? pwm_ptr->hw.actual_freq : pwm_ptr->cfg.freq;
    uint64_t delay_us = (freq > 0u) ? (1000000ULL / freq) : __VSF_HW_PWM_WRAP_MIN_US;
    if (delay_us < __VSF_HW_PWM_WRAP_MIN_US) {
        delay_us = __VSF_HW_PWM_WRAP_MIN_US;
    }
    (void)esp_timer_stop(pwm_ptr->wrap_timer);
    (void)esp_timer_start_once(pwm_ptr->wrap_timer, delay_us);
}

static void __vsf_hw_pwm_teardown(vsf_hw_pwm_t *pwm_ptr)
{
    if (pwm_ptr->wrap_timer != NULL) {
        (void)esp_timer_stop(pwm_ptr->wrap_timer);
        (void)esp_timer_delete(pwm_ptr->wrap_timer);
        pwm_ptr->wrap_timer = NULL;
    }
    if (pwm_ptr->state.is_initialized) {
        (void)ledc_stop(LEDC_LOW_SPEED_MODE, pwm_ptr->channel_num, 0u);
        (void)ledc_timer_pause(LEDC_LOW_SPEED_MODE, pwm_ptr->timer_num);
        ledc_timer_config_t deinit_cfg = {
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .timer_num = pwm_ptr->timer_num,
            .deconfigure = true,
        };
        (void)ledc_timer_config(&deinit_cfg);
        pwm_ptr->state.is_initialized = false;
    }
    pwm_ptr->state.is_enabled = false;
    pwm_ptr->pending_irq = 0u;
    pwm_ptr->hw.duty = 0u;
    pwm_ptr->hw.actual_freq = 0u;
}

vsf_err_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_init)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr,
                                                          vsf_pwm_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if ((cfg_ptr->freq < __VSF_HW_PWM_MIN_FREQ_HZ) || (cfg_ptr->freq > __VSF_HW_PWM_MAX_FREQ_HZ) ||
        (pwm_ptr->pins.gpio_num < 0)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    __vsf_hw_pwm_teardown(pwm_ptr);

    uint32_t res_bits = ledc_find_suitable_duty_resolution(APB_CLK_FREQ, cfg_ptr->freq);
    if (res_bits == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (res_bits > (uint32_t)LEDC_TIMER_14_BIT) {
        res_bits = (uint32_t)LEDC_TIMER_14_BIT;
    }

    ledc_timer_config_t tcfg = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = (ledc_timer_bit_t)res_bits,
        .timer_num = pwm_ptr->timer_num,
        .freq_hz = cfg_ptr->freq,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    if (ledc_timer_config(&tcfg) != ESP_OK) {
        return VSF_ERR_FAIL;
    }

    ledc_channel_config_t ccfg = {
        .gpio_num = pwm_ptr->pins.gpio_num,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = pwm_ptr->channel_num,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = pwm_ptr->timer_num,
        .duty = 0u,
        .hpoint = 0,
    };
    if (ledc_channel_config(&ccfg) != ESP_OK) {
        (void)ledc_timer_pause(LEDC_LOW_SPEED_MODE, pwm_ptr->timer_num);
        tcfg.deconfigure = true;
        (void)ledc_timer_config(&tcfg);
        return VSF_ERR_FAIL;
    }

    const esp_timer_create_args_t timer_args = {
        .callback = __vsf_hw_pwm_wrap_cb,
        .arg = pwm_ptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "vsf_pwm",
        .skip_unhandled_events = false,
    };
    if (esp_timer_create(&timer_args, &pwm_ptr->wrap_timer) != ESP_OK) {
        pwm_ptr->wrap_timer = NULL;
        (void)ledc_stop(LEDC_LOW_SPEED_MODE, pwm_ptr->channel_num, 0u);
        (void)ledc_timer_pause(LEDC_LOW_SPEED_MODE, pwm_ptr->timer_num);
        tcfg.deconfigure = true;
        (void)ledc_timer_config(&tcfg);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    pwm_ptr->cfg = *cfg_ptr;
    pwm_ptr->hw.resolution = (ledc_timer_bit_t)res_bits;
    pwm_ptr->hw.duty = 0u;
    pwm_ptr->hw.actual_freq = ledc_get_freq(LEDC_LOW_SPEED_MODE, pwm_ptr->timer_num);
    if (pwm_ptr->hw.actual_freq == 0u) {
        pwm_ptr->hw.actual_freq = cfg_ptr->freq;
    }
    pwm_ptr->state.is_initialized = true;
    pwm_ptr->state.is_enabled = false;
    pwm_ptr->pending_irq = 0u;

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_fini)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    __vsf_hw_pwm_teardown(pwm_ptr);
    pwm_ptr->irq_mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX,
                       _pwm_get_configuration)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr,
                                               vsf_pwm_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = pwm_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_enable)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    if (!pwm_ptr->state.is_initialized) {
        return fsm_rt_err;
    }
    (void)ledc_timer_resume(LEDC_LOW_SPEED_MODE, pwm_ptr->timer_num);
    (void)ledc_set_duty(LEDC_LOW_SPEED_MODE, pwm_ptr->channel_num, pwm_ptr->hw.duty);
    (void)ledc_update_duty(LEDC_LOW_SPEED_MODE, pwm_ptr->channel_num);
    pwm_ptr->state.is_enabled = true;
    __vsf_hw_pwm_arm_wrap_timer(pwm_ptr);
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_disable)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    if (pwm_ptr->wrap_timer != NULL) {
        (void)esp_timer_stop(pwm_ptr->wrap_timer);
    }
    if (pwm_ptr->state.is_initialized) {
        (void)ledc_stop(LEDC_LOW_SPEED_MODE, pwm_ptr->channel_num, 0u);
    }
    pwm_ptr->state.is_enabled = false;
    return fsm_rt_cpl;
}

vsf_pwm_capability_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX,
                                  _pwm_capability)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    return (vsf_pwm_capability_t){
        .max_freq = __VSF_HW_PWM_MAX_FREQ_HZ,
        .min_freq = __VSF_HW_PWM_MIN_FREQ_HZ,
    };
}

vsf_err_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_set)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr,
                                                         uint8_t channel, uint32_t period, uint32_t pulse)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    if (!pwm_ptr->state.is_initialized || (channel >= VSF_HW_PWM_CHANNEL_COUNT) || (period == 0u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    uint32_t max_duty = 1UL << (uint32_t)pwm_ptr->hw.resolution;
    uint32_t clamped_pulse = (pulse > period) ? period : pulse;
    uint32_t duty = (uint32_t)(((uint64_t)clamped_pulse * max_duty) / period);
    if (duty > max_duty) {
        duty = max_duty;
    }

    pwm_ptr->hw.duty = duty;
    if (ledc_set_duty(LEDC_LOW_SPEED_MODE, pwm_ptr->channel_num, duty) != ESP_OK) {
        return VSF_ERR_FAIL;
    }
    if (pwm_ptr->state.is_enabled) {
        if (ledc_update_duty(LEDC_LOW_SPEED_MODE, pwm_ptr->channel_num) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
    }
    return VSF_ERR_NONE;
}

uint32_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_get_freq)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    if (!pwm_ptr->state.is_initialized) {
        return 0u;
    }
    uint32_t freq = ledc_get_freq(LEDC_LOW_SPEED_MODE, pwm_ptr->timer_num);
    return (freq > 0u) ? freq : pwm_ptr->hw.actual_freq;
}

void VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_irq_enable)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr,
                                                           vsf_pwm_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    pwm_ptr->irq_mask |= (irq_mask & VSF_PWM_IRQ_ALL_BITS_MASK);
    __vsf_hw_pwm_arm_wrap_timer(pwm_ptr);
}

void VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_irq_disable)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr,
                                                            vsf_pwm_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    pwm_ptr->irq_mask &= ~irq_mask;
    if ((pwm_ptr->irq_mask & VSF_PWM_IRQ_MASK_WRAP) == 0) {
        if (pwm_ptr->wrap_timer != NULL) {
            (void)esp_timer_stop(pwm_ptr->wrap_timer);
        }
    }
}

vsf_pwm_irq_mask_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX,
                                _pwm_irq_clear)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr,
                                                vsf_pwm_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    vsf_protect_t orig = vsf_protect_int();
    uint32_t prev = pwm_ptr->pending_irq & irq_mask;
    pwm_ptr->pending_irq &= ~prev;
    vsf_unprotect_int(orig);
    return (vsf_pwm_irq_mask_t)prev;
}

vsf_err_t VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_ctrl)(VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t) * pwm_ptr,
                                                          vsf_pwm_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(NULL != pwm_ptr);
    switch (ctrl) {
    case VSF_HW_PWM_CTRL_SET_PINS:
        if ((param == NULL) || pwm_ptr->state.is_initialized) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        pwm_ptr->pins = *(const vsf_hw_pwm_pins_t *)param;
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_PWM_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_IRQ_ENABLE        ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_IRQ_DISABLE       ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_PWM_CFG_REIMPLEMENT_API_CTRL              ENABLED

// clang-format off
#define VSF_PWM_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm_t)                                \
    VSF_MCONNECT(VSF_PWM_CFG_IMP_PREFIX, _pwm, __IDX) = {                       \
        .timer_num      = (ledc_timer_t)(__IDX),                                \
        .channel_num    = (ledc_channel_t)(__IDX),                              \
        .pins           = {                                                     \
            .gpio_num   = VSF_MCONNECT(VSF_PWM_CFG_IMP_UPCASE_PREFIX,           \
                                       _PWM, __IDX, _GPIO_PIN),                 \
        },                                                                      \
        __HAL_OP};
// clang-format on

#include "hal/driver/common/pwm/pwm_template.inc"

#endif  // VSF_HAL_USE_PWM
/* EOF */
