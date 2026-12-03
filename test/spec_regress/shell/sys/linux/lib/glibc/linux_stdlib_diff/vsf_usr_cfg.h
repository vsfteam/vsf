#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#define VSF_USE_LINUX                                   ENABLED
#define VSF_LINUX_USE_SIMPLE_LIBC                       ENABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB                     ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO                      ENABLED
#define VSF_LINUX_USE_SIMPLE_STRING                     DISABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR        ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR_TRACE_CALLER DISABLED
#define VSF_LINUX_SIMPLE_STDLIB_HEAP_MONITOR_MAX        ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_USE_STRTOXX             ENABLED
#define VSF_LINUX_SIMPLE_LIBC_CFG_NO_MM                 DISABLED
#define VSF_LINUX_LIBC_USE_ENVIRON                      DISABLED
#define VSF_LINUX_CFG_RELATIVE_PATH                     DISABLED
#define VSF_LINUX_APPLET_USE_LIBC_STDLIB                DISABLED
#define VSF_LINUX_APPLET_USE_LIBC_STDIO                 DISABLED

#define VSF_USE_KERNEL                                  DISABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_SIMPLE_STREAM                           DISABLED
#define VSF_USE_FIFO                                    DISABLED

#include <stdbool.h>
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#define VSF_ASSERT(__expr)                              do { if (!(__expr)) { vsf_test_assert_fail(#__expr, __FILE__, __LINE__); } } while (0)
#define VSF_LINUX_ASSERT(__expr)                        VSF_ASSERT(__expr)

#endif
