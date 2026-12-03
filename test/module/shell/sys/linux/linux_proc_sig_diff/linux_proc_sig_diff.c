#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#include "shell/sys/linux/vsf_linux_cfg.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/include/simple_libc/string.h"
#include "shell/sys/linux/include/unistd.h"
#include "shell/sys/linux/include/signal.h"
#include "shell/sys/linux/include/sys/wait.h"
#include "shell/sys/linux/include/errno.h"
#include "shell/sys/linux/include/linux/kobject.h"
#include "shell/sys/linux/include/linux/workqueue.h"
#include "shell/sys/linux/include/linux/wait.h"
#include "shell/sys/linux/include/linux/idr.h"
#include "shell/sys/linux/include/linux/kstrtox.h"

#include "linux_proc_sig_diff_runtime.h"

#define printf host_printf

extern vsf_linux_process_t *__vsf_linux_start_process_internal(
        vsf_linux_main_entry_t entry, char * const * argv, int stack_size, vsf_prio_t prio);
extern pid_t vsf_linux_waitpid(pid_t pid, int *status, int options, bool cleanup);
extern void kobject_init(struct kobject *kobj, const struct kobj_type *ktype);

static int g_fails = 0;
static int g_defects_repro = 0;
static int g_tls_dtor_hits = 0;
static int g_kobj_release_hits = 0;

static void check_eq(const char *tag, int got, int expect)
{
    if (got != expect) {
        printf("FAIL [%s] got=%d expect=%d\n", tag, got, expect);
        g_fails++;
    }
}

static int dummy_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return 0;
}

static void dummy_thread_run(vsf_thread_cb_t *cb)
{
    (void)cb;
}

static void test_tls_dtor(void *p)
{
    (void)p;
    g_tls_dtor_hits++;
}

static void dummy_sighandler(int sig)
{
    (void)sig;
}

static void dummy_work_fn(struct work_struct *w)
{
    (void)w;
}

static void test_kobj_release(struct kobject *kobj)
{
    (void)kobj;
    g_kobj_release_hits++;
}

static const vsf_linux_thread_op_t g_test_thr_op = {
    .priv_size = 0,
    .on_run = dummy_thread_run,
    .on_terminate = vsf_linux_thread_on_terminate,
};

static vsf_linux_process_t *make_parent_process(void)
{
    vsf_linux_process_t *parent = __vsf_linux_start_process_internal(dummy_main, NULL, 8192, vsf_prio_0);
    VSF_LINUX_ASSERT(parent != NULL);
    while (parent->id.pid <= 0) {
        parent->status = 0;
        vsf_linux_delete_process(parent);
        parent = __vsf_linux_start_process_internal(dummy_main, NULL, 8192, vsf_prio_0);
        VSF_LINUX_ASSERT(parent != NULL);
    }
    vsf_linux_thread_t *main_thr = NULL;
    vsf_dlist_peek_head(vsf_linux_thread_t, thread_node, &parent->thread_list, main_thr);
    VSF_LINUX_ASSERT(main_thr != NULL);
    main_thr->flag.feature.is_stack_owner = 1;
    rt_set_cur_eda(&main_thr->use_as__vsf_eda_t);
    return parent;
}

static void destroy_parent_process(vsf_linux_process_t *parent)
{
    rt_set_cur_eda(NULL);
    parent->status = 0;
    vsf_linux_delete_process(parent);
}

static void run_clean_diff(void)
{
    rt_reset();
    vsf_linux_process_t *parent = make_parent_process();

    /* Process + FD cleanup + waitpid zombie reaping */
    for (int iter = 0; iter < 16; iter++) {
        vsf_linux_process_t *child = vsf_linux_create_process(8192, 0, 0);
        check_eq("child_created", child != NULL, 1);
        check_eq("child_in_proc_list", vsf_linux_get_process(child->id.pid) == child, 1);
        check_eq("child_start", vsf_linux_start_process(child), 0);
        check_eq("child_running", (child->status & PID_STATUS_RUNNING) != 0, 1);

        for (int f = 0; f < 3; f++) {
            vsf_linux_fd_t *sfd = (vsf_linux_fd_t *)host_calloc(1, sizeof(vsf_linux_fd_t));
            sfd->priv = (vsf_linux_fd_priv_t *)host_calloc(1, sizeof(vsf_linux_fd_priv_t));
            sfd->fd = f + 3;
            vsf_dlist_add_to_tail(vsf_linux_fd_t, fd_node, &child->fd_list, sfd);
        }

        rt_reset_fd_close_count();
        vsf_linux_cleanup_process(child);
        check_eq("fd_cleanup_all_closed", rt_get_fd_close_count(), 3);
        check_eq("fd_list_empty_after_cleanup", vsf_dlist_is_empty(&child->fd_list), 1);

        vsf_linux_thread_t *cthr = NULL;
        while (!vsf_dlist_is_empty(&child->thread_list)) {
            vsf_dlist_remove_head(vsf_linux_thread_t, thread_node, &child->thread_list, cthr);
            host_free(cthr);
        }

        child->exit_status = (iter + 5) << 8;
        child->status = 0;
        int wstatus = -1;
        pid_t cpid = child->id.pid;
        pid_t rpid = waitpid(cpid, &wstatus, 0);
        check_eq("waitpid_reaped_pid", (int)rpid, (int)cpid);
        check_eq("waitpid_reaped_status", wstatus, (iter + 5) << 8);
        check_eq("waitpid_removed_from_list", vsf_linux_get_process(cpid) == NULL, 1);
    }

    /* Thread create / TLS dtor / detach / wait_thread */
    g_tls_dtor_hits = 0;
    vsf_linux_thread_t *worker = vsf_linux_create_thread(parent, &g_test_thr_op, 8192, NULL);
    check_eq("worker_created", worker != NULL, 1);
    check_eq("worker_found", vsf_linux_get_thread(parent->id.pid, worker->tid) == worker, 1);
    worker->tls[0].data = (void *)(uintptr_t)0x55;
    worker->tls[0].destructor = test_tls_dtor;
    worker->retval = 99;
    vsf_linux_thread_on_terminate(worker);
    check_eq("worker_tls_dtor_called", g_tls_dtor_hits, 1);
    int thr_ret = 0;
    check_eq("wait_thread_ok", vsf_linux_wait_thread(worker->tid, &thr_ret), 0);
    check_eq("wait_thread_retval", thr_ret, 99);

    /* Signal: sigaction + sigprocmask + kill + trigger early-wake */
    struct sigaction sa, oldsa;
    memset(&sa, 0, sizeof(sa));
    memset(&oldsa, 0, sizeof(oldsa));
    sa.sa_handler = dummy_sighandler;
    check_eq("sigaction_set", sigaction(SIGUSR1, &sa, &oldsa), 0);
    check_eq("sigaction_old_dfl", oldsa.sa_handler == SIG_DFL, 1);

    sigset_t set, oldset;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    check_eq("sigprocmask_block", sigprocmask(SIG_BLOCK, &set, &oldset), 0);
    check_eq("sigmask_has_usr1", sigismember(&parent->sig.mask, SIGUSR1) != 0, 1);

    rt_reset_signal_log();
    check_eq("kill_self_usr1", kill(parent->id.pid, SIGUSR1), 0);
    check_eq("sig_pending_set", (parent->sig.pending.sig[0] & (1ULL << SIGUSR1)) != 0, 1);
    check_eq("kill_posted_thread_sig", rt_get_signal_count(), 1);
    check_eq("kill_sig_index", rt_get_last_signal(), SIGUSR1 - 1);

    vsf_linux_trigger_t trig;
    vsf_linux_trigger_init(&trig);
    check_eq("trig_early_signal", vsf_linux_trigger_signal(&trig, 0), 0);
    check_eq("trig_pend_immediate", vsf_linux_trigger_pend(&trig, -1), 0);
    check_eq("trig_list_clean_after_early_wake", vsf_dlist_is_empty(&parent->sig.trigger_list), 1);

    /* vsf_linux_core.c: kobject + wait_queue + kstrto* + workqueue basic */
    struct kobj_type ktype = { .release = test_kobj_release };
    struct kobject kobj;
    memset(&kobj, 0, sizeof(kobj));
    g_kobj_release_hits = 0;
    kobject_init(&kobj, &ktype);
    kobject_get(&kobj);
    kobject_put(&kobj);
    check_eq("kobj_not_released_yet", g_kobj_release_hits, 0);
    kobject_put(&kobj);
    check_eq("kobj_released_at_zero", g_kobj_release_hits, 1);

    struct wait_queue_head wqh;
    struct wait_queue_entry wqe;
    vsf_trig_t wq_trig;
    vsf_eda_trig_init(&wq_trig, false, true);
    init_waitqueue_head(&wqh);
    init_wait_entry(&wqe, 0);
    wqe.__trig = &wq_trig;
    prepare_to_wait_event(&wqh, &wqe, 0);
    wake_up_nr(&wqh, 1);
    check_eq("wqh_empty_after_wake", list_empty(&wqh.head), 1);
    finish_wait(&wqh, &wqe);

    u8 v8 = 0;
    u16 v16 = 0;
    check_eq("kstrtou8_ok", kstrtou8("255", 10, &v8), 0);
    check_eq("kstrtou8_val", v8, 255);
    check_eq("kstrtou8_erange", kstrtou8("256", 10, &v8), -ERANGE);
    check_eq("kstrtou16_ok", kstrtou16("65535", 10, &v16), 0);
    check_eq("kstrtou16_val", v16, 65535);
    check_eq("kstrtou16_erange", kstrtou16("70000", 10, &v16), -ERANGE);

    struct workqueue_struct *wq = alloc_workqueue("testwq", 0, 0);
    check_eq("wq_alloc", wq != NULL, 1);
    struct work_struct w0;
    memset(&w0, 0, sizeof(w0));
    w0.func = dummy_work_fn;
    check_eq("queue_work_first", queue_work(wq, &w0), 1);
    check_eq("queue_work_dup", queue_work(wq, &w0), 0);
    check_eq("cancel_work_ok", cancel_work(&w0), 1);
    check_eq("cancel_work_again", cancel_work(&w0), 0);
    destroy_workqueue(wq);

    destroy_parent_process(parent);
}

static void run_defect_repros(void)
{
    rt_reset();
    vsf_linux_process_t *parent = make_parent_process();

    /* P1: vsf_linux_create_process inherits ppid and gid from parent */
    parent->id.gid = 777;
    vsf_linux_process_t *child = vsf_linux_create_process(8192, 0, 0);
    check_eq("P1_ppid_is_parent_pid", (int)child->id.ppid, (int)parent->id.pid);
    check_eq("P1_gid_inherited", (int)child->id.gid, (int)parent->id.gid);
    g_defects_repro++;

    /* P2: vsf_linux_waitpid(pid > 0, &st, WNOHANG, true) returns 0 without asserting */
    vsf_linux_start_process(child);
    int st = 0;
    rt_set_assert_trap(true);
    pid_t wp_ret = vsf_linux_waitpid(child->id.pid, &st, WNOHANG, true);
    int wp_asserts = rt_get_assert_hits();
    rt_set_assert_trap(false);
    check_eq("P2_waitpid_wnohang_ret_0", (int)wp_ret, 0);
    check_eq("P2_waitpid_wnohang_no_assert", wp_asserts, 0);
    g_defects_repro++;

    /* P3: waitpid(-1, &st, WNOHANG) returns 0 without blocking on vsf_thread_wfe */
    pid_t child_pid = child->id.pid;
    vsf_linux_cleanup_process(child);
    child->working_dir = NULL;
    vsf_linux_thread_t *cthr = NULL;
    while (!vsf_dlist_is_empty(&child->thread_list)) {
        vsf_dlist_remove_head(vsf_linux_thread_t, thread_node, &child->thread_list, cthr);
        host_free(cthr);
    }
    rt_reset_wfe_count();
    vsf_linux_thread_t *cur_thr = vsf_linux_get_cur_thread();
    cur_thr->pid_exited = child_pid;
    pid_t wa_ret = waitpid(-1, &st, WNOHANG);
    int wfe_hits = rt_get_wfe_count();
    check_eq("P3_wait_any_wnohang_ret_0", (int)wa_ret, 0);
    check_eq("P3_wait_any_wnohang_no_wfe", wfe_hits, 0);
    g_defects_repro++;

    if (vsf_linux_get_process(child_pid) != NULL) {
        child->status = 0;
        vsf_linux_delete_process(child);
    }

    /* P4: sigprocmask(SIG_UNBLOCK) delivers pending unmasked signal & sigaction(NULL) is safe */
    struct sigaction qsa;
    memset(&qsa, 0, sizeof(qsa));
    check_eq("P4_sigaction_null_act", sigaction(SIGUSR2, NULL, &qsa), 0);
    check_eq("P4_sigaction_null_old_dfl", qsa.sa_handler == SIG_DFL, 1);

    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR2);
    sigprocmask(SIG_BLOCK, &set, NULL);
    kill(parent->id.pid, SIGUSR2);
    rt_reset_signal_log();
    sigprocmask(SIG_UNBLOCK, &set, NULL);
    bool now_unmasked = (parent->sig.mask.sig[0] & (1ULL << SIGUSR2)) == 0;
    check_eq("P4_unblock_delivers_pending", now_unmasked && rt_get_signal_count() == 1 && rt_get_last_signal() == SIGUSR2 - 1, 1);
    g_defects_repro++;

    /* P5: queue_delayed_work sets start_tick before sorted insertion */
    struct workqueue_struct *wq = alloc_workqueue("bugwq", 0, 0);
    struct delayed_work dw_early, dw_late;
    memset(&dw_early, 0, sizeof(dw_early));
    memset(&dw_late, 0, sizeof(dw_late));
    dw_early.work.func = dummy_work_fn;
    dw_late.work.func = dummy_work_fn;
    rt_set_systimer_tick(100);
    queue_delayed_work(wq, &dw_early, 10);
    queue_delayed_work(wq, &dw_late, 50);
    bool ordered = (dw_early.work.entry.next == &dw_late.work.entry) && (dw_early.start_tick < dw_late.start_tick);
    check_eq("P5_dwork_ordered_by_start_tick", ordered, 1);
    g_defects_repro++;
    cancel_delayed_work(&dw_early);
    cancel_delayed_work(&dw_late);

    /* P6: mod_delayed_work on unqueued dwork balances interrupt lock */
    struct delayed_work dw_fresh;
    memset(&dw_fresh, 0, sizeof(dw_fresh));
    dw_fresh.work.func = dummy_work_fn;
    rt_reset_irq_lock_depth();
    mod_delayed_work(wq, &dw_fresh, 5);
    int leaked_depth = rt_get_irq_lock_depth();
    check_eq("P6_mod_dwork_irq_lock_balanced", leaked_depth, 0);
    g_defects_repro++;
    cancel_delayed_work(&dw_fresh);
    destroy_workqueue(wq);

    /* P7: ida_alloc_range marks allocated bit and includes block offset */
    struct ida ida;
    memset(&ida, 0, sizeof(ida));
    int id0 = ida_alloc_range(&ida, 0, 10, GFP_KERNEL);
    int id1 = ida_alloc_range(&ida, 0, 10, GFP_KERNEL);
    int id64 = ida_alloc_range(&ida, 64, 70, GFP_KERNEL);
    int id65 = ida_alloc_range(&ida, 64, 70, GFP_KERNEL);
    check_eq("P7_ida_id0", id0, 0);
    check_eq("P7_ida_id1", id1, 1);
    check_eq("P7_ida_id64", id64, 64);
    check_eq("P7_ida_id65", id65, 65);
    g_defects_repro++;

    destroy_parent_process(parent);
}

int main(void)
{
    run_clean_diff();
    run_defect_repros();
    if (g_fails != 0) {
        printf("linux_proc_sig_diff FAILED (%d failures)\n", g_fails);
        return 1;
    }
    printf("linux_proc_sig_diff PASS (0 failures, %d defect fixes verified)\n", g_defects_repro);
    return 0;
}
