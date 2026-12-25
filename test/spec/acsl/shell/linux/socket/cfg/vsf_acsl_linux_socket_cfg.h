#ifndef __VSF_ACSL_USR_CFG_H__
#define __VSF_ACSL_USR_CFG_H__

/*@ requires \false;
    assigns \nothing;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                      do { if (!(__EXPR)) { vsf_test_assert_fail(#__EXPR, __FILE__, __LINE__); } } while (0)
#define VSF_KERNEL_ASSERT(__EXPR)               VSF_ASSERT(__EXPR)
#define VSF_LINUX_ASSERT(__EXPR)                VSF_ASSERT(__EXPR)

#define VSF_DRIVER_HEADER                       "vsf_acsl_linux_socket_driver.h"
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE

#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 1

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_HEAP_SIZE                           4096
#define VSF_USE_ARCH_HEAP                       DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_FIFO                            ENABLED
#define VSF_USE_FS                              ENABLED
#define VSF_USE_MAL                             ENABLED
#define VSF_USE_TCPIP                           DISABLED
#define VSF_USE_LWIP                            ENABLED

#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL            ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     0

#define VSF_USE_LINUX                           ENABLED
#define VSF_LINUX_CFG_WRAPPER                   ENABLED
#define VSF_LINUX_LIBC_CFG_WRAPPER              ENABLED
#define VSF_LINUX_SOCKET_CFG_WRAPPER            ENABLED
#define VSF_LINUX_CFG_RELATIVE_PATH             ENABLED
#define VSF_LINUX_USE_SIMPLE_LIBC               ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO              ENABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB             ENABLED
#define VSF_LINUX_USE_SIMPLE_STRING             DISABLED
#define VSF_LINUX_USE_SIMPLE_TIME               ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR DISABLED
#define VSF_LINUX_LIBC_USE_ENVIRON              DISABLED
#define VSF_LINUX_CFG_SUPPORT_SIG               ENABLED
#define VSF_LINUX_CFG_HEAP_SIZE                 0
#define VSF_LINUX_USE_BUSYBOX                   DISABLED
#define VSF_LINUX_USE_DEVFS                     DISABLED
#define VSF_LINUX_USE_USB_HOST                  DISABLED
#define VSF_LINUX_USE_LIBUSB                    DISABLED
#define VSF_LINUX_USE_SOCKET                    ENABLED
#define VSF_LINUX_SOCKET_USE_UNIX               ENABLED
#define VSF_LINUX_SOCKET_USE_INET               ENABLED
#define VSF_LINUX_SOCKET_USE_NETLINK            DISABLED
#define VSF_LINUX_SOCKET_USE_ROUTE              DISABLED
#define VSF_LINUX_SOCKET_USE_BLUETOOTH          DISABLED
#define VSF_LINUX_USE_PROCFS                    DISABLED
#define VSF_LINUX_USE_APPLET                    DISABLED
#define VSF_LINUX_USE_TERMINFO                  DISABLED
#define VSF_LINUX_USE_EPOLL                     DISABLED

#define __OOC_DEBUG__                           1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef unsigned int vsf_gint_state_t;

#endif
