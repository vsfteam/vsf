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

/*============================ MACROS ========================================*/

#ifdef __VSF_HEADER_ONLY_SHOW_ARCH_INFO__

/*\note first define basic info for arch. */
//! arch info
#   define VSF_ARCH_PRI_NUM         16
#   define VSF_ARCH_PRI_BIT         4

// software interrupt provided by a dedicated device
#define VSF_DEV_SWI_NUM             19

#ifdef __cplusplus
extern "C" {
#endif
extern unsigned int system_core_clock;
#ifdef __cplusplus
}
#endif
#define VSF_ARCH_SYSTIMER_FREQ      system_core_clock

#elif defined(__VSF_HAL_SHOW_VENDOR_INFO__)

#   include "../common/device.h"

#else

#ifndef __HAL_DEVICE_ARTERY_AT32F435_H__
#define __HAL_DEVICE_ARTERY_AT32F435_H__

// software interrupt provided by a dedicated device
#define VSF_DEV_SWI_LIST            70, 74, 75, 79, 80, 85, 86, 87, 88, 89, 90, 93, 95, 96, 97, 98, 99, 100, 101

// RAM (default EOPB0=0xFF -> 384 KiB; EOPB0=0x00 -> 512 KiB)
#ifndef VSF_HW_RAM0_SIZE
#   define VSF_HW_RAM0_SIZE         (384 * 1024)
#endif

// FLASH (AT32F435xM: Dual Bank 4032 KiB)
#ifndef VSF_HW_FLASH0_SIZE
#   define VSF_HW_FLASH0_SIZE       (4032 * 1024)
#endif

// GPIO: PORTA..PORTH
#ifndef VSF_HW_GPIO_PORT_COUNT
#   define VSF_HW_GPIO_PORT_COUNT   8
#endif
#ifndef VSF_HW_GPIO_PORT_MASK
#   define VSF_HW_GPIO_PORT_MASK    0x00FF
#endif

// USART1..UART8
#ifndef VSF_HW_USART_MASK
#   define VSF_HW_USART_MASK        0x01FE
#endif

// SPI1..SPI4
#ifndef VSF_HW_SPI_MASK
#   define VSF_HW_SPI_MASK          0x001E
#endif

// I2C1..I2C3
#ifndef VSF_HW_I2C_MASK
#   define VSF_HW_I2C_MASK          0x000E
#endif

// USB OTG: OTGFS1, OTGFS2
#ifndef VSF_HW_USB_OTG_COUNT
#   define VSF_HW_USB_OTG_COUNT     2
#endif

// TIMER: TMR2, TMR5, TMR7
#ifndef VSF_HW_TIMER_COUNT
#   define VSF_HW_TIMER_COUNT       3
#endif
#ifndef VSF_HW_TIMER_MASK
#   define VSF_HW_TIMER_MASK        0x07
#endif

// PWM: TMR3, TMR4
#ifndef VSF_HW_PWM_COUNT
#   define VSF_HW_PWM_COUNT         2
#endif
#ifndef VSF_HW_PWM_MASK
#   define VSF_HW_PWM_MASK          0x03
#endif

// WDT: Independent Watchdog
#ifndef VSF_HW_WDT_COUNT
#   define VSF_HW_WDT_COUNT         1
#endif

// RTC: ERTC
#ifndef VSF_HW_RTC_COUNT
#   define VSF_HW_RTC_COUNT         1
#endif

// ADC: ADC1
#ifndef VSF_HW_ADC_COUNT
#   define VSF_HW_ADC_COUNT         1
#endif

// DAC: DAC (2 channels)
#ifndef VSF_HW_DAC_COUNT
#   define VSF_HW_DAC_COUNT         1
#endif

/*============================ INCLUDES ======================================*/

#include "../common/device.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

#endif      // __HAL_DEVICE_ARTERY_AT32F435_H__
#endif      // __VSF_HEADER_ONLY_SHOW_ARCH_INFO__
/* EOF */
