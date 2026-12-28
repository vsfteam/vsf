/* @cbmc-json {"sources": ["source/kernel/task/vsf_thread.c", "source/kernel/vsf_evtq_list.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_THREAD_SIGNAL=1", "-std=gnu11"], "unwind": 4, "cfg": "core_ext", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF kernel/task/vsf_thread.c and
 * kernel/vsf_evtq_list.c (+ utilities/template/vsf_list.c):
 * verifies __vsf_thread_wait signal protection, loop cb->pos refresh,
 * VSF_EVT_SIGNAL dispatch/continue vs waking event, and vsf_thread_signal
 * empty vs non-empty evt_list & subcall guards. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_THREAD_CLASS_IMPLEMENT
#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

enum {
    VSF_CBMC_EVTQ_NODES = 4u,
};

static uint64_t __dummy_stack[1];
static vsf_evtq_t __evtq_array[1];
static vsf_evt_node_t __evt_nodes[VSF_CBMC_EVTQ_NODES];
static uint8_t __evt_node_next = 0u;

static vsf_evtq_t *__cur_evtq = NULL;
static bool __irq_masked = false;
static uint32_t __int_protect_cnt = 0u;
static uint32_t __longjmp_cnt = 0u;
static uint32_t __sig_calls = 0u;
static uint8_t __sig_seen_mask = 0u;
static int __sig_last = -1;

static vsf_thread_t __thr_wait;
static vsf_thread_cb_t __cb_wait;
static __vsf_eda_frame_t __wait_frame;
static jmp_buf __ret_jmp_buf;
static jmp_buf __stale_jmp_buf;

static uint8_t __jmp_step = 0u;
static vsf_evt_t __jmp_evt_1 = VSF_EVT_SIGNAL;
static int __jmp_sig_1 = 0;
static vsf_evt_t __jmp_evt_2 = VSF_EVT_USER;
static bool __corrupt_pos_in_handler = false;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    vsf_gint_state_t prev = __irq_masked ? 1u : 0u;
    __irq_masked = true;
    __int_protect_cnt++;
    return prev;
}

vsf_gint_state_t vsf_enable_interrupt(void)
{
    vsf_gint_state_t prev = __irq_masked ? 1u : 0u;
    __irq_masked = false;
    return prev;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    vsf_gint_state_t prev = __irq_masked ? 1u : 0u;
    __irq_masked = (state != 0u);
    return prev;
}

void vsf_arch_wakeup(void)
{
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    (void)due;
    return false;
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return 0u;
}

void vsf_kernel_err_report(enum vsf_kernel_error_t err)
{
    (void)err;
    __CPROVER_assert(false, "unexpected vsf_kernel_err_report");
}

/* Minimal OS/EDA hooks isolating real vsf_thread.c + vsf_evtq_list.c. */
vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    return (priority == vsf_prio_0) ? &__evtq_array[0] : NULL;
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority)
{
    (void)pthis;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis)
{
    (void)pthis;
    return vsf_prio_0;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    if (__evt_node_next >= VSF_CBMC_EVTQ_NODES) {
        return NULL;
    }
    return &__evt_nodes[__evt_node_next++];
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    (void)node;
}

vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr)
{
    vsf_evtq_t *old = __cur_evtq;
    __cur_evtq = new_ptr;
    return old;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return (__cur_evtq != NULL) ? __cur_evtq->cur.eda : NULL;
}

void *vsf_eda_get_cur_msg(void)
{
    return (__cur_evtq != NULL) ? (void *)__cur_evtq->cur.msg : NULL;
}

vsf_err_t vsf_eda_post_evt_msg(vsf_eda_t *pthis, vsf_evt_t evt, void *msg)
{
    return vsf_evtq_post_evt_msg(pthis, evt, msg);
}

vsf_err_t vsf_eda_start(vsf_eda_t *pthis, vsf_eda_cfg_t *cfg)
{
    (void)pthis;
    (void)cfg;
    return VSF_ERR_NONE;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    (void)return_value;
    return false;
}

void __vsf_dispatch_evt(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    (void)evt;
}

void __vsf_eda_on_terminate(vsf_eda_t *eda)
{
    (void)eda;
}

vsf_err_t vsf_eda_queue_init(vsf_eda_queue_t *pthis, uint_fast16_t max)
{
    (void)pthis;
    (void)max;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_due_ex(vsf_teda_t *pthis, vsf_systimer_tick_t due)
{
    (void)pthis;
    (void)due;
    return VSF_ERR_NONE;
}

static void __on_sig_handler(vsf_thread_t *thread, int sig)
{
    __CPROVER_assert(thread == &__thr_wait, "signal targets wait thread");
    __sig_calls++;
    __sig_seen_mask |= (uint8_t)(1u << sig);
    __sig_last = sig;
    if (__corrupt_pos_in_handler) {
        /* Simulate pos clobber during signal handling so __vsf_thread_wait
         * must refresh cb->pos = &pos inside its loop before next setjmp. */
        __cb_wait.pos = &__stale_jmp_buf;
    }
}

int __vsf_cbmc_setjmp(void *env)
{
    __CPROVER_assert(env != NULL && env != &__stale_jmp_buf,
                     "setjmp uses active wait frame pos, never stale buf");
    if (__jmp_step == 0u) {
        __jmp_step = 1u;
        return 0;
    }
    if (__jmp_step == 1u) {
        __jmp_step = 2u;
        __evtq_array[0].cur.evt = __jmp_evt_1;
        __evtq_array[0].cur.msg = (uintptr_t)__jmp_sig_1;
        return (int)__jmp_evt_1;
    }
    __evtq_array[0].cur.evt = __jmp_evt_2;
    __evtq_array[0].cur.msg = (uintptr_t)NULL;
    return (int)__jmp_evt_2;
}

void __vsf_cbmc_longjmp(void *env, int val)
{
    __CPROVER_assert(env == &__ret_jmp_buf && val == -1,
                     "wait suspends via longjmp to thread return jmp_buf");
    __longjmp_cnt++;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __init_thread_obj(vsf_thread_t *thr, vsf_thread_cb_t *cb, __vsf_eda_frame_t *frame)
{
    thr->priority = vsf_prio_0;
    thr->flag.feature.is_stack_owner = true;
    thr->flag.feature.is_use_frame = true;
    thr->fn.frame = frame;
    thr->sighandler = __on_sig_handler;
    thr->sig_enable = true;
    cb->stack = __dummy_stack;
    cb->stack_size = 64u;
    frame->ptr.param = cb;
    vsf_evtq_on_eda_init(&thr->use_as__vsf_eda_t);
}

static void __verify_wait_sig_enabled(int sig_live)
{
    __init_thread_obj(&__thr_wait, &__cb_wait, &__wait_frame);
    __cb_wait.ret = &__ret_jmp_buf;
    __cb_wait.pos = &__stale_jmp_buf;

    __jmp_evt_1 = VSF_EVT_SIGNAL;
    __jmp_sig_1 = sig_live;
    __jmp_evt_2 = VSF_EVT_USER;
    __corrupt_pos_in_handler = true;

    __evtq_array[0].cur.eda = &__thr_wait.use_as__vsf_eda_t;
    __vsf_set_cur_evtq(&__evtq_array[0]);

    vsf_evt_t got = vsf_thread_wait();

    __CPROVER_assert(got == VSF_EVT_USER,
                     "VSF_EVT_SIGNAL dispatches sighandler and keeps waiting");
    __CPROVER_assert(__longjmp_cnt == 1u, "initial wait yields via longjmp");
    __CPROVER_assert(__sig_calls == 1u, "live VSF_EVT_SIGNAL handled");
    __CPROVER_assert(__sig_seen_mask == (uint8_t)(1u << sig_live),
                     "live signal bit dispatched");
    __CPROVER_assert(__sig_last == sig_live, "live signal index matches");
    __CPROVER_assert(__thr_wait.sig_pending == 0u, "sig_pending stays empty");
    __CPROVER_assert(__cb_wait.pos == NULL, "wait clears cb->pos on exit");

    __evtq_array[0].cur.eda = NULL;
    __vsf_set_cur_evtq(NULL);
}

static void __verify_wait_sig_disabled(int sig_existing)
{
    __init_thread_obj(&__thr_wait, &__cb_wait, &__wait_frame);
    __thr_wait.sig_pending = (uint8_t)(1u << sig_existing);

    bool prev = vsf_thread_signal_ctrl(&__thr_wait, false);
    __CPROVER_assert(prev && !__thr_wait.sig_enable, "signal_ctrl disables signals");

    __cb_wait.ret = &__ret_jmp_buf;
    __cb_wait.pos = &__stale_jmp_buf;

    /* CBMC's undefined-shift check rejects (int)(uintptr_t)(void *)n for n != 0,
     * so pass signal 0 (NULL) and verify bit 0 merges non-destructively into sig_pending. */
    __jmp_evt_1 = VSF_EVT_SIGNAL;
    __jmp_sig_1 = 0;
    __jmp_evt_2 = (vsf_evt_t)(VSF_EVT_USER + 1);
    __corrupt_pos_in_handler = false;

    __evtq_array[0].cur.eda = &__thr_wait.use_as__vsf_eda_t;
    __vsf_set_cur_evtq(&__evtq_array[0]);

    uint32_t prot_before = __int_protect_cnt;
    vsf_evt_t got = vsf_thread_wait();
    uint32_t prot_after = __int_protect_cnt;

    __CPROVER_assert(got == (vsf_evt_t)(VSF_EVT_USER + 1),
                     "disabled VSF_EVT_SIGNAL records bit and keeps waiting");
    __CPROVER_assert(__sig_calls == 0u, "sighandler suppressed when sig_enable is false");
    __CPROVER_assert(prot_after == prot_before + 1u,
                     "sig_pending update is wrapped in vsf_protect_int");
    __CPROVER_assert(!__irq_masked, "vsf_protect_int lock balanced after wait");
    __CPROVER_assert(__thr_wait.sig_pending == (uint8_t)((1u << sig_existing) | 1u),
                     "disabled signal merged into sig_pending without clobbering existing bits");

    __evtq_array[0].cur.eda = NULL;
    __vsf_set_cur_evtq(NULL);
}

static void __verify_thread_signal_guard(int sig_queued, int sig_direct, int sig_sub)
{
    __init_thread_obj(&__thr_wait, &__cb_wait, &__wait_frame);
    __evtq_array[0].cur.eda = NULL;
    __vsf_set_cur_evtq(NULL);

    /* Non-empty evt_list must record sig_pending instead of posting VSF_EVT_SIGNAL. */
    __CPROVER_assert(vsf_evtq_post_evt(&__thr_wait.use_as__vsf_eda_t, VSF_EVT_USER) == VSF_ERR_NONE,
                     "post pending event to thr_wait");
    __CPROVER_assert(!vsf_slist_queue_is_empty(&__thr_wait.evt_list),
                     "thr_wait evt_list is non-empty");

    vsf_slist_node_t *orig_head = __thr_wait.evt_list.head.next;
    vsf_slist_node_t *orig_tail = __thr_wait.evt_list.tail.next;
    vsf_thread_signal(&__thr_wait, sig_queued);

    __CPROVER_assert((__thr_wait.sig_pending & (uint8_t)(1u << sig_queued)) != 0u,
                     "non-empty evt_list records signal in sig_pending");
    __CPROVER_assert(__thr_wait.evt_list.head.next == orig_head &&
                     __thr_wait.evt_list.tail.next == orig_tail,
                     "non-empty evt_list does not enqueue VSF_EVT_SIGNAL");

    /* Empty evt_list and idle state must post VSF_EVT_SIGNAL immediately. */
    static vsf_thread_t thr_idle;
    static vsf_thread_cb_t cb_idle;
    static __vsf_eda_frame_t idle_frame;
    __init_thread_obj(&thr_idle, &cb_idle, &idle_frame);
    __CPROVER_assert(vsf_slist_queue_is_empty(&thr_idle.evt_list),
                     "idle thread starts with empty evt_list");

    vsf_thread_signal(&thr_idle, sig_direct);

    __CPROVER_assert(thr_idle.sig_pending == 0u,
                     "empty evt_list delivers VSF_EVT_SIGNAL instead of deferring");
    __CPROVER_assert(!vsf_slist_queue_is_empty(&thr_idle.evt_list),
                     "VSF_EVT_SIGNAL node queued on empty evt_list");
    vsf_evt_node_t *posted = (vsf_evt_node_t *)thr_idle.evt_list.head.next;
    __CPROVER_assert(posted->evt == VSF_EVT_SIGNAL &&
                     (int)(uintptr_t)posted->msg == sig_direct,
                     "queued node carries VSF_EVT_SIGNAL and signal index");

    /* Active subcall frame (frame->next != NULL) defers signal into sig_pending. */
    static __vsf_eda_frame_t outer_frame;
    idle_frame.next = &outer_frame;
    vsf_thread_signal(&thr_idle, sig_sub);
    __CPROVER_assert((thr_idle.sig_pending & (uint8_t)(1u << sig_sub)) != 0u,
                     "active subcall defers signal into sig_pending");
}

int main(void)
{
    vsf_evtq_init(&__evtq_array[0]);

    uint8_t scenario = __nondet_u8();
    uint8_t s1 = __nondet_u8();
    uint8_t s2 = __nondet_u8();
    __CPROVER_assume(scenario < 3u);
    __CPROVER_assume(s1 >= 1u && s1 < 8u && s2 < 8u && s1 != s2);

    if (scenario == 0u) {
        __verify_wait_sig_enabled((int)s2);
    } else if (scenario == 1u) {
        __verify_wait_sig_disabled((int)s1);
    } else {
        __verify_thread_signal_guard((int)s1, (int)s2, (int)s1);
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(scenario == 0u);
    __CPROVER_cover(scenario == 1u);
    __CPROVER_cover(scenario == 2u);
#endif
    return 0;
}
