#ifndef __USBH_BTHCI_UNIT_VSF_USR_CFG_H__
#define __USBH_BTHCI_UNIT_VSF_USR_CFG_H__

#include <stdint.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void vsf_bthci_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                \
    do {                                                                \
        if (!(expr)) {                                                  \
            vsf_bthci_unit_assert_fail(#expr, __FILE__, __LINE__);      \
        }                                                               \
    } while (0)

#define VSF_USB_ASSERT(expr)                    VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_USB_HOST                        ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB            DISABLED
#define VSF_USBH_CFG_EDA_PRIORITY               vsf_prio_0
#define VSF_USBH_CFG_MAX_DEVICE                 16
#define VSF_USBH_USE_BTHCI                      ENABLED

/* Intentionally diverge ACL counts from SCO counts to guard against macro mixups */
#define VSF_USBH_BTHCI_CFG_EVENT_IN_NUM         1
#define VSF_USBH_BTHCI_CFG_SCO_IN_NUM           1
#define VSF_USBH_BTHCI_CFG_SCO_OUT_NUM          1
#define VSF_USBH_BTHCI_CFG_ACL_IN_NUM           4
#define VSF_USBH_BTHCI_CFG_ACL_OUT_NUM          3
#define VSF_USBH_BTHCI_CFG_URB_BUFSIZE          256
#define VSF_USBH_BTHCI_CFG_PRIORITY             vsf_prio_0

#define vsf_usbh_malloc                         vsf_bthci_unit_malloc
#define vsf_usbh_malloc_aligned                 vsf_bthci_unit_malloc_aligned
#define vsf_usbh_free                           vsf_bthci_unit_free

#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1

#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#endif
