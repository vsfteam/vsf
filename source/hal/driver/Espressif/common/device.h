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

/*\note first define basic info for arch. */
#if defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__)

#ifndef VSF_ARCH_SWI_NUM
#define VSF_ARCH_SWI_NUM 4
#endif

#ifndef VSF_ARCH_RTOS_PRIORITY_NUM
#define VSF_ARCH_RTOS_PRIORITY_NUM 8
#endif

#ifndef VSF_ARCH_RTOS_CFG_CORE_ID
#define VSF_ARCH_RTOS_CFG_CORE_ID 0
#endif

#ifndef VSF_ARCH_RTOS_CFG_BASE_PRIORITY
#define VSF_ARCH_RTOS_CFG_BASE_PRIORITY 2
#endif

// VSF_ARCH_RTOS_CFG_STACK_DEPTH is in unit VSF_ARCH_RTOS_STACK_T (uint32_t)
#ifndef VSF_ARCH_RTOS_CFG_STACK_DEPTH
#define VSF_ARCH_RTOS_CFG_STACK_DEPTH 1024
#endif

// ESP-IDF StackType_t is uint8_t, so main stack depth is in bytes
#ifndef VSF_ARCH_RTOS_CFG_MAIN_STACK_DEPTH
#define VSF_ARCH_RTOS_CFG_MAIN_STACK_DEPTH 8192
#endif

#ifndef VSF_ARCH_RTOS_CFG_CUSTOM_SYSTIMER
#define VSF_ARCH_RTOS_CFG_CUSTOM_SYSTIMER ENABLED
#endif

#ifndef VSF_ARCH_SYSTIMER_FREQ
#define VSF_ARCH_SYSTIMER_FREQ (1000000ul)
#endif

#ifndef VSF_ARCH_PROVIDE_HEAP
#define VSF_ARCH_PROVIDE_HEAP ENABLED
#endif
#ifndef VSF_ARCH_HEAP_HAS_STATISTICS
#define VSF_ARCH_HEAP_HAS_STATISTICS ENABLED
#endif

#ifndef VSF_ARCH_FREERTOS_CFG_IS_IN_ISR
#define VSF_ARCH_FREERTOS_CFG_IS_IN_ISR xPortInIsrContext
#endif

// software interrupt provided by a dedicated device
#ifndef VSF_DEV_SWI_NUM
#define VSF_DEV_SWI_NUM 0
#endif

#ifndef __RTOS__
#define __RTOS__
#endif
#ifndef __FREERTOS__
#define __FREERTOS__
#endif

// 16-byte align, required by Xtensa windowed ABI and ESP-IDF RISC-V FreeRTOS port
#ifndef VSF_ARCH_STACK_ALIGN_BIT
#define VSF_ARCH_STACK_ALIGN_BIT 4
#endif

#else

#ifndef __HAL_DEVICE_ESPRESSIF_COMMON_H__
#define __HAL_DEVICE_ESPRESSIF_COMMON_H__

/*============================ INCLUDES ======================================*/

#include "soc/periph_defs.h"
#include "soc/soc_caps.h"

/*============================ MACROS ========================================*/

// GPIO
#ifndef VSF_HW_GPIO_PORT_COUNT
#define VSF_HW_GPIO_PORT_COUNT 1
#endif
#ifndef VSF_HW_GPIO_FLASH_PIN_MASK
#define VSF_HW_GPIO_FLASH_PIN_MASK 0ULL
#endif
#ifndef VSF_HW_GPIO_INPUT_ONLY_PIN_MASK
#define VSF_HW_GPIO_INPUT_ONLY_PIN_MASK 0ULL
#endif
#ifndef VSF_HW_GPIO_STRAPPING_PIN_MASK
#define VSF_HW_GPIO_STRAPPING_PIN_MASK 0ULL
#endif
#ifndef VSF_HW_GPIO_MISSING_PIN_MASK
#define VSF_HW_GPIO_MISSING_PIN_MASK 0ULL
#endif
#ifndef VSF_HW_GPIO_PORT0_MASK
// clang-format off
#define VSF_HW_GPIO_PORT0_MASK                                                  \
    ((~0ULL >> (64 - VSF_HW_GPIO_PIN_COUNT)) &                                  \
     ~(VSF_HW_GPIO_MISSING_PIN_MASK | VSF_HW_GPIO_FLASH_PIN_MASK))
// clang-format on
#endif
#ifndef VSF_HW_GPIO_PORT0_OUTPUT_MASK
#define VSF_HW_GPIO_PORT0_OUTPUT_MASK (VSF_HW_GPIO_PORT0_MASK & ~VSF_HW_GPIO_INPUT_ONLY_PIN_MASK)
#endif
#ifndef VSF_HW_GPIO_PROTECT_STRAPPING
#define VSF_HW_GPIO_PROTECT_STRAPPING DISABLED
#endif

// EXTI: maps 1:1 to GPIO via ESP-IDF gpio_install_isr_service()
#ifndef VSF_HW_EXTI_COUNT
#define VSF_HW_EXTI_COUNT 1
#endif
#ifndef VSF_HW_EXTI_CHANNEL_COUNT
#define VSF_HW_EXTI_CHANNEL_COUNT VSF_HW_GPIO_PIN_COUNT
#endif
#ifndef VSF_HW_EXTI_CHANNEL_MASK
#define VSF_HW_EXTI_CHANNEL_MASK VSF_HW_GPIO_PORT0_MASK
#endif

// USART: UART1 & UART2 by default (UART0 is reserved for console/download)
#ifndef VSF_HW_USART_MASK
#define VSF_HW_USART_MASK ((1UL << 1) | (1UL << 2))
#endif
#ifndef VSF_HW_USART1_RTS_PIN
#define VSF_HW_USART1_RTS_PIN (-1)
#endif
#ifndef VSF_HW_USART1_CTS_PIN
#define VSF_HW_USART1_CTS_PIN (-1)
#endif
#ifndef VSF_HW_USART2_RTS_PIN
#define VSF_HW_USART2_RTS_PIN (-1)
#endif
#ifndef VSF_HW_USART2_CTS_PIN
#define VSF_HW_USART2_CTS_PIN (-1)
#endif

// SPI: SPI2 & SPI3 by default
#ifndef VSF_HW_SPI_MASK
#define VSF_HW_SPI_MASK ((1UL << 2) | (1UL << 3))
#endif

// I2C: I2C0 & I2C1 by default
#ifndef VSF_HW_I2C_COUNT
#define VSF_HW_I2C_COUNT 2
#endif

// FLASH: bound to a dedicated custom data partition (never bootloader/app/nvs)
#ifndef VSF_HW_FLASH_COUNT
#define VSF_HW_FLASH_COUNT 1
#endif
#ifndef VSF_HW_FLASH0_PARTITION_LABEL
#define VSF_HW_FLASH0_PARTITION_LABEL "vsf_flash"
#endif

// TIMER: ESP-IDF GPTimer
#ifndef VSF_HW_TIMER_COUNT
#define VSF_HW_TIMER_COUNT 4
#endif

// PWM: LEDC channel/timer 0
#ifndef VSF_HW_PWM_COUNT
#define VSF_HW_PWM_COUNT 1
#endif
#ifndef VSF_HW_PWM0_GPIO_PIN
#define VSF_HW_PWM0_GPIO_PIN 4
#endif

// WDT: ESP-IDF Task Watchdog Timer
#ifndef VSF_HW_WDT_COUNT
#define VSF_HW_WDT_COUNT 1
#endif

// RTC: ESP-IDF system wall-clock RTC
#ifndef VSF_HW_RTC_COUNT
#define VSF_HW_RTC_COUNT 1
#endif

// ADC: SAR ADC1
#ifndef VSF_HW_ADC_COUNT
#define VSF_HW_ADC_COUNT 1
#endif
#ifndef VSF_HW_ADC_CHANNEL_COUNT
#define VSF_HW_ADC_CHANNEL_COUNT SOC_ADC_CHANNEL_NUM(0)
#endif
#ifndef VSF_HW_ADC_MAX_DATA_BITS
#define VSF_HW_ADC_MAX_DATA_BITS SOC_ADC_DIGI_MAX_BITWIDTH
#endif

// DAC: native DAC when SOC_DAC_SUPPORTED
#ifndef VSF_HW_DAC_COUNT
#if SOC_DAC_SUPPORTED
#define VSF_HW_DAC_COUNT 1
#else
#define VSF_HW_DAC_COUNT 0
#endif
#endif

// RNG: hardware TRNG
#ifndef VSF_HW_RNG_COUNT
#define VSF_HW_RNG_COUNT 1
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

#endif  // __HAL_DEVICE_ESPRESSIF_COMMON_H__
#endif  // __VSF_HEADER_ONLY_SHOW_ARCH_INFO__
/* EOF */
