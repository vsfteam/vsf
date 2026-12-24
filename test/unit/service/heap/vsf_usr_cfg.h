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
#define VSF_USE_TRACE                   DISABLED
#define VSF_USE_SIMPLE_STREAM           DISABLED
#define VSF_USE_POOL                    DISABLED
#define VSF_USE_DYNARR                  DISABLED
#define VSF_USE_DYNSTACK                DISABLED

#define VSF_USE_HEAP                    ENABLED
#define VSF_USE_ARCH_HEAP               DISABLED
#define VSF_HEAP_SIZE                   (16u * 1024u)
#define VSF_HEAP_CFG_PROTECT_LEVEL      none
#define VSF_HEAP_CFG_STATISTICS         ENABLED
#define VSF_HEAP_CFG_MCB_MAGIC_EN       ENABLED
#define VSF_HEAP_CFG_MCB_ALIGN_BIT      3
#define VSF_HEAP_CFG_TRACE_LEAKAGE      ENABLED
#define vsf_arch_get_lr()               ((uintptr_t)0xCAFEBABEu)

#define VSF_USE_TEST                    ENABLED
#define VSF_TEST_CFG_PORT_STDIO         ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS       DISABLED

#endif
