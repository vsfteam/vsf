#ifndef VSF_CBMC_VSF_CORE_EXT_VSF_USR_CFG_H
#define VSF_CBMC_VSF_CORE_EXT_VSF_USR_CFG_H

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

#define VSF_USE_TRACE                      DISABLED
#define VSF_USE_FIFO                       ENABLED
#define VSF_USE_POOL                       ENABLED
#define VSF_USE_SIMPLE_STREAM              ENABLED
#define VSF_STREAM_CFG_THRESHOLD           ENABLED
#define VSF_STREAM_CFG_TICKTOCK            DISABLED

#define VSF_FIFO_CFG_PROTECT_LEVEL         none
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL   none
#define VSF_BLOCK_STREAM_CFG_PROTECT_LEVEL none

#if defined(VSF_CBMC_USE_QUEUE_STREAM)
#define VSF_USE_HEAP                     ENABLED
#define VSF_HEAP_SIZE                    0
#define vsf_protect_scheduler()          0u
#define vsf_unprotect_scheduler(__state) ((void)(__state))
#else
#define VSF_USE_HEAP DISABLED
#endif

#if defined(VSF_CBMC_USE_PBUF)
#define VSF_USE_PBUF                      ENABLED
#define VSF_PBUF_CFG_INDIRECT_RW_SUPPORT  ENABLED
#define VSF_PBUF_CFG_SUPPORT_REF_COUNTING DISABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT  ENABLED
#else
#define VSF_USE_PBUF                     DISABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT DISABLED
#endif

#define VSF_POOL_CFG_FEED_ON_HEAP           DISABLED
#define VSF_POOL_CFG_STATISTIC_MODE         ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT ENABLED
#define VSF_POOL_LOCK()                     0u
#define VSF_POOL_UNLOCK()                   ((void)orig)

#define VSF_ARCH_PRI_NUM                    1
#define VSF_ARCH_SWI_NUM                    0
#define __OOC_DEBUG__                       1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#if defined(VSF_CBMC_USE_OS_EVTQ_LIST)
#undef VSF_USE_KERNEL
#define VSF_USE_KERNEL                              ENABLED
#define VSF_OS_CFG_PRIORITY_NUM                     1
#define VSF_OS_CFG_TIMER_ARCH_PRIORITY              vsf_arch_prio_0
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                    DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE            ENABLED
#define VSF_EDA_QUEUE_CFG_SUPPORT_ISR               DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE          ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_TIMER_MODE                   VSF_KERNEL_CFG_TIMER_MODE_TICK
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER       DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD               DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_TRACE                        DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                DISABLED
#define VSF_KERNEL_CFG_CPU_USAGE                    DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT  DISABLED
#elif defined(VSF_CBMC_USE_THREAD_SIGNAL)
#include <setjmp.h>
#undef VSF_USE_KERNEL
#define VSF_USE_KERNEL                              ENABLED
#define VSF_OS_CFG_PRIORITY_NUM                     1
#define VSF_OS_CFG_TIMER_ARCH_PRIORITY              vsf_arch_prio_0
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                    DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE            DISABLED
#define VSF_EDA_QUEUE_CFG_SUPPORT_ISR               DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE          DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_TIMER_MODE                   VSF_KERNEL_CFG_TIMER_MODE_TICK
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER       DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         ENABLED
#define VSF_KERNEL_CFG_EDA_FAST_SUB_CALL            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK             DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT               DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SIMPLE_FSM       DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD               ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL                ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T         uint8_t
#define VSF_KERNEL_CFG_THREAD_STACK_PAGE_SIZE       8
#define VSF_KERNEL_CFG_THREAD_STACK_GUARDIAN_SIZE  0
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_TRACE                        DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                DISABLED
#define VSF_KERNEL_CFG_CPU_USAGE                    DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT  DISABLED
extern int __vsf_cbmc_setjmp(void *env);
extern void __vsf_cbmc_longjmp(void *env, int val);
#define VSF_ARCH_SETJMP(__env)                      __vsf_cbmc_setjmp(&(__env))
#define VSF_ARCH_LONGJMP(__env, __val)              __vsf_cbmc_longjmp(&(__env), (__val))
#endif

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#if defined(VSF_CBMC_USE_OS_EVTQ_LIST) || defined(VSF_CBMC_USE_THREAD_SIGNAL)
extern bool vsf_systimer_is_due(vsf_systimer_tick_t due);
extern vsf_systimer_tick_t vsf_systimer_get(void);
extern void vsf_arch_wakeup(void);
#endif

#define VSF_ASSERT(c) __CPROVER_assert((c), #c)

#endif
