#ifndef __VSF_ACSL_KERNEL_WP_COMMON_H__
#define __VSF_ACSL_KERNEL_WP_COMMON_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_DRIVER_HEADER                           <stddef.h>
#define VSF_ARCH_HEADER                             "./template/template_generic.h"
#define VSF_ARCH_PRI_NUM                            4
#define VSF_USR_SWI_NUM                             4

#ifndef VSF_SYSTIMER_CFG_IMPL_MODE
#   define VSF_SYSTIMER_CFG_IMPL_MODE               VSF_SYSTIMER_IMPL_NONE
#endif

#define VSF_USE_KERNEL                              ENABLED
#define VSF_OS_CFG_PRIORITY_NUM                     4
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 DISABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE          ENABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT         ENABLED
#ifndef VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL
#   define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         DISABLED
#endif
#ifndef VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE
#   define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     ENABLED
#endif
#define VSF_KERNEL_CFG_SUPPORT_THREAD               DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                DISABLED
#define VSF_KERNEL_CFG_TRACE                        DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT  DISABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL                 ENABLED

#ifndef VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY
#   define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY  DISABLED
#endif
#ifndef VSF_KERNEL_CFG_EDA_SUPPORT_TIMER
#   define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER         DISABLED
#endif
#ifndef VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER
#   define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER    DISABLED
#endif
#ifndef VSF_SYNC_CFG_SUPPORT_ISR
#   define VSF_SYNC_CFG_SUPPORT_ISR                 DISABLED
#endif
#ifndef VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR
#   define VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR       DISABLED
#endif
#ifndef VSF_EDA_QUEUE_CFG_SUPPORT_ISR
#   define VSF_EDA_QUEUE_CFG_SUPPORT_ISR            DISABLED
#endif
#ifndef VSF_KERNEL_CFG_QUEUE_MULTI_TX_EN
#   define VSF_KERNEL_CFG_QUEUE_MULTI_TX_EN         DISABLED
#endif
#ifndef VSF_EDA_QUEUE_CFG_REGION
#   define VSF_EDA_QUEUE_CFG_REGION                 DISABLED
#endif

typedef uint32_t vsf_gint_state_t;
#if VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_NONE
typedef uint64_t vsf_systimer_tick_t;
#endif

#define __VSF_EDA_CLASS_IMPLEMENT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel_common.h"
#include "kernel/vsf_eda.h"
#include "kernel/vsf_evtq.h"
#include "kernel/vsf_os.h"

/* Unified monotonic priority-lattice model (shared with source/hal/arch/vsf_arch_abstraction.h):
   - VSF_ACSL_PRIO_IDLE = 0, VSF_ACSL_PRIO_SCHED_MAX = 1, VSF_ACSL_PRIO_INT_MASK = 2
   - vsf_acsl_cur_prio: current execution priority level
   - vsf_acsl_mask_prio: interrupt mask level (PRIMASK, owned by vsf_disable_interrupt/vsf_set_interrupt)
   - vsf_acsl_sched_prio: scheduler lock level (BASEPRI/SWI mask, owned by vsf_forced_sched_lock/unlock)
*/
/*@ ghost extern unsigned int vsf_acsl_sched_prio; */

/*@ axiomatic VsfKernelModel {
      logic vsf_evtq_t *vsf_os_evtq_lookup(integer prio);
      logic vsf_eda_t *vsf_cur_eda_ref{L};
      logic vsf_evt_node_t *vsf_evt_node_alloc_ref{L};
      logic integer vsf_acsl_kernel_eff_prio(integer cur, integer sched, integer mask) =
          cur >= (sched >= mask ? sched : mask) ? cur : (sched >= mask ? sched : mask);
    }
*/

/*@ requires vsf_acsl_sched_prio <= VSF_ACSL_PRIO_INT_MASK;
    assigns vsf_acsl_sched_prio;
    ensures \result == (vsf_sched_lock_status_t)\old(vsf_acsl_sched_prio);
    ensures vsf_acsl_sched_prio ==
        (\old(vsf_acsl_sched_prio) >= VSF_ACSL_PRIO_SCHED_MAX ? \old(vsf_acsl_sched_prio) : VSF_ACSL_PRIO_SCHED_MAX);
    ensures vsf_acsl_sched_prio >= \old(vsf_acsl_sched_prio);
    ensures vsf_acsl_sched_prio >= VSF_ACSL_PRIO_SCHED_MAX;
*/
extern vsf_sched_lock_status_t vsf_forced_sched_lock(void);

/*@ requires 0 <= (integer)origlevel <= VSF_ACSL_PRIO_INT_MASK;
    assigns vsf_acsl_sched_prio;
    ensures vsf_acsl_sched_prio == (unsigned int)origlevel;
*/
extern void vsf_forced_sched_unlock(vsf_sched_lock_status_t origlevel);

#endif
