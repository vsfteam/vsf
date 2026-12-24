#ifndef VSF_CBMC_HEAP_BOUNDS_VSF_USR_CFG_H
#define VSF_CBMC_HEAP_BOUNDS_VSF_USR_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER          <stddef.h>
#define VSF_ARCH_HEADER            "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE VSF_SYSTIMER_IMPL_NONE
#define VSF_USE_KERNEL             DISABLED
#define VSF_USE_HAL                DISABLED
#define VSF_USE_TRACE              DISABLED
#define VSF_USE_SIMPLE_STREAM      DISABLED
#define VSF_USE_POOL               DISABLED
#define VSF_USE_DYNARR             DISABLED
#define VSF_USE_DYNSTACK           DISABLED
#define VSF_USE_HEAP               ENABLED
#define VSF_USE_ARCH_HEAP          ENABLED
#define VSF_ARCH_PROVIDE_HEAP      ENABLED
#define VSF_HEAP_SIZE              0
#define VSF_HEAP_CFG_PROTECT_LEVEL none
#define VSF_HEAP_CFG_STATISTICS    DISABLED
#define VSF_HEAP_CFG_MCB_MAGIC_EN  ENABLED
#define VSF_HEAP_CFG_MCB_ALIGN_BIT 4
#define VSF_HEAP_CFG_FREELIST_NUM  1
#define VSF_HEAP_CFG_TRACE_LEAKAGE ENABLED
#define vsf_arch_get_lr()          ((uintptr_t)0xCAFEBABEu)
#define VSF_ARCH_PRI_NUM           1
#define VSF_ARCH_SWI_NUM           0
#define __OOC_DEBUG__              1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(c) __CPROVER_assert((c), #c)

#endif
