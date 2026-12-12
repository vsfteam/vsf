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

#if VSF_HAL_USE_ADC == ENABLED

#include "hal/vsf_hal.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_timer.h"
#include "soc/soc_caps.h"

/*
 * Hardware Capabilities:
 * - ESP32 SAR ADC1 (8 channels, up to 12-bit resolution, configurable
 *   attenuation up to 12 dB); avoids ADC2 conflict with Wi-Fi/BT RF.
 * Implemented Scope:
 * - init, fini, get_configuration, enable, disable, status, capability,
 *   irq_enable, irq_disable, irq_clear, channel_config, channel_request_once,
 *   and channel_request dispatched asynchronously via esp_timer (task context,
 *   satisfying esp-idf requirement that adc_oneshot_read not run in ISR).
 * TODO Gaps:
 * - High-rate DMA continuous ADC sampling mode (adc_continuous) not wired.
 */

/*============================ MACROS ========================================*/

#ifndef VSF_HW_ADC_CFG_MULTI_CLASS
#define VSF_HW_ADC_CFG_MULTI_CLASS VSF_ADC_CFG_MULTI_CLASS
#endif

#ifndef VSF_HW_ADC_CHANNEL_COUNT
#define VSF_HW_ADC_CHANNEL_COUNT 8
#endif

#ifndef VSF_HW_ADC_MAX_DATA_BITS
#define VSF_HW_ADC_MAX_DATA_BITS 12
#endif

#define VSF_ADC_CFG_IMP_PREFIX          vsf_hw
#define VSF_ADC_CFG_IMP_UPCASE_PREFIX   VSF_HW

#define __VSF_HW_ADC_SUPPORTED_IRQ_MASK VSF_ADC_IRQ_MASK_CPL
#define __VSF_HW_ADC_XFER_DELAY_US      200ULL

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) {
#if VSF_HW_ADC_CFG_MULTI_CLASS == ENABLED
    vsf_adc_t vsf_adc;
#endif
    adc_unit_t unit_id;
    adc_oneshot_unit_handle_t handle;
    esp_timer_handle_t xfer_timer;
    vsf_adc_cfg_t cfg;
    vsf_adc_irq_mask_t irq_mask;
    volatile uint32_t pending_irq;
    struct {
        uint16_t *buffer;
        uint32_t total_cnt;
        uint8_t chan_list[VSF_HW_ADC_CHANNEL_COUNT];
        uint8_t chan_cnt;
        uint8_t once_ch;
        bool is_once;
    } xfer;
    struct {
        bool is_initialized;
        bool is_enabled;
        volatile bool is_busy;
    } state;
} VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t);

/*============================ PROTOTYPES ====================================*/

static adc_atten_t __vsf_hw_adc_map_atten(vsf_adc_channel_mode_t mode);
static void __vsf_hw_adc_xfer_cb(void *arg);
static void __vsf_hw_adc_teardown(vsf_hw_adc_t *adc_ptr);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static adc_atten_t __vsf_hw_adc_map_atten(vsf_adc_channel_mode_t mode)
{
#if SOC_ADC_ATTEN_NUM <= 1
    VSF_UNUSED_PARAM(mode);
    return ADC_ATTEN_DB_0;
#else
    switch (mode & VSF_ADC_CHANNEL_GAIN_MASK) {
    case VSF_ADC_CHANNEL_GAIN_1:
        return ADC_ATTEN_DB_0;
    case VSF_ADC_CHANNEL_GAIN_1_3:
        return ADC_ATTEN_DB_2_5;
    case VSF_ADC_CHANNEL_GAIN_1_2:
        return ADC_ATTEN_DB_6;
    default:
        return ADC_ATTEN_DB_12;
    }
#endif
}

static void __vsf_hw_adc_xfer_cb(void *arg)
{
    vsf_hw_adc_t *adc_ptr = (vsf_hw_adc_t *)arg;
    if ((adc_ptr == NULL) || !adc_ptr->state.is_enabled || !adc_ptr->state.is_busy) {
        return;
    }

    uint16_t *buf = adc_ptr->xfer.buffer;
    uint32_t cnt = adc_ptr->xfer.total_cnt;
    uint8_t ch_cnt = (adc_ptr->xfer.chan_cnt > 0u) ? adc_ptr->xfer.chan_cnt : 1u;

    if ((buf != NULL) && (adc_ptr->handle != NULL)) {
        for (uint32_t i = 0u; i < cnt; i++) {
            uint8_t ch = adc_ptr->xfer.is_once ? adc_ptr->xfer.once_ch : adc_ptr->xfer.chan_list[i % ch_cnt];
            int raw = 0;
            if (adc_oneshot_read(adc_ptr->handle, (adc_channel_t)ch, &raw) == ESP_OK) {
                buf[i] = (uint16_t)raw;
            } else {
                buf[i] = 0u;
            }
        }
    }

    adc_ptr->state.is_busy = false;
    if ((adc_ptr->irq_mask & __VSF_HW_ADC_SUPPORTED_IRQ_MASK) != 0) {
        adc_ptr->pending_irq |= VSF_ADC_IRQ_MASK_CPL;
        if (adc_ptr->cfg.isr.handler_fn != NULL) {
            adc_ptr->cfg.isr.handler_fn(adc_ptr->cfg.isr.target_ptr, (vsf_adc_t *)adc_ptr, VSF_ADC_IRQ_MASK_CPL);
        }
    }
}

static void __vsf_hw_adc_teardown(vsf_hw_adc_t *adc_ptr)
{
    if (adc_ptr->xfer_timer != NULL) {
        (void)esp_timer_stop(adc_ptr->xfer_timer);
        (void)esp_timer_delete(adc_ptr->xfer_timer);
        adc_ptr->xfer_timer = NULL;
    }
    if (adc_ptr->handle != NULL) {
        (void)adc_oneshot_del_unit(adc_ptr->handle);
        adc_ptr->handle = NULL;
    }
    adc_ptr->state.is_busy = false;
    adc_ptr->state.is_enabled = false;
    adc_ptr->state.is_initialized = false;
    adc_ptr->pending_irq = 0u;
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_init)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr,
                                                          vsf_adc_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if (cfg_ptr->clock_hz == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    __vsf_hw_adc_teardown(adc_ptr);

    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = adc_ptr->unit_id,
#if SOC_ADC_DIG_CTRL_SUPPORTED && !SOC_ADC_RTC_CTRL_SUPPORTED
        .clk_src = ADC_DIGI_CLK_SRC_DEFAULT,
#elif SOC_ADC_RTC_CTRL_SUPPORTED
        .clk_src = ADC_RTC_CLK_SRC_DEFAULT,
#else
        .clk_src = 0,
#endif
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    esp_err_t err = adc_oneshot_new_unit(&unit_cfg, &adc_ptr->handle);
    if (err != ESP_OK) {
        adc_ptr->handle = NULL;
        return (err == ESP_ERR_NO_MEM) ? VSF_ERR_NOT_ENOUGH_RESOURCES : VSF_ERR_FAIL;
    }

    adc_oneshot_chan_cfg_t chan_cfg = {
#if SOC_ADC_ATTEN_NUM <= 1
        .atten = ADC_ATTEN_DB_0,
#else
        .atten = ADC_ATTEN_DB_12,
#endif
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_oneshot_config_channel(adc_ptr->handle, ADC_CHANNEL_0, &chan_cfg) != ESP_OK) {
        __vsf_hw_adc_teardown(adc_ptr);
        return VSF_ERR_FAIL;
    }

    const esp_timer_create_args_t timer_args = {
        .callback = __vsf_hw_adc_xfer_cb,
        .arg = adc_ptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "vsf_adc",
        .skip_unhandled_events = false,
    };
    if (esp_timer_create(&timer_args, &adc_ptr->xfer_timer) != ESP_OK) {
        adc_ptr->xfer_timer = NULL;
        __vsf_hw_adc_teardown(adc_ptr);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    adc_ptr->cfg = *cfg_ptr;
    adc_ptr->xfer.chan_list[0] = 0u;
    adc_ptr->xfer.chan_cnt = 1u;
    adc_ptr->state.is_initialized = true;
    adc_ptr->state.is_enabled = false;
    adc_ptr->state.is_busy = false;
    adc_ptr->pending_irq = 0u;

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_fini)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    __vsf_hw_adc_teardown(adc_ptr);
    adc_ptr->irq_mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX,
                       _adc_get_configuration)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr,
                                               vsf_adc_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = adc_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_enable)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    if (!adc_ptr->state.is_initialized) {
        return fsm_rt_err;
    }
    adc_ptr->state.is_enabled = true;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_disable)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    if (adc_ptr->xfer_timer != NULL) {
        (void)esp_timer_stop(adc_ptr->xfer_timer);
    }
    adc_ptr->state.is_busy = false;
    adc_ptr->state.is_enabled = false;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_irq_enable)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr,
                                                           vsf_adc_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    adc_ptr->irq_mask |= (irq_mask & __VSF_HW_ADC_SUPPORTED_IRQ_MASK);
}

void VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_irq_disable)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr,
                                                            vsf_adc_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    adc_ptr->irq_mask &= ~irq_mask;
}

vsf_adc_irq_mask_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX,
                                _adc_irq_clear)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr,
                                                vsf_adc_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    vsf_protect_t orig = vsf_protect_int();
    uint32_t prev = adc_ptr->pending_irq & irq_mask;
    adc_ptr->pending_irq &= ~prev;
    vsf_unprotect_int(orig);
    return (vsf_adc_irq_mask_t)prev;
}

vsf_adc_status_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX,
                              _adc_status)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    return (vsf_adc_status_t){
        .is_busy = adc_ptr->state.is_busy ? 1u : 0u,
    };
}

vsf_adc_capability_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX,
                                  _adc_capability)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    return (vsf_adc_capability_t){
        .irq_mask = __VSF_HW_ADC_SUPPORTED_IRQ_MASK,
        .max_data_bits = VSF_HW_ADC_MAX_DATA_BITS,
        .channel_count = VSF_HW_ADC_CHANNEL_COUNT,
    };
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX,
                       _adc_channel_config)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr,
                                            vsf_adc_channel_cfg_t *channel_cfgs_ptr, uint32_t count)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    VSF_HAL_ASSERT(NULL != channel_cfgs_ptr);
    if ((count == 0u) || (count > VSF_HW_ADC_CHANNEL_COUNT)) {
        return VSF_ERR_INVALID_RANGE;
    }
    if (!adc_ptr->state.is_initialized || (adc_ptr->handle == NULL)) {
        return VSF_ERR_NOT_READY;
    }

    for (uint32_t i = 0u; i < count; i++) {
        if (channel_cfgs_ptr[i].channel >= VSF_HW_ADC_CHANNEL_COUNT) {
            return VSF_ERR_INVALID_RANGE;
        }
        adc_oneshot_chan_cfg_t chan_cfg = {
            .atten = __vsf_hw_adc_map_atten(channel_cfgs_ptr[i].mode),
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_oneshot_config_channel(adc_ptr->handle, (adc_channel_t)channel_cfgs_ptr[i].channel, &chan_cfg) !=
            ESP_OK) {
            return VSF_ERR_FAIL;
        }
        adc_ptr->xfer.chan_list[i] = channel_cfgs_ptr[i].channel;
    }
    adc_ptr->xfer.chan_cnt = (uint8_t)count;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_hw_adc_start_xfer_timer(vsf_hw_adc_t *adc_ptr)
{
    adc_ptr->state.is_busy = true;
    (void)esp_timer_stop(adc_ptr->xfer_timer);
    if (esp_timer_start_once(adc_ptr->xfer_timer, __VSF_HW_ADC_XFER_DELAY_US) != ESP_OK) {
        adc_ptr->state.is_busy = false;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX,
                       _adc_channel_request_once)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr,
                                                  vsf_adc_channel_cfg_t *channel_cfg_ptr, void *buffer_ptr)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    VSF_HAL_ASSERT(NULL != channel_cfg_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);

    if (channel_cfg_ptr->channel >= VSF_HW_ADC_CHANNEL_COUNT) {
        return VSF_ERR_INVALID_RANGE;
    }
    if (!adc_ptr->state.is_enabled || (adc_ptr->handle == NULL)) {
        return VSF_ERR_NOT_READY;
    }
    if (adc_ptr->state.is_busy) {
        return VSF_ERR_BUSY;
    }

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = __vsf_hw_adc_map_atten(channel_cfg_ptr->mode),
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_oneshot_config_channel(adc_ptr->handle, (adc_channel_t)channel_cfg_ptr->channel, &chan_cfg) != ESP_OK) {
        return VSF_ERR_FAIL;
    }

    adc_ptr->xfer.buffer = (uint16_t *)buffer_ptr;
    adc_ptr->xfer.total_cnt = 1u;
    adc_ptr->xfer.once_ch = channel_cfg_ptr->channel;
    adc_ptr->xfer.is_once = true;
    return __vsf_hw_adc_start_xfer_timer(adc_ptr);
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX,
                       _adc_channel_request)(VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) * adc_ptr, void *buffer_ptr,
                                             uint_fast32_t count)
{
    VSF_HAL_ASSERT(NULL != adc_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);

    if (count == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!adc_ptr->state.is_enabled || (adc_ptr->handle == NULL)) {
        return VSF_ERR_NOT_READY;
    }
    if (adc_ptr->state.is_busy) {
        return VSF_ERR_BUSY;
    }

    adc_ptr->xfer.buffer = (uint16_t *)buffer_ptr;
    adc_ptr->xfer.total_cnt = (uint32_t)count;
    adc_ptr->xfer.is_once = false;
    return __vsf_hw_adc_start_xfer_timer(adc_ptr);
}

/*============================ INCLUDES ======================================*/

#define VSF_ADC_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_ADC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_ADC_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED

// clang-format off
#define VSF_ADC_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t)                                \
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc, __IDX) = {                       \
        .unit_id = (adc_unit_t)(__IDX),                                         \
        __HAL_OP};
// clang-format on

#include "hal/driver/common/adc/adc_template.inc"

#endif  // VSF_HAL_USE_ADC
/* EOF */
