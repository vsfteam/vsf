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

#if VSF_HAL_USE_DAC == ENABLED

#include "hal/vsf_hal.h"
#include "esp_idf_version.h"
#include "soc/soc_caps.h"
#if SOC_DAC_SUPPORTED
#include "driver/dac_oneshot.h"
#endif
#include "esp_timer.h"

/*
 * Hardware Capabilities:
 * - ESP32 native 8-bit DAC (2 channels: DAC_CHAN_0 on GPIO25, DAC_CHAN_1 on
 *   GPIO26); guarded with SOC_DAC_SUPPORTED for newer ESP32-Sx/Cx SoCs.
 * Implemented Scope:
 * - init, fini, get_configuration, enable, disable, status, capability,
 *   irq_enable, irq_disable, irq_clear, channel_config, channel_request_once,
 *   and channel_request via dac_oneshot with deferred CPL callback via esp_timer.
 * - Channels are allocated lazily on use and released on disable/fini so
 *   GPIO25/26 remain available for UART2/GPIO when DAC is idle.
 * TODO Gaps:
 * - Continuous DMA DAC streaming (dac_continuous via I2S0) not wired.
 */

/*============================ MACROS ========================================*/

#ifndef VSF_HW_DAC_CFG_MULTI_CLASS
#define VSF_HW_DAC_CFG_MULTI_CLASS VSF_DAC_CFG_MULTI_CLASS
#endif

#ifndef VSF_HW_DAC_CHANNEL_COUNT
#if SOC_DAC_SUPPORTED
#define VSF_HW_DAC_CHANNEL_COUNT SOC_DAC_CHAN_NUM
#else
#define VSF_HW_DAC_CHANNEL_COUNT 1
#endif
#endif

#define VSF_DAC_CFG_IMP_PREFIX          vsf_hw
#define VSF_DAC_CFG_IMP_UPCASE_PREFIX   VSF_HW

#define __VSF_HW_DAC_SUPPORTED_IRQ_MASK (VSF_DAC_IRQ_MASK_IDLE | VSF_DAC_IRQ_MASK_CPL)
#define __VSF_HW_DAC_XFER_DELAY_US      200ULL

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) {
#if VSF_HW_DAC_CFG_MULTI_CLASS == ENABLED
    vsf_dac_t vsf_dac;
#endif
    vsf_dac_cfg_t cfg;
    vsf_dac_irq_mask_t irq_mask;
    volatile uint32_t pending_irq;
    esp_timer_handle_t xfer_timer;
    struct {
#if SOC_DAC_SUPPORTED
        dac_oneshot_handle_t handles[VSF_HW_DAC_CHANNEL_COUNT];
#endif
        uint8_t chan_list[VSF_HW_DAC_CHANNEL_COUNT];
        uint8_t chan_cnt;
    } hw;
    struct {
        const void *buffer;
        uint32_t total_cnt;
        uint32_t once_val;
        uint8_t once_ch;
        bool is_once;
    } xfer;
    struct {
        bool is_initialized;
        bool is_enabled;
        volatile bool is_busy;
    } state;
} VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t);

/*============================ PROTOTYPES ====================================*/

static void __vsf_hw_dac_release_channels(vsf_hw_dac_t *dac_ptr);
static vsf_err_t __vsf_hw_dac_ensure_channel(vsf_hw_dac_t *dac_ptr, uint8_t ch);
static void __vsf_hw_dac_xfer_cb(void *arg);
static void __vsf_hw_dac_teardown(vsf_hw_dac_t *dac_ptr);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_dac_release_channels(vsf_hw_dac_t *dac_ptr)
{
#if SOC_DAC_SUPPORTED
    for (uint8_t i = 0u; i < VSF_HW_DAC_CHANNEL_COUNT; i++) {
        if (dac_ptr->hw.handles[i] != NULL) {
            (void)dac_oneshot_del_channel(dac_ptr->hw.handles[i]);
            dac_ptr->hw.handles[i] = NULL;
        }
    }
#else
    VSF_UNUSED_PARAM(dac_ptr);
#endif
}

static vsf_err_t __vsf_hw_dac_ensure_channel(vsf_hw_dac_t *dac_ptr, uint8_t ch)
{
#if SOC_DAC_SUPPORTED
    if (ch >= VSF_HW_DAC_CHANNEL_COUNT) {
        return VSF_ERR_INVALID_RANGE;
    }
    if (dac_ptr->hw.handles[ch] == NULL) {
        dac_oneshot_config_t chan_cfg = {
            .chan_id = (dac_channel_t)ch,
        };
        esp_err_t err = dac_oneshot_new_channel(&chan_cfg, &dac_ptr->hw.handles[ch]);
        if (err != ESP_OK) {
            dac_ptr->hw.handles[ch] = NULL;
            return (err == ESP_ERR_NO_MEM) ? VSF_ERR_NOT_ENOUGH_RESOURCES : VSF_ERR_FAIL;
        }
    }
    return VSF_ERR_NONE;
#else
    VSF_UNUSED_PARAM(dac_ptr);
    VSF_UNUSED_PARAM(ch);
    return VSF_ERR_NOT_SUPPORT;
#endif
}

static void __vsf_hw_dac_xfer_cb(void *arg)
{
    vsf_hw_dac_t *dac_ptr = (vsf_hw_dac_t *)arg;
    if ((dac_ptr == NULL) || !dac_ptr->state.is_enabled || !dac_ptr->state.is_busy) {
        return;
    }

#if SOC_DAC_SUPPORTED
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
#define __vsf_hw_dac_output_code(h, val) dac_oneshot_output_code((h), (uint16_t)(val))
#else
#define __vsf_hw_dac_output_code(h, val) dac_oneshot_output_voltage((h), (uint8_t)(val))
#endif
    if (dac_ptr->xfer.is_once) {
        uint8_t ch = dac_ptr->xfer.once_ch;
        if ((ch < VSF_HW_DAC_CHANNEL_COUNT) && (dac_ptr->hw.handles[ch] != NULL)) {
            uint32_t mask = (1UL << SOC_DAC_RESOLUTION) - 1UL;
            (void)__vsf_hw_dac_output_code(dac_ptr->hw.handles[ch], dac_ptr->xfer.once_val & mask);
        }
    } else if (dac_ptr->xfer.buffer != NULL) {
        uint8_t ch_cnt = (dac_ptr->hw.chan_cnt > 0u) ? dac_ptr->hw.chan_cnt : 1u;
        const uint8_t *buf = (const uint8_t *)dac_ptr->xfer.buffer;
        for (uint32_t i = 0u; i < dac_ptr->xfer.total_cnt; i++) {
            uint8_t ch = dac_ptr->hw.chan_list[i % ch_cnt];
            if ((ch < VSF_HW_DAC_CHANNEL_COUNT) && (dac_ptr->hw.handles[ch] != NULL)) {
                (void)__vsf_hw_dac_output_code(dac_ptr->hw.handles[ch], buf[i]);
            }
        }
    }
#undef __vsf_hw_dac_output_code
#endif

    dac_ptr->state.is_busy = false;
    if ((dac_ptr->irq_mask & VSF_DAC_IRQ_MASK_CPL) != 0) {
        dac_ptr->pending_irq |= VSF_DAC_IRQ_MASK_CPL;
        if (dac_ptr->cfg.isr.handler_fn != NULL) {
            dac_ptr->cfg.isr.handler_fn(dac_ptr->cfg.isr.target_ptr, (vsf_dac_t *)dac_ptr, VSF_DAC_IRQ_MASK_CPL);
        }
    }
}

static void __vsf_hw_dac_teardown(vsf_hw_dac_t *dac_ptr)
{
    if (dac_ptr->xfer_timer != NULL) {
        (void)esp_timer_stop(dac_ptr->xfer_timer);
        (void)esp_timer_delete(dac_ptr->xfer_timer);
        dac_ptr->xfer_timer = NULL;
    }
    __vsf_hw_dac_release_channels(dac_ptr);
    dac_ptr->state.is_busy = false;
    dac_ptr->state.is_enabled = false;
    dac_ptr->state.is_initialized = false;
    dac_ptr->pending_irq = 0u;
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_init)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr,
                                                          vsf_dac_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

#if !SOC_DAC_SUPPORTED
    VSF_UNUSED_PARAM(cfg_ptr);
    return VSF_ERR_NOT_SUPPORT;
#else
    __vsf_hw_dac_teardown(dac_ptr);

    const esp_timer_create_args_t timer_args = {
        .callback = __vsf_hw_dac_xfer_cb,
        .arg = dac_ptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "vsf_dac",
        .skip_unhandled_events = false,
    };
    if (esp_timer_create(&timer_args, &dac_ptr->xfer_timer) != ESP_OK) {
        dac_ptr->xfer_timer = NULL;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    dac_ptr->cfg = *cfg_ptr;
    dac_ptr->hw.chan_list[0] = 0u;
    dac_ptr->hw.chan_cnt = 1u;
    dac_ptr->state.is_initialized = true;
    dac_ptr->state.is_enabled = false;
    dac_ptr->state.is_busy = false;
    dac_ptr->pending_irq = 0u;
    return VSF_ERR_NONE;
#endif
}

void VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_fini)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    __vsf_hw_dac_teardown(dac_ptr);
    dac_ptr->irq_mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX,
                       _dac_get_configuration)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr,
                                               vsf_dac_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = dac_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_enable)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    if (!dac_ptr->state.is_initialized) {
        return fsm_rt_err;
    }
    dac_ptr->state.is_enabled = true;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_disable)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    if (dac_ptr->xfer_timer != NULL) {
        (void)esp_timer_stop(dac_ptr->xfer_timer);
    }
    __vsf_hw_dac_release_channels(dac_ptr);
    dac_ptr->state.is_busy = false;
    dac_ptr->state.is_enabled = false;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_irq_enable)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr,
                                                           vsf_dac_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    dac_ptr->irq_mask |= (irq_mask & __VSF_HW_DAC_SUPPORTED_IRQ_MASK);
}

void VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_irq_disable)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr,
                                                            vsf_dac_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    dac_ptr->irq_mask &= ~irq_mask;
}

vsf_dac_irq_mask_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX,
                                _dac_irq_clear)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr,
                                                vsf_dac_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    vsf_protect_t orig = vsf_protect_int();
    uint32_t prev = dac_ptr->pending_irq & irq_mask;
    dac_ptr->pending_irq &= ~prev;
    vsf_unprotect_int(orig);
    return (vsf_dac_irq_mask_t)prev;
}

vsf_dac_status_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX,
                              _dac_status)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    return (vsf_dac_status_t){
        .is_busy = dac_ptr->state.is_busy ? 1u : 0u,
    };
}

vsf_dac_capability_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX,
                                  _dac_capability)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
#if SOC_DAC_SUPPORTED
    return (vsf_dac_capability_t){
        .irq_mask = __VSF_HW_DAC_SUPPORTED_IRQ_MASK,
        .max_resolution_bits = SOC_DAC_RESOLUTION,
        .min_resolution_bits = SOC_DAC_RESOLUTION,
        .channel_count = SOC_DAC_CHAN_NUM,
    };
#else
    return (vsf_dac_capability_t){
        .irq_mask = 0,
        .max_resolution_bits = 0,
        .min_resolution_bits = 0,
        .channel_count = 0,
    };
#endif
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX,
                       _dac_channel_config)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr,
                                            vsf_dac_channel_cfg_t *channel_cfgs_ptr, uint_fast8_t count)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    VSF_HAL_ASSERT(NULL != channel_cfgs_ptr);
    if ((count == 0u) || (count > VSF_HW_DAC_CHANNEL_COUNT)) {
        return VSF_ERR_INVALID_RANGE;
    }
    if (!dac_ptr->state.is_initialized) {
        return VSF_ERR_NOT_READY;
    }

    for (uint_fast8_t i = 0u; i < count; i++) {
        vsf_err_t err = __vsf_hw_dac_ensure_channel(dac_ptr, channel_cfgs_ptr[i].channel);
        if (err != VSF_ERR_NONE) {
            return err;
        }
        dac_ptr->hw.chan_list[i] = channel_cfgs_ptr[i].channel;
    }
    dac_ptr->hw.chan_cnt = (uint8_t)count;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_hw_dac_start_xfer_timer(vsf_hw_dac_t *dac_ptr)
{
    dac_ptr->state.is_busy = true;
    (void)esp_timer_stop(dac_ptr->xfer_timer);
    if (esp_timer_start_once(dac_ptr->xfer_timer, __VSF_HW_DAC_XFER_DELAY_US) != ESP_OK) {
        dac_ptr->state.is_busy = false;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX,
                       _dac_channel_request_once)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr,
                                                  vsf_dac_channel_cfg_t *channel_cfg_ptr, uint_fast16_t value)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    VSF_HAL_ASSERT(NULL != channel_cfg_ptr);

    if (!dac_ptr->state.is_enabled || (dac_ptr->xfer_timer == NULL)) {
        return VSF_ERR_NOT_READY;
    }
    if (dac_ptr->state.is_busy) {
        return VSF_ERR_BUSY;
    }

    vsf_err_t err = __vsf_hw_dac_ensure_channel(dac_ptr, channel_cfg_ptr->channel);
    if (err != VSF_ERR_NONE) {
        return err;
    }

    dac_ptr->xfer.once_ch = channel_cfg_ptr->channel;
    dac_ptr->xfer.once_val = (uint32_t)value;
    dac_ptr->xfer.is_once = true;
    return __vsf_hw_dac_start_xfer_timer(dac_ptr);
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX,
                       _dac_channel_request)(VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) * dac_ptr, void *buffer_ptr,
                                             uint_fast32_t count)
{
    VSF_HAL_ASSERT(NULL != dac_ptr);
    VSF_HAL_ASSERT(NULL != buffer_ptr);

    if (count == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!dac_ptr->state.is_enabled || (dac_ptr->xfer_timer == NULL)) {
        return VSF_ERR_NOT_READY;
    }
    if (dac_ptr->state.is_busy) {
        return VSF_ERR_BUSY;
    }

    uint8_t ch_cnt = (dac_ptr->hw.chan_cnt > 0u) ? dac_ptr->hw.chan_cnt : 1u;
    for (uint8_t i = 0u; i < ch_cnt; i++) {
        vsf_err_t err = __vsf_hw_dac_ensure_channel(dac_ptr, dac_ptr->hw.chan_list[i]);
        if (err != VSF_ERR_NONE) {
            return err;
        }
    }

    dac_ptr->xfer.buffer = buffer_ptr;
    dac_ptr->xfer.total_cnt = (uint32_t)count;
    dac_ptr->xfer.is_once = false;
    return __vsf_hw_dac_start_xfer_timer(dac_ptr);
}

/*============================ INCLUDES ======================================*/

#define VSF_DAC_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_DAC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_DAC_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED

// clang-format off
#define VSF_DAC_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t)                                \
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac, __IDX) = {                       \
        __HAL_OP};
// clang-format on

#include "hal/driver/common/dac/dac_template.inc"

#endif  // VSF_HAL_USE_DAC
/* EOF */
