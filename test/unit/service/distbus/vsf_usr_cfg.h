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

#define VSF_ASSERT(__EXPR)              assert(__EXPR)

#define VSF_USE_KERNEL                  DISABLED
#define VSF_USE_HAL                     DISABLED
#define VSF_USE_TRACE                   DISABLED
#define VSF_USE_SIMPLE_STREAM           DISABLED
#define VSF_USE_HEAP                    DISABLED
#define VSF_USE_POOL                    DISABLED
#define VSF_USE_DISTBUS                 ENABLED
#define VSF_DISTBUS_CFG_DEBUG           DISABLED
#define VSF_DISTBUS_CFG_DEBUG_MSG       DISABLED

#define VSF_USE_TEST                    ENABLED
#define VSF_TEST_CFG_PORT_STDIO         ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS       DISABLED

#endif
