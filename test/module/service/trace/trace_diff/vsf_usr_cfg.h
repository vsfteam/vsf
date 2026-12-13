#ifndef VSF_TRACE_DIFF_CFG_H
#define VSF_TRACE_DIFF_CFG_H

#include <stdint.h>

extern void trace_diff_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            trace_diff_assert_fail(#expr, __FILE__, __LINE__);                  \
        }                                                                       \
    } while (0)

#define VSF_SERVICE_ASSERT(expr)                VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM                        0

#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_STREAM                          DISABLED
#define VSF_USE_TRACE                           ENABLED
#define VSF_TRACE_CFG_BUFSIZE                   16
#define VSF_TRACE_CFG_COLOR_EN                  DISABLED
#define VSF_TRACE_CFG_PROTECT_LEVEL             none

#endif
