#ifndef VSF_CBMC_TRACE_FINI_VSF_USR_CFG_H
#define VSF_CBMC_TRACE_FINI_VSF_USR_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_DRIVER_HEADER               <stddef.h>
#define VSF_ARCH_HEADER                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE      VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_PRI_NUM                1
#define VSF_ARCH_SWI_NUM                0

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(__EXPR)              __CPROVER_assert((__EXPR), #__EXPR)

#define VSF_USE_KERNEL                  DISABLED
#define VSF_USE_HAL                     DISABLED
#define VSF_USE_HEAP                    DISABLED
#define VSF_USE_POOL                    DISABLED
#define VSF_USE_SIMPLE_STREAM           ENABLED
#define VSF_USE_TRACE                   ENABLED
#define VSF_USE_SIMPLE_SPRINTF          DISABLED

#define VSF_TRACE_CFG_BUFSIZE           64
#define VSF_TRACE_CFG_COLOR_EN          DISABLED
#define VSF_TRACE_CFG_PROTECT_LEVEL     test_custom

extern uint32_t vsf_protect_test_custom(void);
extern void vsf_unprotect_test_custom(uint32_t orig);

#define __OOC_DEBUG__                   1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#endif
