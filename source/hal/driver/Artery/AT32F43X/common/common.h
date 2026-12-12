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

#ifndef __HAL_DRIVER_ARTERY_AT32F43X_COMMON_H__
#define __HAL_DRIVER_ARTERY_AT32F43X_COMMON_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"
#include "hal/arch/vsf_arch.h"

/*============================ MACROS ========================================*/

#define VSF_HW_REG_REGION(__WORD_OFFSET, __BIT_OFFSET, __BIT_LENGTH)            \
            (((__WORD_OFFSET) << 16) | ((__BIT_LENGTH) << 8) | ((__BIT_OFFSET) << 0))
#define VSF_HW_CLKRST_REGION            VSF_HW_REG_REGION

/*============================ MACROFIED FUNCTIONS ===========================*/

#define vsf_hw_peripheral_clk_set       vsf_hw_clkrst_region_set
#define vsf_hw_peripheral_clk_get       vsf_hw_clkrst_region_get

#define vsf_hw_peripheral_rst_set       vsf_hw_clkrst_region_set_bit
#define vsf_hw_peripheral_rst_clear     vsf_hw_clkrst_region_clear_bit
#define vsf_hw_peripheral_rst_get       vsf_hw_clkrst_region_get_bit

#define vsf_hw_peripheral_enable        vsf_hw_clkrst_region_set_bit
#define vsf_hw_peripheral_disable       vsf_hw_clkrst_region_clear_bit

#define VSF_SYSTIMER_FREQ               vsf_hw_clk_get_freq_hz(&VSF_HW_CLK_CPU)

/*============================ TYPES =========================================*/

typedef enum vsf_hw_peripheral_rst_t {
    // CRM_AHBRST1 (offset 0x10 -> word 0x04)
#if defined(VSF_HW_USB_OTG_MASK) && (VSF_HW_USB_OTG_MASK & (1 << 1))
    VSF_HW_RST_USBOTG1                  = VSF_HW_CLKRST_REGION(0x04, 29, 1),
    VSF_HW_RST_OTGFS2                   = VSF_HW_RST_USBOTG1,
#endif
    VSF_HW_RST_DMA2                     = VSF_HW_CLKRST_REGION(0x04, 24, 1),
    VSF_HW_RST_DMA1                     = VSF_HW_CLKRST_REGION(0x04, 22, 1),
    VSF_HW_RST_EDMA                     = VSF_HW_CLKRST_REGION(0x04, 21, 1),
    VSF_HW_RST_CRC                      = VSF_HW_CLKRST_REGION(0x04, 12, 1),
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 7))
    VSF_HW_RST_GPIO7                    = VSF_HW_CLKRST_REGION(0x04,  7, 1),
    VSF_HW_RST_GPIOH                    = VSF_HW_RST_GPIO7,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 6))
    VSF_HW_RST_GPIO6                    = VSF_HW_CLKRST_REGION(0x04,  6, 1),
    VSF_HW_RST_GPIOG                    = VSF_HW_RST_GPIO6,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 5))
    VSF_HW_RST_GPIO5                    = VSF_HW_CLKRST_REGION(0x04,  5, 1),
    VSF_HW_RST_GPIOF                    = VSF_HW_RST_GPIO5,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 4))
    VSF_HW_RST_GPIO4                    = VSF_HW_CLKRST_REGION(0x04,  4, 1),
    VSF_HW_RST_GPIOE                    = VSF_HW_RST_GPIO4,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 3))
    VSF_HW_RST_GPIO3                    = VSF_HW_CLKRST_REGION(0x04,  3, 1),
    VSF_HW_RST_GPIOD                    = VSF_HW_RST_GPIO3,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 2))
    VSF_HW_RST_GPIO2                    = VSF_HW_CLKRST_REGION(0x04,  2, 1),
    VSF_HW_RST_GPIOC                    = VSF_HW_RST_GPIO2,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 1))
    VSF_HW_RST_GPIO1                    = VSF_HW_CLKRST_REGION(0x04,  1, 1),
    VSF_HW_RST_GPIOB                    = VSF_HW_RST_GPIO1,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 0))
    VSF_HW_RST_GPIO0                    = VSF_HW_CLKRST_REGION(0x04,  0, 1),
    VSF_HW_RST_GPIOA                    = VSF_HW_RST_GPIO0,
#endif

    // CRM_AHBRST2 (offset 0x14 -> word 0x05)
#if defined(VSF_HW_USB_OTG_MASK) && (VSF_HW_USB_OTG_MASK & (1 << 0))
    VSF_HW_RST_USBOTG0                  = VSF_HW_CLKRST_REGION(0x05,  7, 1),
    VSF_HW_RST_OTGFS1                   = VSF_HW_RST_USBOTG0,
#endif

    // CRM_AHBRST3 (offset 0x18 -> word 0x06)
    VSF_HW_RST_QSPI1                    = VSF_HW_CLKRST_REGION(0x06,  1, 1),
    VSF_HW_RST_QSPI2                    = VSF_HW_CLKRST_REGION(0x06, 14, 1),

    // CRM_APB1RST (offset 0x20 -> word 0x08)
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 8))
    VSF_HW_RST_UART8                    = VSF_HW_CLKRST_REGION(0x08, 31, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 7))
    VSF_HW_RST_UART7                    = VSF_HW_CLKRST_REGION(0x08, 30, 1),
#endif
    VSF_HW_RST_DAC                      = VSF_HW_CLKRST_REGION(0x08, 29, 1),
    VSF_HW_RST_PWC                      = VSF_HW_CLKRST_REGION(0x08, 28, 1),
    VSF_HW_RST_CAN2                     = VSF_HW_CLKRST_REGION(0x08, 26, 1),
    VSF_HW_RST_CAN1                     = VSF_HW_CLKRST_REGION(0x08, 25, 1),
#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 3))
    VSF_HW_RST_I2C3                     = VSF_HW_CLKRST_REGION(0x08, 23, 1),
#endif
#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 2))
    VSF_HW_RST_I2C2                     = VSF_HW_CLKRST_REGION(0x08, 22, 1),
#endif
#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 1))
    VSF_HW_RST_I2C1                     = VSF_HW_CLKRST_REGION(0x08, 21, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 5))
    VSF_HW_RST_USART5                   = VSF_HW_CLKRST_REGION(0x08, 20, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 4))
    VSF_HW_RST_USART4                   = VSF_HW_CLKRST_REGION(0x08, 19, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 3))
    VSF_HW_RST_USART3                   = VSF_HW_CLKRST_REGION(0x08, 18, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 2))
    VSF_HW_RST_USART2                   = VSF_HW_CLKRST_REGION(0x08, 17, 1),
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 3))
    VSF_HW_RST_SPI3                     = VSF_HW_CLKRST_REGION(0x08, 15, 1),
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 2))
    VSF_HW_RST_SPI2                     = VSF_HW_CLKRST_REGION(0x08, 14, 1),
#endif
    VSF_HW_RST_WWDT                     = VSF_HW_CLKRST_REGION(0x08, 11, 1),
    VSF_HW_RST_TMR14                    = VSF_HW_CLKRST_REGION(0x08,  8, 1),
    VSF_HW_RST_TMR13                    = VSF_HW_CLKRST_REGION(0x08,  7, 1),
    VSF_HW_RST_TMR12                    = VSF_HW_CLKRST_REGION(0x08,  6, 1),
    VSF_HW_RST_TMR7                     = VSF_HW_CLKRST_REGION(0x08,  5, 1),
    VSF_HW_RST_TMR6                     = VSF_HW_CLKRST_REGION(0x08,  4, 1),
    VSF_HW_RST_TMR5                     = VSF_HW_CLKRST_REGION(0x08,  3, 1),
    VSF_HW_RST_TMR4                     = VSF_HW_CLKRST_REGION(0x08,  2, 1),
    VSF_HW_RST_TMR3                     = VSF_HW_CLKRST_REGION(0x08,  1, 1),
    VSF_HW_RST_TMR2                     = VSF_HW_CLKRST_REGION(0x08,  0, 1),

    // CRM_APB2RST (offset 0x24 -> word 0x09)
    VSF_HW_RST_ACC                      = VSF_HW_CLKRST_REGION(0x09, 29, 1),
    VSF_HW_RST_TMR20                    = VSF_HW_CLKRST_REGION(0x09, 20, 1),
    VSF_HW_RST_TMR11                    = VSF_HW_CLKRST_REGION(0x09, 18, 1),
    VSF_HW_RST_TMR10                    = VSF_HW_CLKRST_REGION(0x09, 17, 1),
    VSF_HW_RST_TMR9                     = VSF_HW_CLKRST_REGION(0x09, 16, 1),
    VSF_HW_RST_SCFG                     = VSF_HW_CLKRST_REGION(0x09, 14, 1),
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 4))
    VSF_HW_RST_SPI4                     = VSF_HW_CLKRST_REGION(0x09, 13, 1),
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 1))
    VSF_HW_RST_SPI1                     = VSF_HW_CLKRST_REGION(0x09, 12, 1),
#endif
    VSF_HW_RST_ADC                      = VSF_HW_CLKRST_REGION(0x09,  8, 1),
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 6))
    VSF_HW_RST_USART6                   = VSF_HW_CLKRST_REGION(0x09,  5, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 1))
    VSF_HW_RST_USART1                   = VSF_HW_CLKRST_REGION(0x09,  4, 1),
#endif
    VSF_HW_RST_TMR8                     = VSF_HW_CLKRST_REGION(0x09,  1, 1),
    VSF_HW_RST_TMR1                     = VSF_HW_CLKRST_REGION(0x09,  0, 1),
} vsf_hw_peripheral_rst_t;

typedef enum vsf_hw_peripheral_en_t {
    // CRM_AHBEN1 (offset 0x30 -> word 0x0C)
#if defined(VSF_HW_USB_OTG_MASK) && (VSF_HW_USB_OTG_MASK & (1 << 1))
    VSF_HW_EN_USBOTG1                   = VSF_HW_CLKRST_REGION(0x0C, 29, 1),
    VSF_HW_EN_OTGFS2                    = VSF_HW_EN_USBOTG1,
#endif
    VSF_HW_EN_DMA2                      = VSF_HW_CLKRST_REGION(0x0C, 24, 1),
    VSF_HW_EN_DMA1                      = VSF_HW_CLKRST_REGION(0x0C, 22, 1),
    VSF_HW_EN_EDMA                      = VSF_HW_CLKRST_REGION(0x0C, 21, 1),
    VSF_HW_EN_CRC                       = VSF_HW_CLKRST_REGION(0x0C, 12, 1),
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 7))
    VSF_HW_EN_GPIO7                     = VSF_HW_CLKRST_REGION(0x0C,  7, 1),
    VSF_HW_EN_GPIOH                     = VSF_HW_EN_GPIO7,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 6))
    VSF_HW_EN_GPIO6                     = VSF_HW_CLKRST_REGION(0x0C,  6, 1),
    VSF_HW_EN_GPIOG                     = VSF_HW_EN_GPIO6,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 5))
    VSF_HW_EN_GPIO5                     = VSF_HW_CLKRST_REGION(0x0C,  5, 1),
    VSF_HW_EN_GPIOF                     = VSF_HW_EN_GPIO5,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 4))
    VSF_HW_EN_GPIO4                     = VSF_HW_CLKRST_REGION(0x0C,  4, 1),
    VSF_HW_EN_GPIOE                     = VSF_HW_EN_GPIO4,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 3))
    VSF_HW_EN_GPIO3                     = VSF_HW_CLKRST_REGION(0x0C,  3, 1),
    VSF_HW_EN_GPIOD                     = VSF_HW_EN_GPIO3,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 2))
    VSF_HW_EN_GPIO2                     = VSF_HW_CLKRST_REGION(0x0C,  2, 1),
    VSF_HW_EN_GPIOC                     = VSF_HW_EN_GPIO2,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 1))
    VSF_HW_EN_GPIO1                     = VSF_HW_CLKRST_REGION(0x0C,  1, 1),
    VSF_HW_EN_GPIOB                     = VSF_HW_EN_GPIO1,
#endif
#if defined(VSF_HW_GPIO_PORT_MASK) && (VSF_HW_GPIO_PORT_MASK & (1 << 0))
    VSF_HW_EN_GPIO0                     = VSF_HW_CLKRST_REGION(0x0C,  0, 1),
    VSF_HW_EN_GPIOA                     = VSF_HW_EN_GPIO0,
#endif

    // CRM_AHBEN2 (offset 0x34 -> word 0x0D)
#if defined(VSF_HW_USB_OTG_MASK) && (VSF_HW_USB_OTG_MASK & (1 << 0))
    VSF_HW_EN_USBOTG0                   = VSF_HW_CLKRST_REGION(0x0D,  7, 1),
    VSF_HW_EN_OTGFS1                    = VSF_HW_EN_USBOTG0,
#endif

    // CRM_AHBEN3 (offset 0x38 -> word 0x0E)
    VSF_HW_EN_QSPI1                     = VSF_HW_CLKRST_REGION(0x0E,  1, 1),
    VSF_HW_EN_QSPI2                     = VSF_HW_CLKRST_REGION(0x0E, 14, 1),

    // CRM_APB1EN (offset 0x40 -> word 0x10)
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 8))
    VSF_HW_EN_UART8                     = VSF_HW_CLKRST_REGION(0x10, 31, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 7))
    VSF_HW_EN_UART7                     = VSF_HW_CLKRST_REGION(0x10, 30, 1),
#endif
    VSF_HW_EN_DAC                       = VSF_HW_CLKRST_REGION(0x10, 29, 1),
    VSF_HW_EN_PWC                       = VSF_HW_CLKRST_REGION(0x10, 28, 1),
    VSF_HW_EN_CAN2                      = VSF_HW_CLKRST_REGION(0x10, 26, 1),
    VSF_HW_EN_CAN1                      = VSF_HW_CLKRST_REGION(0x10, 25, 1),
#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 3))
    VSF_HW_EN_I2C3                      = VSF_HW_CLKRST_REGION(0x10, 23, 1),
#endif
#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 2))
    VSF_HW_EN_I2C2                      = VSF_HW_CLKRST_REGION(0x10, 22, 1),
#endif
#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 1))
    VSF_HW_EN_I2C1                      = VSF_HW_CLKRST_REGION(0x10, 21, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 5))
    VSF_HW_EN_USART5                    = VSF_HW_CLKRST_REGION(0x10, 20, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 4))
    VSF_HW_EN_USART4                    = VSF_HW_CLKRST_REGION(0x10, 19, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 3))
    VSF_HW_EN_USART3                    = VSF_HW_CLKRST_REGION(0x10, 18, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 2))
    VSF_HW_EN_USART2                    = VSF_HW_CLKRST_REGION(0x10, 17, 1),
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 3))
    VSF_HW_EN_SPI3                      = VSF_HW_CLKRST_REGION(0x10, 15, 1),
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 2))
    VSF_HW_EN_SPI2                      = VSF_HW_CLKRST_REGION(0x10, 14, 1),
#endif
    VSF_HW_EN_WWDT                      = VSF_HW_CLKRST_REGION(0x10, 11, 1),
    VSF_HW_EN_TMR14                     = VSF_HW_CLKRST_REGION(0x10,  8, 1),
    VSF_HW_EN_TMR13                     = VSF_HW_CLKRST_REGION(0x10,  7, 1),
    VSF_HW_EN_TMR12                     = VSF_HW_CLKRST_REGION(0x10,  6, 1),
    VSF_HW_EN_TMR7                      = VSF_HW_CLKRST_REGION(0x10,  5, 1),
    VSF_HW_EN_TMR6                      = VSF_HW_CLKRST_REGION(0x10,  4, 1),
    VSF_HW_EN_TMR5                      = VSF_HW_CLKRST_REGION(0x10,  3, 1),
    VSF_HW_EN_TMR4                      = VSF_HW_CLKRST_REGION(0x10,  2, 1),
    VSF_HW_EN_TMR3                      = VSF_HW_CLKRST_REGION(0x10,  1, 1),
    VSF_HW_EN_TMR2                      = VSF_HW_CLKRST_REGION(0x10,  0, 1),

    // CRM_APB2EN (offset 0x44 -> word 0x11)
    VSF_HW_EN_ACC                       = VSF_HW_CLKRST_REGION(0x11, 29, 1),
    VSF_HW_EN_TMR20                     = VSF_HW_CLKRST_REGION(0x11, 20, 1),
    VSF_HW_EN_TMR11                     = VSF_HW_CLKRST_REGION(0x11, 18, 1),
    VSF_HW_EN_TMR10                     = VSF_HW_CLKRST_REGION(0x11, 17, 1),
    VSF_HW_EN_TMR9                      = VSF_HW_CLKRST_REGION(0x11, 16, 1),
    VSF_HW_EN_SCFG                      = VSF_HW_CLKRST_REGION(0x11, 14, 1),
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 4))
    VSF_HW_EN_SPI4                      = VSF_HW_CLKRST_REGION(0x11, 13, 1),
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 1))
    VSF_HW_EN_SPI1                      = VSF_HW_CLKRST_REGION(0x11, 12, 1),
#endif
    VSF_HW_EN_ADC1                      = VSF_HW_CLKRST_REGION(0x11,  8, 1),
    VSF_HW_EN_ADC2                      = VSF_HW_CLKRST_REGION(0x11,  9, 1),
    VSF_HW_EN_ADC3                      = VSF_HW_CLKRST_REGION(0x11, 10, 1),
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 6))
    VSF_HW_EN_USART6                    = VSF_HW_CLKRST_REGION(0x11,  5, 1),
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 1))
    VSF_HW_EN_USART1                    = VSF_HW_CLKRST_REGION(0x11,  4, 1),
#endif
    VSF_HW_EN_TMR8                      = VSF_HW_CLKRST_REGION(0x11,  1, 1),
    VSF_HW_EN_TMR1                      = VSF_HW_CLKRST_REGION(0x11,  0, 1),
} vsf_hw_peripheral_en_t;

typedef struct vsf_hw_clk_t vsf_hw_clk_t;

typedef enum vsf_hw_sysclk_preset_t {
    VSF_HW_SYSCLK_288M                  = 288,
    VSF_HW_SYSCLK_216M                  = 216,
    VSF_HW_SYSCLK_144M                  = 144,
    VSF_HW_SYSCLK_72M                   = 72,
} vsf_hw_sysclk_preset_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_hw_clk_t VSF_HW_CLK_HSE;
#define VSF_HW_CLK_HEXT                 VSF_HW_CLK_HSE
extern const vsf_hw_clk_t VSF_HW_CLK_HSI48;
extern const vsf_hw_clk_t VSF_HW_CLK_HSI8;
extern const vsf_hw_clk_t VSF_HW_CLK_HSI;
#define VSF_HW_CLK_HICK                 VSF_HW_CLK_HSI
extern const vsf_hw_clk_t VSF_HW_CLK_LSE;
#define VSF_HW_CLK_LEXT                 VSF_HW_CLK_LSE
extern const vsf_hw_clk_t VSF_HW_CLK_LSI;
#define VSF_HW_CLK_LICK                 VSF_HW_CLK_LSI

extern const vsf_hw_clk_t VSF_HW_CLK_PLL;
extern const vsf_hw_clk_t VSF_HW_CLK_PLL_USB;

extern const vsf_hw_clk_t VSF_HW_CLK_SYS;
#define VSF_HW_CLK_SCLK                 VSF_HW_CLK_SYS
extern const vsf_hw_clk_t VSF_HW_CLK_AHB;
#define VSF_HW_CLK_HCLK                 VSF_HW_CLK_AHB
#define VSF_HW_CLK_CPU                  VSF_HW_CLK_AHB

extern const vsf_hw_clk_t VSF_HW_CLK_SYSTICK_EXT;
extern const vsf_hw_clk_t VSF_HW_CLK_APB1;
extern const vsf_hw_clk_t VSF_HW_CLK_APB2;

#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 1))
#   define VSF_HW_CLK_USART1            VSF_HW_CLK_APB2
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 2))
#   define VSF_HW_CLK_USART2            VSF_HW_CLK_APB1
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 3))
#   define VSF_HW_CLK_USART3            VSF_HW_CLK_APB1
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 4))
#   define VSF_HW_CLK_USART4            VSF_HW_CLK_APB1
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 5))
#   define VSF_HW_CLK_USART5            VSF_HW_CLK_APB1
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 6))
#   define VSF_HW_CLK_USART6            VSF_HW_CLK_APB2
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 7))
#   define VSF_HW_CLK_USART7            VSF_HW_CLK_APB1
#   define VSF_HW_CLK_UART7             VSF_HW_CLK_USART7
#endif
#if defined(VSF_HW_USART_MASK) && (VSF_HW_USART_MASK & (1 << 8))
#   define VSF_HW_CLK_USART8            VSF_HW_CLK_APB1
#   define VSF_HW_CLK_UART8             VSF_HW_CLK_USART8
#endif

#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 1))
#   define VSF_HW_CLK_SPI1              VSF_HW_CLK_APB2
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 2))
#   define VSF_HW_CLK_SPI2              VSF_HW_CLK_APB1
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 3))
#   define VSF_HW_CLK_SPI3              VSF_HW_CLK_APB1
#endif
#if defined(VSF_HW_SPI_MASK) && (VSF_HW_SPI_MASK & (1 << 4))
#   define VSF_HW_CLK_SPI4              VSF_HW_CLK_APB2
#endif

#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 1))
#   define VSF_HW_CLK_I2C1              VSF_HW_CLK_APB1
#endif
#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 2))
#   define VSF_HW_CLK_I2C2              VSF_HW_CLK_APB1
#endif
#if defined(VSF_HW_I2C_MASK) && (VSF_HW_I2C_MASK & (1 << 3))
#   define VSF_HW_CLK_I2C3              VSF_HW_CLK_APB1
#endif

#if defined(VSF_HW_USB_OTG_MASK) && (VSF_HW_USB_OTG_MASK & (1 << 0))
extern const vsf_hw_clk_t VSF_HW_CLK_USBOTG0;
#   define VSF_HW_CLK_OTGFS1            VSF_HW_CLK_USBOTG0
#endif
#if defined(VSF_HW_USB_OTG_MASK) && (VSF_HW_USB_OTG_MASK & (1 << 1))
extern const vsf_hw_clk_t VSF_HW_CLK_USBOTG1;
#   define VSF_HW_CLK_OTGFS2            VSF_HW_CLK_USBOTG1
#endif

/*============================ PROTOTYPES ====================================*/

extern void vsf_hw_clkrst_region_set(uint32_t region, uint_fast8_t value);
extern uint_fast8_t vsf_hw_clkrst_region_get(uint32_t region);

extern void vsf_hw_clkrst_region_set_bit(uint32_t region);
extern void vsf_hw_clkrst_region_clear_bit(uint32_t region);
extern uint_fast8_t vsf_hw_clkrst_region_get_bit(uint32_t region);

extern void vsf_hw_update_flash_latency(uint32_t sys_clk_hz);

extern const vsf_hw_clk_t * vsf_hw_clk_get_src(const vsf_hw_clk_t *clk);
extern uint32_t vsf_hw_clk_get_freq_hz(const vsf_hw_clk_t *clk);
extern uint32_t vsf_hw_tmr_get_input_clk_hz(const vsf_hw_clk_t *clk, uint8_t is_apb2);
extern void vsf_hw_clk_enable(const vsf_hw_clk_t *clk);
extern void vsf_hw_clk_disable(const vsf_hw_clk_t *clk);
extern bool vsf_hw_clk_is_enabled(const vsf_hw_clk_t *clk);
extern bool vsf_hw_clk_is_ready(const vsf_hw_clk_t *clk);
extern vsf_err_t vsf_hw_clk_config(const vsf_hw_clk_t *clk, const vsf_hw_clk_t *clksrc, uint16_t prescaler, uint32_t freq_hz);
extern vsf_err_t vsf_hw_clock_preset_config(vsf_hw_sysclk_preset_t preset);
extern uint32_t vsf_hw_get_eopb0_sram_kb(void);
extern void SystemInit(void);
extern void system_core_clock_update(void);

#endif
/* EOF */
