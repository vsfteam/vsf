#ifndef __VSF_ACSL_USR_CFG_H__
#define __VSF_ACSL_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

#ifdef VSF_ACSL_COUNT_ASSERTS
/*@ ghost extern unsigned char vsf_acsl_assert_count; */
/*@ requires vsf_acsl_assert_count < 255;
    assigns vsf_acsl_assert_count;
    ensures vsf_acsl_assert_count == \old(vsf_acsl_assert_count) + 1;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#else
/*@ requires \false;
    assigns \nothing;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#endif

#define VSF_ASSERT(__EXPR)                              do { if (!(__EXPR)) { vsf_test_assert_fail(#__EXPR, __FILE__, __LINE__); } } while (0)
#define VSF_HAL_ASSERT(__EXPR)                          VSF_ASSERT(__EXPR)

#ifdef VSF_ACSL_SERVICE

#define VSF_DRIVER_HEADER                               <stddef.h>
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE

#ifndef VSF_USE_KERNEL
#define VSF_USE_KERNEL                                  DISABLED
#endif
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_FIFO                                    ENABLED
#define VSF_USE_POOL                                    ENABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_USE_JSON                                    ENABLED

#define VSF_FIFO_CFG_PROTECT_LEVEL                      none
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL                none
#define VSF_BLOCK_STREAM_CFG_PROTECT_LEVEL              none

#define VSF_POOL_CFG_FEED_ON_HEAP                       DISABLED
#define VSF_POOL_CFG_STATISTIC_MODE                     DISABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT                ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT             ENABLED
#define VSF_POOL_LOCK()                                 0u
#define VSF_POOL_UNLOCK()                               ((void)orig)

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#elif defined(VSF_ACSL_AUDIO_I2S)

#define VSF_DRIVER_HEADER                               "audio_i2s_wp_driver.h"
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                                  ENABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_FIFO                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_STREAM                                  DISABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_STREAM_CFG_THRESHOLD                        ENABLED
#define VSF_STREAM_CFG_TICKTOCK                         DISABLED

#define VSF_USE_AUDIO                                   ENABLED
#define VSF_AUDIO_USE_PLAYBACK                          ENABLED
#define VSF_AUDIO_USE_CAPTURE                           ENABLED
#define VSF_AUDIO_USE_DUMMY                             DISABLED
#define VSF_AUDIO_USE_DECODER_WAV                       DISABLED

#define VSF_HAL_USE_I2S                                 ENABLED
#define VSF_I2S_CFG_MULTI_CLASS                         DISABLED
#define VSF_I2S_CFG_FUNCTION_RENAME                     DISABLED

#define VSF_OS_CFG_PRIORITY_NUM                         1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT             DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE                DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE              DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER                DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL             ENABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL                     ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD                   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE              DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                    DISABLED
#define VSF_KERNEL_CFG_TRACE                            DISABLED

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0
#define __OOC_DEBUG__                                   1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#elif defined(VSF_ACSL_COMPONENT_USBH)

#include <stddef.h>
#include <string.h>

#define VSF_DRIVER_HEADER                               "vsf_acsl_usb_driver.h"
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_TRACE_CFG_LINEEND                           "\n"
#define vsf_trace_info(...)                             ((void)0)
#define vsf_trace_warning(...)                          ((void)0)
#define vsf_trace_debug(...)                            ((void)0)
#define vsf_trace_error(...)                            ((void)0)

#define VSF_USE_FIFO                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_STREAM                                  DISABLED
#define VSF_USE_INPUT                                   DISABLED
#if defined(VSF_ACSL_USBH_UAC)
#   define VSF_USE_SIMPLE_STREAM                        ENABLED
#   define VSF_USE_AUDIO                                ENABLED
#else
#   define VSF_USE_SIMPLE_STREAM                        DISABLED
#endif
#if defined(VSF_ACSL_USBH_MSC)
#   define VSF_USE_SCSI                                 ENABLED
#endif

#define VSF_HAL_USE_USBD                                DISABLED
#define VSF_HAL_USE_USBH                                ENABLED

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0
#define __OOC_DEBUG__                                   1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define VSF_USE_USB_HOST                                ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB                    DISABLED
#define VSF_USBH_CFG_ISO_EN                             DISABLED
#define VSF_USBH_CFG_MAX_DEVICE                         8
#define VSF_USBH_USE_HUB                                DISABLED
#if defined(VSF_ACSL_USBH_LIBUSB)
#   define VSF_USBH_USE_LIBUSB                          ENABLED
#endif
#if defined(VSF_ACSL_USBH_XB1)
#   define VSF_USBH_USE_HID                             ENABLED
#   define VSF_USBH_USE_XB1                             ENABLED
#endif
#if defined(VSF_ACSL_USBH_MSC)
#   define VSF_USBH_USE_MSC                             ENABLED
#   define VSF_USBH_MSC_CFG_MAX_LUN                     2
#endif
#if defined(VSF_ACSL_USBH_UAC)
#   define VSF_USBH_USE_UAC                             ENABLED
#   define VSF_USBH_UAC_CFG_STREAM_NUM                  4
#   define VSF_USBH_UAC_CFG_URB_NUM_PER_STREAM          2
#   define VSF_USBH_UAC_CFG_URB_WITH_BUFFER             ENABLED
#endif
#if defined(VSF_ACSL_USBH_BTHCI)
#   define VSF_USBH_USE_BTHCI                           ENABLED
#   define VSF_USBH_BTHCI_CFG_ACL_IN_NUM                0
#   define VSF_USBH_BTHCI_CFG_ACL_OUT_NUM               0
#   define VSF_USBH_BTHCI_CFG_SCO_IN_NUM                1
#   define VSF_USBH_BTHCI_CFG_SCO_OUT_NUM               1
#   define VSF_USBH_BTHCI_CFG_URB_BUFSIZE               64
#endif

#define vsf_usbh_malloc                                 __vsf_acsl_usbh_malloc
#define vsf_usbh_malloc_aligned                         __vsf_acsl_usbh_malloc_aligned
#define vsf_usbh_free                                   __vsf_acsl_usbh_free

#define VSF_USE_KERNEL                                  ENABLED
#define VSF_OS_CFG_PRIORITY_NUM                         1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                     ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT             DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE                DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE              DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER                ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL             ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE         ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD                   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE              ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED     ENABLED
#define VSF_KERNEL_CFG_TRACE                            DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                    DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT      DISABLED
#define VSF_OS_CFG_EVTQ_BITSIZE                         3

#define VSF_USB_ASSERT(__EXPR)                          VSF_ASSERT(__EXPR)

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#else

#ifdef VSF_ACSL_USART_STREAM
#define VSF_USE_KERNEL                                  DISABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_FIFO                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_STREAM_CFG_TICKTOCK                         DISABLED
#define VSF_STREAM_CFG_THRESHOLD                        DISABLED
#define __OOC_DEBUG__                                   1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0
#endif

#ifndef VSF_DRIVER_HEADER
#define VSF_DRIVER_HEADER                              "common_reg_driver.h"
#endif

#define VSF_HAL_USE_I2C                                 ENABLED
#define VSF_HAL_USE_MULTIPLEX_I2C                       ENABLED
#define VSF_HAL_USE_MERGER_REQUEST_I2C                  ENABLED
#define VSF_HAL_USE_GPIO_I2C                            DISABLED
#define VSF_HAL_USE_USART                               ENABLED
#define VSF_HAL_USE_SPI                                 ENABLED
#define VSF_HAL_USE_FIFO2REQ_SPI                        ENABLED
#define VSF_HAL_USE_MULTIPLEX_CS_SPI                    ENABLED
#define VSF_HAL_USE_GPIO                                ENABLED
#define VSF_HAL_USE_EXTI                                DISABLED
#define VSF_HAL_USE_PM                                  DISABLED
#define VSF_HAL_USE_I2S                                 ENABLED
#define VSF_HAL_USE_TIMER                               ENABLED
#define VSF_HAL_USE_ADC                                 ENABLED
#define VSF_HAL_USE_DAC                                 ENABLED
#define VSF_HAL_USE_DMA                                 ENABLED
#define VSF_HAL_USE_ETH                                 ENABLED
#define VSF_HAL_USE_WDT                                 ENABLED
#define VSF_HAL_USE_RTC                                 ENABLED
#define VSF_HAL_USE_USBD                                DISABLED
#define VSF_HAL_USE_USBH                                DISABLED
#define VSF_HAL_USE_FLASH                               ENABLED
#define VSF_HAL_USE_PWM                                 ENABLED
#define VSF_HAL_USE_SDIO                                ENABLED
#define VSF_HAL_USE_FB                                  DISABLED
#define VSF_HAL_USE_RNG                                 ENABLED
#define VSF_HAL_USE_MULTIPLEX_RNG                       ENABLED

#ifndef VSF_I2C_CFG_MULTI_CLASS
#   define VSF_I2C_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_USART_CFG_MULTI_CLASS
#   define VSF_USART_CFG_MULTI_CLASS                    ENABLED
#endif
#ifndef VSF_SPI_CFG_MULTI_CLASS
#   define VSF_SPI_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_GPIO_CFG_MULTI_CLASS
#   define VSF_GPIO_CFG_MULTI_CLASS                     ENABLED
#endif
#ifndef VSF_ADC_CFG_MULTI_CLASS
#   define VSF_ADC_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_DAC_CFG_MULTI_CLASS
#   define VSF_DAC_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_I2S_CFG_MULTI_CLASS
#   define VSF_I2S_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_DMA_CFG_MULTI_CLASS
#   define VSF_DMA_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_FLASH_CFG_MULTI_CLASS
#   define VSF_FLASH_CFG_MULTI_CLASS                    ENABLED
#endif
#ifndef VSF_SDIO_CFG_MULTI_CLASS
#   define VSF_SDIO_CFG_MULTI_CLASS                     ENABLED
#endif
#ifndef VSF_ETH_CFG_MULTI_CLASS
#   define VSF_ETH_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_PWM_CFG_MULTI_CLASS
#   define VSF_PWM_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_TIMER_CFG_MULTI_CLASS
#   define VSF_TIMER_CFG_MULTI_CLASS                    ENABLED
#endif
#ifndef VSF_WDT_CFG_MULTI_CLASS
#   define VSF_WDT_CFG_MULTI_CLASS                      ENABLED
#endif
#ifndef VSF_RNG_CFG_MULTI_CLASS
#   define VSF_RNG_CFG_MULTI_CLASS                      ENABLED
#endif

#endif

#endif
