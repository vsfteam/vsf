#ifndef VSF_LINUX_CORE_DEVS_DIFF_CFG_H
#define VSF_LINUX_CORE_DEVS_DIFF_CFG_H

#include <stdint.h>
#include <stddef.h>
#include <time.h>

static inline long strscpy(char *dest, const char *src, size_t count)
{
    size_t i = 0;
    if (count == 0) {
        return 0;
    }
    for (; i + 1 < count && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    dest[i] = '\0';
    return (long)i;
}

extern void linux_core_devs_diff_assert_fail(const char *expr, const char *file, int line);
extern void * linux_core_devs_diff_malloc(uint_fast32_t size);
extern void linux_core_devs_diff_free(void *buffer);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            linux_core_devs_diff_assert_fail(#expr, __FILE__, __LINE__);        \
        }                                                                       \
    } while (0)

#define VSF_LINUX_ASSERT(expr)                  VSF_ASSERT(expr)
#define VSF_USB_ASSERT(expr)                    VSF_ASSERT(expr)
#define VSF_INPUT_ASSERT(expr)                  VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#define VSF_USE_LINUX                           ENABLED
#define VSF_LINUX_USE_DEVFS                     DISABLED
#define VSF_LINUX_USE_USB_HOST                  ENABLED
#define VSF_LINUX_CFG_WRAPPER                   DISABLED
#define VSF_LINUX_CFG_PLS_NUM                   0
#define VSF_LINUX_CFG_TLS_NUM                   0

#define VSF_USE_USB_HOST                        ENABLED
#define VSF_USBH_CFG_PIPE_HAS_EXTRA             ENABLED
#define VSF_USBH_CFG_ISO_EN                     DISABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB            DISABLED

#define VSF_USE_INPUT                           ENABLED
#define VSF_INPUT_CFG_REGISTRATION_MECHANISM    ENABLED
#define VSF_INPUT_CFG_PROTECT_LEVEL             none

#define vsf_usbh_malloc                         linux_core_devs_diff_malloc
#define vsf_usbh_free                           linux_core_devs_diff_free

#endif
