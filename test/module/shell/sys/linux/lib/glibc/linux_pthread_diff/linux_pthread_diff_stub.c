#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <setjmp.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_IMPLEMENT
#include "shell/sys/linux/vsf_linux_cfg.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/include/simple_libc/string.h"
#include "shell/sys/linux/include/simple_libc/stdlib.h"
#include "shell/sys/linux/include/simple_libc/time.h"
#include "shell/sys/linux/include/pthread.h"
#include "shell/sys/linux/include/semaphore.h"
#include "shell/sys/linux/include/errno.h"

#include "linux_pthread_diff_runtime.h"

static int g_assert_hits = 0;
static bool g_assert_trap = false;

static vsf_linux_thread_t *g_cur_thread = NULL;
static vsf_linux_process_t g_proc;
static int g_next_tid = 1;
static int g_errno_val = 0;

static vsf_sync_reason_t g_next_sync_reason = VSF_SYNC_GET;
static vsf_timeout_tick_t g_last_pend_timeout = -2;
static int g_thread_exit_called = 0;
static bool g_thread_exit_jmp_armed = false;
static jmp_buf g_thread_exit_jmp;
static bool g_tls_alloc_map[VSF_LINUX_CFG_TLS_NUM];
static void (*g_tls_dtors[VSF_LINUX_CFG_TLS_NUM])(void *);
static struct timespec g_mock_now = { 10, 0 };

const vsf_linux_thread_op_t __vsf_linux_main_op = { 0 };

void linux_pthread_diff_assert(int expr, const char *file, int line)
{
    if (!expr) {
        if (g_assert_trap) {
            g_assert_hits++;
            return;
        }
        host_abort(file, line);
    }
}

void *VSF_LINUX_WRAPPER(malloc)(size_t size)
{
    return host_malloc(size);
}

void VSF_LINUX_WRAPPER(free)(void *ptr)
{
    host_free(ptr);
}

void VSF_LINUX_WRAPPER(exit)(int status)
{
    (void)status;
    vsf_thread_exit();
}

void rt_reset(void)
{
    g_assert_hits = 0;
    g_assert_trap = false;
    memset(&g_proc, 0, sizeof(g_proc));
    vsf_dlist_init(&g_proc.thread_list);
    g_cur_thread = NULL;
    g_next_tid = 1;
    g_errno_val = 0;
    g_next_sync_reason = VSF_SYNC_GET;
    g_last_pend_timeout = -2;
    g_thread_exit_called = 0;
    g_thread_exit_jmp_armed = false;
    memset(g_tls_alloc_map, 0, sizeof(g_tls_alloc_map));
    memset(g_tls_dtors, 0, sizeof(g_tls_dtors));
    g_mock_now.tv_sec = 10;
    g_mock_now.tv_nsec = 0;
}

void rt_set_assert_trap(bool enable)
{
    g_assert_trap = enable;
    g_assert_hits = 0;
}

int rt_get_assert_hits(void)
{
    return g_assert_hits;
}

void rt_set_cur_thread(vsf_linux_thread_t *t)
{
    g_cur_thread = t;
}

vsf_linux_thread_t *rt_get_cur_thread(void)
{
    return g_cur_thread;
}

void rt_set_next_sync_reason(vsf_sync_reason_t reason)
{
    g_next_sync_reason = reason;
}

vsf_timeout_tick_t rt_get_last_pend_timeout(void)
{
    return g_last_pend_timeout;
}

void rt_set_mock_now(long sec, long nsec)
{
    g_mock_now.tv_sec = sec;
    g_mock_now.tv_nsec = nsec;
}

int rt_get_thread_exit_called(void)
{
    return g_thread_exit_called;
}

void rt_reset_thread_exit_called(void)
{
    g_thread_exit_called = 0;
}

void rt_arm_thread_exit_jmp(jmp_buf *env)
{
    memcpy(&g_thread_exit_jmp, env, sizeof(jmp_buf));
    g_thread_exit_jmp_armed = true;
}

void rt_disarm_thread_exit_jmp(void)
{
    g_thread_exit_jmp_armed = false;
}

vsf_linux_thread_t *rt_alloc_thread(const vsf_linux_thread_op_t *op)
{
    size_t priv_sz = op ? (size_t)op->priv_size : 0;
    vsf_linux_thread_t *t = (vsf_linux_thread_t *)host_calloc(1, sizeof(vsf_linux_thread_t) + priv_sz);
    VSF_LINUX_ASSERT(t != NULL);
    t->op = op;
    t->tid = g_next_tid++;
    t->process = &g_proc;
    t->on_terminate = op ? (vsf_eda_on_terminate_t)op->on_terminate : NULL;
    vsf_dlist_init_node(vsf_linux_thread_t, thread_node, t);
    vsf_dlist_add_to_tail(vsf_linux_thread_t, thread_node, &g_proc.thread_list, t);
    return t;
}

void rt_free_all_threads(void)
{
    vsf_linux_thread_t *t;
    while (!vsf_dlist_is_empty(&g_proc.thread_list)) {
        vsf_dlist_remove_head(vsf_linux_thread_t, thread_node, &g_proc.thread_list, t);
        host_free(t);
    }
    g_cur_thread = NULL;
}

int *__vsf_linux_errno(void)
{
    return &g_errno_val;
}

static struct _reent g_reent;
struct _reent *__vsf_linux_getreent(void)
{
    return g_cur_thread ? &g_cur_thread->__reent : &g_reent;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return 0;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t orig)
{
    (void)orig;
}

vsf_err_t __vsf_eda_sync_increase_ex(vsf_sync_t *sync, vsf_eda_t *eda, bool is_broadcast)
{
    (void)is_broadcast;
    return vsf_eda_sync_increase_ex(sync, eda);
}

int VSF_LINUX_WRAPPER(clock_gettime)(clockid_t clk_id, struct timespec *tp)
{
    (void)clk_id;
    *tp = g_mock_now;
    return 0;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms * 1000;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)time_us;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return g_cur_thread ? &g_cur_thread->use_as__vsf_eda_t : NULL;
}

vsf_evt_t vsf_thread_wait(void)
{
    return VSF_EVT_SYNC;
}

void vsf_thread_exit(void)
{
    g_thread_exit_called++;
    if (g_thread_exit_jmp_armed) {
        g_thread_exit_jmp_armed = false;
        longjmp(g_thread_exit_jmp, 1);
    }
    host_abort(__FILE__, __LINE__);
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *sync, uint_fast16_t cur, uint_fast16_t max)
{
    sync->cur_union.cur_value = cur;
    sync->max_union.max_value = max;
    if (sync->cur_union.bits.has_owner) {
        vsf_mutex_t *mtx = (vsf_mutex_t *)sync;
        mtx->eda_owner = NULL;
    }
    vsf_dlist_init(&sync->pending_list);
    return VSF_ERR_NONE;
}

void vsf_eda_sync_cancel(vsf_sync_t *sync)
{
    sync->cur_union.bits.cur = 0;
    vsf_dlist_init(&sync->pending_list);
}

vsf_err_t vsf_eda_sync_increase_ex(vsf_sync_t *sync, vsf_eda_t *eda)
{
    (void)eda;
    if (sync->cur_union.bits.has_owner) {
        vsf_mutex_t *mtx = (vsf_mutex_t *)sync;
        mtx->eda_owner = NULL;
        sync->cur_union.bits.cur = 1;
        return VSF_ERR_NONE;
    }
    if (!vsf_dlist_is_empty(&sync->pending_list)) {
        vsf_eda_t *waiter = NULL;
        vsf_dlist_remove_head(vsf_eda_t, pending_node, &sync->pending_list, waiter);
        (void)waiter;
    } else if (sync->cur_union.bits.cur < sync->max_union.bits.max) {
        sync->cur_union.bits.cur++;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *sync)
{
    return vsf_eda_sync_increase_ex(sync, NULL);
}

vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *sync, vsf_timeout_tick_t timeout, vsf_eda_t *eda)
{
    g_last_pend_timeout = timeout;
    if (eda == NULL) {
        eda = vsf_eda_get_cur();
    }
    if (sync->cur_union.bits.has_owner) {
        vsf_mutex_t *mtx = (vsf_mutex_t *)sync;
        if (mtx->eda_owner == NULL) {
            mtx->eda_owner = eda;
            sync->cur_union.bits.cur = 0;
            return VSF_ERR_NONE;
        }
        return VSF_ERR_NOT_READY;
    }
    if (sync->cur_union.bits.cur > 0) {
        sync->cur_union.bits.cur--;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_READY;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *sync, vsf_timeout_tick_t timeout)
{
    return vsf_eda_sync_decrease_ex(sync, timeout, NULL);
}

void __vsf_eda_sync_pend(vsf_sync_t *sync, vsf_eda_t *eda, vsf_timeout_tick_t timeout)
{
    g_last_pend_timeout = timeout;
    if (eda == NULL) {
        eda = vsf_eda_get_cur();
    }
    if (eda != NULL && timeout != 0) {
        vsf_dlist_queue_enqueue(vsf_eda_t, pending_node, &sync->pending_list, eda);
    }
}

vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *sync, vsf_evt_t evt)
{
    (void)sync;
    (void)evt;
    return g_next_sync_reason;
}

vsf_err_t vsf_eda_trig_set_ex(vsf_trig_t *trig, bool is_broadcast)
{
    (void)is_broadcast;
    trig->cur_union.bits.cur = 1;
    vsf_dlist_init(&trig->pending_list);
    return VSF_ERR_NONE;
}

void vsf_eda_sync_force_reset(vsf_sync_t *sync)
{
    sync->cur_union.bits.cur = 0;
}

vsf_linux_thread_t *vsf_linux_create_thread(vsf_linux_process_t *process,
        const vsf_linux_thread_op_t *op, int stack_size, void *stack)
{
    (void)process;
    (void)stack_size;
    (void)stack;
    return rt_alloc_thread(op);
}

int vsf_linux_start_thread(vsf_linux_thread_t *thread, vsf_prio_t priority)
{
    (void)thread;
    (void)priority;
    return 0;
}

vsf_linux_thread_t *vsf_linux_get_thread(pid_t pid, int tid)
{
    (void)pid;
    __vsf_dlist_foreach_unsafe(vsf_linux_thread_t, thread_node, &g_proc.thread_list) {
        if (_->tid == tid) {
            return _;
        }
    }
    return NULL;
}

vsf_linux_thread_t *vsf_linux_get_cur_thread(void)
{
    return g_cur_thread;
}

vsf_linux_process_t *vsf_linux_get_cur_process(void)
{
    return &g_proc;
}

void vsf_linux_detach_thread(vsf_linux_thread_t *thread)
{
    if (vsf_dlist_is_in(vsf_linux_thread_t, thread_node, &g_proc.thread_list, thread)) {
        vsf_dlist_remove(vsf_linux_thread_t, thread_node, &g_proc.thread_list, thread);
    }
}

int vsf_linux_wait_thread(int tid, int *retval)
{
    vsf_linux_thread_t *t = vsf_linux_get_thread(-1, tid);
    if (t == NULL) {
        return -1;
    }
    if (retval != NULL) {
        *retval = t->retval;
    }
    vsf_linux_detach_thread(t);
    if (t->op && t->op->on_terminate) {
        t->op->on_terminate(t);
    }
    host_free(t);
    return 0;
}

void vsf_linux_thread_on_terminate(vsf_linux_thread_t *thread)
{
    for (int i = 0; i < VSF_LINUX_CFG_TLS_NUM; i++) {
        if (thread->tls[i].destructor != NULL && thread->tls[i].data != NULL) {
            thread->tls[i].destructor(thread->tls[i].data);
            thread->tls[i].destructor = NULL;
            thread->tls[i].data = NULL;
        }
    }
}

int vsf_linux_trigger_signal(vsf_linux_trigger_t *trig, int sig)
{
    (void)trig;
    (void)sig;
    return 0;
}

int vsf_linux_tls_alloc(void (*destructor)(void *))
{
    for (int i = 0; i < VSF_LINUX_CFG_TLS_NUM; i++) {
        if (!g_tls_alloc_map[i]) {
            g_tls_alloc_map[i] = true;
            g_tls_dtors[i] = destructor;
            return i;
        }
    }
    return -1;
}

void vsf_linux_tls_free(int idx)
{
    if (idx >= 0 && idx < VSF_LINUX_CFG_TLS_NUM) {
        g_tls_alloc_map[idx] = false;
        g_tls_dtors[idx] = NULL;
    }
}

vsf_linux_localstorage_t *vsf_linux_tls_get(int idx)
{
    if (g_cur_thread == NULL || idx < 0 || idx >= VSF_LINUX_CFG_TLS_NUM || !g_tls_alloc_map[idx]) {
        return NULL;
    }
    g_cur_thread->tls[idx].destructor = g_tls_dtors[idx];
    return &g_cur_thread->tls[idx];
}
