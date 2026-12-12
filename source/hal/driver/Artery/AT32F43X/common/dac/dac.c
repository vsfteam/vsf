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
 * Implemented capabilities (AT32F43X DAC1/DAC2):
 * - init/fini, get_configuration, enable/disable, status, capability
 * - irq_enable/irq_disable/irq_clear (VSF_DAC_IRQ_MASK_CPL | VSF_DAC_IRQ_MASK_IDLE)
 * - channel_config, channel_request_once, channel_request (8-bit and 12-bit
 *   right-aligned output via software trigger on channel 0/1)
 *
 * Unimplemented / not supported:
 * - Hardware timer trigger / DMA streaming / noise & triangle wave / ctrl commands
 */

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_DAC == ENABLED

#include "hal/vsf_hal.h"

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_DAC_CFG_MULTI_CLASS
#   define VSF_HW_DAC_CFG_MULTI_CLASS           VSF_DAC_CFG_MULTI_CLASS
#endif

#define VSF_DAC_CFG_IMP_PREFIX                  vsf_hw
#define VSF_DAC_CFG_IMP_UPCASE_PREFIX           VSF_HW

/* AT32F43X DAC constants */
#define __VSF_HW_DAC_RES_8B                     8U
#define __VSF_HW_DAC_RES_12B                    12U
#define __VSF_HW_DAC_MASK_8B                    0x00FFU
#define __VSF_HW_DAC_MASK_12B                   0x0FFFU
#define __VSF_HW_DAC_SETTLE_LOOPS               256U        /* ~3 us settling at 288 MHz */
#define __VSF_HW_DAC_SWTRG_CH0                  (1UL << 0)
#define __VSF_HW_DAC_SWTRG_CH1                  (1UL << 1)

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) {
#if VSF_HW_DAC_CFG_MULTI_CLASS == ENABLED
    vsf_dac_t                                   vsf_dac;
#endif
    struct {
        dac_type                                *reg;
        vsf_hw_peripheral_en_t                  en;
        vsf_hw_peripheral_rst_t                 rst;
        uint8_t                                 irqn;
    } hw;
    struct {
        vsf_dac_isr_t                           isr;
        vsf_dac_irq_mask_t                      mask;
    } irq;
    struct {
        uint8_t                                 active_channel;
        uint8_t                                 resolution;
        uint8_t                                 enabled;
        uint8_t                                 is_busy;
    } state;
} VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_dac_write_sample(dac_type *reg, uint8_t ch, uint8_t res, uint16_t val)
{
    if (ch == 0U) {
        if (res == __VSF_HW_DAC_RES_8B) {
            reg->d1dth8r = val & __VSF_HW_DAC_MASK_8B;
        } else {
            reg->d1dth12r = val & __VSF_HW_DAC_MASK_12B;
        }
        reg->swtrg = __VSF_HW_DAC_SWTRG_CH0;
    } else {
        if (res == __VSF_HW_DAC_RES_8B) {
            reg->d2dth8r = val & __VSF_HW_DAC_MASK_8B;
        } else {
            reg->d2dth12r = val & __VSF_HW_DAC_MASK_12B;
        }
        reg->swtrg = __VSF_HW_DAC_SWTRG_CH1;
    }

    for (volatile uint32_t i = 0U; i < __VSF_HW_DAC_SETTLE_LOOPS; i++) {
        __NOP();
    }
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_init)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    vsf_dac_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    vsf_hw_peripheral_enable(dac_ptr->hw.en);
    vsf_hw_peripheral_rst_set(dac_ptr->hw.rst);
    vsf_hw_peripheral_rst_clear(dac_ptr->hw.rst);

    dac_type *reg = dac_ptr->hw.reg;
    reg->ctrl = 0U;
    reg->ctrl_bit.d1trgen  = 1U;
    reg->ctrl_bit.d1trgsel = DAC_SOFTWARE_TRIGGER;
    reg->ctrl_bit.d2trgen  = 1U;
    reg->ctrl_bit.d2trgsel = DAC_SOFTWARE_TRIGGER;

    dac_ptr->state.active_channel = 0U;
    dac_ptr->state.resolution     = __VSF_HW_DAC_RES_12B;
    dac_ptr->state.enabled        = 0U;
    dac_ptr->state.is_busy        = 0U;

    dac_ptr->irq.isr  = cfg_ptr->isr;
    dac_ptr->irq.mask = 0;

    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(dac_ptr->hw.irqn, (uint32_t)cfg_ptr->isr.prio);
    } else {
        NVIC_DisableIRQ(dac_ptr->hw.irqn);
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_fini)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);

    NVIC_DisableIRQ(dac_ptr->hw.irqn);
    dac_ptr->hw.reg->ctrl = 0U;
    vsf_hw_peripheral_rst_set(dac_ptr->hw.rst);
    vsf_hw_peripheral_rst_clear(dac_ptr->hw.rst);
    vsf_hw_peripheral_disable(dac_ptr->hw.en);

    dac_ptr->state.enabled = 0U;
    dac_ptr->state.is_busy = 0U;
    dac_ptr->irq.mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_get_configuration)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    vsf_dac_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    cfg_ptr->isr = dac_ptr->irq.isr;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_enable)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);

    dac_type *reg = dac_ptr->hw.reg;
    if (dac_ptr->state.active_channel == 0U) {
        reg->ctrl_bit.d1en = 1U;
    } else {
        reg->ctrl_bit.d2en = 1U;
    }
    dac_ptr->state.enabled = 1U;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_disable)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);

    dac_type *reg = dac_ptr->hw.reg;
    reg->ctrl_bit.d1en = 0U;
    reg->ctrl_bit.d2en = 0U;
    dac_ptr->state.enabled = 0U;
    dac_ptr->state.is_busy = 0U;
    return fsm_rt_cpl;
}

vsf_dac_status_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_status)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    return (vsf_dac_status_t) {
        .is_busy = dac_ptr->state.is_busy != 0U,
    };
}

vsf_dac_capability_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_capability)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    return (vsf_dac_capability_t) {
        .irq_mask            = VSF_DAC_IRQ_MASK_IDLE | VSF_DAC_IRQ_MASK_CPL,
        .max_resolution_bits = __VSF_HW_DAC_RES_12B,
        .min_resolution_bits = __VSF_HW_DAC_RES_8B,
        .channel_count       = VSF_HW_DAC_CHANNEL_COUNT,
    };
}

void VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_irq_enable)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    vsf_dac_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_HAL_ASSERT((irq_mask & ~VSF_DAC_IRQ_ALL_BITS_MASK) == 0);
    dac_ptr->irq.mask |= irq_mask;
}

void VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_irq_disable)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    vsf_dac_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_HAL_ASSERT((irq_mask & ~VSF_DAC_IRQ_ALL_BITS_MASK) == 0);
    dac_ptr->irq.mask &= ~irq_mask;
}

vsf_dac_irq_mask_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_irq_clear)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    vsf_dac_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_UNUSED_PARAM(irq_mask);
    return 0;
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_channel_config)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    vsf_dac_channel_cfg_t *channel_cfgs_ptr,
    uint_fast8_t count
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_HAL_ASSERT(channel_cfgs_ptr != NULL);

    if (count == 0U) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    for (uint_fast8_t i = 0U; i < count; i++) {
        uint8_t ch = channel_cfgs_ptr[i].channel;
        uint8_t res = channel_cfgs_ptr[i].resolution;
        if (ch >= VSF_HW_DAC_CHANNEL_COUNT) {
            return VSF_ERR_INVALID_RANGE;
        }
        if (res == 0U) {
            res = __VSF_HW_DAC_RES_12B;
        }
        if ((res != __VSF_HW_DAC_RES_8B) && (res != __VSF_HW_DAC_RES_12B)) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        dac_ptr->state.active_channel = ch;
        dac_ptr->state.resolution     = res;
        if (dac_ptr->state.enabled != 0U) {
            if (ch == 0U) {
                dac_ptr->hw.reg->ctrl_bit.d1en = 1U;
            } else {
                dac_ptr->hw.reg->ctrl_bit.d2en = 1U;
            }
        }
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_channel_request_once)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    vsf_dac_channel_cfg_t *channel_cfg_ptr,
    uint_fast16_t value
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_HAL_ASSERT(channel_cfg_ptr != NULL);

    if (channel_cfg_ptr->channel >= VSF_HW_DAC_CHANNEL_COUNT) {
        return VSF_ERR_INVALID_RANGE;
    }
    if (dac_ptr->state.enabled == 0U) {
        return VSF_ERR_NOT_READY;
    }

    uint8_t res = (channel_cfg_ptr->resolution == 0U) ? __VSF_HW_DAC_RES_12B : channel_cfg_ptr->resolution;
    if ((res != __VSF_HW_DAC_RES_8B) && (res != __VSF_HW_DAC_RES_12B)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    dac_type *reg = dac_ptr->hw.reg;
    if (channel_cfg_ptr->channel == 0U) {
        reg->ctrl_bit.d1en = 1U;
    } else {
        reg->ctrl_bit.d2en = 1U;
    }

    dac_ptr->state.is_busy = 1U;
    __vsf_hw_dac_write_sample(reg, channel_cfg_ptr->channel, res, (uint16_t)value);
    dac_ptr->state.is_busy = 0U;

    if (((dac_ptr->irq.mask & VSF_DAC_IRQ_MASK_CPL) != 0) &&
        (dac_ptr->irq.isr.handler_fn != NULL)) {
        dac_ptr->irq.isr.handler_fn(
            dac_ptr->irq.isr.target_ptr,
            (vsf_dac_t *)dac_ptr,
            VSF_DAC_IRQ_MASK_CPL
        );
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_channel_request)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);

    if (count == 0U) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (dac_ptr->state.enabled == 0U) {
        return VSF_ERR_NOT_READY;
    }

    dac_type *reg = dac_ptr->hw.reg;
    uint8_t ch = dac_ptr->state.active_channel;
    uint8_t res = dac_ptr->state.resolution;

    dac_ptr->state.is_busy = 1U;
    if (res == __VSF_HW_DAC_RES_8B) {
        const uint8_t *samples = (const uint8_t *)buffer_ptr;
        for (uint_fast32_t i = 0U; i < count; i++) {
            __vsf_hw_dac_write_sample(reg, ch, res, samples[i]);
        }
    } else {
        const uint16_t *samples = (const uint16_t *)buffer_ptr;
        for (uint_fast32_t i = 0U; i < count; i++) {
            __vsf_hw_dac_write_sample(reg, ch, res, samples[i]);
        }
    }
    dac_ptr->state.is_busy = 0U;

    if (((dac_ptr->irq.mask & VSF_DAC_IRQ_MASK_CPL) != 0) &&
        (dac_ptr->irq.isr.handler_fn != NULL)) {
        dac_ptr->irq.isr.handler_fn(
            dac_ptr->irq.isr.target_ptr,
            (vsf_dac_t *)dac_ptr,
            VSF_DAC_IRQ_MASK_CPL
        );
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_ctrl)(
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t) *dac_ptr,
    vsf_dac_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(dac_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

/*============================ INCLUDES ======================================*/

#define VSF_DAC_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_DAC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_DAC_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_DAC_CFG_REIMPLEMENT_API_CTRL              ENABLED

#define VSF_DAC_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac_t)                                \
    VSF_MCONNECT(VSF_DAC_CFG_IMP_PREFIX, _dac, __IDX) = {                       \
        .hw = {                                                                 \
            .reg  = VSF_MCONNECT(VSF_DAC_CFG_IMP_UPCASE_PREFIX, _DAC, __IDX,    \
                                 _REG),                                         \
            .en   = VSF_MCONNECT(VSF_DAC_CFG_IMP_UPCASE_PREFIX, _DAC, __IDX,    \
                                 _EN),                                          \
            .rst  = VSF_MCONNECT(VSF_DAC_CFG_IMP_UPCASE_PREFIX, _DAC, __IDX,    \
                                 _RST),                                         \
            .irqn = VSF_MCONNECT(VSF_DAC_CFG_IMP_UPCASE_PREFIX, _DAC, __IDX,    \
                                 _IRQN),                                        \
        },                                                                      \
        __HAL_OP};
#include "hal/driver/common/dac/dac_template.inc"

#endif /* VSF_HAL_USE_DAC == ENABLED */
/* EOF */
