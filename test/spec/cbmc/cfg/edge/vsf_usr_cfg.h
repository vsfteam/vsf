#ifndef VSF_CBMC_VSF_EDGE_VSF_USR_CFG_H
#define VSF_CBMC_VSF_EDGE_VSF_USR_CFG_H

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

#define VSF_USE_HEAP DISABLED

#if defined(VSF_CBMC_USE_DISTBUS)
#define VSF_USE_DISTBUS           ENABLED
#define VSF_DISTBUS_CFG_DEBUG     DISABLED
#define VSF_DISTBUS_CFG_DEBUG_MSG DISABLED
#endif

#if defined(VSF_CBMC_USE_TRACE)
#define VSF_USE_TRACE                    ENABLED
#define VSF_USE_SIMPLE_STREAM            ENABLED
#define VSF_TRACE_CFG_BUFSIZE            64
#define VSF_TRACE_CFG_COLOR_EN           DISABLED
#define VSF_TRACE_CFG_PROTECT_LEVEL      none
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL none
#define VSF_USE_FIFO                     DISABLED
#define VSF_USE_POOL                     DISABLED
#else
#define VSF_USE_TRACE DISABLED
#define VSF_USE_FIFO  DISABLED
#ifndef VSF_USE_POOL
#define VSF_USE_POOL DISABLED
#endif
#define VSF_USE_SIMPLE_STREAM DISABLED
#endif

#define VSF_ARCH_PRI_NUM 1
#define VSF_ARCH_SWI_NUM 0
#define __OOC_DEBUG__    1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#ifdef VSF_CBMC_USE_PREEMPT
#define VSF_CBMC_PRIO_PREEMPT_EXTERN
#include "vsf_cbmc_prio_preempt.h"
#endif

#if defined(VSF_CBMC_USE_BMPEVT) || defined(VSF_CBMC_USE_EDA_QUEUE) || defined(VSF_CBMC_USE_SIMPLE_SHELL)
#undef VSF_USE_KERNEL
#define VSF_USE_KERNEL              ENABLED
#define VSF_OS_CFG_PRIORITY_NUM     1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC ENABLED
#if defined(VSF_CBMC_USE_BMPEVT)
#define VSF_SYNC_CFG_SUPPORT_ISR            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE    DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER    DISABLED
#elif defined(VSF_CBMC_USE_SIMPLE_SHELL)
#define VSF_KERNEL_USE_SIMPLE_SHELL           ENABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT   ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER      ENABLED
#define VSF_KERNEL_CFG_TIMER_MODE             VSF_KERNEL_CFG_TIMER_MODE_TICK
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK       DISABLED
#else
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT  DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE     ENABLED
#ifdef VSF_CBMC_USE_PREEMPT
#define VSF_SYNC_CFG_SUPPORT_ISR             ENABLED
#define VSF_EDA_QUEUE_CFG_SUPPORT_ISR        ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY  vsf_prio_0
#else
#define VSF_SYNC_CFG_SUPPORT_ISR             DISABLED
#define VSF_EDA_QUEUE_CFG_SUPPORT_ISR        DISABLED
#endif
#define VSF_EDA_QUEUE_CFG_REGION             DISABLED
#define VSF_KERNEL_CFG_QUEUE_MULTI_TX_EN     DISABLED
#define VSF_KERNEL_CFG_QUEUE_HAS_RX_NOTIFIED ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER     DISABLED
#endif
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE          DISABLED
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

#if defined(VSF_CBMC_USE_SIMPLE_SHELL)
extern bool vsf_systimer_is_due(vsf_systimer_tick_t due);
extern vsf_systimer_tick_t vsf_systimer_get(void);
#endif

#define VSF_ASSERT(c)       __CPROVER_assert((c), #c)
#define VSF_LINUX_ASSERT(c) __CPROVER_assert((c), #c)

#endif
