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
/*============================ MACROS ========================================*/

#ifdef __VSF_HEADER_ONLY_SHOW_ARCH_INFO__

#   define VSF_ARCH_PRI_NUM             16
#   define VSF_ARCH_PRI_BIT             4

#elif defined(__VSF_HAL_SHOW_VENDOR_INFO__)

#   define __VSF_HEADER_ONLY_SHOW_VENDOR_INFO__
#   include "./vendor/libraries/cmsis/cm4/device_support/at32f435_437.h"

#else

#ifndef __HAL_DEVICE_COMMON_ARTERY_AT32F43X_H__
#define __HAL_DEVICE_COMMON_ARTERY_AT32F43X_H__

// RAM

#ifndef VSF_HW_RAM_COUNT
#   define VSF_HW_RAM_COUNT             1
#endif
#if VSF_HW_RAM_COUNT >= 1 && !defined(VSF_HW_RAM0_ADDR)
#   define VSF_HW_RAM0_ADDR             0x20000000
#endif

// FLASH (Dual Bank: Bank1 2048 KiB + Bank2 1984 KiB = 4032 KiB, 4 KiB sector)

#ifndef VSF_HW_FLASH_COUNT
#   define VSF_HW_FLASH_COUNT           1
#endif
#if VSF_HW_FLASH_COUNT >= 1
#   define VSF_HW_FLASH0_ADDR           0x08000000
#   define VSF_HW_FLASH0_REG            FLASH
#   define VSF_HW_FLASH0_IRQN           4       // FLASH_IRQn
#endif

// GPIO: PORT0..PORT7 (GPIOA..GPIOH)

#ifndef VSF_HW_GPIO_PORT_MASK
#   ifdef VSF_HW_GPIO_PORT_COUNT
#       define VSF_HW_GPIO_PORT_MASK    ((1 << VSF_HW_GPIO_PORT_COUNT) - 1)
#   else
#       define VSF_HW_GPIO_PORT_MASK    0xFF
#   endif
#endif
#if VSF_HW_GPIO_PORT_MASK & ~0xFF
#   error invalid VSF_HW_GPIO_PORT_MASK
#endif

#ifndef VSF_HW_GPIO_PIN_COUNT
#   define VSF_HW_GPIO_PIN_COUNT        16
#endif
#ifndef VSF_HW_GPIO_FUNCTION_MAX
#   define VSF_HW_GPIO_FUNCTION_MAX     16
#endif

#if VSF_HW_GPIO_PORT_MASK & (1 << 0)
#   define VSF_HW_GPIO_PORT0_REG        GPIOA
#   ifndef VSF_HW_GPIO_PORT0_MASK
#       define VSF_HW_GPIO_PORT0_MASK   0xFFFF
#   endif
#endif
#if VSF_HW_GPIO_PORT_MASK & (1 << 1)
#   define VSF_HW_GPIO_PORT1_REG        GPIOB
#   ifndef VSF_HW_GPIO_PORT1_MASK
#       define VSF_HW_GPIO_PORT1_MASK   0xFFFF
#   endif
#endif
#if VSF_HW_GPIO_PORT_MASK & (1 << 2)
#   define VSF_HW_GPIO_PORT2_REG        GPIOC
#   ifndef VSF_HW_GPIO_PORT2_MASK
#       define VSF_HW_GPIO_PORT2_MASK   0xFFFF
#   endif
#endif
#if VSF_HW_GPIO_PORT_MASK & (1 << 3)
#   define VSF_HW_GPIO_PORT3_REG        GPIOD
#   ifndef VSF_HW_GPIO_PORT3_MASK
#       define VSF_HW_GPIO_PORT3_MASK   0xFFFF
#   endif
#endif
#if VSF_HW_GPIO_PORT_MASK & (1 << 4)
#   define VSF_HW_GPIO_PORT4_REG        GPIOE
#   ifndef VSF_HW_GPIO_PORT4_MASK
#       define VSF_HW_GPIO_PORT4_MASK   0xFFFF
#   endif
#endif
#if VSF_HW_GPIO_PORT_MASK & (1 << 5)
#   define VSF_HW_GPIO_PORT5_REG        GPIOF
#   ifndef VSF_HW_GPIO_PORT5_MASK
#       define VSF_HW_GPIO_PORT5_MASK   0xFFFF
#   endif
#endif
#if VSF_HW_GPIO_PORT_MASK & (1 << 6)
#   define VSF_HW_GPIO_PORT6_REG        GPIOG
#   ifndef VSF_HW_GPIO_PORT6_MASK
#       define VSF_HW_GPIO_PORT6_MASK   0xFFFF
#   endif
#endif
#if VSF_HW_GPIO_PORT_MASK & (1 << 7)
#   define VSF_HW_GPIO_PORT7_REG        GPIOH
#   ifndef VSF_HW_GPIO_PORT7_MASK
#       define VSF_HW_GPIO_PORT7_MASK   0xFFFF
#   endif
#endif

// DMA: DMA1 & DMA2 with DMAMUX

#define VSF_HW_DMA_COUNT                2
#define VSF_HW_DMA_MASK                 0x06
#define VSF_HW_DMA_CHANNEL_NUM          7
#define VSF_HW_DMA1_REG                 DMA1
#define VSF_HW_DMA1_EN                  VSF_HW_EN_DMA1
#define VSF_HW_DMA1_RST                 VSF_HW_RST_DMA1
#   define VSF_HW_DMA1_CHANNEL0_IRQN    56      // DMA1_Channel1_IRQn
#   define VSF_HW_DMA1_CHANNEL1_IRQN    57      // DMA1_Channel2_IRQn
#   define VSF_HW_DMA1_CHANNEL2_IRQN    58      // DMA1_Channel3_IRQn
#   define VSF_HW_DMA1_CHANNEL3_IRQN    59      // DMA1_Channel4_IRQn
#   define VSF_HW_DMA1_CHANNEL4_IRQN    60      // DMA1_Channel5_IRQn
#   define VSF_HW_DMA1_CHANNEL5_IRQN    68      // DMA1_Channel6_IRQn
#   define VSF_HW_DMA1_CHANNEL6_IRQN    69      // DMA1_Channel7_IRQn
#define VSF_HW_DMA2_REG                 DMA2
#define VSF_HW_DMA2_EN                  VSF_HW_EN_DMA2
#define VSF_HW_DMA2_RST                 VSF_HW_RST_DMA2
#   define VSF_HW_DMA2_CHANNEL0_IRQN    108     // DMA2_Channel1_IRQn
#   define VSF_HW_DMA2_CHANNEL1_IRQN    109     // DMA2_Channel2_IRQn
#   define VSF_HW_DMA2_CHANNEL2_IRQN    110     // DMA2_Channel3_IRQn
#   define VSF_HW_DMA2_CHANNEL3_IRQN    111     // DMA2_Channel4_IRQn
#   define VSF_HW_DMA2_CHANNEL4_IRQN    112     // DMA2_Channel5_IRQn
#   define VSF_HW_DMA2_CHANNEL5_IRQN    113     // DMA2_Channel6_IRQn
#   define VSF_HW_DMA2_CHANNEL6_IRQN    114     // DMA2_Channel7_IRQn

// EXTI: EXINT0..EXINT22

#define VSF_HW_EXTI_COUNT               1
#define VSF_HW_EXTI_MASK                1
#ifndef VSF_HW_EXTI_CHANNEL_COUNT
#   define VSF_HW_EXTI_CHANNEL_COUNT    23
#endif
#ifndef VSF_HW_EXTI_CHANNEL_MASK
#   define VSF_HW_EXTI_CHANNEL_MASK     0x7FFFFF
#endif
#ifndef VSF_HW_EXTI_IRQ_NUM
#   define VSF_HW_EXTI_IRQ_NUM          13
#endif

#if VSF_HW_EXTI_MASK & (1 << 0)
#   define VSF_HW_EXTI0_REG             EXINT
#   define VSF_HW_EXTI0_IRQ_NUM         13
#       define VSF_HW_EXTI0_IRQ0_MASK   (1 << 0)
#       define VSF_HW_EXTI0_IRQ0_IRQN   6       // EXINT0_IRQn
#       define VSF_HW_EXTI0_IRQ1_MASK   (1 << 1)
#       define VSF_HW_EXTI0_IRQ1_IRQN   7       // EXINT1_IRQn
#       define VSF_HW_EXTI0_IRQ2_MASK   (1 << 2)
#       define VSF_HW_EXTI0_IRQ2_IRQN   8       // EXINT2_IRQn
#       define VSF_HW_EXTI0_IRQ3_MASK   (1 << 3)
#       define VSF_HW_EXTI0_IRQ3_IRQN   9       // EXINT3_IRQn
#       define VSF_HW_EXTI0_IRQ4_MASK   (1 << 4)
#       define VSF_HW_EXTI0_IRQ4_IRQN   10      // EXINT4_IRQn
#       define VSF_HW_EXTI0_IRQ5_MASK   (0x1F << 5)
#       define VSF_HW_EXTI0_IRQ5_IRQN   23      // EXINT9_5_IRQn
#       define VSF_HW_EXTI0_IRQ6_MASK   (0x3F << 10)
#       define VSF_HW_EXTI0_IRQ6_IRQN   40      // EXINT15_10_IRQn
#       define VSF_HW_EXTI0_IRQ7_MASK   (1 << 16)
#       define VSF_HW_EXTI0_IRQ7_IRQN   1       // PVM_IRQn
#       define VSF_HW_EXTI0_IRQ8_MASK   (1 << 17)
#       define VSF_HW_EXTI0_IRQ8_IRQN   41      // ERTCAlarm_IRQn
#       define VSF_HW_EXTI0_IRQ9_MASK   (1 << 18)
#       define VSF_HW_EXTI0_IRQ9_IRQN   42      // OTGFS1_WKUP_IRQn
#       define VSF_HW_EXTI0_IRQ10_MASK  (1 << 19)
#       define VSF_HW_EXTI0_IRQ10_IRQN  2       // TAMP_STAMP_IRQn
#       define VSF_HW_EXTI0_IRQ11_MASK  (1 << 20)
#       define VSF_HW_EXTI0_IRQ11_IRQN  76      // OTGFS2_WKUP_IRQn
#       define VSF_HW_EXTI0_IRQ12_MASK  (1 << 22)
#       define VSF_HW_EXTI0_IRQ12_IRQN  3       // ERTC_WKUP_IRQn
#endif

// USART: USART1..UART8

#ifndef VSF_HW_USART_MASK
#   ifdef VSF_HW_USART_COUNT
#       define VSF_HW_USART_MASK        ((1 << VSF_HW_USART_COUNT) - 1)
#   else
#       define VSF_HW_USART_MASK        0x01FE
#   endif
#endif
#if VSF_HW_USART_MASK & ~0x01FE
#   error invalid VSF_HW_USART_MASK
#endif

#if VSF_HW_USART_MASK & (1 << 1)
#   define VSF_HW_USART1_REG            USART1
#   define VSF_HW_USART1_CLK            VSF_HW_CLK_USART1
#   define VSF_HW_USART1_EN             VSF_HW_EN_USART1
#   define VSF_HW_USART1_RST            VSF_HW_RST_USART1
#   define VSF_HW_USART1_SYNC           true
#   define VSF_HW_USART1_IRQN           37      // USART1_IRQn
#   define VSF_HW_USART1_RX_DMA_REQUEST 0x18    // DMAMUX_DMAREQ_ID_USART1_RX
#   define VSF_HW_USART1_TX_DMA_REQUEST 0x19    // DMAMUX_DMAREQ_ID_USART1_TX
#endif
#if VSF_HW_USART_MASK & (1 << 2)
#   define VSF_HW_USART2_REG            USART2
#   define VSF_HW_USART2_CLK            VSF_HW_CLK_USART2
#   define VSF_HW_USART2_EN             VSF_HW_EN_USART2
#   define VSF_HW_USART2_RST            VSF_HW_RST_USART2
#   define VSF_HW_USART2_SYNC           true
#   define VSF_HW_USART2_IRQN           38      // USART2_IRQn
#   define VSF_HW_USART2_RX_DMA_REQUEST 0x1A    // DMAMUX_DMAREQ_ID_USART2_RX
#   define VSF_HW_USART2_TX_DMA_REQUEST 0x1B    // DMAMUX_DMAREQ_ID_USART2_TX
#endif
#if VSF_HW_USART_MASK & (1 << 3)
#   define VSF_HW_USART3_REG            USART3
#   define VSF_HW_USART3_CLK            VSF_HW_CLK_USART3
#   define VSF_HW_USART3_EN             VSF_HW_EN_USART3
#   define VSF_HW_USART3_RST            VSF_HW_RST_USART3
#   define VSF_HW_USART3_SYNC           true
#   define VSF_HW_USART3_IRQN           39      // USART3_IRQn
#   define VSF_HW_USART3_RX_DMA_REQUEST 0x1C    // DMAMUX_DMAREQ_ID_USART3_RX
#   define VSF_HW_USART3_TX_DMA_REQUEST 0x1D    // DMAMUX_DMAREQ_ID_USART3_TX
#endif
#if VSF_HW_USART_MASK & (1 << 4)
#   define VSF_HW_USART4_REG            UART4
#   define VSF_HW_USART4_CLK            VSF_HW_CLK_USART4
#   define VSF_HW_USART4_EN             VSF_HW_EN_USART4
#   define VSF_HW_USART4_RST            VSF_HW_RST_USART4
#   define VSF_HW_USART4_SYNC           false
#   define VSF_HW_USART4_IRQN           52      // UART4_IRQn
#   define VSF_HW_USART4_RX_DMA_REQUEST 0x1E    // DMAMUX_DMAREQ_ID_UART4_RX
#   define VSF_HW_USART4_TX_DMA_REQUEST 0x1F    // DMAMUX_DMAREQ_ID_UART4_TX
#endif
#if VSF_HW_USART_MASK & (1 << 5)
#   define VSF_HW_USART5_REG            UART5
#   define VSF_HW_USART5_CLK            VSF_HW_CLK_USART5
#   define VSF_HW_USART5_EN             VSF_HW_EN_USART5
#   define VSF_HW_USART5_RST            VSF_HW_RST_USART5
#   define VSF_HW_USART5_SYNC           false
#   define VSF_HW_USART5_IRQN           53      // UART5_IRQn
#   define VSF_HW_USART5_RX_DMA_REQUEST 0x20    // DMAMUX_DMAREQ_ID_UART5_RX
#   define VSF_HW_USART5_TX_DMA_REQUEST 0x21    // DMAMUX_DMAREQ_ID_UART5_TX
#endif
#if VSF_HW_USART_MASK & (1 << 6)
#   define VSF_HW_USART6_REG            USART6
#   define VSF_HW_USART6_CLK            VSF_HW_CLK_USART6
#   define VSF_HW_USART6_EN             VSF_HW_EN_USART6
#   define VSF_HW_USART6_RST            VSF_HW_RST_USART6
#   define VSF_HW_USART6_SYNC           true
#   define VSF_HW_USART6_IRQN           71      // USART6_IRQn
#   define VSF_HW_USART6_RX_DMA_REQUEST 0x72    // DMAMUX_DMAREQ_ID_USART6_RX
#   define VSF_HW_USART6_TX_DMA_REQUEST 0x73    // DMAMUX_DMAREQ_ID_USART6_TX
#endif
#if VSF_HW_USART_MASK & (1 << 7)
#   define VSF_HW_USART7_REG            UART7
#   define VSF_HW_USART7_CLK            VSF_HW_CLK_UART7
#   define VSF_HW_USART7_EN             VSF_HW_EN_UART7
#   define VSF_HW_USART7_RST            VSF_HW_RST_UART7
#   define VSF_HW_USART7_SYNC           false
#   define VSF_HW_USART7_IRQN           82      // UART7_IRQn
#   define VSF_HW_USART7_RX_DMA_REQUEST 0x74    // DMAMUX_DMAREQ_ID_UART7_RX
#   define VSF_HW_USART7_TX_DMA_REQUEST 0x75    // DMAMUX_DMAREQ_ID_UART7_TX
#endif
#if VSF_HW_USART_MASK & (1 << 8)
#   define VSF_HW_USART8_REG            UART8
#   define VSF_HW_USART8_CLK            VSF_HW_CLK_UART8
#   define VSF_HW_USART8_EN             VSF_HW_EN_UART8
#   define VSF_HW_USART8_RST            VSF_HW_RST_UART8
#   define VSF_HW_USART8_SYNC           false
#   define VSF_HW_USART8_IRQN           83      // UART8_IRQn
#   define VSF_HW_USART8_RX_DMA_REQUEST 0x76    // DMAMUX_DMAREQ_ID_UART8_RX
#   define VSF_HW_USART8_TX_DMA_REQUEST 0x77    // DMAMUX_DMAREQ_ID_UART8_TX
#endif

// SPI: SPI1..SPI4

#ifndef VSF_HW_SPI_MASK
#   ifdef VSF_HW_SPI_COUNT
#       define VSF_HW_SPI_MASK          ((1 << VSF_HW_SPI_COUNT) - 1)
#   else
#       define VSF_HW_SPI_MASK          0x1E
#   endif
#endif
#if VSF_HW_SPI_MASK & ~0x1E
#   error invalid VSF_HW_SPI_MASK
#endif

#if VSF_HW_SPI_MASK & (1 << 1)
#   define VSF_HW_SPI1_REG              SPI1
#   define VSF_HW_SPI1_CLK              VSF_HW_CLK_SPI1
#   define VSF_HW_SPI1_EN               VSF_HW_EN_SPI1
#   define VSF_HW_SPI1_RST              VSF_HW_RST_SPI1
#   define VSF_HW_SPI1_IRQN             35      // SPI1_IRQn
#   define VSF_HW_SPI1_TX_DMA_REQUEST   0x0B    // DMAMUX_DMAREQ_ID_SPI1_TX
#   define VSF_HW_SPI1_RX_DMA_REQUEST   0x0A    // DMAMUX_DMAREQ_ID_SPI1_RX
#endif
#if VSF_HW_SPI_MASK & (1 << 2)
#   define VSF_HW_SPI2_REG              SPI2
#   define VSF_HW_SPI2_CLK              VSF_HW_CLK_SPI2
#   define VSF_HW_SPI2_EN               VSF_HW_EN_SPI2
#   define VSF_HW_SPI2_RST              VSF_HW_RST_SPI2
#   define VSF_HW_SPI2_IRQN             36      // SPI2_I2S2EXT_IRQn
#   define VSF_HW_SPI2_TX_DMA_REQUEST   0x0D    // DMAMUX_DMAREQ_ID_SPI2_TX
#   define VSF_HW_SPI2_RX_DMA_REQUEST   0x0C    // DMAMUX_DMAREQ_ID_SPI2_RX
#endif
#if VSF_HW_SPI_MASK & (1 << 3)
#   define VSF_HW_SPI3_REG              SPI3
#   define VSF_HW_SPI3_CLK              VSF_HW_CLK_SPI3
#   define VSF_HW_SPI3_EN               VSF_HW_EN_SPI3
#   define VSF_HW_SPI3_RST              VSF_HW_RST_SPI3
#   define VSF_HW_SPI3_IRQN             51      // SPI3_I2S3EXT_IRQn
#   define VSF_HW_SPI3_TX_DMA_REQUEST   0x0F    // DMAMUX_DMAREQ_ID_SPI3_TX
#   define VSF_HW_SPI3_RX_DMA_REQUEST   0x0E    // DMAMUX_DMAREQ_ID_SPI3_RX
#endif
#if VSF_HW_SPI_MASK & (1 << 4)
#   define VSF_HW_SPI4_REG              SPI4
#   define VSF_HW_SPI4_CLK              VSF_HW_CLK_SPI4
#   define VSF_HW_SPI4_EN               VSF_HW_EN_SPI4
#   define VSF_HW_SPI4_RST              VSF_HW_RST_SPI4
#   define VSF_HW_SPI4_IRQN             84      // SPI4_IRQn
#   define VSF_HW_SPI4_TX_DMA_REQUEST   0x6B    // DMAMUX_DMAREQ_ID_SPI4_TX
#   define VSF_HW_SPI4_RX_DMA_REQUEST   0x6A    // DMAMUX_DMAREQ_ID_SPI4_RX
#endif

// I2C: I2C1..I2C3

#ifndef VSF_HW_I2C_MASK
#   ifdef VSF_HW_I2C_COUNT
#       define VSF_HW_I2C_MASK          ((1 << VSF_HW_I2C_COUNT) - 1)
#   else
#       define VSF_HW_I2C_MASK          0x0E
#   endif
#endif
#if VSF_HW_I2C_MASK & ~0x0E
#   error invalid VSF_HW_I2C_MASK
#endif

#if VSF_HW_I2C_MASK & (1 << 1)
#   define VSF_HW_I2C1_REG              I2C1
#   define VSF_HW_I2C1_CLK              VSF_HW_CLK_I2C1
#   define VSF_HW_I2C1_EN               VSF_HW_EN_I2C1
#   define VSF_HW_I2C1_RST              VSF_HW_RST_I2C1
#   define VSF_HW_I2C1_EVENT_IRQN       31      // I2C1_EVT_IRQn
#   define VSF_HW_I2C1_ERROR_IRQN       32      // I2C1_ERR_IRQn
#   define VSF_HW_I2C1_RX_DMA_REQUEST   0x10    // DMAMUX_DMAREQ_ID_I2C1_RX
#   define VSF_HW_I2C1_TX_DMA_REQUEST   0x11    // DMAMUX_DMAREQ_ID_I2C1_TX
#endif
#if VSF_HW_I2C_MASK & (1 << 2)
#   define VSF_HW_I2C2_REG              I2C2
#   define VSF_HW_I2C2_CLK              VSF_HW_CLK_I2C2
#   define VSF_HW_I2C2_EN               VSF_HW_EN_I2C2
#   define VSF_HW_I2C2_RST              VSF_HW_RST_I2C2
#   define VSF_HW_I2C2_EVENT_IRQN       33      // I2C2_EVT_IRQn
#   define VSF_HW_I2C2_ERROR_IRQN       34      // I2C2_ERR_IRQn
#   define VSF_HW_I2C2_RX_DMA_REQUEST   0x12    // DMAMUX_DMAREQ_ID_I2C2_RX
#   define VSF_HW_I2C2_TX_DMA_REQUEST   0x13    // DMAMUX_DMAREQ_ID_I2C2_TX
#endif
#if VSF_HW_I2C_MASK & (1 << 3)
#   define VSF_HW_I2C3_REG              I2C3
#   define VSF_HW_I2C3_CLK              VSF_HW_CLK_I2C3
#   define VSF_HW_I2C3_EN               VSF_HW_EN_I2C3
#   define VSF_HW_I2C3_RST              VSF_HW_RST_I2C3
#   define VSF_HW_I2C3_EVENT_IRQN       72      // I2C3_EVT_IRQn
#   define VSF_HW_I2C3_ERROR_IRQN       73      // I2C3_ERR_IRQn
#   define VSF_HW_I2C3_RX_DMA_REQUEST   0x14    // DMAMUX_DMAREQ_ID_I2C3_RX
#   define VSF_HW_I2C3_TX_DMA_REQUEST   0x15    // DMAMUX_DMAREQ_ID_I2C3_TX
#endif

// USB OTG: OTGFS1, OTGFS2

#ifndef VSF_HW_USB_OTG_MASK
#   ifdef VSF_HW_USB_OTG_COUNT
#       define VSF_HW_USB_OTG_MASK      ((1 << VSF_HW_USB_OTG_COUNT) - 1)
#   else
#       define VSF_HW_USB_OTG_MASK      0x03
#   endif
#endif

#ifndef USB_DWCOTG_MAX_EP_NUM
#   define USB_DWCOTG_MAX_EP_NUM        16
#endif

#if VSF_HW_USB_OTG_MASK & (1 << 0)
#   define VSF_HW_USB_OTG0_IRQN         67      // OTGFS1_IRQn
#   define VSF_HW_USB_OTG0_IRQHandler   OTGFS1_IRQHandler
#   define VSF_HW_USB_OTG0_CONFIG                                               \
            .dc_ep_num                  = 8 << 1,                               \
            .hc_ep_num                  = 16,                                   \
            .reg                        = (void *)OTGFS1_BASE,                  \
            .irq                        = VSF_HW_USB_OTG0_IRQN,                 \
            .en                         = VSF_HW_EN_OTGFS1,                     \
            .phyclk                     = &VSF_HW_CLK_OTGFS1,                   \
            .phyclk_freq_required       = 48 * 1000 * 1000,                     \
            /* vk_dwcotg_hw_info_t */                                           \
                .buffer_word_size       = 320,                                  \
                .speed                  = USB_SPEED_FULL,                       \
                .dma_en                 = false,                                \
                .ulpi_en                = false,                                \
                .utmi_en                = false,                                \
                .vbus_en                = false,
#endif

#if VSF_HW_USB_OTG_MASK & (1 << 1)
#   define VSF_HW_USB_OTG1_IRQN         77      // OTGFS2_IRQn
#   define VSF_HW_USB_OTG1_IRQHandler   OTGFS2_IRQHandler
#   define VSF_HW_USB_OTG1_CONFIG                                               \
            .dc_ep_num                  = 8 << 1,                               \
            .hc_ep_num                  = 16,                                   \
            .reg                        = (void *)OTGFS2_BASE,                  \
            .irq                        = VSF_HW_USB_OTG1_IRQN,                 \
            .en                         = VSF_HW_EN_OTGFS2,                     \
            .phyclk                     = &VSF_HW_CLK_OTGFS2,                   \
            .phyclk_freq_required       = 48 * 1000 * 1000,                     \
            /* vk_dwcotg_hw_info_t */                                           \
                .buffer_word_size       = 320,                                  \
                .speed                  = USB_SPEED_FULL,                       \
                .dma_en                 = false,                                \
                .ulpi_en                = false,                                \
                .utmi_en                = false,                                \
                .vbus_en                = false,
#endif

// TIMER: timer0=TMR2(32-bit), timer1=TMR5(32-bit), timer2=TMR7(16-bit basic)

#ifndef VSF_HW_TIMER_MASK
#   ifdef VSF_HW_TIMER_COUNT
#       define VSF_HW_TIMER_MASK        ((1 << VSF_HW_TIMER_COUNT) - 1)
#   else
#       define VSF_HW_TIMER_MASK        0x07
#   endif
#endif
#if VSF_HW_TIMER_MASK & ~0x07
#   error invalid VSF_HW_TIMER_MASK
#endif

#if VSF_HW_TIMER_MASK & (1 << 0)
#   define VSF_HW_TIMER0_REG            TMR2
#   define VSF_HW_TIMER0_CLK            VSF_HW_CLK_APB1
#   define VSF_HW_TIMER0_EN             VSF_HW_EN_TMR2
#   define VSF_HW_TIMER0_RST            VSF_HW_RST_TMR2
#   define VSF_HW_TIMER0_IRQN           28      // TMR2_GLOBAL_IRQn
#   define VSF_HW_TIMER0_BITLEN         32
#   define VSF_HW_TIMER0_CHANNEL_NUM    4
#   define VSF_HW_TIMER0_IS_APB2        0
#endif
#if VSF_HW_TIMER_MASK & (1 << 1)
#   define VSF_HW_TIMER1_REG            TMR5
#   define VSF_HW_TIMER1_CLK            VSF_HW_CLK_APB1
#   define VSF_HW_TIMER1_EN             VSF_HW_EN_TMR5
#   define VSF_HW_TIMER1_RST            VSF_HW_RST_TMR5
#   define VSF_HW_TIMER1_IRQN           50      // TMR5_GLOBAL_IRQn
#   define VSF_HW_TIMER1_BITLEN         32
#   define VSF_HW_TIMER1_CHANNEL_NUM    4
#   define VSF_HW_TIMER1_IS_APB2        0
#endif
#if VSF_HW_TIMER_MASK & (1 << 2)
#   define VSF_HW_TIMER2_REG            TMR7
#   define VSF_HW_TIMER2_CLK            VSF_HW_CLK_APB1
#   define VSF_HW_TIMER2_EN             VSF_HW_EN_TMR7
#   define VSF_HW_TIMER2_RST            VSF_HW_RST_TMR7
#   define VSF_HW_TIMER2_IRQN           55      // TMR7_GLOBAL_IRQn
#   define VSF_HW_TIMER2_BITLEN         16
#   define VSF_HW_TIMER2_CHANNEL_NUM    0
#   define VSF_HW_TIMER2_IS_APB2        0
#endif

// PWM: pwm0=TMR3(16-bit 4-ch), pwm1=TMR4(16-bit 4-ch)

#ifndef VSF_HW_PWM_MASK
#   ifdef VSF_HW_PWM_COUNT
#       define VSF_HW_PWM_MASK          ((1 << VSF_HW_PWM_COUNT) - 1)
#   else
#       define VSF_HW_PWM_MASK          0x03
#   endif
#endif
#if VSF_HW_PWM_MASK & ~0x03
#   error invalid VSF_HW_PWM_MASK
#endif

#if VSF_HW_PWM_MASK & (1 << 0)
#   define VSF_HW_PWM0_REG              TMR3
#   define VSF_HW_PWM0_CLK              VSF_HW_CLK_APB1
#   define VSF_HW_PWM0_EN               VSF_HW_EN_TMR3
#   define VSF_HW_PWM0_RST              VSF_HW_RST_TMR3
#   define VSF_HW_PWM0_IRQN             29      // TMR3_GLOBAL_IRQn
#   define VSF_HW_PWM0_CHANNEL_COUNT    4
#   define VSF_HW_PWM0_IS_APB2          0
#endif
#if VSF_HW_PWM_MASK & (1 << 1)
#   define VSF_HW_PWM1_REG              TMR4
#   define VSF_HW_PWM1_CLK              VSF_HW_CLK_APB1
#   define VSF_HW_PWM1_EN               VSF_HW_EN_TMR4
#   define VSF_HW_PWM1_RST              VSF_HW_RST_TMR4
#   define VSF_HW_PWM1_IRQN             30      // TMR4_GLOBAL_IRQn
#   define VSF_HW_PWM1_CHANNEL_COUNT    4
#   define VSF_HW_PWM1_IS_APB2          0
#endif

// WDT: Independent Watchdog (WDT)

#ifndef VSF_HW_WDT_COUNT
#   define VSF_HW_WDT_COUNT             1
#endif
#ifndef VSF_HW_WDT_MASK
#   define VSF_HW_WDT_MASK              ((1 << VSF_HW_WDT_COUNT) - 1)
#endif
#if VSF_HW_WDT_MASK & (1 << 0)
#   define VSF_HW_WDT0_REG              WDT
#endif

// RTC: ERTC

#ifndef VSF_HW_RTC_COUNT
#   define VSF_HW_RTC_COUNT             1
#endif
#ifndef VSF_HW_RTC_MASK
#   define VSF_HW_RTC_MASK              ((1 << VSF_HW_RTC_COUNT) - 1)
#endif
#if VSF_HW_RTC_MASK & (1 << 0)
#   define VSF_HW_RTC0_REG              ERTC
#endif

// ADC: ADC1

#ifndef VSF_HW_ADC_COUNT
#   define VSF_HW_ADC_COUNT             1
#endif
#ifndef VSF_HW_ADC_MASK
#   define VSF_HW_ADC_MASK              ((1 << VSF_HW_ADC_COUNT) - 1)
#endif
#ifndef VSF_HW_ADC_CHANNEL_COUNT
#   define VSF_HW_ADC_CHANNEL_COUNT     19
#endif
#ifndef VSF_HW_ADC_MAX_DATA_BITS
#   define VSF_HW_ADC_MAX_DATA_BITS     12
#endif
#if VSF_HW_ADC_MASK & (1 << 0)
#   define VSF_HW_ADC0_REG              ADC1
#   define VSF_HW_ADC0_CLK              VSF_HW_CLK_AHB
#   define VSF_HW_ADC0_EN               VSF_HW_EN_ADC1
#   define VSF_HW_ADC0_RST              VSF_HW_RST_ADC
#   define VSF_HW_ADC0_IRQN             18      // ADC1_2_3_IRQn
#endif

// DAC: DAC controller (channels 0=DAC1, 1=DAC2)

#ifndef VSF_HW_DAC_COUNT
#   define VSF_HW_DAC_COUNT             1
#endif
#ifndef VSF_HW_DAC_MASK
#   define VSF_HW_DAC_MASK              ((1 << VSF_HW_DAC_COUNT) - 1)
#endif
#ifndef VSF_HW_DAC_CHANNEL_COUNT
#   define VSF_HW_DAC_CHANNEL_COUNT     2
#endif
#if VSF_HW_DAC_MASK & (1 << 0)
#   define VSF_HW_DAC0_REG              DAC
#   define VSF_HW_DAC0_EN               VSF_HW_EN_DAC
#   define VSF_HW_DAC0_RST              VSF_HW_RST_DAC
#   define VSF_HW_DAC0_IRQN             54      // TMR6_DAC_GLOBAL_IRQn
#endif

/*============================ INCLUDES ======================================*/

#include "./common.h"
#include "./device_irq.h"
#include "./device_af.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

#endif      // __HAL_DEVICE_COMMON_ARTERY_AT32F43X_H__
#endif      // __VSF_HEADER_ONLY_SHOW_ARCH_INFO__
/* EOF */
