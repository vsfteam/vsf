#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdint.h>

extern void input_ts_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            input_ts_assert_fail(#expr, __FILE__, __LINE__);                    \
        }                                                                       \
    } while (0)

#define VSF_INPUT_ASSERT(expr)                  VSF_ASSERT(expr)

#ifndef VSF_DRIVER_HEADER
#   define VSF_DRIVER_HEADER                    <stddef.h>
#endif
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define VSF_ARCH_PRI_NUM                        2
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED
typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_INPUT                           ENABLED
#define VSF_INPUT_CFG_REGISTRATION_MECHANISM    ENABLED
#define VSF_INPUT_CFG_PROTECT_LEVEL             none
#define VSF_INPUT_CFG_TIMESTAMP                 DISABLED

#ifndef VSF_USE_TEST
#   define VSF_USE_TEST                         ENABLED
#endif
#define VSF_TEST_CFG_PORT_STDIO                 ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

#endif
