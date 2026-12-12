/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#include "hal/vsf_hal.h"
#include "hal/driver/vendor_driver.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

enum {
    VSF_HW_CLK_PRESCALER_NONE           = 0,
    VSF_HW_CLK_PRESCALER_CONST,
    VSF_HW_CLK_PRESCALER_DIV,
    VSF_HW_CLK_PRESCALER_RSHIFT,
    VSF_HW_CLK_PRESCALER_FUNC,
};
enum {
    VSF_HW_CLK_TYPE_CONST,
    VSF_HW_CLK_TYPE_CLK,
    VSF_HW_CLK_TYPE_SEL,
};
enum {
    VSF_HW_CLK_RDY_BIT                  = 0,
    VSF_HW_CLK_RDY_MATCH_CLKSEL,
};

struct vsf_hw_clk_t {
    union {
        uint32_t clksel_region;
        uint32_t clkbypass_region;
        uint32_t clkcaltrim_region;
    };
    union {
        uint32_t clkprescaler_region;
        uint32_t clkcakkey_region;
    };
    uint32_t clken_region;
    uint32_t clkrdy_region;

    union {
        const vsf_hw_clk_t * const *clksel_mapper;
        uint32_t clk_freq_hz;
        const vsf_hw_clk_t *clksrc;
    };
    union {
        const uint16_t *clkprescaler_mapper;
        uint32_t prescaler;
        uint32_t (*getclk)(const vsf_hw_clk_t *clk, uint32_t clksrc_freq_hz, uint32_t prescaler);
    };

    uint8_t clksrc_type;
    uint8_t clkprescaler_type;
    uint8_t clkrdy_type;
    uint8_t clkprescaler_max;
};

/*============================ PROTOTYPES ====================================*/

static uint32_t __vsf_hw_pll_getclk(const vsf_hw_clk_t *clk, uint32_t clksrc_freq_hz, uint32_t prescaler);
static uint32_t __vsf_hw_pll_usb_getclk(const vsf_hw_clk_t *clk, uint32_t clksrc_freq_hz, uint32_t prescaler);

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_hw_clk_t VSF_HW_CLK_HSE = {
    .clkbypass_region           = VSF_HW_CLKRST_REGION(0x00, 18,  1),   // CRM_CTRL.HEXTBYPS
    .clken_region               = VSF_HW_CLKRST_REGION(0x00, 16,  1),   // CRM_CTRL.HEXTEN
    .clkrdy_region              = VSF_HW_CLKRST_REGION(0x00, 17,  1),   // CRM_CTRL.HEXTSTBL
    .clk_freq_hz                = HEXT_VALUE,
    .clksrc_type                = VSF_HW_CLK_TYPE_CONST,
};

const vsf_hw_clk_t VSF_HW_CLK_HSI48 = {
    .clkcaltrim_region          = VSF_HW_CLKRST_REGION(0x00,  2, 14),   // CRM_CTRL.HICKCAL & HICKTRIM
    .clkcakkey_region           = VSF_HW_CLKRST_REGION(0x28,  0,  8),   // CRM_MISC1.HICKCAL_KEY
    .clken_region               = VSF_HW_CLKRST_REGION(0x00,  0,  1),   // CRM_CTRL.HICKEN
    .clkrdy_region              = VSF_HW_CLKRST_REGION(0x00,  1,  1),   // CRM_CTRL.HICKSTBL
    .clk_freq_hz                = 48 * 1000 * 1000,
    .clksrc_type                = VSF_HW_CLK_TYPE_CONST,
};

const vsf_hw_clk_t VSF_HW_CLK_HSI8 = {
    .clksrc                     = &VSF_HW_CLK_HSI48,
    .clksrc_type                = VSF_HW_CLK_TYPE_CLK,
    .prescaler                  = 6,
    .clkprescaler_type          = VSF_HW_CLK_PRESCALER_CONST,
};

static const vsf_hw_clk_t * const __VSF_HW_CLK_HSI_CLKSEL_MAPPER[2] = {
    &VSF_HW_CLK_HSI8, &VSF_HW_CLK_HSI48
};
const vsf_hw_clk_t VSF_HW_CLK_HSI = {
    .clksel_region              = VSF_HW_CLKRST_REGION(0x28, 12,  1),   // CRM_MISC1.HICKDIV
    .clksel_mapper              = __VSF_HW_CLK_HSI_CLKSEL_MAPPER,
    .clksrc_type                = VSF_HW_CLK_TYPE_SEL,
};

const vsf_hw_clk_t VSF_HW_CLK_LSE = {
    .clkbypass_region           = VSF_HW_CLKRST_REGION(0x1C,  2,  1),   // CRM_BPDC.LEXTBYPS
    .clken_region               = VSF_HW_CLKRST_REGION(0x1C,  0,  1),   // CRM_BPDC.LEXTEN
    .clkrdy_region              = VSF_HW_CLKRST_REGION(0x1C,  1,  1),   // CRM_BPDC.LEXTSTBL
    .clk_freq_hz                = LEXT_VALUE,
    .clksrc_type                = VSF_HW_CLK_TYPE_CONST,
};

const vsf_hw_clk_t VSF_HW_CLK_LSI = {
    .clken_region               = VSF_HW_CLKRST_REGION(0x1D,  0,  1),   // CRM_CTRLSTS.LICKEN
    .clkrdy_region              = VSF_HW_CLKRST_REGION(0x1D,  1,  1),   // CRM_CTRLSTS.LICKSTBL
    .clk_freq_hz                = 40 * 1000,
    .clksrc_type                = VSF_HW_CLK_TYPE_CONST,
};

static const vsf_hw_clk_t * const __VSF_HW_CLK_HSI_TO_SYS_CLKSEL_MAPPER[2] = {
    &VSF_HW_CLK_HSI8, &VSF_HW_CLK_HSI
};
const vsf_hw_clk_t VSF_HW_CLK_HSI_TO_SYS = {
    .clksel_region              = VSF_HW_CLKRST_REGION(0x28, 14,  1),   // CRM_MISC1.HICK_TO_SCLK
    .clksel_mapper              = __VSF_HW_CLK_HSI_TO_SYS_CLKSEL_MAPPER,
    .clksrc_type                = VSF_HW_CLK_TYPE_SEL,
};

static const vsf_hw_clk_t * const __VSF_HW_CLK_PLL_CLKSEL_MAPPER[2] = {
    &VSF_HW_CLK_HSI8, &VSF_HW_CLK_HSE
};
const vsf_hw_clk_t VSF_HW_CLK_PLL = {
    .clken_region               = VSF_HW_CLKRST_REGION(0x00, 24,  1),   // CRM_CTRL.PLLEN
    .clkrdy_region              = VSF_HW_CLKRST_REGION(0x00, 25,  1),   // CRM_CTRL.PLLSTBL
    .clksel_region              = VSF_HW_CLKRST_REGION(0x01, 22,  1),   // CRM_PLLCFG.PLLRCS
    .clkprescaler_region        = VSF_HW_CLKRST_REGION(0x01,  0, 19),   // CRM_PLLCFG[18:0]
    .clksel_mapper              = __VSF_HW_CLK_PLL_CLKSEL_MAPPER,
    .clksrc_type                = VSF_HW_CLK_TYPE_SEL,
    .getclk                     = __vsf_hw_pll_getclk,
    .clkprescaler_type          = VSF_HW_CLK_PRESCALER_FUNC,
};

const vsf_hw_clk_t VSF_HW_CLK_PLL_USB = {
    .clkprescaler_region        = VSF_HW_CLKRST_REGION(0x29, 12,  4),   // CRM_MISC2.USBDIV
    .clksrc                     = &VSF_HW_CLK_PLL,
    .clksrc_type                = VSF_HW_CLK_TYPE_CLK,
    .getclk                     = __vsf_hw_pll_usb_getclk,
    .clkprescaler_type          = VSF_HW_CLK_PRESCALER_FUNC,
};

static const vsf_hw_clk_t * const __VSF_HW_CLK_SYS_CLKSEL_MAPPER[4] = {
    &VSF_HW_CLK_HSI_TO_SYS, &VSF_HW_CLK_HSE, &VSF_HW_CLK_PLL, NULL
};
const vsf_hw_clk_t VSF_HW_CLK_SYS = {
    .clksel_region              = VSF_HW_CLKRST_REGION(0x02,  0,  2),   // CRM_CFG.SCLKSEL
    .clkrdy_region              = VSF_HW_CLKRST_REGION(0x02,  2,  2),   // CRM_CFG.SCLKSTS
    .clksel_mapper              = __VSF_HW_CLK_SYS_CLKSEL_MAPPER,
    .clksrc_type                = VSF_HW_CLK_TYPE_SEL,
    .clkrdy_type                = VSF_HW_CLK_RDY_MATCH_CLKSEL,
};

static const uint16_t __VSF_HW_CLK_AHB_PRESCALER[16] = {
    1, 1, 1, 1, 1, 1, 1, 1, 2, 4, 8, 16, 64, 128, 256, 512
};
const vsf_hw_clk_t VSF_HW_CLK_AHB = {
    .clkprescaler_region        = VSF_HW_CLKRST_REGION(0x02,  4,  4),   // CRM_CFG.AHBDIV
    .clksrc                     = &VSF_HW_CLK_SYS,
    .clksrc_type                = VSF_HW_CLK_TYPE_CLK,
    .clkprescaler_mapper        = __VSF_HW_CLK_AHB_PRESCALER,
    .clkprescaler_type          = VSF_HW_CLK_PRESCALER_DIV,
};

const vsf_hw_clk_t VSF_HW_CLK_SYSTICK_EXT = {
    .clksrc                     = &VSF_HW_CLK_AHB,
    .clksrc_type                = VSF_HW_CLK_TYPE_CLK,
    .prescaler                  = 8,
    .clkprescaler_type          = VSF_HW_CLK_PRESCALER_CONST,
};

static const uint16_t __VSF_HW_CLK_APB_PRESCALER[8] = {
    1, 1, 1, 1, 2, 4, 8, 16
};
const vsf_hw_clk_t VSF_HW_CLK_APB1 = {
    .clkprescaler_region        = VSF_HW_CLKRST_REGION(0x02, 10,  3),   // CRM_CFG.APB1DIV
    .clksrc                     = &VSF_HW_CLK_AHB,
    .clksrc_type                = VSF_HW_CLK_TYPE_CLK,
    .clkprescaler_mapper        = __VSF_HW_CLK_APB_PRESCALER,
    .clkprescaler_type          = VSF_HW_CLK_PRESCALER_DIV,
};

const vsf_hw_clk_t VSF_HW_CLK_APB2 = {
    .clkprescaler_region        = VSF_HW_CLKRST_REGION(0x02, 13,  3),   // CRM_CFG.APB2DIV
    .clksrc                     = &VSF_HW_CLK_AHB,
    .clksrc_type                = VSF_HW_CLK_TYPE_CLK,
    .clkprescaler_mapper        = __VSF_HW_CLK_APB_PRESCALER,
    .clkprescaler_type          = VSF_HW_CLK_PRESCALER_DIV,
};

#if defined(VSF_HW_USB_OTG_MASK) && (VSF_HW_USB_OTG_MASK & (1 << 0))
static const vsf_hw_clk_t * const __VSF_HW_CLK_USBOTG0_CLKSEL_MAPPER[2] = {
    &VSF_HW_CLK_PLL_USB, &VSF_HW_CLK_HSI48
};
const vsf_hw_clk_t VSF_HW_CLK_USBOTG0 = {
    .clksel_region              = VSF_HW_CLKRST_REGION(0x28, 13,  1),   // CRM_MISC1.HICK_TO_USB
    .clksel_mapper              = __VSF_HW_CLK_USBOTG0_CLKSEL_MAPPER,
    .clksrc_type                = VSF_HW_CLK_TYPE_SEL,
};
#endif

#if defined(VSF_HW_USB_OTG_MASK) && (VSF_HW_USB_OTG_MASK & (1 << 1))
const vsf_hw_clk_t VSF_HW_CLK_USBOTG1 = {
    .clksel_region              = VSF_HW_CLKRST_REGION(0x28, 13,  1),   // CRM_MISC1.HICK_TO_USB
    .clksel_mapper              = __VSF_HW_CLK_USBOTG0_CLKSEL_MAPPER,
    .clksrc_type                = VSF_HW_CLK_TYPE_SEL,
};
#endif

VSF_CAL_WEAK(system_core_clock)
unsigned int system_core_clock = HICK_VALUE;

/*============================ IMPLEMENTATION ================================*/

void vsf_hw_clkrst_region_set(uint32_t region, uint_fast8_t value)
{
    uint8_t bit_length = (region >> 8) & 0xFF, bit_offset = (region >> 0) & 0x1F;
    VSF_HAL_ASSERT(!(value & ~((1u << bit_length) - 1)));
    uint8_t reg_word_offset = region >> 16;
    uint32_t mask = ((1u << bit_length) - 1) << bit_offset;

    vsf_atom32_op(
        &(((uint32_t *)CRM_BASE)[reg_word_offset]),
        (_ & ~mask) | ((uint32_t)value << bit_offset)
    );
}

uint_fast8_t vsf_hw_clkrst_region_get(uint32_t region)
{
    uint8_t bit_length = (region >> 8) & 0xFF, bit_offset = (region >> 0) & 0x1F;
    uint8_t reg_word_offset = region >> 16;

    return (((uint32_t *)CRM_BASE)[reg_word_offset] >> bit_offset) & ((1u << bit_length) - 1);
}

void vsf_hw_clkrst_region_set_bit(uint32_t region)
{
    VSF_HAL_ASSERT(1 == ((region >> 8) & 0xFF));
    uint8_t bit_offset = (region >> 0) & 0x1F;
    uint8_t reg_word_offset = region >> 16;

    vsf_atom_or(32,
        &(((uint32_t *)CRM_BASE)[reg_word_offset]),
        (1u << bit_offset)
    );
}

void vsf_hw_clkrst_region_clear_bit(uint32_t region)
{
    VSF_HAL_ASSERT(1 == ((region >> 8) & 0xFF));
    uint8_t bit_offset = (region >> 0) & 0x1F;
    uint8_t reg_word_offset = region >> 16;

    vsf_atom_and(32,
        &(((uint32_t *)CRM_BASE)[reg_word_offset]),
        ~(1u << bit_offset)
    );
}

uint_fast8_t vsf_hw_clkrst_region_get_bit(uint32_t region)
{
    VSF_HAL_ASSERT(1 == ((region >> 8) & 0xFF));
    uint8_t bit_offset = (region >> 0) & 0x1F;
    uint8_t reg_word_offset = region >> 16;

    return (((uint32_t *)CRM_BASE)[reg_word_offset] >> bit_offset) & 1;
}

void vsf_hw_update_flash_latency(uint32_t sys_clk_hz)
{
    if (sys_clk_hz > 200000000u) {
        flash_clock_divider_set(FLASH_CLOCK_DIV_3);
    } else if (sys_clk_hz > 100000000u) {
        flash_clock_divider_set(FLASH_CLOCK_DIV_2);
    } else {
        flash_clock_divider_set(FLASH_CLOCK_DIV_2);
    }
}

const vsf_hw_clk_t * vsf_hw_clk_get_src(const vsf_hw_clk_t *clk)
{
    VSF_HAL_ASSERT(clk != NULL);

    switch (clk->clksrc_type) {
    case VSF_HW_CLK_TYPE_CLK:
        return clk->clksrc;
    case VSF_HW_CLK_TYPE_SEL:
        return clk->clksel_mapper[vsf_hw_clkrst_region_get(clk->clksel_region)];
    default:
        return NULL;
    }
}

static uint32_t __vsf_hw_clk_get_src_freq_hz(const vsf_hw_clk_t *clk)
{
    VSF_HAL_ASSERT(clk != NULL);
    switch (clk->clksrc_type) {
    case VSF_HW_CLK_TYPE_CONST:
        return clk->clk_freq_hz;
    case VSF_HW_CLK_TYPE_CLK:
        VSF_HAL_ASSERT(clk->clksrc != NULL);
        return vsf_hw_clk_get_freq_hz(clk->clksrc);
    case VSF_HW_CLK_TYPE_SEL: {
            const vsf_hw_clk_t *clksrc = clk->clksel_mapper[vsf_hw_clkrst_region_get(clk->clksel_region)];
            if (NULL == clksrc) {
                return 0;
            }
            return vsf_hw_clk_get_freq_hz(clksrc);
        }
    default:
        VSF_HAL_ASSERT(false);
        return 0;
    }
}

uint32_t vsf_hw_clk_get_freq_hz(const vsf_hw_clk_t *clk)
{
    VSF_HAL_ASSERT(clk != NULL);

    if (    (clk->clken_region != 0)
        &&  !vsf_hw_clkrst_region_get_bit(clk->clken_region)) {
        return 0;
    }

    uint32_t clk_freq_hz = __vsf_hw_clk_get_src_freq_hz(clk);

    if (VSF_HW_CLK_PRESCALER_CONST == clk->clkprescaler_type) {
        VSF_HAL_ASSERT(clk->prescaler > 0);
        clk_freq_hz /= clk->prescaler;
    } else if (clk->clkprescaler_type != VSF_HW_CLK_PRESCALER_NONE) {
        bool isfunc = clk->clkprescaler_type == VSF_HW_CLK_PRESCALER_FUNC;
        uint32_t prescaler = 0;

        if (clk->clkprescaler_region != 0) {
            prescaler = vsf_hw_clkrst_region_get(clk->clkprescaler_region);
            if ((clk->clkprescaler_max != 0) && (prescaler > clk->clkprescaler_max)) {
                VSF_HAL_ASSERT(false);
                return 0;
            }
            if ((clk->clkprescaler_mapper != NULL) && !isfunc) {
                prescaler = clk->clkprescaler_mapper[prescaler];
            }
        }

        switch (clk->clkprescaler_type) {
        case VSF_HW_CLK_PRESCALER_DIV:
            VSF_HAL_ASSERT(prescaler > 0);
            clk_freq_hz /= prescaler;
            break;
        case VSF_HW_CLK_PRESCALER_RSHIFT:
            clk_freq_hz >>= prescaler;
            break;
        case VSF_HW_CLK_PRESCALER_FUNC:
            clk_freq_hz = clk->getclk(clk, clk_freq_hz, prescaler);
            break;
        }
    }
    return clk_freq_hz;
}

void vsf_hw_clk_enable(const vsf_hw_clk_t *clk)
{
    VSF_HAL_ASSERT(clk != NULL);
    if (clk->clken_region != 0) {
        vsf_hw_clkrst_region_set_bit(clk->clken_region);
    }
    while (!vsf_hw_clk_is_ready(clk));
}

void vsf_hw_clk_disable(const vsf_hw_clk_t *clk)
{
    VSF_HAL_ASSERT(clk != NULL);
    if (clk->clken_region != 0) {
        vsf_hw_clkrst_region_clear_bit(clk->clken_region);
    }
}

bool vsf_hw_clk_is_enabled(const vsf_hw_clk_t *clk)
{
    if (clk->clken_region != 0) {
        return !!vsf_hw_clkrst_region_get_bit(clk->clken_region);
    }
    return true;
}

bool vsf_hw_clk_is_ready(const vsf_hw_clk_t *clk)
{
    if (clk->clkrdy_region != 0) {
        switch (clk->clkrdy_type) {
        case VSF_HW_CLK_RDY_BIT:
            return !!vsf_hw_clkrst_region_get_bit(clk->clkrdy_region);
        case VSF_HW_CLK_RDY_MATCH_CLKSEL:
            return vsf_hw_clkrst_region_get(clk->clksel_region) == vsf_hw_clkrst_region_get(clk->clkrdy_region);
        }
    }
    return true;
}

vsf_err_t vsf_hw_clk_config(const vsf_hw_clk_t *clk, const vsf_hw_clk_t *clksrc, uint16_t prescaler, uint32_t freq_hz)
{
    VSF_HAL_ASSERT(clk != NULL);
    if (clksrc != NULL) {
        VSF_HAL_ASSERT(clk->clksel_region != 0);
        if (clk->clksrc_type != VSF_HW_CLK_TYPE_SEL) {
            VSF_HAL_ASSERT(false);
            return VSF_ERR_INVALID_PARAMETER;
        }

        uint8_t clksel_num = 1u << ((clk->clksel_region >> 8) & 0xFF);
        uint8_t clksel_idx = 0;
        for (; clksel_idx < clksel_num; clksel_idx++) {
            if (clk->clksel_mapper[clksel_idx] == clksrc) {
                break;
            }
        }
        if (clksel_idx >= clksel_num) {
            VSF_HAL_ASSERT(false);
            return VSF_ERR_INVALID_PARAMETER;
        }

        vsf_hw_clkrst_region_set(clk->clksel_region, clksel_idx);
        if (clk->clkrdy_region != 0 && clk->clkrdy_type == VSF_HW_CLK_RDY_MATCH_CLKSEL) {
            while (!vsf_hw_clk_is_ready(clk));
        }
    }

    if (prescaler != 0) {
        VSF_HAL_ASSERT(clk->clkprescaler_region != 0);

        switch (clk->clkprescaler_type) {
        case VSF_HW_CLK_PRESCALER_DIV:
            if (clk->clkprescaler_mapper != NULL) {
                uint8_t prescaler_num = 1u << ((clk->clkprescaler_region >> 8) & 0xFF);
                for (uint8_t i = 0; i < prescaler_num; i++) {
                    if (clk->clkprescaler_mapper[i] == prescaler) {
                        prescaler = i;
                        break;
                    }
                }
            }
            break;
        case VSF_HW_CLK_PRESCALER_RSHIFT: {
                uint16_t i = 0;
                while (prescaler > 1) {
                    prescaler >>= 1;
                    i++;
                }
                if (((1u << ((clk->clkprescaler_region >> 8) & 0xFF)) - 1) < i) {
                    VSF_HAL_ASSERT(false);
                    return VSF_ERR_INVALID_PARAMETER;
                }
                prescaler = i;
            }
            break;
        case VSF_HW_CLK_PRESCALER_CONST:
        case VSF_HW_CLK_PRESCALER_FUNC:
            VSF_HAL_ASSERT(false);
            return VSF_ERR_INVALID_PARAMETER;
        }

        if ((clk->clkprescaler_max != 0) && (prescaler > clk->clkprescaler_max)) {
            VSF_HAL_ASSERT(false);
            return VSF_ERR_INVALID_PARAMETER;
        }
        vsf_hw_clkrst_region_set(clk->clkprescaler_region, prescaler);
    } else if (freq_hz != 0) {
        uint32_t clk_freq_hz = __vsf_hw_clk_get_src_freq_hz(clk);
        VSF_HAL_ASSERT(clk_freq_hz >= freq_hz);
        return vsf_hw_clk_config(clk, NULL, clk_freq_hz / freq_hz, 0);
    }
    return VSF_ERR_NONE;
}

static uint32_t __vsf_hw_pll_getclk(const vsf_hw_clk_t *clk, uint32_t clksrc_freq_hz, uint32_t prescaler)
{
    uint32_t pll_ms = CRM->pllcfg_bit.pllms;
    uint32_t pll_ns = CRM->pllcfg_bit.pllns;
    uint32_t pll_fr = 1u << CRM->pllcfg_bit.pllfr;
    if (pll_ms == 0) {
        return 0;
    }
    return (uint32_t)(((uint64_t)clksrc_freq_hz * pll_ns) / (pll_ms * pll_fr));
}

static uint32_t __vsf_hw_pll_usb_getclk(const vsf_hw_clk_t *clk, uint32_t clksrc_freq_hz, uint32_t prescaler)
{
    static const uint8_t usbdiv_x2[13] = {
        3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 14
    };
    if (prescaler >= dimof(usbdiv_x2)) {
        return 0;
    }
    return (uint32_t)(((uint64_t)clksrc_freq_hz * 2u) / usbdiv_x2[prescaler]);
}

vsf_err_t vsf_hw_clock_preset_config(vsf_hw_sysclk_preset_t preset)
{
    uint16_t pll_ns;
    crm_pll_fr_type pll_fr;
    crm_usb_div_type usb_div;
    crm_apb1_div_type apb1_div;
    crm_apb2_div_type apb2_div;
    pwc_ldo_output_voltage_type ldo;
    flash_clock_divider_type fdiv;

    switch (preset) {
    case VSF_HW_SYSCLK_288M:
        pll_ns   = 144;
        pll_fr   = CRM_PLL_FR_4;
        usb_div  = CRM_USB_DIV_6;
        apb1_div = CRM_APB1_DIV_2;
        apb2_div = CRM_APB2_DIV_2;
        ldo      = PWC_LDO_OUTPUT_1V3;
        fdiv     = FLASH_CLOCK_DIV_3;
        break;
    case VSF_HW_SYSCLK_216M:
        pll_ns   = 108;
        pll_fr   = CRM_PLL_FR_4;
        usb_div  = CRM_USB_DIV_4_5;
        apb1_div = CRM_APB1_DIV_2;
        apb2_div = CRM_APB2_DIV_2;
        ldo      = PWC_LDO_OUTPUT_1V3;
        fdiv     = FLASH_CLOCK_DIV_3;
        break;
    case VSF_HW_SYSCLK_144M:
        pll_ns   = 72;
        pll_fr   = CRM_PLL_FR_4;
        usb_div  = CRM_USB_DIV_3;
        apb1_div = CRM_APB1_DIV_1;
        apb2_div = CRM_APB2_DIV_1;
        ldo      = PWC_LDO_OUTPUT_1V2;
        fdiv     = FLASH_CLOCK_DIV_2;
        break;
    case VSF_HW_SYSCLK_72M:
        pll_ns   = 72;
        pll_fr   = CRM_PLL_FR_8;
        usb_div  = CRM_USB_DIV_1_5;
        apb1_div = CRM_APB1_DIV_1;
        apb2_div = CRM_APB2_DIV_1;
        ldo      = PWC_LDO_OUTPUT_1V1;
        fdiv     = FLASH_CLOCK_DIV_2;
        break;
    default:
        return VSF_ERR_INVALID_PARAMETER;
    }

    /* Switch safely back to HICK before altering PLL/LDO/flash divider */
    CRM->ctrl_bit.hicken = TRUE;
    while (CRM->ctrl_bit.hickstbl != SET) {
    }
    CRM->cfg_bit.sclksel = CRM_SCLK_HICK;
    while (CRM->cfg_bit.sclksts != CRM_SCLK_HICK) {
    }

    CRM->ctrl_bit.pllen = FALSE;
    CRM->apb1en_bit.pwcen = TRUE;
    PWC->ldoov_bit.ldoovsel = ldo;
    FLASH->divr_bit.fdiv = fdiv;

    CRM->ctrl_bit.hexten = TRUE;
    for (uint32_t t = 0; (CRM->ctrl_bit.hextstbl != SET) && (t < 0x100000u); t++) {
    }
    if (CRM->ctrl_bit.hextstbl != SET) {
        return VSF_ERR_FAIL;
    }

    CRM->pllcfg_bit.pllrcs = CRM_PLL_SOURCE_HEXT;
    CRM->pllcfg_bit.pllms  = 1;
    CRM->pllcfg_bit.pllns  = pll_ns;
    CRM->pllcfg_bit.pllfr  = pll_fr;

    CRM->misc1_bit.hick_to_usb = 0;
    CRM->misc2_bit.usbdiv = usb_div;

    CRM->ctrl_bit.pllen = TRUE;
    while (CRM->ctrl_bit.pllstbl != SET) {
    }

    CRM->cfg_bit.ahbdiv  = CRM_AHB_DIV_1;
    CRM->cfg_bit.apb2div = apb2_div;
    CRM->cfg_bit.apb1div = apb1_div;

    CRM->misc2_bit.auto_step_en = 3;
    CRM->cfg_bit.sclksel = CRM_SCLK_PLL;
    while (CRM->cfg_bit.sclksts != CRM_SCLK_PLL) {
    }
    CRM->misc2_bit.auto_step_en = 0;

    system_core_clock_update();
    return VSF_ERR_NONE;
}

uint32_t vsf_hw_get_eopb0_sram_kb(void)
{
    uint8_t eopb0 = (uint8_t)(USD->eopb0 & 0xFFu);
    switch (eopb0) {
    case 0x00: return 512u;
    case 0x01: return 448u;
    case 0x02:
    case 0xFF: return 384u;
    case 0x03: return 320u;
    case 0x04: return 256u;
    case 0x05: return 192u;
    case 0x06: return 128u;
    default:   return 384u;
    }
}

VSF_CAL_WEAK(SystemInit)
void SystemInit(void)
{
#if defined(__FPU_USED) && (__FPU_USED == 1U)
    SCB->CPACR |= ((3UL << 10U * 2U) | (3UL << 11U * 2U));
#endif

    CRM->ctrl_bit.hicken = TRUE;
    while (CRM->ctrl_bit.hickstbl != SET) {
    }

    CRM->cfg_bit.sclksel = CRM_SCLK_HICK;
    while (CRM->cfg_bit.sclksts != CRM_SCLK_HICK) {
    }

    CRM->ctrl &= ~(0x010D0000U);
    CRM->cfg = 0;
    CRM->pllcfg = 0x00033002U;

    CRM->misc1_bit.hick_to_sclk = 1;
    __ISB();
    CRM->misc1_bit.hickdiv = 0;
    __ISB();
    CRM->misc1 = 0;
    __ISB();

    CRM->clkint = 0x009F0000U;

#ifdef VECT_TAB_SRAM
    SCB->VTOR = SRAM_BASE;
#else
    SCB->VTOR = FLASH_BASE;
#endif
}

VSF_CAL_WEAK(system_core_clock_update)
void system_core_clock_update(void)
{
    system_core_clock = vsf_hw_clk_get_freq_hz(&VSF_HW_CLK_AHB);
}

uint32_t vsf_hw_tmr_get_input_clk_hz(const vsf_hw_clk_t *clk, uint8_t is_apb2)
{
    uint32_t pclk_hz = vsf_hw_clk_get_freq_hz(clk);
    uint32_t apb_div = (is_apb2 != 0U) ? CRM->cfg_bit.apb2div : CRM->cfg_bit.apb1div;
    // AT32F43X doubles TMR input clock when APB prescaler >= 2 (bit 2 of apb1div/apb2div is set)
    if ((apb_div & (1UL << 2)) != 0U) {
        return pclk_hz * 2U;
    }
    return pclk_hz;
}

/* EOF */
