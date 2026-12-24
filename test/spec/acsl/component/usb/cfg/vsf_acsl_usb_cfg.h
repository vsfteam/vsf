#ifndef __VSF_ACSL_USR_CFG_H__
#define __VSF_ACSL_USR_CFG_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*@ requires \false;
    assigns \nothing;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR) \
    do { if (!(__EXPR)) { vsf_test_assert_fail(#__EXPR, __FILE__, __LINE__); } } while (0)
#define VSF_USB_ASSERT(__EXPR)              VSF_ASSERT(__EXPR)
#ifndef VSF_SERVICE_ASSERT
#   define VSF_SERVICE_ASSERT(__EXPR)       VSF_ASSERT(__EXPR)
#endif
#ifndef VSF_HAL_ASSERT
#   define VSF_HAL_ASSERT(__EXPR)           VSF_ASSERT(__EXPR)
#endif

#define VSF_DRIVER_HEADER                   "vsf_acsl_usb_driver.h"
#define VSF_ARCH_HEADER                     "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE          VSF_SYSTIMER_IMPL_NONE

#ifndef VSF_USE_KERNEL
#   define VSF_USE_KERNEL                   DISABLED
#endif
#define VSF_USE_HEAP                        DISABLED
#define VSF_USE_TRACE                       DISABLED
#define VSF_TRACE_CFG_LINEEND               "\n"
#define vsf_trace_info(...)                 ((void)0)
#define vsf_trace_warning(...)              ((void)0)
#define vsf_trace_debug(...)                ((void)0)
#define VSF_USE_FIFO                        DISABLED
#define VSF_USE_POOL                        DISABLED
#define VSF_USE_STREAM                      DISABLED
#ifndef VSF_USE_SIMPLE_STREAM
#   define VSF_USE_SIMPLE_STREAM            DISABLED
#endif
#define VSF_USE_INPUT                       DISABLED

#define VSF_HAL_USE_GPIO                    DISABLED
#define VSF_HAL_USE_EXTI                    DISABLED
#define VSF_HAL_USE_PM                      DISABLED
#define VSF_HAL_USE_USART                   DISABLED
#define VSF_HAL_USE_SPI                     DISABLED
#define VSF_HAL_USE_FIFO2REQ_SPI            DISABLED
#define VSF_HAL_USE_MULTIPLEX_CS_SPI        DISABLED
#define VSF_HAL_USE_GPIO_CS_SPI             DISABLED
#define VSF_HAL_USE_I2C                     DISABLED
#define VSF_HAL_USE_MULTIPLEX_I2C           DISABLED
#define VSF_HAL_USE_MERGER_REQUEST_I2C      DISABLED
#define VSF_HAL_USE_GPIO_I2C                DISABLED
#define VSF_HAL_USE_I2S                     DISABLED
#define VSF_HAL_USE_TIMER                   DISABLED
#define VSF_HAL_USE_ADC                     DISABLED
#define VSF_HAL_USE_DAC                     DISABLED
#define VSF_HAL_USE_DMA                     DISABLED
#define VSF_HAL_USE_ETH                     DISABLED
#define VSF_HAL_USE_WDT                     DISABLED
#define VSF_HAL_USE_RTC                     DISABLED
#define VSF_HAL_USE_FLASH                   DISABLED
#define VSF_HAL_USE_PWM                     DISABLED
#define VSF_HAL_USE_SDIO                    DISABLED
#define VSF_HAL_USE_FB                      DISABLED
#define VSF_HAL_USE_RNG                     DISABLED
#define VSF_HAL_USE_MULTIPLEX_RNG           DISABLED
#ifndef VSF_HAL_USE_USBD
#   define VSF_HAL_USE_USBD                 ENABLED
#endif
#ifndef VSF_HAL_USE_USBH
#   define VSF_HAL_USE_USBH                 DISABLED
#endif

#define VSF_ARCH_PRI_NUM                    1
#define VSF_ARCH_SWI_NUM                    0
#define __OOC_DEBUG__                       1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#endif
