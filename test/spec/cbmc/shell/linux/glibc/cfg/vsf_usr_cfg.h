#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#define VSF_ASSERT(__EXPR)                      __CPROVER_assert((__EXPR), #__EXPR)
#define VSF_KERNEL_ASSERT(__EXPR)               __CPROVER_assert((__EXPR), #__EXPR)
#define VSF_LINUX_ASSERT(__EXPR)                __CPROVER_assert((__EXPR), #__EXPR)

#define VSF_DRIVER_HEADER                       "linux_glibc_cbmc_driver.h"
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define __OOC_DEBUG__                           1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_SWI_NUM                        0
#define VSF_OS_CFG_PRIORITY_NUM                 1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_HEAP_SIZE                           4096
#define VSF_USE_ARCH_HEAP                       DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_FS                              ENABLED

#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE

#define VSF_USE_LINUX                           ENABLED
#define VSF_LINUX_CFG_WRAPPER                   ENABLED
#define VSF_LINUX_LIBC_CFG_WRAPPER              ENABLED
#define VSF_LINUX_CFG_RELATIVE_PATH             ENABLED
#define VSF_LINUX_USE_SIMPLE_LIBC               ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO              ENABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB             ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_USE_STRTOXX     ENABLED
#define VSF_LINUX_USE_SIMPLE_STRING             DISABLED
#define VSF_LINUX_USE_SIMPLE_TIME               ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR_TRACE_CALLER DISABLED
#define VSF_LINUX_SIMPLE_STDLIB_HEAP_MONITOR_QUIET ENABLED
#define VSF_LINUX_LIBC_USE_ENVIRON              ENABLED
#define VSF_LINUX_CFG_SUPPORT_SIG               ENABLED
#define VSF_LINUX_USE_DEVFS                     DISABLED
#define VSF_LINUX_USE_USB_HOST                  DISABLED
#define VSF_LINUX_USE_SOCKET                    DISABLED
#define VSF_LINUX_USE_APPLET                    DISABLED
#define VSF_LINUX_CFG_PRINT_BUFF_SIZE           256

#include <stdint.h>
typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#endif /* __VSF_USR_CFG_H__ */
