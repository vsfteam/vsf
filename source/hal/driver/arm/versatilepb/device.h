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

/*============================ MACROS ========================================*/

#if defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__)

#   define VSF_ARCH_PRI_NUM             4
#   define VSF_ARCH_PRI_BIT             2
#   define VSF_DEV_SWI_NUM              0

#elif defined(__VSF_HAL_SHOW_VENDOR_INFO__)

#else

#ifndef __HAL_DEVICE_ARM_VERSATILEPB_H__
#define __HAL_DEVICE_ARM_VERSATILEPB_H__

/*============================ INCLUDES ======================================*/

#include "hal/arch/vsf_arch.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

// ARM VersatilePB interrupt controllers (PL190 VIC + Secondary Interrupt Controller)
#define VSF_VERSATILEPB_VIC_BASE        0x10140000UL
#define VSF_VERSATILEPB_VIC_IRQSTATUS   (*(volatile uint32_t *)(VSF_VERSATILEPB_VIC_BASE + 0x00UL))
#define VSF_VERSATILEPB_VIC_INTSELECT   (*(volatile uint32_t *)(VSF_VERSATILEPB_VIC_BASE + 0x0CUL))
#define VSF_VERSATILEPB_VIC_INTENABLE   (*(volatile uint32_t *)(VSF_VERSATILEPB_VIC_BASE + 0x10UL))
#define VSF_VERSATILEPB_VIC_INTENCLEAR  (*(volatile uint32_t *)(VSF_VERSATILEPB_VIC_BASE + 0x14UL))

#define VSF_VERSATILEPB_SIC_BASE        0x10003000UL
#define VSF_VERSATILEPB_SIC_STATUS      (*(volatile uint32_t *)(VSF_VERSATILEPB_SIC_BASE + 0x00UL))
#define VSF_VERSATILEPB_SIC_ENABLE      (*(volatile uint32_t *)(VSF_VERSATILEPB_SIC_BASE + 0x08UL))
#define VSF_VERSATILEPB_SIC_ENCLR       (*(volatile uint32_t *)(VSF_VERSATILEPB_SIC_BASE + 0x0CUL))
#define VSF_VERSATILEPB_SIC_PICENABLE   (*(volatile uint32_t *)(VSF_VERSATILEPB_SIC_BASE + 0x20UL))
#define VSF_VERSATILEPB_SIC_PICENCLR    (*(volatile uint32_t *)(VSF_VERSATILEPB_SIC_BASE + 0x24UL))

// PL181 MMCI0
#define VSF_VERSATILEPB_MMCI0_BASE      0x10005000UL
#define VSF_VERSATILEPB_MMCI_CLK_HZ     24000000UL

// PL011 UARTs (24 MHz reference clock)
#define VSF_VERSATILEPB_UART0_BASE      0x101F1000UL
#define VSF_VERSATILEPB_UART1_BASE      0x101F2000UL
#define VSF_VERSATILEPB_UART2_BASE      0x101F3000UL
#define VSF_VERSATILEPB_UART_CLK_HZ     24000000UL

// SP804 Dual Timers (1 MHz reference clock)
#define VSF_VERSATILEPB_TIMER0_BASE     0x101E2000UL
#define VSF_VERSATILEPB_TIMER1_BASE     0x101E3000UL
#define VSF_VERSATILEPB_TIMER_CLK_HZ    1000000UL

#define VSF_VERSATILEPB_SIC_IRQ_MASK    (1UL << MCI0_IRQn)

// HAL hardware instance descriptors
#define VSF_HW_SDIO_COUNT               1
#define VSF_HW_SDIO0_REG                VSF_VERSATILEPB_MMCI0_BASE
#define VSF_HW_SDIO0_IRQN               MCI0_IRQn
#define VSF_HW_SDIO0_IRQHandler         MCI0_IRQHandler

#define VSF_HW_USART_COUNT              3
#define VSF_HW_USART0_REG               VSF_VERSATILEPB_UART0_BASE
#define VSF_HW_USART0_IRQN              UART0_IRQn
#define VSF_HW_USART0_IRQHandler        UART0_IRQHandler
#define VSF_HW_USART1_REG               VSF_VERSATILEPB_UART1_BASE
#define VSF_HW_USART1_IRQN              UART1_IRQn
#define VSF_HW_USART1_IRQHandler        UART1_IRQHandler
#define VSF_HW_USART2_REG               VSF_VERSATILEPB_UART2_BASE
#define VSF_HW_USART2_IRQN              UART2_IRQn
#define VSF_HW_USART2_IRQHandler        UART2_IRQHandler

#define VSF_HW_TIMER_COUNT              2
#define VSF_HW_TIMER_CHANNEL_COUNT      2
#define VSF_HW_TIMER0_REG               VSF_VERSATILEPB_TIMER0_BASE
#define VSF_HW_TIMER0_IRQN              TIMER0_1_IRQn
#define VSF_HW_TIMER0_IRQHandler        TIMER0_1_IRQHandler
#define VSF_HW_TIMER1_REG               VSF_VERSATILEPB_TIMER1_BASE
#define VSF_HW_TIMER1_IRQN              TIMER2_3_IRQn
#define VSF_HW_TIMER1_IRQHandler        TIMER2_3_IRQHandler

/*============================ TYPES =========================================*/

typedef enum IRQn_Type {
    TIMER0_1_IRQn                       = 4,
    TIMER2_3_IRQn                       = 5,
    UART0_IRQn                          = 12,
    UART1_IRQn                          = 13,
    UART2_IRQn                          = 14,
    MCI0_IRQn                           = 22,
} IRQn_Type;

#ifdef __cplusplus
}
#endif

#endif      // __HAL_DEVICE_ARM_VERSATILEPB_H__
#endif      // __VSF_HEADER_ONLY_SHOW_ARCH_INFO__
/* EOF */
