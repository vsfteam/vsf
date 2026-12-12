#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

extern void linux_proc_sig_diff_assert(int expr, const char *file, int line);
#define VSF_ASSERT(expr)                        linux_proc_sig_diff_assert(!!(expr), __FILE__, __LINE__)
#define VSF_LINUX_ASSERT(expr)                  linux_proc_sig_diff_assert(!!(expr), __FILE__, __LINE__)

#define VSF_USE_LINUX                           ENABLED
#define VSF_LINUX_CFG_RELATIVE_PATH             ENABLED
#define VSF_LINUX_CFG_WRAPPER                   ENABLED
#define VSF_LINUX_CFG_SUPPORT_SIG               ENABLED
#define VSF_LINUX_CFG_TLS_NUM                   4
#define VSF_LINUX_CFG_PLS_NUM                   0
#define VSF_LINUX_USE_SIMPLE_LIBC               ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO              ENABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB             ENABLED
#define VSF_LINUX_USE_SIMPLE_STRING             ENABLED
#define VSF_LINUX_USE_SIMPLE_TIME               ENABLED
#define VSF_LINUX_USE_VFORK                     ENABLED
#define VSF_LINUX_USE_APPLET                    DISABLED
#define VSF_LINUX_USE_SCRIPT                    DISABLED
#define VSF_LINUX_USE_PROCFS                    DISABLED
#define VSF_LINUX_USE_DEVFS                     DISABLED
#define VSF_LINUX_USE_EPOLL                     DISABLED
#define VSF_LINUX_CFG_SUPPORT_SHM               DISABLED
#define VSF_LINUX_CFG_SUPPORT_SEM               DISABLED
#define VSF_LINUX_USE_SOCKET                    DISABLED
#define VSF_LINUX_LIBC_USE_ENVIRON              ENABLED
#define VSF_LINUX_CFG_LINK_FILE                 DISABLED
#define VSF_LINUX_CFG_HEAP_SIZE                 0
#define VSF_LINUX_CFG_STACKSIZE                 8192
#define VSF_LINUX_CFG_PRIO_LOWEST               vsf_prio_0
#define VSF_LINUX_CFG_PRIO_HIGHEST              vsf_prio_0

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_HEAP_CFG_STATISTICS                 ENABLED
#define VSF_USE_FS                              ENABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_LOADER                          DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL            ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_EDA_FAST_SUB_CALL        DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK         DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_THREAD_STACK_CHECK       DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2
#define VSF_ARCH_LIMIT_NO_SET_STACK

#endif
