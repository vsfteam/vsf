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
#include "./driver.h"

/*============================ MACROS ========================================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

#define VSF_VERSATILEPB_WEAK_ISR(__NAME)                                        \
    VSF_CAL_WEAK(__NAME)                                                        \
    void __NAME(void)                                                           \
    {                                                                           \
    }

VSF_VERSATILEPB_WEAK_ISR(TIMER0_1_IRQHandler)
VSF_VERSATILEPB_WEAK_ISR(TIMER2_3_IRQHandler)
VSF_VERSATILEPB_WEAK_ISR(UART0_IRQHandler)
VSF_VERSATILEPB_WEAK_ISR(UART1_IRQHandler)
VSF_VERSATILEPB_WEAK_ISR(UART2_IRQHandler)
VSF_VERSATILEPB_WEAK_ISR(MCI0_IRQHandler)

/*============================ IMPLEMENTATION ================================*/

void vsf_hw_versatilepb_irq_enable(IRQn_Type irqn)
{
    uint32_t bit = 1UL << (uint32_t)irqn;
    if (bit & VSF_VERSATILEPB_SIC_IRQ_MASK) {
        VSF_VERSATILEPB_SIC_ENABLE = bit;
        VSF_VERSATILEPB_SIC_PICENABLE = bit;
    }
    VSF_VERSATILEPB_VIC_INTENABLE = bit;
}

void vsf_hw_versatilepb_irq_disable(IRQn_Type irqn)
{
    uint32_t bit = 1UL << (uint32_t)irqn;
    VSF_VERSATILEPB_VIC_INTENCLEAR = bit;
    if (bit & VSF_VERSATILEPB_SIC_IRQ_MASK) {
        VSF_VERSATILEPB_SIC_ENCLR = bit;
        VSF_VERSATILEPB_SIC_PICENCLR = bit;
    }
}

VSF_CAL_ROOT void IRQ_Handler(void)
{
    uint32_t vic_status = VSF_VERSATILEPB_VIC_IRQSTATUS;
    uint32_t sic_status = VSF_VERSATILEPB_SIC_STATUS;

    if (vic_status & (1UL << TIMER0_1_IRQn)) {
        TIMER0_1_IRQHandler();
    }
    if (vic_status & (1UL << TIMER2_3_IRQn)) {
        TIMER2_3_IRQHandler();
    }
    if (vic_status & (1UL << UART0_IRQn)) {
        UART0_IRQHandler();
    }
    if (vic_status & (1UL << UART1_IRQn)) {
        UART1_IRQHandler();
    }
    if (vic_status & (1UL << UART2_IRQn)) {
        UART2_IRQHandler();
    }
    if ((vic_status & (1UL << MCI0_IRQn)) || (sic_status & (1UL << MCI0_IRQn))) {
        MCI0_IRQHandler();
    }
}

bool vsf_driver_init(void)
{
    VSF_VERSATILEPB_VIC_INTENCLEAR = 0xFFFFFFFFUL;
    VSF_VERSATILEPB_VIC_INTSELECT = 0x00000000UL;
    VSF_VERSATILEPB_SIC_ENCLR = 0xFFFFFFFFUL;
    VSF_VERSATILEPB_SIC_PICENCLR = 0xFFFFFFFFUL;
    return true;
}

/* EOF */
