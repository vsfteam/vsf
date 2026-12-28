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

#include "hal/vsf_hal_cfg.h"
#include "./device.h"

/*============================ MACROS ========================================*/

#ifndef M480_PLLSRC
#   define M480_PLLSRC                      M480_PLLSRC_HXT
#endif
#ifndef M480_HCLKSRC
#   define M480_HCLKSRC                     M480_HCLKSRC_PLLFOUT
#endif
#ifndef M480_LXT_FREQ_HZ
#   define M480_LXT_FREQ_HZ                 0
#endif
#define M480_HIRC_FREQ_HZ                   (12 * 1000 * 1000)
#define M480_LIRC_FREQ_HZ                   (10 * 1000)

#define M480_CLK_PLLCTL_NO_1                (0x0UL << CLK_PLLCTL_OUTDIV_Pos)
#define M480_CLK_PLLCTL_NO_2                (0x1UL << CLK_PLLCTL_OUTDIV_Pos)
#define M480_CLK_PLLCTL_NO_4                (0x3UL << CLK_PLLCTL_OUTDIV_Pos)

#define M480_CLK_CLKSEL0_HCLKSEL_HXT        (0x00UL << CLK_CLKSEL0_HCLKSEL_Pos)
#define M480_CLK_CLKSEL0_HCLKSEL_LXT        (0x01UL << CLK_CLKSEL0_HCLKSEL_Pos)
#define M480_CLK_CLKSEL0_HCLKSEL_PLL        (0x02UL << CLK_CLKSEL0_HCLKSEL_Pos)
#define M480_CLK_CLKSEL0_HCLKSEL_LIRC       (0x03UL << CLK_CLKSEL0_HCLKSEL_Pos)
#define M480_CLK_CLKSEL0_HCLKSEL_HIRC       (0x07UL << CLK_CLKSEL0_HCLKSEL_Pos)

#define M480_CLK_CLKSEL1_TIM0SEL_HXT        (0x00UL << CLK_CLKSEL1_TMR0SEL_Pos)
#define M480_CLK_CLKSEL1_TIM0SEL_LXT        (0x01UL << CLK_CLKSEL1_TMR0SEL_Pos)
#define M480_CLK_CLKSEL1_TIM0SEL_PCLK       (0x02UL << CLK_CLKSEL1_TMR0SEL_Pos)
#define M480_CLK_CLKSEL1_TIM0SEL_EXTTRG     (0x03UL << CLK_CLKSEL1_TMR0SEL_Pos)
#define M480_CLK_CLKSEL1_TIM0SEL_LIRC       (0x05UL << CLK_CLKSEL1_TMR0SEL_Pos)
#define M480_CLK_CLKSEL1_TIM0SEL_HIRC       (0x07UL << CLK_CLKSEL1_TMR0SEL_Pos)

#define M480_TCSR_MODE_ONESHOT              (0x00UL << TIMER_CTL_OPMODE_Pos)
#define M480_TCSR_MODE_PERIODIC             (0x01UL << TIMER_CTL_OPMODE_Pos)
#define M480_TCSR_MODE_TOGGLE               (0x02UL << TIMER_CTL_OPMODE_Pos)
#define M480_TCSR_MODE_COUNTINUOUS          (0x03UL << TIMER_CTL_OPMODE_Pos)

/*============================ MACROFIED FUNCTIONS ===========================*/

#define M480_CLK_PLLCTL_NR(x)               (((x) - 1) << 9)
#define M480_CLK_PLLCTL_NF(x)               (((x) - 2) << 0)

/*============================ TYPES =========================================*/

typedef enum m480_hclksrc_t {
    M480_HCLKSRC_HIRC = 7,
    M480_HCLKSRC_PLL2FOUT = 4,
    M480_HCLKSRC_LIRC = 3,
    M480_HCLKSRC_PLLFOUT = 2,
    M480_HCLKSRC_LXT = 1,
    M480_HCLKSRC_HXT = 0,
} m480_hclksrc_t;

typedef enum m480_pclksrc_t {
    M480_PCLKSRC_HCLK = 0,
    M480_PCLKSRC_HCLKd2 = 1,
} m480_pclksrc_t;

typedef enum m480_pllsrc_t {
    M480_PLLSRC_HXT = 0,
    M480_PLLSRC_HIRC = 1,
    M480_PLLSRC_NONE = -1,
} m480_pllsrc_t;

/*============================ GLOBAL VARIABLES ==============================*/

uint32_t SystemCoreClock = __HIRC; // vsf-qa: allow-hal-mutable-static (CMSIS system_M480.h required clock global)
uint32_t CyclesPerUs = (__HIRC / 1000000UL); // vsf-qa: allow-hal-mutable-static (CMSIS system_M480.h required clock global)
uint32_t PllClock = __HIRC; // vsf-qa: allow-hal-mutable-static (CMSIS system_M480.h required clock global)

/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

// TODO: if these initialization is implemented in startup file, remove here
int __low_level_init(void)
{
    // to use SRAM BANK2
    CLK->AHBCLK |= CLK_AHBCLK_SPIMCKEN_Msk;
    SPIM->CTL1 |= 1 << 2;

    return 1;
}

/*! \note initialize device driver
 *  \param none
 *  \retval true initialization succeeded.
 *  \retval false initialization failed
 */
bool vsf_driver_init(void)
{
    uint32_t temp32;
    uint32_t freq_in;
    bool state = m480_reg_unlock();
    bool hxt_ready = false;

    // Enable HIRC first and switch HCLK to HIRC safely before modifying PLL
    CLK->PWRCTL |= CLK_PWRCTL_HIRCEN_Msk;
    // vsf-qa: allow-non-fifo-hw-wait (HIRC oscillator stabilization during early driver init)
    for (uint32_t timeout = 500000u; (timeout > 0u) && ((CLK->STATUS & CLK_STATUS_HIRCSTB_Msk) != CLK_STATUS_HIRCSTB_Msk); timeout--) {}
    if ((CLK->STATUS & CLK_STATUS_HIRCSTB_Msk) != CLK_STATUS_HIRCSTB_Msk) {
        m480_reg_lock(state);
        return false;
    }
    CLK->CLKSEL0 = (CLK->CLKSEL0 & (~CLK_CLKSEL0_HCLKSEL_Msk)) | M480_CLK_CLKSEL0_HCLKSEL_HIRC;
    CLK->CLKDIV0 &= (~CLK_CLKDIV0_HCLKDIV_Msk);

    // Try HXT if selected
    if ((M480_PLLSRC == M480_PLLSRC_HXT) || (M480_HCLKSRC == M480_HCLKSRC_HXT)) {
        CLK->PWRCTL |= CLK_PWRCTL_HXTEN_Msk;
        // vsf-qa: allow-non-fifo-hw-wait (bounded wait for optional external crystal)
        for (uint32_t timeout = 500000u; timeout > 0u; timeout--) {
            if ((CLK->STATUS & CLK_STATUS_HXTSTB_Msk) == CLK_STATUS_HXTSTB_Msk) {
                hxt_ready = true;
                break;
            }
        }
    }

    // Enable PLL
    if (M480_HCLKSRC == M480_HCLKSRC_PLLFOUT) {
        uint8_t no;
        uint32_t no_mask;

        switch (M480_PLLSRC) {
        case M480_PLLSRC_HXT:
            if (hxt_ready) {
                temp32 = 0;
                freq_in = M480_HXT_FREQ_HZ;
            } else {
                // Fallback to internal 12MHz HIRC when external crystal is absent
                temp32 = CLK_PLLCTL_PLLSRC_Msk;
                freq_in = M480_HIRC_FREQ_HZ;
            }
            break;
        case M480_PLLSRC_HIRC:
            temp32 = CLK_PLLCTL_PLLSRC_Msk;
            freq_in = M480_HIRC_FREQ_HZ;
            break;
        default:
            m480_reg_lock(state);
            return false;
        }

        if ((M480_PLL_FREQ_HZ * 1 > (200 * 1000 * 1000)) &&
                (M480_PLL_FREQ_HZ * 1 < (500 * 1000 * 1000))) {
            no = 1;
            no_mask = M480_CLK_PLLCTL_NO_1;
        } else if ((M480_PLL_FREQ_HZ * 2 > (200 * 1000 * 1000)) &&
                (M480_PLL_FREQ_HZ * 2 < (500 * 1000 * 1000))) {
            no = 2;
            no_mask = M480_CLK_PLLCTL_NO_2;
        } else if ((M480_PLL_FREQ_HZ * 4 > (200 * 1000 * 1000)) &&
                (M480_PLL_FREQ_HZ * 4 < (500 * 1000 * 1000))) {
            no = 4;
            no_mask = M480_CLK_PLLCTL_NO_4;
        } else {
            m480_reg_lock(state);
            return false;
        }

        CLK->PLLCTL |= CLK_PLLCTL_PD_Msk;
        CLK->PLLCTL = temp32 | no_mask |
            M480_CLK_PLLCTL_NR(freq_in / 6000000) |
            M480_CLK_PLLCTL_NF(M480_PLL_FREQ_HZ * no / 12000000);
        // vsf-qa: allow-non-fifo-hw-wait (PLL lock stabilization during early driver init)
        for (uint32_t timeout = 500000u; (timeout > 0u) && ((CLK->STATUS & CLK_STATUS_PLLSTB_Msk) != CLK_STATUS_PLLSTB_Msk); timeout--) {}
        if ((CLK->STATUS & CLK_STATUS_PLLSTB_Msk) != CLK_STATUS_PLLSTB_Msk) {
            m480_reg_lock(state);
            return false;
        }
    }

    if (M480_HCLK_FREQ_HZ <= 27 * 1000 * 1000) {
        FMC->CYCCTL = 1;
    } else if (M480_HCLK_FREQ_HZ <= 54 * 1000 * 1000) {
        FMC->CYCCTL = 2;
    } else if (M480_HCLK_FREQ_HZ <= 81 * 1000 * 1000) {
        FMC->CYCCTL = 3;
    } else if (M480_HCLK_FREQ_HZ <= 108 * 1000 * 1000) {
        FMC->CYCCTL = 4;
    } else if (M480_HCLK_FREQ_HZ <= 135 * 1000 * 1000) {
        FMC->CYCCTL = 5;
    } else if (M480_HCLK_FREQ_HZ <= 162 * 1000 * 1000) {
        FMC->CYCCTL = 6;
    } else {
        FMC->CYCCTL = 8;
    }

    // set hclk
    switch (M480_HCLKSRC) {
    case M480_HCLKSRC_HIRC:
        freq_in = M480_HIRC_FREQ_HZ;
        temp32 = M480_CLK_CLKSEL0_HCLKSEL_HIRC;
        break;
    case M480_HCLKSRC_LIRC:
        freq_in = M480_LIRC_FREQ_HZ;
        temp32 = M480_CLK_CLKSEL0_HCLKSEL_LIRC;
        break;
    case M480_HCLKSRC_PLLFOUT:
        freq_in = M480_PLL_FREQ_HZ;
        temp32 = M480_CLK_CLKSEL0_HCLKSEL_PLL;
        break;
    case M480_HCLKSRC_LXT:
        freq_in = M480_LXT_FREQ_HZ;
        temp32 = M480_CLK_CLKSEL0_HCLKSEL_LXT;
        break;
    case M480_HCLKSRC_HXT:
        freq_in = M480_HXT_FREQ_HZ;
        temp32 = M480_CLK_CLKSEL0_HCLKSEL_HXT;
        break;
    default:
        m480_reg_lock(state);
        return false;
    }

    // hclk div
    CLK->CLKDIV0 = (CLK->CLKDIV0 & ~CLK_CLKDIV0_HCLKDIV_Msk) | ((freq_in / M480_HCLK_FREQ_HZ) - 1);
    // pclk div
    CLK->PCLKDIV = 0;
    switch (M480_PCLK0_FREQ_HZ) {
    case M480_HCLK_FREQ_HZ:         break;
    case M480_HCLK_FREQ_HZ / 2:     CLK->PCLKDIV |= 1; break;
    case M480_HCLK_FREQ_HZ / 4:     CLK->PCLKDIV |= 2; break;
    case M480_HCLK_FREQ_HZ / 8:     CLK->PCLKDIV |= 3; break;
    case M480_HCLK_FREQ_HZ / 16:    CLK->PCLKDIV |= 4; break;
    default:
        VSF_HAL_ASSERT(false);
    }
    switch (M480_PCLK1_FREQ_HZ) {
    case M480_HCLK_FREQ_HZ:         break;
    case M480_HCLK_FREQ_HZ / 2:     CLK->PCLKDIV |= 1 << 4; break;
    case M480_HCLK_FREQ_HZ / 4:     CLK->PCLKDIV |= 2 << 4; break;
    case M480_HCLK_FREQ_HZ / 8:     CLK->PCLKDIV |= 3 << 4; break;
    case M480_HCLK_FREQ_HZ / 16:    CLK->PCLKDIV |= 4 << 4; break;
    default:
        VSF_HAL_ASSERT(false);
    }

    // enable hclk from real source
    CLK->CLKSEL0 = (CLK->CLKSEL0 & ~CLK_CLKSEL0_HCLKSEL_Msk) | temp32;

    m480_reg_lock(state);
    SystemCoreClockUpdate();

    return true;
}

static uint32_t __m480_calc_pll_clk(void)
{
    uint32_t pll_reg = CLK->PLLCTL;
    if (pll_reg & CLK_PLLCTL_PD_Msk) {
        return 0u;
    }

    static const uint8_t no_tbl[4] = { 1u, 2u, 2u, 4u };
    uint32_t fin = M480_HIRC_FREQ_HZ;
    if (!(pll_reg & CLK_PLLCTL_PLLSRC_Msk)) {
        fin = M480_HXT_FREQ_HZ;
    }
    uint32_t nr = ((pll_reg & CLK_PLLCTL_INDIV_Msk) >> CLK_PLLCTL_INDIV_Pos) + 1u;
    uint32_t nf = ((pll_reg & CLK_PLLCTL_FBDIV_Msk) >> CLK_PLLCTL_FBDIV_Pos) + 2u;
    uint32_t no = no_tbl[(pll_reg & CLK_PLLCTL_OUTDIV_Msk) >> CLK_PLLCTL_OUTDIV_Pos];
    return (((fin >> 2) * nf) / (nr * no) << 2) * 2u;
}

void SystemCoreClockUpdate(void)
{
    uint32_t freq;
    PllClock = __m480_calc_pll_clk();

    switch (CLK->CLKSEL0 & CLK_CLKSEL0_HCLKSEL_Msk) {
    case M480_CLK_CLKSEL0_HCLKSEL_HXT:
        freq = M480_HXT_FREQ_HZ;
        break;
    case M480_CLK_CLKSEL0_HCLKSEL_LXT:
        freq = M480_LXT_FREQ_HZ;
        break;
    case M480_CLK_CLKSEL0_HCLKSEL_PLL:
        freq = PllClock;
        break;
    case M480_CLK_CLKSEL0_HCLKSEL_LIRC:
        freq = M480_LIRC_FREQ_HZ;
        break;
    case M480_CLK_CLKSEL0_HCLKSEL_HIRC:
    default:
        freq = M480_HIRC_FREQ_HZ;
        break;
    }

    uint32_t div = ((CLK->CLKDIV0 & CLK_CLKDIV0_HCLKDIV_Msk) >> CLK_CLKDIV0_HCLKDIV_Pos) + 1u;
    SystemCoreClock = freq / div;
    CyclesPerUs = (SystemCoreClock + 500000UL) / 1000000UL;
}

void SystemInit(void)
{
    SystemCoreClockUpdate();
}

/* EOF */
