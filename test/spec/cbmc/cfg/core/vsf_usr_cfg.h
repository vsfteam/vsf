#ifndef VSF_CBMC_VSF_CORE_VSF_USR_CFG_H
#define VSF_CBMC_VSF_CORE_VSF_USR_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER          <stddef.h>
#define VSF_ARCH_HEADER            "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE VSF_SYSTIMER_IMPL_NONE

#ifndef VSF_USE_KERNEL
#define VSF_USE_KERNEL DISABLED
#endif

#if defined(VSF_CBMC_USE_HEAP)
#define VSF_USE_HEAP               ENABLED
#define VSF_ARCH_PROVIDE_HEAP      ENABLED
#define VSF_USE_ARCH_HEAP          ENABLED
#define VSF_HEAP_CFG_PROTECT_LEVEL none
#define VSF_HEAP_CFG_MCB_ALIGN_BIT 4
#define VSF_HEAP_CFG_MCB_MAGIC_EN  ENABLED
#define VSF_HEAP_CFG_STATISTICS    ENABLED
#define VSF_HEAP_CFG_FREELIST_NUM  1
#define VSF_HEAP_SIZE              0
#else
#define VSF_USE_HEAP DISABLED
#endif

#if defined(VSF_CBMC_USE_SPRINTF)
#define VSF_USE_SIMPLE_SPRINTF           ENABLED
#define VSF_SIMPLE_SPRINTF_SUPPORT_FLOAT DISABLED
#define VSF_SIMPLE_SPRINTF_SUPPORT_IPMAC DISABLED
#define VSF_SIMPLE_SPRINTF_SUPPORT_HEX   DISABLED
#define VSF_SIMPLE_SPRINTF_SUPPORT_UUID  DISABLED
#endif

#define VSF_USE_TRACE                       DISABLED
#define VSF_USE_FIFO                        ENABLED
#define VSF_USE_POOL                        ENABLED
#define VSF_USE_SIMPLE_STREAM               ENABLED

#if defined(VSF_CBMC_USE_JSON)
#include <ctype.h>
#undef isalnum
#undef isspace
#define isalnum(c)                                                             \
    ((((c) >= '0') && ((c) <= '9')) || (((c) >= 'a') && ((c) <= 'z')) ||       \
     (((c) >= 'A') && ((c) <= 'Z')))
#define isspace(c)                                                             \
    (((c) == ' ') || ((c) == '\t') || ((c) == '\n') || ((c) == '\r') ||        \
     ((c) == '\v') || ((c) == '\f'))
#define VSF_USE_JSON ENABLED
extern void __vsf_cbmc_json_assert_fail(void);
#define VSF_SERVICE_ASSERT(c)                   \
    do {                                        \
        if (!(c)) {                             \
            __vsf_cbmc_json_assert_fail();      \
        }                                       \
    } while (0)
#endif

#ifndef VSF_CBMC_USE_PREEMPT
#define VSF_FIFO_CFG_PROTECT_LEVEL          none
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL    none
#define VSF_BLOCK_STREAM_CFG_PROTECT_LEVEL  none
#endif

#define VSF_POOL_CFG_FEED_ON_HEAP           DISABLED
#define VSF_POOL_CFG_STATISTIC_MODE         ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT    DISABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT ENABLED
#define VSF_POOL_LOCK()                     0u
#define VSF_POOL_UNLOCK()                   ((void)orig)

#define VSF_ARCH_PRI_NUM                    1
#define VSF_ARCH_SWI_NUM                    0
#define __OOC_DEBUG__                       1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#if defined(VSF_CBMC_USE_KERNEL)
#undef VSF_USE_KERNEL
#define VSF_USE_KERNEL                      ENABLED
#define VSF_OS_CFG_PRIORITY_NUM             1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE         ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC         ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE    DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE  DISABLED
#if defined(VSF_CBMC_USE_TIMER)
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER      ENABLED
#define VSF_KERNEL_CFG_TIMER_MODE             VSF_KERNEL_CFG_TIMER_MODE_TICK
#if defined(VSF_CBMC_USE_CALLBACK_TIMER)
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER ENABLED
#define VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR    ENABLED
#else
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER DISABLED
#endif
#else
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER DISABLED
#endif
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD               DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_TRACE                        DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT  DISABLED
#define VSF_OS_CFG_EVTQ_BITSIZE                     3
#endif

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#if defined(VSF_CBMC_USE_TIMER)
extern bool vsf_systimer_is_due(vsf_systimer_tick_t due);
extern vsf_systimer_tick_t vsf_systimer_get(void);
#endif

#define VSF_ASSERT(c) __CPROVER_assert((c), #c)

#endif
