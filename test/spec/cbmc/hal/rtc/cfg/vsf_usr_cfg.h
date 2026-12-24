#ifndef VSF_CBMC_WIN_RTC_VSF_USR_CFG_H
#define VSF_CBMC_WIN_RTC_VSF_USR_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER              "vsf_cbmc_win_rtc_driver.h"
#define VSF_ARCH_HEADER                "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE     VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                 DISABLED
#define VSF_USE_HEAP                   DISABLED
#define VSF_USE_TRACE                  DISABLED
#define VSF_USE_FIFO                   DISABLED
#define VSF_USE_POOL                   DISABLED
#define VSF_USE_STREAM                 DISABLED
#define VSF_USE_SIMPLE_STREAM          DISABLED
#define VSF_USE_USB_DEVICE             DISABLED
#define VSF_USE_USB_HOST               DISABLED

#define VSF_HAL_USE_RTC                ENABLED
#define VSF_HOSTOS_RTC_COUNT           1
#define VSF_RTC_CFG_MULTI_CLASS        ENABLED
#define VSF_REMAPPED_RTC_CFG_MULTI_CLASS ENABLED

#define VSF_HAL_USE_GPIO               DISABLED
#define VSF_HAL_USE_EXTI               DISABLED
#define VSF_HAL_USE_PM                 DISABLED
#define VSF_HAL_USE_USART              DISABLED
#define VSF_HAL_USE_SPI                DISABLED
#define VSF_HAL_USE_I2C                DISABLED
#define VSF_HAL_USE_I2S                DISABLED
#define VSF_HAL_USE_TIMER              DISABLED
#define VSF_HAL_USE_ADC                DISABLED
#define VSF_HAL_USE_DAC                DISABLED
#define VSF_HAL_USE_DMA                DISABLED
#define VSF_HAL_USE_ETH                DISABLED
#define VSF_HAL_USE_WDT                DISABLED
#define VSF_HAL_USE_FLASH              DISABLED
#define VSF_HAL_USE_PWM                DISABLED
#define VSF_HAL_USE_SDIO               DISABLED
#define VSF_HAL_USE_FB                 DISABLED
#define VSF_HAL_USE_RNG                DISABLED
#define VSF_HAL_USE_USBD               DISABLED
#define VSF_HAL_USE_USBH               DISABLED

#define VSF_ARCH_PRI_NUM               2
#define VSF_ARCH_SWI_NUM               0
#define __OOC_DEBUG__                  1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(c)                  __CPROVER_assert((c), #c)
#define VSF_HAL_ASSERT(c)              __CPROVER_assert((c), #c)

#endif
