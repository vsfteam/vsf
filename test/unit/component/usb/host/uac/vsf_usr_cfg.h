#ifndef __USBH_UAC_VSF_USR_CFG_H__
#define __USBH_UAC_VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void vsf_usbh_uac_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            vsf_usbh_uac_unit_assert_fail(#__EXPR, __FILE__, __LINE__);         \
        }                                                                       \
    } while (0)

#define VSF_USB_ASSERT(__EXPR)                  VSF_ASSERT(__EXPR)
#define VSF_KERNEL_ASSERT(__EXPR)               VSF_ASSERT(__EXPR)
#define VSF_SERVICE_ASSERT(__EXPR)              VSF_ASSERT(__EXPR)

/* Test Framework */
#define VSF_USE_TEST                            ENABLED
#define VSF_TEST_CFG_USE_EDA                    DISABLED
#define VSF_TEST_CFG_NO_SECTION_SCAN            ENABLED

/* Kernel & EDA */
#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

/* Stream */
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL        interrupt

/* HAL */
#define VSF_HAL_USE_USBH                        ENABLED
#define VSF_HAL_USE_USBD                        DISABLED

/* USB Host & UAC */
#define VSF_USE_USB_HOST                        ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB            DISABLED
#define VSF_USBH_CFG_ISO_EN                     ENABLED
#define VSF_USBH_CFG_MAX_DEVICE                 8
#define VSF_USBH_CFG_EDA_PRIORITY               vsf_prio_0
#define VSF_USBH_USE_UAC                        ENABLED
#define VSF_USBH_UAC_CFG_STREAM_NUM             2
#define VSF_USBH_UAC_CFG_URB_NUM_PER_STREAM     2

extern void *__vsf_unit_usbh_malloc(uint_fast32_t size);
extern void *__vsf_unit_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment);
extern void __vsf_unit_usbh_free(void *buffer);

#define vsf_usbh_malloc                         __vsf_unit_usbh_malloc
#define vsf_usbh_malloc_aligned                 __vsf_unit_usbh_malloc_aligned
#define vsf_usbh_free                           __vsf_unit_usbh_free

#endif
