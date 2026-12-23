#ifndef VSF_CBMC_JSON_VSF_USR_CFG_H
#define VSF_CBMC_JSON_VSF_USR_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER          <stddef.h>
#define VSF_ARCH_HEADER            "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE VSF_SYSTIMER_IMPL_NONE
#define VSF_USE_KERNEL             DISABLED
#define VSF_USE_HEAP               DISABLED
#define VSF_USE_POOL               DISABLED
#define VSF_USE_DYNARR             DISABLED
#define VSF_USE_DYNSTACK           DISABLED
#define VSF_USE_TRACE              DISABLED
#define VSF_USE_SIMPLE_STREAM      DISABLED
#define VSF_USE_SIMPLE_SPRINTF     DISABLED
#define VSF_USE_JSON               ENABLED
#define VSF_ARCH_PRI_NUM           1
#define VSF_ARCH_SWI_NUM           0
#define __OOC_DEBUG__              1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(c) __CPROVER_assert((c), #c)

#endif
