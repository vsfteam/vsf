#ifndef VSF_CBMC_VSF_LINUX_VSF_USR_CFG_H
#define VSF_CBMC_VSF_LINUX_VSF_USR_CFG_H

#define VSF_DRIVER_HEADER                       <stdint.h>
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE

#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_SWI_NUM                        0
#define __OOC_DEBUG__                           1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_HEAP_SIZE                           0
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_FIFO                            ENABLED
#define VSF_USE_POOL                            ENABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_STREAM_CFG_THRESHOLD                ENABLED
#define VSF_STREAM_CFG_TICKTOCK                 DISABLED
#define VSF_USE_FS                              ENABLED
#define VSF_FS_CFG_VFS_FILE_HAS_OP              ENABLED
#define VSF_USE_MAL                             ENABLED

#define VSF_OS_CFG_PRIORITY_NUM                 1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT DISABLED

#define VSF_USE_LINUX                           ENABLED
#define VSF_LINUX_CFG_WRAPPER                   DISABLED
#define VSF_LINUX_LIBC_CFG_WRAPPER              DISABLED
#define VSF_LINUX_CFG_RELATIVE_PATH             ENABLED
#define VSF_LINUX_CFG_FD_BITMAP_SIZE            8
#define VSF_LINUX_CFG_FS_CACHE_SIZE             16
#define VSF_LINUX_CFG_FS_CACHE_THRESHOLD        8
#define VSF_LINUX_CFG_LINK_FILE                 DISABLED
#define VSF_LINUX_USE_SIMPLE_LIBC               ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO              DISABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB             DISABLED
#define VSF_LINUX_USE_SIMPLE_STRING             DISABLED
#define VSF_LINUX_USE_SIMPLE_TIME               ENABLED
#define VSF_LINUX_CFG_SUPPORT_SIG               DISABLED
#define VSF_LINUX_CFG_HEAP_SIZE                 0
#define VSF_LINUX_USE_BUSYBOX                   DISABLED
#define VSF_LINUX_USE_DEVFS                     ENABLED
#define VSF_LINUX_DEVFS_USE_RAND                DISABLED
#define VSF_LINUX_USE_TERMINAL_KEYBOARD         DISABLED
#define VSF_LINUX_USE_USB_HOST                  DISABLED
#define VSF_LINUX_USE_LIBUSB                    DISABLED
#define VSF_LINUX_USE_SOCKET                    DISABLED
#define VSF_LINUX_USE_PROCFS                    ENABLED
#define VSF_LINUX_USE_APPLET                    DISABLED
#define VSF_LINUX_USE_TERMINFO                  DISABLED
#define VSF_LINUX_USE_EPOLL                     ENABLED

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(c)                           __CPROVER_assert((c), #c)
#define VSF_LINUX_ASSERT(c)                     __CPROVER_assert((c), #c)
#define VSF_KERNEL_ASSERT(c)                    __CPROVER_assert((c), #c)

#endif
