#ifndef __VSF_CBMC_WIN_UART_USR_CFG_H__
#define __VSF_CBMC_WIN_UART_USR_CFG_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER                       "hal/driver/x86/win/driver.h"
#define VSF_ARCH_HEADER                         "win_uart_arch_stub.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_FIFO                            DISABLED
#define VSF_USE_POOL                            DISABLED
#define VSF_USE_STREAM                          DISABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_STREAM_CFG_TICKTOCK                 DISABLED
#define VSF_STREAM_CFG_THRESHOLD                DISABLED
#define VSF_USE_USB_DEVICE                      DISABLED
#define VSF_USE_USB_HOST                        DISABLED

#define VSF_HAL_USE_DEBUG_STREAM                DISABLED
#define VSF_HAL_USE_USART                       ENABLED
#define VSF_HOSTOS_USART_COUNT                  4
#define VSF_HOSTOS_USART_CFG_FIFO_SIZE          16
#define VSF_HAL_DISTBUS_USART_CFG_PROTECT_LEVEL none
#define VSF_USART_CFG_MULTI_CLASS               ENABLED
#define VSF_FIFO2REQ_USART_CFG_MULTI_CLASS      ENABLED
#define VSF_FIFO2REQ_USART_PROTECT_LEVEL        none
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL        none

#define VSF_HAL_USE_RTC                         DISABLED
#define VSF_HAL_USE_RNG                         DISABLED
#define VSF_HAL_USE_GPIO                        DISABLED
#define VSF_HAL_USE_EXTI                        DISABLED
#define VSF_HAL_USE_PM                          DISABLED
#define VSF_HAL_USE_SPI                         DISABLED
#define VSF_HAL_USE_I2C                         DISABLED
#define VSF_HAL_USE_I2S                         DISABLED
#define VSF_HAL_USE_TIMER                       DISABLED
#define VSF_HAL_USE_ADC                         DISABLED
#define VSF_HAL_USE_DAC                         DISABLED
#define VSF_HAL_USE_DMA                         DISABLED
#define VSF_HAL_USE_ETH                         DISABLED
#define VSF_HAL_USE_WDT                         DISABLED
#define VSF_HAL_USE_USBD                        DISABLED
#define VSF_HAL_USE_USBH                        DISABLED
#define VSF_HAL_USE_FLASH                       DISABLED
#define VSF_HAL_USE_PWM                         DISABLED
#define VSF_HAL_USE_SDIO                        DISABLED
#define VSF_HAL_USE_FB                          DISABLED

#define VSF_ARCH_PRI_NUM                        2
#define VSF_ARCH_SWI_NUM                        0
#define __OOC_DEBUG__                           1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(c)                           __CPROVER_assert((c), #c)
#define VSF_HAL_ASSERT(c)                       __CPROVER_assert((c), #c)

#endif
