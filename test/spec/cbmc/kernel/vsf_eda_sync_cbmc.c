/* @cbmc cfg=core unwind=6 extra_args=-DVSF_CBMC_USE_KERNEL=1 sources=source/kernel/vsf_eda.c,source/kernel/vsf_evtq_array.c,source/utilities/template/vsf_list.c */
/* Direct-link CBMC proof for real VSF kernel/__eda/vsf_eda_sync.c (via kernel/vsf_eda.c),
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c:
 * verifies semaphore, mutex, critical section, trigger, and sync_cancel invariants
 * (FIFO wakeup order, mutual exclusion, manual vs auto-reset trigger broadcast,
 * cancel delivery, non-blocking poll, and overrun guard). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

enum {
    VSF_CBMC_EVTQ_BITS = 3,
    VSF_CBMC_EVTQ_SIZE = 1u << VSF_CBMC_EVTQ_BITS,
};

static vsf_evt_node_t __evtq_nodes[VSF_CBMC_EVTQ_SIZE];
static vsf_evtq_t __evtq;
static vsf_mutex_t __mutex;
static vsf_crit_t __crit;
static vsf_sem_t __sem;
static vsf_trig_t __trig;

static uint8_t __wake_order[4];
static uint8_t __wake_idx = 0u;
static uint8_t __cancel_cnt = 0u;
static uint8_t __mutex_got_cnt = 0u;
static uint8_t __crit_got_cnt = 0u;
static uint8_t __trig_got_cnt = 0u;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    (void)priority;
    return &__evtq;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis)
{
    (void)pthis;
    return vsf_prio_0;
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority)
{
    (void)pthis;
    (void)priority;
    return VSF_ERR_NONE;
}

void vsf_kernel_err_report(enum vsf_kernel_error_t err)
{
    (void)err;
    __CPROVER_assert(false, "unexpected vsf_kernel_err_report");
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_set_cur_evtq")
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *evtq);

static vsf_err_t __vsf_cbmc_poll_evtq(void)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    vsf_err_t err = vsf_evtq_poll(&__evtq);
    __vsf_set_cur_evtq(old);
    return err;
}

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __vsf_cbmc_mutex_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_mutex_enter(&__mutex, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "contended mutex_enter returns VSF_ERR_NOT_READY");
    } else if (evt == VSF_EVT_SYNC) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__mutex.use_as__vsf_sync_t, evt);
        __CPROVER_assert(r == VSF_SYNC_GET, "mutex waiter wakes with VSF_SYNC_GET");
        __CPROVER_assert(!eda->flag.state.is_sync_got, "is_sync_got cleared after get_reason");
        __mutex_got_cnt++;
    }
}

static void __vsf_cbmc_crit_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_crit_enter(&__crit, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "contended crit_enter returns VSF_ERR_NOT_READY");
    } else if (evt == VSF_EVT_SYNC) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__crit.use_as__vsf_sync_t, evt);
        __CPROVER_assert(r == VSF_SYNC_GET, "crit waiter wakes with VSF_SYNC_GET");
        __crit_got_cnt++;
    }
}

static void __vsf_cbmc_sem_waiter1_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_sem_pend(&__sem, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "sem waiter 1 pends");
    } else if (evt == VSF_EVT_SYNC) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__sem, evt);
        __CPROVER_assert(r == VSF_SYNC_GET, "sem waiter 1 gets VSF_SYNC_GET");
        __wake_order[__wake_idx++] = 1u;
    } else if (evt == VSF_EVT_SYNC_CANCEL) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__sem, evt);
        __CPROVER_assert(r == VSF_SYNC_CANCEL, "sem waiter 1 gets VSF_SYNC_CANCEL");
        __cancel_cnt++;
    }
}

static void __vsf_cbmc_sem_waiter2_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_sem_pend(&__sem, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "sem waiter 2 pends");
    } else if (evt == VSF_EVT_SYNC) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__sem, evt);
        __CPROVER_assert(r == VSF_SYNC_GET, "sem waiter 2 gets VSF_SYNC_GET");
        __wake_order[__wake_idx++] = 2u;
    } else if (evt == VSF_EVT_SYNC_CANCEL) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__sem, evt);
        __CPROVER_assert(r == VSF_SYNC_CANCEL, "sem waiter 2 gets VSF_SYNC_CANCEL");
        __cancel_cnt++;
    }
}

static void __vsf_cbmc_trig_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_sync_decrease(&__trig, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "trig waiter pends");
    } else if (evt == VSF_EVT_SYNC) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__trig, evt);
        __CPROVER_assert(r == VSF_SYNC_GET, "trig waiter wakes with VSF_SYNC_GET");
        __trig_got_cnt++;
    }
}

int main(void)
{
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);

    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __evtq.node = __evtq_nodes;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");

    uint8_t scenario = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(scenario < 3u);

    bool hit_mutex_crit = false;
    bool hit_sem_fifo = false;
    bool hit_sem_cancel = false;
    bool hit_trig_manual = false;
    bool hit_trig_auto = false;
    bool hit_overrun = false;

    if (scenario == 0u) {
        /* 1. Mutex & critical section mutual exclusion, handoff, and double-leave overrun. */
        __CPROVER_assert(vsf_eda_mutex_init(&__mutex) == VSF_ERR_NONE, "mutex_init succeeds");
        __CPROVER_assert(__mutex.use_as__vsf_sync_t.cur_union.bits.cur == 1u, "mutex starts unlocked (cur=1)");
        __CPROVER_assert(vsf_eda_mutex_leave(&__mutex) == VSF_ERR_OVERRUN,
                         "leave unlocked mutex returns VSF_ERR_OVERRUN");
        hit_overrun = true;

        vsf_eda_t holder = { 0 };
        __CPROVER_assert(vsf_eda_sync_decrease_ex(&__mutex.use_as__vsf_sync_t, 0, &holder) == VSF_ERR_NONE,
                         "first mutex enter succeeds immediately");
        __CPROVER_assert(__mutex.use_as__vsf_sync_t.cur_union.bits.cur == 0u, "mutex cur is 0 while held");
        __CPROVER_assert(vsf_eda_sync_decrease_ex(&__mutex.use_as__vsf_sync_t, 0, &holder) == VSF_ERR_NOT_READY,
                         "non-blocking try-enter on held mutex returns VSF_ERR_NOT_READY");

        vsf_eda_t mtx_waiter = { 0 };
        mtx_waiter.fn.evthandler = __vsf_cbmc_mutex_waiter_handler;
        __CPROVER_assert(vsf_eda_init(&mtx_waiter, vsf_prio_0) == VSF_ERR_NONE, "mtx_waiter init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll mtx_waiter INIT");
        __CPROVER_assert(__mutex_got_cnt == 0u, "mtx_waiter blocked until leave");

        __CPROVER_assert(vsf_eda_mutex_leave(&__mutex) == VSF_ERR_NONE, "mutex_leave wakes waiter");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll delivers mutex VSF_EVT_SYNC");
        __CPROVER_assert(__mutex_got_cnt == 1u, "mtx_waiter acquired mutex");
        __CPROVER_assert(__mutex.use_as__vsf_sync_t.cur_union.bits.cur == 0u, "mutex remains locked by handoff");

        __CPROVER_assert(vsf_eda_crit_init(&__crit) == VSF_ERR_NONE, "crit_init succeeds");
        __CPROVER_assert(vsf_eda_sync_decrease_ex(&__crit.use_as__vsf_sync_t, 0, &holder) == VSF_ERR_NONE,
                         "crit immediate enter succeeds");
        vsf_eda_t crit_waiter = { 0 };
        crit_waiter.fn.evthandler = __vsf_cbmc_crit_waiter_handler;
        __CPROVER_assert(vsf_eda_init(&crit_waiter, vsf_prio_0) == VSF_ERR_NONE, "crit_waiter init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll crit_waiter INIT");
        __CPROVER_assert(vsf_eda_crit_leave(&__crit) == VSF_ERR_NONE, "crit_leave wakes waiter");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll delivers crit VSF_EVT_SYNC");
        __CPROVER_assert(__crit_got_cnt == 1u, "crit_waiter acquired crit");
        hit_mutex_crit = true;
    } else if (scenario == 1u) {
        /* 2. Semaphore FIFO wakeup vs sync_cancel on 2 pending waiters. */
        __CPROVER_assert(vsf_eda_sem_init(&__sem, 0u, 2u) == VSF_ERR_NONE, "sem_init(0, 2) succeeds");
        vsf_eda_t sem_w1 = { 0 };
        vsf_eda_t sem_w2 = { 0 };
        sem_w1.fn.evthandler = __vsf_cbmc_sem_waiter1_handler;
        sem_w2.fn.evthandler = __vsf_cbmc_sem_waiter2_handler;
        __CPROVER_assert(vsf_eda_init(&sem_w1, vsf_prio_0) == VSF_ERR_NONE, "sem_w1 init");
        __CPROVER_assert(vsf_eda_init(&sem_w2, vsf_prio_0) == VSF_ERR_NONE, "sem_w2 init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll sem waiters INIT");

        bool do_cancel = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
        if (do_cancel) {
            vsf_eda_sync_cancel(&__sem);
            __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll delivers VSF_EVT_SYNC_CANCEL");
            __CPROVER_assert(__cancel_cnt == 2u, "sync_cancel cancels both pending waiters");
            __CPROVER_assert(vsf_dlist_is_empty(&__sem.pending_list), "pending_list empty after cancel");
            hit_sem_cancel = true;
        } else {
            __CPROVER_assert(vsf_eda_sem_post(&__sem) == VSF_ERR_NONE, "first post wakes w1");
            __CPROVER_assert(vsf_eda_sem_post(&__sem) == VSF_ERR_NONE, "second post wakes w2");
            __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll delivers sem wakeups");
            __CPROVER_assert(__wake_idx == 2u && __wake_order[0] == 1u && __wake_order[1] == 2u,
                             "sem wakes pending waiters in strict FIFO order");
            __CPROVER_assert(vsf_eda_sem_post(&__sem) == VSF_ERR_NONE, "post #1 increments cur to 1");
            __CPROVER_assert(vsf_eda_sem_post(&__sem) == VSF_ERR_NONE, "post #2 increments cur to 2");
            __CPROVER_assert(vsf_eda_sem_post(&__sem) == VSF_ERR_OVERRUN, "post #3 at max=2 returns VSF_ERR_OVERRUN");
            vsf_eda_sync_force_reset(&__sem);
            __CPROVER_assert(__sem.cur_union.bits.cur == 0u, "force_reset zeroes cur");
            hit_sem_fifo = true;
        }
    } else {
        /* 3. Trigger: manual-reset wakes all 2 waiters; auto-reset wakes only 1. */
        bool manual_reset = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
        __CPROVER_assert(vsf_eda_trig_init(&__trig, false, manual_reset) == VSF_ERR_NONE, "trig_init succeeds");
        vsf_eda_t trig_w1 = { 0 };
        vsf_eda_t trig_w2 = { 0 };
        trig_w1.fn.evthandler = __vsf_cbmc_trig_waiter_handler;
        trig_w2.fn.evthandler = __vsf_cbmc_trig_waiter_handler;
        __CPROVER_assert(vsf_eda_init(&trig_w1, vsf_prio_0) == VSF_ERR_NONE, "trig_w1 init");
        __CPROVER_assert(vsf_eda_init(&trig_w2, vsf_prio_0) == VSF_ERR_NONE, "trig_w2 init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll trig waiters INIT");

        __CPROVER_assert(vsf_eda_trig_set(&__trig, manual_reset) == VSF_ERR_NONE, "trig_set succeeds");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll trig wakeups");
        if (manual_reset) {
            __CPROVER_assert(__trig_got_cnt == 2u, "manual-reset trigger wakes all pending waiters");
            __CPROVER_assert(__trig.cur_union.bits.cur == 1u, "manual-reset trigger stays set");
            vsf_eda_trig_reset(&__trig);
            __CPROVER_assert(__trig.cur_union.bits.cur == 0u, "trig_reset clears count");
            hit_trig_manual = true;
        } else {
            __CPROVER_assert(__trig_got_cnt == 1u, "auto-reset trigger wakes exactly one waiter");
            __CPROVER_assert(__trig.cur_union.bits.cur == 0u, "auto-reset trigger clears count");
            __CPROVER_assert(!vsf_dlist_is_empty(&__trig.pending_list), "second waiter remains pending");
            hit_trig_auto = true;
        }
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_mutex_crit);
    __CPROVER_cover(hit_overrun);
    __CPROVER_cover(hit_sem_fifo);
    __CPROVER_cover(hit_sem_cancel);
    __CPROVER_cover(hit_trig_manual);
    __CPROVER_cover(hit_trig_auto);
#endif
    return 0;
}
