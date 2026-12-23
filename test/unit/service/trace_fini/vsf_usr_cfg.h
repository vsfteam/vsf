#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define VSF_DRIVER_HEADER               <stddef.h>
#define VSF_ARCH_HEADER                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE      VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_PRI_NUM                1
#define VSF_ARCH_SWI_NUM                0

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

extern bool vsf_test_on_assert_fail(const char *file, uint32_t line, const char *expr);
#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            if (!vsf_test_on_assert_fail(__FILE__, (uint32_t)__LINE__, #__EXPR)) { \
                assert(__EXPR);                                                 \
            }                                                                   \
        }                                                                       \
    } while (0)

#define VSF_USE_KERNEL                  DISABLED
#define VSF_USE_HAL                     DISABLED
#define VSF_USE_HEAP                    DISABLED
#define VSF_USE_POOL                    DISABLED
#define VSF_USE_SIMPLE_STREAM           ENABLED
#define VSF_USE_TRACE                   ENABLED
#define VSF_USE_SIMPLE_SPRINTF          DISABLED

#define VSF_TRACE_CFG_COLOR_EN          DISABLED
#define VSF_TRACE_CFG_PROTECT_LEVEL     test_custom

extern uint32_t vsf_protect_test_custom(void);
extern void vsf_unprotect_test_custom(uint32_t orig);

#define VSF_USE_TEST                    ENABLED
#define VSF_TEST_CFG_PORT_STDIO         ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS       DISABLED

#endif
