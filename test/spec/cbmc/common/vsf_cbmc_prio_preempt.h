#ifndef VSF_CBMC_PRIO_PREEMPT_H
#define VSF_CBMC_PRIO_PREEMPT_H

/* Reusable CBMC monotonic priority-lattice preemption model for VSF.
 *
 * Models single-core VSF EDA / ISR preemption under a monotonic priority lattice:
 *   VSF_CBMC_PRIO_IDLE  = 0
 *   VSF_CBMC_PRIO_SCHED = 1
 *   VSF_CBMC_PRIO_INT   = 2
 * Arbitrary numeric priorities (vsf_cbmc_prio_t) are supported as long as
 * strictly higher numbers represent strictly higher execution/mask priorities.
 *
 * Multi-TU usage:
 *   Define VSF_CBMC_PRIO_PREEMPT_EXTERN before including in shared cfg headers,
 *   and define VSF_CBMC_PRIO_PREEMPT_IMPL in exactly one harness .c file.
 */

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t vsf_cbmc_prio_t;

#ifndef VSF_CBMC_PRIO_IDLE
#   define VSF_CBMC_PRIO_IDLE   ((vsf_cbmc_prio_t)0u)
#endif

#ifndef VSF_CBMC_PRIO_SCHED
#   define VSF_CBMC_PRIO_SCHED  ((vsf_cbmc_prio_t)1u)
#endif

#ifndef VSF_CBMC_PRIO_INT
#   define VSF_CBMC_PRIO_INT    ((vsf_cbmc_prio_t)2u)
#endif

typedef struct vsf_cbmc_prio_state_t {
    vsf_cbmc_prio_t cur_prio;
    uint32_t        protect_depth;
    uint32_t        preempt_count;
} vsf_cbmc_prio_state_t;

typedef struct vsf_cbmc_prio_snapshot_t {
    vsf_cbmc_prio_t prio;
    uint32_t        depth;
} vsf_cbmc_prio_snapshot_t;

extern vsf_cbmc_prio_state_t __vsf_cbmc_prio_state;

#if defined(VSF_CBMC_PRIO_PREEMPT_IMPL) || !defined(VSF_CBMC_PRIO_PREEMPT_EXTERN)
vsf_cbmc_prio_state_t __vsf_cbmc_prio_state = { 0 };
#endif

static inline bool __vsf_cbmc_prio_nondet_bool(void)
{
    uint8_t raw = 0u;
    __CPROVER_havoc_object(&raw);
    return (raw & 1u) != 0u;
}

static inline void vsf_cbmc_prio_init(vsf_cbmc_prio_t initial_prio)
{
    __vsf_cbmc_prio_state.cur_prio      = initial_prio;
    __vsf_cbmc_prio_state.protect_depth = 0u;
    __vsf_cbmc_prio_state.preempt_count = 0u;
}

static inline vsf_cbmc_prio_t vsf_cbmc_prio_cur(void)
{
    return __vsf_cbmc_prio_state.cur_prio;
}

static inline uint32_t vsf_cbmc_prio_depth(void)
{
    return __vsf_cbmc_prio_state.protect_depth;
}

static inline uint32_t vsf_cbmc_preempt_count(void)
{
    return __vsf_cbmc_prio_state.preempt_count;
}

static inline vsf_cbmc_prio_snapshot_t vsf_cbmc_prio_snapshot(void)
{
    vsf_cbmc_prio_snapshot_t snap = {
        .prio  = __vsf_cbmc_prio_state.cur_prio,
        .depth = __vsf_cbmc_prio_state.protect_depth,
    };
    return snap;
}

/* Monotonically raise priority on critical-section entry; returns previous level. */
static inline vsf_cbmc_prio_t vsf_cbmc_protect_raise(vsf_cbmc_prio_t level)
{
    vsf_cbmc_prio_t orig = __vsf_cbmc_prio_state.cur_prio;
    if (level > __vsf_cbmc_prio_state.cur_prio) {
        __vsf_cbmc_prio_state.cur_prio = level;
    }
    __vsf_cbmc_prio_state.protect_depth++;
    return orig;
}

/* Restore priority on critical-section exit; asserts balanced LIFO discipline. */
static inline void vsf_cbmc_protect_restore(vsf_cbmc_prio_t orig)
{
    __CPROVER_assert(__vsf_cbmc_prio_state.protect_depth > 0u,
                     "vsf_cbmc_protect_restore without matching protect_raise");
    __CPROVER_assert(orig <= __vsf_cbmc_prio_state.cur_prio,
                     "vsf_cbmc_protect_restore must restore non-increasing priority");
    __vsf_cbmc_prio_state.protect_depth--;
    __vsf_cbmc_prio_state.cur_prio = orig;
}

/* Enter/leave an EDA execution priority without changing lock protect_depth. */
static inline vsf_cbmc_prio_t vsf_cbmc_eda_enter(vsf_cbmc_prio_t eda_prio)
{
    vsf_cbmc_prio_t orig = __vsf_cbmc_prio_state.cur_prio;
    if (eda_prio > __vsf_cbmc_prio_state.cur_prio) {
        __vsf_cbmc_prio_state.cur_prio = eda_prio;
    }
    return orig;
}

static inline void vsf_cbmc_eda_leave(vsf_cbmc_prio_t orig)
{
    __CPROVER_assert(orig <= __vsf_cbmc_prio_state.cur_prio,
                     "vsf_cbmc_eda_leave must restore non-increasing priority");
    __vsf_cbmc_prio_state.cur_prio = orig;
}

/* Lock-leak assertions: cur_prio (and protect_depth) must return to entry level. */
static inline void vsf_cbmc_prio_assert_restored(vsf_cbmc_prio_t entry_prio)
{
    __CPROVER_assert(__vsf_cbmc_prio_state.cur_prio == entry_prio,
                     "lock leak: cur_prio did not return to entry level");
}

static inline void vsf_cbmc_prio_assert_balanced(vsf_cbmc_prio_snapshot_t entry)
{
    __CPROVER_assert(__vsf_cbmc_prio_state.cur_prio == entry.prio,
                     "lock leak: cur_prio did not return to entry level");
    __CPROVER_assert(__vsf_cbmc_prio_state.protect_depth == entry.depth,
                     "lock leak: unbalanced protect/unprotect depth");
}

static inline void vsf_cbmc_prio_assert_idle(void)
{
    __CPROVER_assert(__vsf_cbmc_prio_state.cur_prio == VSF_CBMC_PRIO_IDLE,
                     "lock leak: cur_prio did not return to VSF_CBMC_PRIO_IDLE");
    __CPROVER_assert(__vsf_cbmc_prio_state.protect_depth == 0u,
                     "lock leak: protect_depth non-zero at end of operation");
}

/* Non-deterministically preempt with fn(arg) ONLY when cur_prio < irq_prio.
 * While inside fn, cur_prio is raised to irq_prio, preventing same/lower
 * priority re-entry; on return, lock balance and priority restoration are asserted. */
#define VSF_CBMC_MAYBE_PREEMPT(__irq_prio, __fn, __arg)                          \
    do {                                                                         \
        vsf_cbmc_prio_t __vsf_irq_p = (vsf_cbmc_prio_t)(__irq_prio);             \
        if (__vsf_cbmc_prio_state.cur_prio < __vsf_irq_p) {                     \
            if (__vsf_cbmc_prio_nondet_bool()) {                                 \
                vsf_cbmc_prio_t __vsf_saved_p = __vsf_cbmc_prio_state.cur_prio;  \
                uint32_t __vsf_saved_d = __vsf_cbmc_prio_state.protect_depth;    \
                __vsf_cbmc_prio_state.cur_prio = __vsf_irq_p;                    \
                __vsf_cbmc_prio_state.preempt_count++;                           \
                (__fn)(__arg);                                                   \
                __CPROVER_assert(                                                \
                    __vsf_cbmc_prio_state.cur_prio == __vsf_irq_p,               \
                    "lock leak: preempt handler failed to restore priority");    \
                __CPROVER_assert(                                                \
                    __vsf_cbmc_prio_state.protect_depth == __vsf_saved_d,        \
                    "lock leak: unbalanced protect/unprotect in preempt");       \
                __vsf_cbmc_prio_state.cur_prio = __vsf_saved_p;                  \
            }                                                                    \
        }                                                                        \
    } while (0)

#endif /* VSF_CBMC_PRIO_PREEMPT_H */
