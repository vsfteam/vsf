#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#define VSF_USE_LINUX                           ENABLED
#define VSF_LINUX_USE_SOCKET                    ENABLED
#define VSF_LINUX_SOCKET_USE_UNIX               ENABLED
#define VSF_LINUX_SOCKET_USE_INET               ENABLED
#define VSF_LINUX_SOCKET_USE_NETLINK            DISABLED
#define VSF_LINUX_SOCKET_USE_ROUTE              DISABLED
#define VSF_LINUX_SOCKET_USE_BLUETOOTH          DISABLED
#define VSF_USE_LWIP                            ENABLED
#define VSF_LINUX_CFG_RELATIVE_PATH             DISABLED
#define VSF_LINUX_USE_SIMPLE_STDIO              DISABLED
#define VSF_LINUX_USE_SIMPLE_LIBC               DISABLED
#define VSF_LINUX_USE_BUSYBOX                   DISABLED
#define VSF_LINUX_USE_PROCFS                    DISABLED
#define VSF_LINUX_APPLET_USE_IFADDRS            DISABLED
#define VSF_LINUX_APPLET_USE_NETDB              DISABLED
#define VSF_LINUX_APPLET_USE_ARPA_INET          DISABLED
#define VSF_LINUX_APPLET_USE_SYS_SOCKET         DISABLED

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_FIFO                            DISABLED

#include <stdbool.h>
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#define VSF_ASSERT(__expr)                      do { if (!(__expr)) { vsf_test_assert_fail(#__expr, __FILE__, __LINE__); } } while (0)
#define VSF_LINUX_ASSERT(__expr)                VSF_ASSERT(__expr)

#endif
