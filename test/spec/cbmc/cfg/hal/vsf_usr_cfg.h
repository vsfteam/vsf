#ifndef VSF_CBMC_VSF_HAL_VSF_USR_CFG_H
#define VSF_CBMC_VSF_HAL_VSF_USR_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER              "vsf_cbmc_hal_driver.h"
#define VSF_ARCH_HEADER                "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE     VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                 DISABLED
#define VSF_USE_HEAP                   DISABLED
#define VSF_USE_TRACE                  DISABLED
#define VSF_USE_FIFO                   DISABLED
#define VSF_USE_POOL                   DISABLED
#define VSF_USE_STREAM                 DISABLED
#ifndef VSF_USE_SIMPLE_STREAM
#define VSF_USE_SIMPLE_STREAM          DISABLED
#endif
#define VSF_USE_USB_DEVICE             DISABLED
#define VSF_USE_USB_HOST               DISABLED

#define VSF_HAL_USE_GPIO               ENABLED
#define VSF_HAL_USE_EXTI               DISABLED
#define VSF_HAL_USE_PM                 DISABLED
#define VSF_HAL_USE_USART              ENABLED
#define VSF_HAL_USE_SPI                ENABLED
#define VSF_HAL_USE_FIFO2REQ_SPI       ENABLED
#define VSF_HAL_USE_GPIO_CS_SPI        ENABLED
#define VSF_HAL_USE_MULTIPLEX_CS_SPI   DISABLED
#define VSF_HAL_USE_I2C                ENABLED
#define VSF_HAL_USE_MULTIPLEX_I2C      DISABLED
#define VSF_HAL_USE_MERGER_REQUEST_I2C DISABLED
#define VSF_HAL_USE_GPIO_I2C           DISABLED
#define VSF_HAL_USE_I2S                DISABLED
#define VSF_HAL_USE_TIMER              ENABLED
#define VSF_HAL_USE_ADC                ENABLED
#define VSF_HAL_USE_DAC                DISABLED
#define VSF_HAL_USE_DMA                ENABLED
#define VSF_HAL_USE_ETH                DISABLED
#define VSF_HAL_USE_WDT                ENABLED
#define VSF_HAL_USE_RTC                DISABLED
#define VSF_HAL_USE_FLASH              ENABLED
#define VSF_HAL_USE_PWM                ENABLED
#ifndef VSF_HAL_USE_SDIO
#define VSF_HAL_USE_SDIO               DISABLED
#endif
#define VSF_HAL_USE_FB                 DISABLED
#ifndef VSF_HAL_USE_RNG
#define VSF_HAL_USE_RNG                DISABLED
#endif
#ifndef VSF_HAL_USE_MULTIPLEX_RNG
#define VSF_HAL_USE_MULTIPLEX_RNG      DISABLED
#endif
#define VSF_HAL_USE_USBD               DISABLED
#define VSF_HAL_USE_USBH               DISABLED

#define VSF_GPIO_CFG_MULTI_CLASS       ENABLED
#ifndef VSF_EXTI_GPIO_CFG_MULTI_CLASS
#define VSF_EXTI_GPIO_CFG_MULTI_CLASS ENABLED
#endif
#ifndef VSF_REMAPPED_GPIO_CFG_MULTI_CLASS
#define VSF_REMAPPED_GPIO_CFG_MULTI_CLASS ENABLED
#endif
#define VSF_SPI_CFG_MULTI_CLASS         ENABLED
#define VSF_GPIO_CS_SPI_CFG_MULTI_CLASS ENABLED
#ifndef VSF_FIFO2REQ_SPI_CFG_MULTI_CLASS
#define VSF_FIFO2REQ_SPI_CFG_MULTI_CLASS ENABLED
#endif
#ifndef VSF_USART_CFG_MULTI_CLASS
#define VSF_USART_CFG_MULTI_CLASS ENABLED
#endif
#ifndef VSF_FIFO2REQ_USART_CFG_MULTI_CLASS
#define VSF_FIFO2REQ_USART_CFG_MULTI_CLASS ENABLED
#endif
#define VSF_I2C_CFG_MULTI_CLASS             ENABLED
#define VSF_FLASH_CFG_MULTI_CLASS           ENABLED
#define VSF_DMA_CFG_MULTI_CLASS             ENABLED
#define VSF_ADC_CFG_MULTI_CLASS             ENABLED
#define VSF_TIMER_CFG_MULTI_CLASS           ENABLED
#define VSF_PWM_CFG_MULTI_CLASS             ENABLED
#ifndef VSF_RNG_CFG_MULTI_CLASS
#define VSF_RNG_CFG_MULTI_CLASS             ENABLED
#endif

#define VSF_EXTI_GPIO_CFG_PROTECT_LEVEL     none
#define VSF_EXTI_GPIO_CFG_ISR_PROTECT_EN    DISABLED
#define VSF_FIFO2REQ_SPI_PROTECT_LEVEL      none
#define VSF_FIFO2REQ_SPI_CFG_ISR_PROTECT_EN DISABLED
#define VSF_FIFO2REQ_USART_PROTECT_LEVEL    none
#define VSF_I2C_REQUEST_CFG_PROTECT_LEVEL   none
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL    none

#define VSF_GPIO_CFG_PIN_COUNT              8

#define VSF_ARCH_PRI_NUM                    2
#define VSF_ARCH_SWI_NUM                    0
#define __OOC_DEBUG__                       1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#if defined(VSF_CBMC_USE_HAL_ASSERT_HOOK)
extern bool vsf_cbmc_hal_allow_assert(void);
#define VSF_ASSERT(c)     do { if (!(c)) { __CPROVER_assert(vsf_cbmc_hal_allow_assert(), #c); } } while (0)
#define VSF_HAL_ASSERT(c) VSF_ASSERT(c)
#else
#define VSF_ASSERT(c)     __CPROVER_assert((c), #c)
#define VSF_HAL_ASSERT(c) __CPROVER_assert((c), #c)
#endif

#endif
