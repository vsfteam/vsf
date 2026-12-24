#ifndef VSF_CBMC_VSF_MAL_VSF_USR_CFG_H
#define VSF_CBMC_VSF_MAL_VSF_USR_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER                       <stddef.h>
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_TRACE_CFG_LINEEND                   "\n"

#define VSF_USE_FIFO                            DISABLED
#define VSF_USE_POOL                            DISABLED
#define VSF_USE_STREAM                          DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED

#define VSF_USE_MAL                             ENABLED
#define VSF_MAL_USE_CACHED_MAL                  ENABLED

#define VSF_OS_CFG_PRIORITY_NUM                 1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED

#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_SWI_NUM                        0
#define __OOC_DEBUG__                           1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(c)                           __CPROVER_assert((c), #c)
#define VSF_MAL_ASSERT(c)                       __CPROVER_assert((c), #c)
#define VSF_KERNEL_ASSERT(c)                    __CPROVER_assert((c), #c)
#define VSF_SERVICE_ASSERT(c)                   __CPROVER_assert((c), #c)

extern void *vsf_heap_malloc(uint_fast32_t size);
extern void vsf_heap_free(void *ptr);

#endif
