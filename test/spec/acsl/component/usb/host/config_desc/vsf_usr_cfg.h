#ifndef __VSF_ACSL_USBH_CONFIG_DESC_USR_CFG_H__
#define __VSF_ACSL_USBH_CONFIG_DESC_USR_CFG_H__
#define __VSF_ACSL_USR_CFG_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*@ requires \false;
    assigns \nothing;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                          do { if (!(__EXPR)) { vsf_test_assert_fail(#__EXPR, __FILE__, __LINE__); } } while (0)
#define VSF_USB_ASSERT(__EXPR)                      VSF_ASSERT(__EXPR)

#define VSF_DRIVER_HEADER                           "vsf_acsl_usb_driver.h"
#define VSF_ARCH_HEADER                             "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                  VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                              ENABLED
#define VSF_OS_CFG_PRIORITY_NUM                     1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                    DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE          DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD               DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_TRACE                        DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT  DISABLED
#define VSF_OS_CFG_EVTQ_BITSIZE                     3

#define VSF_USE_HEAP                                DISABLED
#define VSF_USE_TRACE                               DISABLED
#define vsf_trace_info(...)                         ((void)0)
#define vsf_trace_warning(...)                      ((void)0)
#define vsf_trace_debug(...)                        ((void)0)
#define VSF_USE_FIFO                                DISABLED
#define VSF_USE_POOL                                DISABLED
#define VSF_USE_STREAM                              DISABLED
#define VSF_USE_SIMPLE_STREAM                       DISABLED
#define VSF_USE_INPUT                               DISABLED

#define VSF_HAL_USE_USBD                            DISABLED
#define VSF_HAL_USE_USBH                            ENABLED

#define VSF_ARCH_PRI_NUM                            1
#define VSF_ARCH_SWI_NUM                            0
#define __OOC_DEBUG__                               1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define VSF_USE_USB_HOST                            ENABLED
#define VSF_USBH_USE_HID                            DISABLED
#define VSF_USBH_USE_HUB                            DISABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB                DISABLED
#define VSF_USBH_CFG_ISO_EN                         DISABLED
#define VSF_USBH_CFG_EDA_PRIORITY                   vsf_prio_0
#define VSF_USBH_CFG_MAX_DEVICE                     4
#define vsf_usbh_malloc                             __vsf_acsl_usbh_malloc
#define vsf_usbh_malloc_aligned                     __vsf_acsl_usbh_malloc_aligned
#define vsf_usbh_free                               __vsf_acsl_usbh_free

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#endif
