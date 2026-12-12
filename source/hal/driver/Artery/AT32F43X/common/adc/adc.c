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
 * Implemented capabilities (AT32F43X ADC1):
 * - init/fini, get_configuration, enable (with hardware calibration), disable,
 *   status, capability
 * - irq_enable/irq_disable/irq_clear (VSF_ADC_IRQ_MASK_CPL via OCCE)
 * - channel_config (channels 0..18 including internal Temp/Vrefint/Vbat),
 *   channel_request_once (polling), channel_request (interrupt-driven multi-sample)
 * - Data alignment (right/left), 12-bit resolution
 *
 * Unimplemented / not supported:
 * - Hardware external trigger routing / DMA multi-channel scan / ctrl commands
 *   (ctrl returns VSF_ERR_NOT_SUPPORT)
 */

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_ADC == ENABLED

#include "hal/vsf_hal.h"

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_ADC_CFG_MULTI_CLASS
#   define VSF_HW_ADC_CFG_MULTI_CLASS           VSF_ADC_CFG_MULTI_CLASS
#endif

#define VSF_ADC_CFG_IMP_PREFIX                  vsf_hw
#define VSF_ADC_CFG_IMP_UPCASE_PREFIX           VSF_HW

/* AT32F43X ADC constants and bit masks */
#define __VSF_HW_ADC_STS_OCCE_BIT               (1UL << 1)
#define __VSF_HW_ADC_STS_RDY_BIT                (1UL << 6)
#define __VSF_HW_ADC_CTRL1_OCCEIEN_BIT          (1UL << 5)
#define __VSF_HW_ADC_CTRL2_ADCEN_BIT            (1UL << 0)
#define __VSF_HW_ADC_CTRL2_ADCAL_BIT            (1UL << 2)
#define __VSF_HW_ADC_CTRL2_ADCALINIT_BIT        (1UL << 3)
#define __VSF_HW_ADC_CTRL2_OCSWTRG_BIT          (1UL << 30)
#define __VSF_HW_ADC_DEFAULT_CHANNEL            17U         /* Internal Vrefint */
#define __VSF_HW_ADC_TEMP_CH                    16U
#define __VSF_HW_ADC_VREFINT_CH                 17U
#define __VSF_HW_ADC_VBAT_CH                    18U
#define __VSF_HW_ADC_CH10_BASE                  10U
#define __VSF_HW_ADC_SPT_BITS_PER_CH            3U
#define __VSF_HW_ADC_SPT_MASK                   0x07UL
#define __VSF_HW_ADC_DIV_MIN                    2U
#define __VSF_HW_ADC_DIV_MAX                    17U
#define __VSF_HW_ADC_MAX_CLK_HZ                 80000000U
#define __VSF_HW_ADC_MAX_SEQ_LEN                16U
#define __VSF_HW_ADC_SPIN_LIMIT                 1000000U

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) {
#if VSF_HW_ADC_CFG_MULTI_CLASS == ENABLED
    vsf_adc_t                                   vsf_adc;
#endif
    struct {
        adc_type                                *reg;
        const vsf_hw_clk_t                      *clk;
        vsf_hw_peripheral_en_t                  en;
        vsf_hw_peripheral_rst_t                 rst;
        uint8_t                                 irqn;
    } hw;
    struct {
        vsf_adc_isr_t                           isr;
        vsf_adc_irq_mask_t                      mask;
    } irq;
    struct {
        vsf_adc_cfg_t                           cfg;
        uint8_t                                 ch_list[__VSF_HW_ADC_MAX_SEQ_LEN];
        uint8_t                                 ch_count;
        uint8_t                                 enabled;
        uint8_t                                 calibrated;
    } state;
    struct {
        uint16_t                                *buffer;
        uint32_t                                total;
        uint32_t                                index;
        uint8_t                                 is_busy;
    } op;
} VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static adc_sampletime_select_type __vsf_hw_adc_map_sampletime(uint16_t sample_cycles)
{
    static const uint16_t __thresholds[] = { 3U, 7U, 13U, 25U, 48U, 93U, 248U };
    if (sample_cycles == 0U) {
        return ADC_SAMPLETIME_640_5;
    }
    for (uint8_t i = 0U; i < (uint8_t)dimof(__thresholds); i++) {
        if (sample_cycles < __thresholds[i]) {
            return (adc_sampletime_select_type)i;
        }
    }
    return ADC_SAMPLETIME_640_5;
}

static void __vsf_hw_adc_apply_channel_spt(adc_type *reg, uint8_t ch, uint8_t spt)
{
    if ((ch == __VSF_HW_ADC_TEMP_CH) || (ch == __VSF_HW_ADC_VREFINT_CH)) {
        ADCCOM->cctrl_bit.itsrven = 1U;
    } else if (ch == __VSF_HW_ADC_VBAT_CH) {
        ADCCOM->cctrl_bit.vbaten = 1U;
    }

    if (ch < __VSF_HW_ADC_CH10_BASE) {
        uint32_t shift = (uint32_t)ch * __VSF_HW_ADC_SPT_BITS_PER_CH;
        reg->spt2 = (reg->spt2 & ~(__VSF_HW_ADC_SPT_MASK << shift)) | ((uint32_t)spt << shift);
    } else {
        uint32_t shift = (uint32_t)(ch - __VSF_HW_ADC_CH10_BASE) * __VSF_HW_ADC_SPT_BITS_PER_CH;
        reg->spt1 = (reg->spt1 & ~(__VSF_HW_ADC_SPT_MASK << shift)) | ((uint32_t)spt << shift);
    }
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_init)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    vsf_adc_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    if (cfg_ptr->clock_hz == 0U) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    vsf_hw_peripheral_enable(adc_ptr->hw.en);
    vsf_hw_peripheral_rst_set(adc_ptr->hw.rst);
    vsf_hw_peripheral_rst_clear(adc_ptr->hw.rst);

    uint32_t hclk_hz = vsf_hw_clk_get_freq_hz(adc_ptr->hw.clk);
    uint32_t target_hz = (cfg_ptr->clock_hz > __VSF_HW_ADC_MAX_CLK_HZ)
                             ? __VSF_HW_ADC_MAX_CLK_HZ
                             : cfg_ptr->clock_hz;
    uint32_t div = (hclk_hz + target_hz - 1U) / target_hz;
    while ((div > 0U) && ((hclk_hz / div) > __VSF_HW_ADC_MAX_CLK_HZ)) {
        div++;
    }
    if (div < __VSF_HW_ADC_DIV_MIN) {
        div = __VSF_HW_ADC_DIV_MIN;
    }
    if (div > __VSF_HW_ADC_DIV_MAX) {
        div = __VSF_HW_ADC_DIV_MAX;
    }

    ADCCOM->cctrl_bit.mssel  = ADC_INDEPENDENT_MODE;
    ADCCOM->cctrl_bit.adcdiv = (adc_div_type)(div - __VSF_HW_ADC_DIV_MIN);

    adc_type *reg = adc_ptr->hw.reg;
    reg->ctrl1 = 0U;
    reg->ctrl2 = 0U;
    reg->ctrl2_bit.dtalign = ((cfg_ptr->mode & VSF_ADC_DATA_ALIGN_MASK) == VSF_ADC_DATA_ALIGN_LEFT) ? 1U : 0U;
    reg->osq1 = 0U;
    reg->osq3 = 0U;
    reg->sts  = 0U;

    adc_ptr->state.cfg = *cfg_ptr;
    adc_ptr->state.cfg.clock_hz = hclk_hz / div;
    adc_ptr->state.ch_list[0] = __VSF_HW_ADC_DEFAULT_CHANNEL;
    adc_ptr->state.ch_count   = 1U;
    adc_ptr->state.enabled    = 0U;
    adc_ptr->state.calibrated = 0U;
    __vsf_hw_adc_apply_channel_spt(reg, adc_ptr->state.ch_list[0], (uint8_t)ADC_SAMPLETIME_640_5);

    adc_ptr->op.buffer  = NULL;
    adc_ptr->op.total   = 0U;
    adc_ptr->op.index   = 0U;
    adc_ptr->op.is_busy = 0U;

    adc_ptr->irq.isr  = cfg_ptr->isr;
    adc_ptr->irq.mask = 0;

    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(adc_ptr->hw.irqn, (uint32_t)cfg_ptr->isr.prio);
        NVIC_EnableIRQ(adc_ptr->hw.irqn);
    } else {
        NVIC_DisableIRQ(adc_ptr->hw.irqn);
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_fini)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);

    adc_type *reg = adc_ptr->hw.reg;
    NVIC_DisableIRQ(adc_ptr->hw.irqn);
    reg->ctrl1 &= ~__VSF_HW_ADC_CTRL1_OCCEIEN_BIT;
    reg->ctrl2 &= ~__VSF_HW_ADC_CTRL2_ADCEN_BIT;
    reg->sts = 0U;
    vsf_hw_peripheral_disable(adc_ptr->hw.en);
    adc_ptr->state.enabled = 0U;
    adc_ptr->op.is_busy = 0U;
    adc_ptr->irq.mask = 0;
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_get_configuration)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    vsf_adc_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    *cfg_ptr = adc_ptr->state.cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_enable)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);

    adc_type *reg = adc_ptr->hw.reg;
    reg->ctrl2 |= __VSF_HW_ADC_CTRL2_ADCEN_BIT;

    uint32_t spin = __VSF_HW_ADC_SPIN_LIMIT;
    // Spin-wait: ADC internal regulator stabilization takes < 10 us
    while (((reg->sts & __VSF_HW_ADC_STS_RDY_BIT) == 0U) && (spin > 0U)) {
        spin--;
    }

    if (adc_ptr->state.calibrated == 0U) {
        reg->ctrl2 |= __VSF_HW_ADC_CTRL2_ADCALINIT_BIT;
        spin = __VSF_HW_ADC_SPIN_LIMIT;
        // Spin-wait: calibration register reset takes < 5 us
        while (((reg->ctrl2 & __VSF_HW_ADC_CTRL2_ADCALINIT_BIT) != 0U) && (spin > 0U)) {
            spin--;
        }

        reg->ctrl2 |= __VSF_HW_ADC_CTRL2_ADCAL_BIT;
        spin = __VSF_HW_ADC_SPIN_LIMIT;
        // Spin-wait: self-calibration finishes in < 30 us
        while (((reg->ctrl2 & __VSF_HW_ADC_CTRL2_ADCAL_BIT) != 0U) && (spin > 0U)) {
            spin--;
        }
        adc_ptr->state.calibrated = 1U;
    }

    adc_ptr->state.enabled = 1U;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_disable)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);

    adc_type *reg = adc_ptr->hw.reg;
    reg->ctrl1 &= ~__VSF_HW_ADC_CTRL1_OCCEIEN_BIT;
    reg->ctrl2 &= ~__VSF_HW_ADC_CTRL2_ADCEN_BIT;
    adc_ptr->state.enabled = 0U;
    adc_ptr->op.is_busy = 0U;
    return fsm_rt_cpl;
}

vsf_adc_status_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_status)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    return (vsf_adc_status_t) {
        .is_busy = adc_ptr->op.is_busy != 0U,
    };
}

vsf_adc_capability_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_capability)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    return (vsf_adc_capability_t) {
        .irq_mask      = VSF_ADC_IRQ_MASK_CPL,
        .max_data_bits = VSF_HW_ADC_MAX_DATA_BITS,
        .channel_count = VSF_HW_ADC_CHANNEL_COUNT,
    };
}

void VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_irq_enable)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    vsf_adc_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    VSF_HAL_ASSERT((irq_mask & ~VSF_ADC_IRQ_ALL_BITS_MASK) == 0);
    adc_ptr->irq.mask |= irq_mask;
}

void VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_irq_disable)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    vsf_adc_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    VSF_HAL_ASSERT((irq_mask & ~VSF_ADC_IRQ_ALL_BITS_MASK) == 0);
    adc_ptr->irq.mask &= ~irq_mask;
    if ((irq_mask & VSF_ADC_IRQ_MASK_CPL) != 0) {
        adc_ptr->hw.reg->ctrl1 &= ~__VSF_HW_ADC_CTRL1_OCCEIEN_BIT;
    }
}

vsf_adc_irq_mask_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_irq_clear)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    vsf_adc_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);

    adc_type *reg = adc_ptr->hw.reg;
    vsf_adc_irq_mask_t pending = 0;
    if (((irq_mask & VSF_ADC_IRQ_MASK_CPL) != 0) &&
        ((reg->sts & __VSF_HW_ADC_STS_OCCE_BIT) != 0U)) {
        reg->sts = ~__VSF_HW_ADC_STS_OCCE_BIT;
        pending |= VSF_ADC_IRQ_MASK_CPL;
    }
    return pending;
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_channel_config)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    vsf_adc_channel_cfg_t *channel_cfgs_ptr,
    uint32_t channel_cfgs_cnt
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    VSF_HAL_ASSERT(channel_cfgs_ptr != NULL);

    if ((channel_cfgs_cnt == 0U) || (channel_cfgs_cnt > __VSF_HW_ADC_MAX_SEQ_LEN)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    for (uint32_t i = 0U; i < channel_cfgs_cnt; i++) {
        if (channel_cfgs_ptr[i].channel >= VSF_HW_ADC_CHANNEL_COUNT) {
            return VSF_ERR_INVALID_RANGE;
        }
        uint8_t ch = channel_cfgs_ptr[i].channel;
        uint8_t spt = (uint8_t)__vsf_hw_adc_map_sampletime(channel_cfgs_ptr[i].sample_cycles);
        adc_ptr->state.ch_list[i] = ch;
        __vsf_hw_adc_apply_channel_spt(adc_ptr->hw.reg, ch, spt);
    }
    adc_ptr->state.ch_count = (uint8_t)channel_cfgs_cnt;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_channel_request_once)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    vsf_adc_channel_cfg_t *channel_cfg_ptr,
    void *buffer_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    VSF_HAL_ASSERT(channel_cfg_ptr != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);

    if (channel_cfg_ptr->channel >= VSF_HW_ADC_CHANNEL_COUNT) {
        return VSF_ERR_INVALID_RANGE;
    }
    if (adc_ptr->state.enabled == 0U) {
        return VSF_ERR_NOT_READY;
    }
    if (adc_ptr->op.is_busy != 0U) {
        return VSF_ERR_BUSY;
    }

    adc_type *reg = adc_ptr->hw.reg;
    uint8_t spt = (uint8_t)__vsf_hw_adc_map_sampletime(channel_cfg_ptr->sample_cycles);
    __vsf_hw_adc_apply_channel_spt(reg, channel_cfg_ptr->channel, spt);

    adc_ptr->op.is_busy = 1U;
    reg->ctrl1 &= ~__VSF_HW_ADC_CTRL1_OCCEIEN_BIT;
    reg->osq1_bit.oclen = 0U;
    reg->osq3_bit.osn1  = channel_cfg_ptr->channel;
    reg->sts = ~__VSF_HW_ADC_STS_OCCE_BIT;
    reg->ctrl2 |= __VSF_HW_ADC_CTRL2_OCSWTRG_BIT;

    uint32_t spin = __VSF_HW_ADC_SPIN_LIMIT;
    // Spin-wait: single conversion at ADCCLK takes < 50 us
    while (((reg->sts & __VSF_HW_ADC_STS_OCCE_BIT) == 0U) && (spin > 0U)) {
        spin--;
    }

    *(uint16_t *)buffer_ptr = (uint16_t)reg->odt;
    adc_ptr->op.is_busy = 0U;

    if (((adc_ptr->irq.mask & VSF_ADC_IRQ_MASK_CPL) != 0) &&
        (adc_ptr->irq.isr.handler_fn != NULL)) {
        adc_ptr->irq.isr.handler_fn(
            adc_ptr->irq.isr.target_ptr,
            (vsf_adc_t *)adc_ptr,
            VSF_ADC_IRQ_MASK_CPL
        );
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_channel_request)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    VSF_HAL_ASSERT(buffer_ptr != NULL);

    if (count == 0U) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (adc_ptr->state.enabled == 0U) {
        return VSF_ERR_NOT_READY;
    }
    if (adc_ptr->op.is_busy != 0U) {
        return VSF_ERR_BUSY;
    }

    adc_type *reg = adc_ptr->hw.reg;
    adc_ptr->op.buffer  = (uint16_t *)buffer_ptr;
    adc_ptr->op.total   = (uint32_t)count;
    adc_ptr->op.index   = 0U;
    adc_ptr->op.is_busy = 1U;

    reg->osq1_bit.oclen = 0U;
    reg->osq3_bit.osn1  = adc_ptr->state.ch_list[0];
    reg->sts = ~__VSF_HW_ADC_STS_OCCE_BIT;
    reg->ctrl1 |= __VSF_HW_ADC_CTRL1_OCCEIEN_BIT;
    reg->ctrl2 |= __VSF_HW_ADC_CTRL2_OCSWTRG_BIT;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_ctrl)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr,
    vsf_adc_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static void VSF_MCONNECT(__, VSF_ADC_CFG_IMP_PREFIX, _adc_irqhandler)(
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t) *adc_ptr
) {
    VSF_HAL_ASSERT(adc_ptr != NULL);

    adc_type *reg = adc_ptr->hw.reg;
    if ((reg->sts & __VSF_HW_ADC_STS_OCCE_BIT) == 0U) {
        return;
    }

    uint16_t sample = (uint16_t)reg->odt;
    reg->sts = ~__VSF_HW_ADC_STS_OCCE_BIT;

    if ((adc_ptr->op.is_busy != 0U) && (adc_ptr->op.index < adc_ptr->op.total)) {
        adc_ptr->op.buffer[adc_ptr->op.index++] = sample;
        if (adc_ptr->op.index < adc_ptr->op.total) {
            uint8_t next_ch = adc_ptr->state.ch_list[adc_ptr->op.index % adc_ptr->state.ch_count];
            reg->osq3_bit.osn1 = next_ch;
            reg->ctrl2 |= __VSF_HW_ADC_CTRL2_OCSWTRG_BIT;
            return;
        }
        reg->ctrl1 &= ~__VSF_HW_ADC_CTRL1_OCCEIEN_BIT;
        adc_ptr->op.is_busy = 0U;
        if (((adc_ptr->irq.mask & VSF_ADC_IRQ_MASK_CPL) != 0) &&
            (adc_ptr->irq.isr.handler_fn != NULL)) {
            adc_ptr->irq.isr.handler_fn(
                adc_ptr->irq.isr.target_ptr,
                (vsf_adc_t *)adc_ptr,
                VSF_ADC_IRQ_MASK_CPL
            );
        }
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_ADC_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_ADC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_ADC_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_ADC_CFG_REIMPLEMENT_API_CTRL              ENABLED

#define VSF_ADC_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc_t)                                \
    VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc, __IDX) = {                       \
        .hw = {                                                                 \
            .reg  = VSF_MCONNECT(VSF_ADC_CFG_IMP_UPCASE_PREFIX, _ADC, __IDX,    \
                                 _REG),                                         \
            .clk  = &VSF_MCONNECT(VSF_ADC_CFG_IMP_UPCASE_PREFIX, _ADC, __IDX,   \
                                  _CLK),                                        \
            .en   = VSF_MCONNECT(VSF_ADC_CFG_IMP_UPCASE_PREFIX, _ADC, __IDX,    \
                                 _EN),                                          \
            .rst  = VSF_MCONNECT(VSF_ADC_CFG_IMP_UPCASE_PREFIX, _ADC, __IDX,    \
                                 _RST),                                         \
            .irqn = VSF_MCONNECT(VSF_ADC_CFG_IMP_UPCASE_PREFIX, _ADC, __IDX,    \
                                 _IRQN),                                        \
        },                                                                      \
        __HAL_OP};                                                              \
    void VSF_MCONNECT(VSF_HW_INTERRUPT,                                         \
                      VSF_MCONNECT(VSF_ADC_CFG_IMP_UPCASE_PREFIX, _ADC, __IDX,  \
                                   _IRQN))(void) {                              \
        uintptr_t irq_state = vsf_hal_irq_enter();                              \
        VSF_MCONNECT(__, VSF_ADC_CFG_IMP_PREFIX, _adc_irqhandler)(              \
            &VSF_MCONNECT(VSF_ADC_CFG_IMP_PREFIX, _adc, __IDX));                \
        vsf_hal_irq_leave(irq_state);                                           \
    }
#include "hal/driver/common/adc/adc_template.inc"

#endif /* VSF_HAL_USE_ADC == ENABLED */
/* EOF */
