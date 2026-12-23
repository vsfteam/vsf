#ifndef VSF_CBMC_VSF_USB_EXT_VSF_USR_CFG_H
#define VSF_CBMC_VSF_USB_EXT_VSF_USR_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER          "vsf_cbmc_usb_driver.h"
#define VSF_ARCH_HEADER            "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_HEAP               DISABLED
#define VSF_USE_TRACE              DISABLED
#define VSF_TRACE_CFG_LINEEND      "\n"
#if !defined(VSF_CBMC_USE_KERNEL) && !defined(VSF_CBMC_USE_USBD_UAC)
#define vsf_trace_info(...)    ((void)0)
#define vsf_trace_warning(...) ((void)0)
#define vsf_trace_debug(...)   ((void)0)
#endif
#define VSF_USE_FIFO   DISABLED
#define VSF_USE_POOL   DISABLED
#define VSF_USE_STREAM DISABLED
#define VSF_USE_INPUT  DISABLED

#if defined(VSF_CBMC_USE_USBD_UAC)
#define VSF_USE_SIMPLE_STREAM ENABLED
#define VSF_USE_AUDIO         ENABLED
#else
#define VSF_USE_SIMPLE_STREAM DISABLED
#endif

#define VSF_HAL_USE_USBD ENABLED
#define VSF_HAL_USE_USBH ENABLED

#define VSF_ARCH_PRI_NUM 1
#define VSF_ARCH_SWI_NUM 0
#define __OOC_DEBUG__    1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#if defined(VSF_CBMC_USE_USBD)
#define VSF_USE_USB_DEVICE         ENABLED
#define VSF_USBD_CFG_RAW_MODE      DISABLED
#define VSF_USBD_CFG_AUTOSETUP     ENABLED
#define VSF_USBD_CFG_STREAM_EN     DISABLED
#define VSF_USBD_CFG_USE_EDA       DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL none
#define VSF_USBD_CFG_TRACE         DISABLED
#define VSF_USBD_CFG_TRACE_SETUP   DISABLED
#define VSF_USBD_CFG_TRACE_EVT     DISABLED
#endif

#if defined(VSF_CBMC_USE_USBD_UAC)
#define VSF_USBD_USE_UAC                         ENABLED
#define VSF_USBD_UAC_CFG_UAC1_EN                 ENABLED
#define VSF_USBD_UAC_CFG_UAC2_EN                 ENABLED
#define VSF_USBD_UAC_WORKAROUND_CONTROL_OVERFLOW ENABLED
#define VSF_USBD_UAC_CFG_TRACE_EN                DISABLED
#define VSF_USBD_UAC_CFG_PACKET_SIZE_MAX         64
#endif

#if defined(VSF_CBMC_USE_USBD_DFU)
#define VSF_USBD_USE_DFU ENABLED
#endif

#if defined(VSF_CBMC_USE_MUSB_DCD)
#define VSF_USE_USB_DEVICE                 ENABLED
#define VSF_USBD_USE_DCD_MUSB_FDRC         ENABLED
#define VSF_MUSB_FDRC_DYNAMIC_FIFO         1
#define VSF_MUSB_FDRC_DCD_CFG_BGTRACE_SIZE 0
#endif

#if defined(VSF_CBMC_USE_USBH_HUB)
#define VSF_USE_USB_HOST             ENABLED
#define VSF_USBH_USE_HUB             ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB DISABLED
#define VSF_USBH_CFG_ISO_EN          DISABLED
#define VSF_USBH_CFG_MAX_DEVICE      8
#define vsf_usbh_malloc              __vsf_cbmc_usbh_malloc
#define vsf_usbh_malloc_aligned      __vsf_cbmc_usbh_malloc_aligned
#define vsf_usbh_free                __vsf_cbmc_usbh_free
#endif

#if defined(VSF_CBMC_USE_LIBUSB_HCD)
#define __LINUX__                      1
#define VSF_USE_USB_HOST               ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB   DISABLED
#define VSF_USBH_USE_HUB               DISABLED
#define VSF_USBH_USE_HCD_LIBUSB        ENABLED
#define VSF_LIBUSB_HCD_CFG_DEV_NUM     1
#define VSF_LIBUSB_HCD_DEV0_VID        0x1234
#define VSF_LIBUSB_HCD_DEV0_PID        0x5678
#define VSF_LIBUSB_CFG_INSTALL_DRIVER  DISABLED
#define VSF_LIBUSB_HCD_CFG_TRACE_URB_EN DISABLED
#define VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN DISABLED
#define VSF_LIBUSB_CFG_INCLUDE         "vsf_cbmc_libusb.h"
#define vsf_usbh_malloc                __vsf_cbmc_libusb_malloc
#define vsf_usbh_free                  __vsf_cbmc_libusb_free
extern void *__vsf_cbmc_libusb_malloc(uint_fast32_t size);
extern void __vsf_cbmc_libusb_free(void *buffer);
typedef struct vsf_arch_irq_thread_t {
    int dummy;
} vsf_arch_irq_thread_t;
typedef struct vsf_arch_irq_request_t {
    int dummy;
} vsf_arch_irq_request_t;
typedef void (*vsf_arch_irq_entry_t)(void *);
#endif

#if defined(VSF_CBMC_USE_KERNEL)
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
#else
#define VSF_USE_KERNEL DISABLED
#endif

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(c)     __CPROVER_assert((c), #c)
#define VSF_USB_ASSERT(c) __CPROVER_assert((c), #c)

#endif
