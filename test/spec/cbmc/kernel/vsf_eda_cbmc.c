/* @cbmc cfg=core unwind=6 extra_args=-DVSF_CBMC_USE_KERNEL=1 sources=source/kernel/vsf_eda.c,source/kernel/vsf_evtq_array.c,source/utilities/template/vsf_list.c */
/* Direct-link CBMC proof for real VSF kernel/vsf_eda.c, kernel/vsf_evtq_array.c,
 * and utilities/template/vsf_list.c:
 * verifies evtq post/poll/clean, semaphore pend/post/overrun, trigger set/reset/pend,
 * and immediate vs deferred EDA termination. */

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
static uint32_t __activate_cnt = 0u;
static uint32_t __term_cnt = 0u;
static uint32_t __sem_woke_cnt = 0u;
static uint32_t __trig_woke_cnt = 0u;
static vsf_sem_t __sem;
static vsf_trig_t __trig;

/* Minimal interrupt-state & OS evtq hooks required by real vsf_eda.c and vsf_evtq_array.c. */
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
    __activate_cnt++;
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

static void __on_eda_terminate(vsf_eda_t *eda)
{
    (void)eda;
    __term_cnt++;
}

static void __sem_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_sem_pend(&__sem, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "waiter pends when sem count is 0");
    } else if (evt == VSF_EVT_SYNC) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__sem, evt);
        __CPROVER_assert(r == VSF_SYNC_GET, "waiter wakes with VSF_SYNC_GET");
        __sem_woke_cnt++;
    }
}

static void __trig_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_sync_decrease(&__trig, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "trig waiter pends when trigger unset");
    } else if (evt == VSF_EVT_SYNC) {
        vsf_sync_reason_t r = vsf_eda_sync_get_reason(&__trig, evt);
        __CPROVER_assert(r == VSF_SYNC_GET, "trig waiter wakes with VSF_SYNC_GET");
        __trig_woke_cnt++;
    }
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_set_cur_evtq")
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *evtq);

static vsf_err_t __poll_evtq(void)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    vsf_err_t err = vsf_evtq_poll(&__evtq);
    __vsf_set_cur_evtq(old);
    return err;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);

    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __evtq.node = __evtq_nodes;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
    __CPROVER_assert(vsf_evtq_is_empty(&__evtq), "evtq starts empty");

    /* 1. Verify semaphore init, blocking pend, post wakeup, and overrun guard. */
    __CPROVER_assert(vsf_eda_sem_init(&__sem, 0u) == VSF_ERR_NONE, "sem_init succeeds");
    __sem.max_union.bits.max = 2u;

    vsf_eda_t sem_waiter = { 0 };
    sem_waiter.fn.evthandler = __sem_waiter_handler;
    sem_waiter.on_terminate = __on_eda_terminate;
    __CPROVER_assert(vsf_eda_init(&sem_waiter, vsf_prio_0) == VSF_ERR_NONE, "sem_waiter init succeeds");
    __CPROVER_assert(!vsf_evtq_is_empty(&__evtq), "eda_init posts VSF_EVT_INIT");

    __CPROVER_assert(__poll_evtq() == VSF_ERR_NONE, "poll dispatches waiter INIT");
    __CPROVER_assert(__sem_woke_cnt == 0u, "waiter has not woken before post");
    __CPROVER_assert(__sem.cur_union.bits.cur == 0u, "sem count stays 0 while waiter pending");

    uint8_t extra_posts = __nondet_u8();
    __CPROVER_assume(extra_posts <= 3u);

    __CPROVER_assert(vsf_eda_sem_post(&__sem) == VSF_ERR_NONE, "first sem_post wakes waiter");
    __CPROVER_assert(__poll_evtq() == VSF_ERR_NONE, "poll delivers VSF_EVT_SYNC");
    __CPROVER_assert(__sem_woke_cnt == 1u, "waiter woke exactly once");
    __CPROVER_assert(__sem.cur_union.bits.cur == 0u, "sem count is 0 after waiter handoff");

    bool hit_overrun = false;
    for (uint8_t i = 0u; i < extra_posts; i++) {
        vsf_err_t perr = vsf_eda_sem_post(&__sem);
        if (i < 2u) {
            __CPROVER_assert(perr == VSF_ERR_NONE, "sem_post below max succeeds");
            __CPROVER_assert(__sem.cur_union.bits.cur == (uint16_t)(i + 1u), "sem count increments");
        } else {
            __CPROVER_assert(perr == VSF_ERR_OVERRUN, "sem_post at max returns VSF_ERR_OVERRUN");
            __CPROVER_assert(__sem.cur_union.bits.cur == 2u, "sem count saturates at max");
            hit_overrun = true;
        }
    }

    /* 2. Verify manual-reset vs auto-reset trigger wakeup & state persistence. */
    bool manual_reset = (__nondet_u8() & 1u) != 0u;
    __CPROVER_assert(vsf_eda_trig_init(&__trig, false, manual_reset) == VSF_ERR_NONE, "trig_init succeeds");

    vsf_eda_t trig_waiter = { 0 };
    trig_waiter.fn.evthandler = __trig_waiter_handler;
    __CPROVER_assert(vsf_eda_init(&trig_waiter, vsf_prio_0) == VSF_ERR_NONE, "trig_waiter init succeeds");
    __CPROVER_assert(__poll_evtq() == VSF_ERR_NONE, "poll dispatches trig_waiter INIT");
    __CPROVER_assert(__trig_woke_cnt == 0u, "trig_waiter blocked until set");

    __CPROVER_assert(vsf_eda_trig_set(&__trig, manual_reset) == VSF_ERR_NONE, "trig_set wakes waiter");
    __CPROVER_assert(__poll_evtq() == VSF_ERR_NONE, "poll delivers trigger VSF_EVT_SYNC");
    __CPROVER_assert(__trig_woke_cnt == 1u, "trig_waiter woke once");
    if (manual_reset) {
        __CPROVER_assert(__trig.cur_union.bits.cur == 1u, "manual-reset trigger stays set after wakeup");
        vsf_eda_trig_reset(&__trig);
        __CPROVER_assert(__trig.cur_union.bits.cur == 0u, "trigger count is 0 after reset");
    } else {
        __CPROVER_assert(__trig.cur_union.bits.cur == 0u, "auto-reset trigger clears upon wakeup");
    }

    /* 3. Verify deferred EDA termination when evt_cnt > 0 vs immediate when evt_cnt == 0. */
    bool defer_term = (__nondet_u8() & 1u) != 0u;
    if (defer_term) {
        __CPROVER_assert(vsf_evtq_post_evt(&sem_waiter, VSF_EVT_USER) == VSF_ERR_NONE, "post dummy evt");
        vsf_evtq_on_eda_fini(&sem_waiter);
        __CPROVER_assert(__term_cnt == 0u && sem_waiter.flag.state.is_to_exit,
                         "termination deferred while evt pending");
        __CPROVER_assert(__poll_evtq() == VSF_ERR_NONE, "poll drains pending evt and terminates");
        __CPROVER_assert(__term_cnt == 1u, "on_terminate invoked once after drain");
    } else {
        vsf_evtq_on_eda_fini(&sem_waiter);
        __CPROVER_assert(__term_cnt == 1u, "immediate termination when evt_cnt == 0");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_overrun);
    __CPROVER_cover(extra_posts == 0u);
    __CPROVER_cover(manual_reset);
    __CPROVER_cover(!manual_reset);
    __CPROVER_cover(defer_term);
    __CPROVER_cover(!defer_term);
#endif
    return 0;
}
