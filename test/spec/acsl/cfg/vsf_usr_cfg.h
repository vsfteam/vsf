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
#elif defined(VSF_ACSL_USBD_MIDI)

#define VSF_DRIVER_HEADER                               "vsf_acsl_usb_driver.h"
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                                  DISABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_FIFO                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_STREAM                                  DISABLED
#define VSF_USE_SIMPLE_STREAM                           DISABLED
#define VSF_USE_INPUT                                   DISABLED
#define VSF_HAL_USE_USBD                                ENABLED
#define VSF_USE_USB_DEVICE                              ENABLED
#define VSF_USBD_USE_MIDI                               ENABLED
#define VSF_USBD_CFG_RAW_MODE                           DISABLED
#define VSF_USBD_CFG_AUTOSETUP                          ENABLED
#define VSF_USBD_CFG_STREAM_EN                          DISABLED
#define VSF_USBD_CFG_USE_EDA                            DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL                      none
#define VSF_USBD_CFG_TRACE                              DISABLED
#define VSF_USBD_CFG_TRACE_SETUP                        DISABLED
#define VSF_USBD_CFG_TRACE_EVT                          DISABLED

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0
#define VSF_USB_ASSERT(__EXPR)                          VSF_ASSERT(__EXPR)

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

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
#ifndef VSF_USE_HEAP
#define VSF_USE_HEAP                                    DISABLED
#endif
#ifndef VSF_USE_TRACE
#define VSF_USE_TRACE                                   DISABLED
#endif
#define VSF_USE_FIFO                                    ENABLED
#define VSF_USE_POOL                                    ENABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_USE_JSON                                    ENABLED
#define VSF_USE_PBUF                                    ENABLED
#define VSF_PBUF_CFG_SUPPORT_REF_COUNTING               ENABLED
#define VSF_PBUF_CFG_INDIRECT_RW_SUPPORT                DISABLED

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

#elif defined(VSF_ACSL_BTSTACK)

#define VSF_DRIVER_HEADER                               <stddef.h>
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_TICK_MODE

#define VSF_USE_KERNEL                                  ENABLED
#define VSF_USE_HAL                                     DISABLED
#define VSF_USE_OSA_SERVICE                             DISABLED
#define VSF_USE_SIMPLE_STREAM                           DISABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_BTSTACK                                 ENABLED

#define VSF_KERNEL_CFG_SUPPORT_THREAD                   DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL             DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                    DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER                ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER           DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE                DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE              DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE         DISABLED
#define VSF_KERNEL_CFG_TRACE                            DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY             1
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE              DISABLED

#define VSF_ARCH_SWI_NUM                                0
#define VSF_DEV_SWI_NUM                                 2
#define VSF_OS_CFG_PRIORITY_NUM                         2
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                     DISABLED
#define VSF_ARCH_PRI_NUM                                1

#define VSF_BTSTACK_CFG_PRIORITY                        vsf_prio_0
#define VSF_BTSTACK_CFG_THREAD_REG                      DISABLED
#define VSF_BTSTACK_CFG_TIMER_PROTECT                   ENABLED

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#elif defined(VSF_ACSL_TGUI)

#define VSF_DRIVER_HEADER                               "tgui_wp_driver.h"
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                                  ENABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_FIFO                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_SIMPLE_STREAM                           DISABLED
#define VSF_USE_INPUT                                   DISABLED

#define VSF_OS_CFG_PRIORITY_NUM                         1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT             DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE                DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE              DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER                ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER           ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL             DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK                 ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT                   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD                   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE              ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                    DISABLED
#define VSF_KERNEL_CFG_TRACE                            DISABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL                     DISABLED

#define VSF_USE_MSG_TREE                                ENABLED
#define VSF_MSG_TREE_CFG_SUPPORT_NAME_STRING            DISABLED
#define VSF_MSG_TREE_CFG_SUPPORT_DUAL_LIST              ENABLED

#define VSF_USE_UI                                      ENABLED
#define VSF_USE_TINY_GUI                                ENABLED
#define VSF_TGUI_CFG_RENDERING_TEMPLATE_SEL             VSF_TGUI_V_TEMPLATE_EXAMPLE
#define VSF_TGUI_CFG_REFRESH_SCHEME                     VSF_TGUI_REFRESH_SCHEME_PRE_ORDER_TRAVERSAL
#define VSF_TGUI_CFG_SUPPORT_DIRTY_REGION               DISABLED
#define VSF_TGUI_CFG_SUPPORT_TRANSPARENT_CONTROL        DISABLED
#define VSF_TGUI_CFG_SUPPORT_MOUSE_LIKE_EVENTS          ENABLED
#define VSF_TGUI_CFG_SUPPORT_MOUSE_MOVE_HANDLING        DISABLED
#define VSF_TGUI_CFG_SUPPORT_KEY_EVENTS                 DISABLED
#define VSF_TGUI_CFG_SUPPORT_TIMER                      ENABLED
#define VSF_TGUI_CFG_FONT_USE_FREETYPE                  DISABLED
#define VSF_TGUI_CFG_FONT_USE_LVGL                      DISABLED
#define VSF_TGUI_CFG_DYNAMIC                            DISABLED
#define VSF_TGUI_CFG_SUPPORT_NAME_STRING                DISABLED
#define VSF_TGUI_CFG_SUPPORT_CONSTRUCTOR_SCHEME         DISABLED
#define VSF_TGUI_CFG_SUPPORT_DESTRUCTOR_SCHEME          ENABLED
#define VSF_TGUI_CFG_SHOW_LOG                           DISABLED
#define VSF_TGUI_LOG(...)
#define __vk_tgui_label_v_get_font(__p)                 ((uint8_t)0)

#define VSF_DISP_USE_FB                                 DISABLED
#define VSF_USE_DISP                                    DISABLED
#define VSF_HAL_USE_FB                                  DISABLED

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0
#define __OOC_DEBUG__                                   1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#elif defined(VSF_ACSL_USBD)

#define VSF_DRIVER_HEADER                               "vsf_cbmc_usb_driver.h"
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                                  DISABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_TRACE_CFG_LINEEND                           "\n"
#define vsf_trace_info(...)                             ((void)0)
#define vsf_trace_warning(...)                          ((void)0)
#define vsf_trace_debug(...)                            ((void)0)
#define VSF_USE_FIFO                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_STREAM                                  DISABLED
#define VSF_USE_SIMPLE_STREAM                           DISABLED
#define VSF_USE_INPUT                                   DISABLED

#define VSF_HAL_USE_USBD                                ENABLED
#define VSF_HAL_USE_USBH                                DISABLED

#define VSF_USE_USB_DEVICE                              ENABLED
#define VSF_USBD_CFG_RAW_MODE                           DISABLED
#define VSF_USBD_CFG_AUTOSETUP                          DISABLED
#define VSF_USBD_CFG_STREAM_EN                          DISABLED
#define VSF_USBD_CFG_USE_EDA                            DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL                      none
#define VSF_USBD_CFG_TRACE                              DISABLED
#define VSF_USBD_CFG_TRACE_SETUP                        DISABLED
#define VSF_USBD_CFG_TRACE_EVT                          DISABLED

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#elif defined(VSF_ACSL_USBD_CDCNCM)

#define VSF_DRIVER_HEADER                               "cdcncm_wp_driver.h"
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE
#define __OOC_DEBUG__                                   1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define VSF_USE_KERNEL                                  DISABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_TRACE_CFG_LINEEND                           "\n"
#define vsf_trace_info(...)                             ((void)0)
#define vsf_trace_error(...)                            ((void)0)
#define VSF_USE_FIFO                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_USE_TCPIP                                   DISABLED

#define VSF_HAL_USE_USBD                                ENABLED
#define VSF_USE_USB_DEVICE                              ENABLED
#define VSF_USBD_CFG_RAW_MODE                           DISABLED
#define VSF_USBD_CFG_STREAM_EN                          ENABLED
#define VSF_USBD_CFG_USE_EDA                            DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL                      none
#define VSF_USBD_USE_CDC                                ENABLED
#define VSF_USBD_USE_CDCNCM                             ENABLED
#define VSF_USBD_CDCNCM_SUPPORT_NTB32                   ENABLED

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0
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
