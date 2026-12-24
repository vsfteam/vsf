/* @cbmc-json {"name": "vsf_linux_proc_sig", "group": "shell", "cfg_dir": "test/spec/cbmc/shell/linux/proc_sig/cfg", "sources": ["source/utilities/template/vsf_list.c"], "flags": ["-std=gnu11", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-Dstrlcpy=__wrap_strlcpy", "-Dstrscpy=__wrap_strscpy"], "unwind": 66, "flatten_plooc": true, "mutants": [{"name": "revert_ppid", "file": "source/shell/sys/linux/vsf_linux.c", "find": "process->id.ppid = cur_process->id.pid;", "replace": "((void)0);"}, {"name": "revert_gid", "file": "source/shell/sys/linux/vsf_linux.c", "find": "process->id.gid = cur_process->id.gid;", "replace": "((void)0);"}, {"name": "revert_pipe2_nonblock", "file": "source/shell/sys/linux/vsf_linux.c", "find": "fcntl(pipefd[0], F_SETFL, fcntl(pipefd[0], F_GETFL) | O_NONBLOCK);", "replace": "fcntl(pipefd[0], F_SETFD, O_NONBLOCK);"}, {"name": "revert_sigaction_null_act", "file": "source/shell/sys/linux/vsf_linux.c", "find": "    if (act != NULL) {", "replace": "    if (1) {"}, {"name": "revert_waitpid_wnohang_any", "file": "source/shell/sys/linux/vsf_linux.c", "find": "            if (!child_pgid && (_->status & PID_STATUS_RUNNING)) {\n                child_pgid = _->id.gid;\n            }\n        }\n        if (options & WNOHANG) {", "replace": "            if (!child_pgid && (_->status & PID_STATUS_RUNNING)) {\n                child_pgid = _->id.gid;\n            }\n        }\n        if (0 && (options & WNOHANG)) {"}, {"name": "revert_waitpid_wnohang_pid", "file": "source/shell/sys/linux/vsf_linux.c", "find": "    if (options & ~WNOHANG) {", "replace": "    if (options != 0) {"}, {"name": "revert_sigprocmask_deliver", "file": "source/shell/sys/linux/vsf_linux.c", "find": "        if (((how == SIG_UNBLOCK) || (how == SIG_SETMASK)) && (deliverable != 0)) {", "replace": "        if (0 && ((how == SIG_UNBLOCK) || (how == SIG_SETMASK)) && (deliverable != 0)) {"}]} */

/* Direct-link CBMC proof for real source/shell/sys/linux/vsf_linux.c (PR #413). */

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/*============================ MINIMAL KERNEL/FS STUBS =======================*/

static vsf_eda_t *s_cur_eda = NULL;
static int s_fd_flags[8];
static int s_fl_flags[8];
static uint32_t s_sig_deliver_cnt = 0;
static int s_last_sig_idx = -1;
static bool s_wfe_called = false;
static bool s_disallow_wfe = false;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t orig) { (void)orig; }
vsf_systimer_tick_t vsf_systimer_get(void) { return 1000; }
vsf_systimer_tick_t vsf_systimer_get_tick(void) { return 1000; }
bool vsf_systimer_is_due(vsf_systimer_tick_t due) { return 1000 >= due; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return ms; }
vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t us) { return us; }
vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t t) { return t; }
vsf_systimer_tick_t vsf_systimer_tick_to_us(vsf_systimer_tick_t t) { return t; }
void vsf_arch_shutdown(void) {}
void vsf_arch_reset(void) {}

static vsf_linux_process_t s_alloc_proc;
static vsf_linux_sig_handler_t s_alloc_sig[2];
static uint8_t s_alloc_sig_idx = 0;
static char s_alloc_cwd[8];
static uint8_t s_alloc_misc[4][128] __attribute__((aligned(8)));
static uint8_t s_alloc_misc_idx = 0;

static void * __cbmc_alloc(size_t sz)
{
    if (sz >= sizeof(vsf_linux_process_t)) {
        return &s_alloc_proc;
    }
    if ((sz == sizeof(vsf_linux_sig_handler_t)) && (s_alloc_sig_idx < 2)) {
        return &s_alloc_sig[s_alloc_sig_idx++];
    }
    return (s_alloc_misc_idx < 4) ? s_alloc_misc[s_alloc_misc_idx++] : NULL;
}

void * __vsf_heap_malloc_aligned(vsf_heap_t *h, uint_fast32_t sz, uint_fast32_t a) { (void)h; (void)a; return __cbmc_alloc(sz); }
void * __vsf_heap_malloc_aligned_imp(vsf_heap_t *h, uint_fast32_t sz, uint_fast32_t a) { return __vsf_heap_malloc_aligned(h, sz, a); }
void * vsf_heap_malloc_aligned_imp(uint_fast32_t sz, uint_fast32_t a) { (void)a; return __cbmc_alloc(sz); }
void * vsf_heap_malloc_imp(uint_fast32_t sz) { return __cbmc_alloc(sz); }
void * __vsf_heap_realloc_aligned_imp(vsf_heap_t *h, void *p, uint_fast32_t sz, uint_fast32_t a) { (void)h; (void)p; (void)a; return __cbmc_alloc(sz); }
void * __vsf_heap_realloc_aligned(vsf_heap_t *h, void *p, uint_fast32_t sz, uint_fast32_t a) { return __vsf_heap_realloc_aligned_imp(h, p, sz, a); }
void * vsf_heap_realloc_aligned_imp(void *p, uint_fast32_t sz, uint_fast32_t a) { (void)p; (void)a; return __cbmc_alloc(sz); }
void __vsf_heap_free_imp(vsf_heap_t *h, void *p) { (void)h; (void)p; }
void __vsf_heap_free(vsf_heap_t *h, void *p) { (void)h; (void)p; }
void vsf_heap_free_imp(void *p) { (void)p; }
void __vsf_heap_init(vsf_heap_t *h) { (void)h; }
void __vsf_heap_add_buffer(vsf_heap_t *h, uint8_t *b, uint_fast32_t s) { (void)h; (void)b; (void)s; }
void __vsf_heap_statistics(vsf_heap_t *h, vsf_heap_statistics_t *s) { (void)h; if (s) { s->all_size = 65536; s->used_size = 1024; } }
void vsf_heap_statistics(vsf_heap_statistics_t *s) { __vsf_heap_statistics(NULL, s); }

vsf_eda_t * vsf_eda_get_cur(void) { return s_cur_eda; }
vsf_err_t __vsf_eda_init(vsf_eda_t *eda, vsf_prio_t pri, vsf_eda_feature_t f) { (void)eda; (void)pri; (void)f; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_evt(vsf_eda_t *eda, vsf_evt_t evt) { (void)eda; (void)evt; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *eda, void *msg) { (void)eda; (void)msg; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *s, uint_fast16_t cur, uint_fast16_t max) { (void)s; (void)cur; (void)max; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *s) { (void)s; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase_ex(vsf_sync_t *s, vsf_eda_t *e) { (void)s; (void)e; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *s, vsf_timeout_tick_t t) { (void)s; (void)t; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *s, vsf_timeout_tick_t t, vsf_eda_t *e) { (void)s; (void)t; (void)e; return VSF_ERR_NONE; }
void vsf_eda_sync_cancel(vsf_sync_t *s) { (void)s; }
vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t t) { (void)t; return VSF_ERR_NONE; }
vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *e, vsf_systimer_tick_t t) { (void)e; (void)t; return VSF_ERR_NONE; }
vsf_err_t vsf_teda_cancel_timer(void) { return VSF_ERR_NONE; }
vsf_err_t vsf_teda_cancel_timer_ex(vsf_teda_t *e) { (void)e; return VSF_ERR_NONE; }
vsf_err_t vsf_callback_timer_add(vsf_callback_timer_t *t, vsf_systimer_tick_t d) { (void)t; (void)d; return VSF_ERR_NONE; }
vsf_err_t vsf_callback_timer_remove(vsf_callback_timer_t *t) { (void)t; return VSF_ERR_NONE; }
vsf_err_t vsf_thread_start(vsf_thread_t *t, vsf_thread_cb_t *cb, vsf_prio_t p) { (void)t; (void)cb; (void)p; return VSF_ERR_NONE; }
vsf_evt_t vsf_thread_wait(void) { s_wfe_called = true; return VSF_EVT_USER; }
void vsf_thread_wfe(vsf_evt_t evt)
{
    (void)evt;
    s_wfe_called = true;
    __CPROVER_assert(!s_disallow_wfe, "WNOHANG must not block in vsf_thread_wfe");
    __CPROVER_assume(!s_disallow_wfe);
}
void vsf_thread_delay(vsf_systimer_tick_t t) { (void)t; }
void vsf_thread_ret(void) {}
vsf_sync_reason_t __vsf_thread_wait_for_sync(vsf_sync_t *s, vsf_timeout_tick_t t) { (void)s; (void)t; return VSF_SYNC_GET; }
vsf_err_t vsf_thread_signal(vsf_thread_t *thread, int sig)
{
    (void)thread;
    s_sig_deliver_cnt++;
    s_last_sig_idx = sig;
    return VSF_ERR_NONE;
}
void vsf_thread_sendmsg(vsf_thread_t *t, void *m) { (void)t; (void)m; }

static vsf_linux_fd_t s_pipe_rx_fd = { .fd = 3 };
static vsf_linux_fd_t s_pipe_tx_fd = { .fd = 4 };
static vsf_linux_pipe_priv_t s_pipe_rx_priv;
static vsf_linux_pipe_priv_t s_pipe_tx_priv;

vsf_linux_fd_t * vsf_linux_rx_pipe(vsf_queue_stream_t *q)
{
    (void)q;
    s_fd_flags[3] = 0;
    s_fl_flags[3] = O_RDONLY;
    s_pipe_rx_fd.fd = 3;
    s_pipe_rx_fd.priv = &s_pipe_rx_priv.use_as__vsf_linux_fd_priv_t;
    return &s_pipe_rx_fd;
}

vsf_linux_fd_t * vsf_linux_tx_pipe(vsf_linux_pipe_priv_t *priv_rx)
{
    (void)priv_rx;
    s_fd_flags[4] = 0;
    s_fl_flags[4] = O_WRONLY;
    s_pipe_tx_fd.fd = 4;
    s_pipe_tx_fd.priv = &s_pipe_tx_priv.use_as__vsf_linux_fd_priv_t;
    return &s_pipe_tx_fd;
}

int __wrap_fcntl(int fd, int cmd, ...)
{
    va_list ap;
    va_start(ap, cmd);
    int arg = 0;
    if ((cmd == F_SETFD) || (cmd == F_SETFL)) {
        arg = va_arg(ap, int);
    }
    va_end(ap);
    if (fd < 0 || fd >= 8) {
        return -1;
    }
    switch (cmd) {
    case F_GETFD: return s_fd_flags[fd];
    case F_SETFD: s_fd_flags[fd] = arg; return 0;
    case F_GETFL: return s_fl_flags[fd];
    case F_SETFL: s_fl_flags[fd] = arg; return 0;
    default: return -1;
    }
}

void __vsf_linux_fs_init(void) {}
void __vsf_linux_fs_close_do(vsf_linux_fd_t *sfd) { (void)sfd; }
int __vsf_linux_fs_open_root(vsf_linux_process_t *p) { (void)p; return 0; }
int __wrap_open(const char *p, int f, ...) { (void)p; (void)f; return -1; }
int __wrap_close(int fd) { (void)fd; return 0; }
ssize_t __wrap_read(int fd, void *b, size_t c) { (void)fd; (void)b; (void)c; return -1; }
ssize_t __wrap_write(int fd, const void *b, size_t c) { (void)fd; (void)b; (void)c; return -1; }
int __wrap_stat(const char *p, struct stat *b) { (void)p; (void)b; return -1; }
int __wrap_fstat(int fd, struct stat *b) { (void)fd; (void)b; return -1; }
vsf_linux_fd_t * __vsf_linux_fd_get_ex(vsf_linux_process_t *p, int fd) { (void)p; (void)fd; return NULL; }
vsf_linux_fd_t * vsf_linux_fd_get(int fd) { (void)fd; return NULL; }
int __vsf_linux_fd_create_ex(vsf_linux_process_t *p, vsf_linux_fd_t **s, const vsf_linux_fd_op_t *o, int d, vsf_linux_fd_priv_t *pr)
{
    (void)p; (void)s; (void)o; (void)d; (void)pr; return -1;
}
void __vsf_linux_fd_delete_ex(vsf_linux_process_t *p, int fd) { (void)p; (void)fd; }
vsf_linux_fd_t * vsf_linux_stream(vsf_stream_t *r, vsf_stream_t *t) { (void)r; (void)t; return NULL; }
void vsf_linux_fd_set_status(vsf_linux_fd_priv_t *p, short s, vsf_protect_t o) { (void)p; (void)s; (void)o; }
void vsf_linux_fd_clear_status(vsf_linux_fd_priv_t *p, short s, vsf_protect_t o) { (void)p; (void)s; (void)o; }
void vsf_linux_fd_set_events(vsf_linux_fd_priv_t *p, short e, vsf_protect_t o) { (void)p; (void)e; (void)o; }
int vsf_linux_fs_bind_target_ex(const char *p, void *t, const vsf_linux_fd_op_t *o, vsf_param_eda_evthandler_t r, vsf_param_eda_evthandler_t w, uint_fast32_t f, uint64_t sz) { (void)p; (void)t; (void)o; (void)r; (void)w; (void)f; (void)sz; return 0; }
void vsf_linux_glibc_init(void) {}
int __wrap_vsnprintf(char *s, size_t n, const char *f, va_list a) { (void)s; (void)n; (void)f; (void)a; return 0; }
int __wrap_snprintf(char *s, size_t n, const char *f, ...) { (void)s; (void)n; (void)f; return 0; }
int __wrap_printf(const char *f, ...) { (void)f; return 0; }
int __wrap_fprintf(FILE *st, const char *f, ...) { (void)st; (void)f; return 0; }
void * __wrap_malloc(size_t s) { return __cbmc_alloc(s); }
void * __wrap_calloc(size_t n, size_t s) { return __cbmc_alloc(n * s); }
void * __wrap_realloc(void *p, size_t s) { (void)p; return __cbmc_alloc(s); }
void __wrap_free(void *p) { (void)p; }
char * __wrap_strdup(const char *s)
{
    if (s == NULL) { return NULL; }
    s_alloc_cwd[0] = s[0];
    s_alloc_cwd[1] = '\0';
    return s_alloc_cwd;
}
void vk_fs_init(void) {}
vsf_err_t vk_file_close(vk_file_t *f) { (void)f; return VSF_ERR_NONE; }
char * vk_file_getname(vk_file_t *f) { (void)f; return ""; }

#include "shell/sys/linux/vsf_linux.c"

/*============================ VERIFICATION HARNESS ==========================*/

static int __nondet_int(void)
{
    int v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __dummy_handler(int sig) { (void)sig; }

static void __init_root_proc(vsf_linux_process_t *proc, vsf_linux_thread_t *thr, pid_t pid, pid_t gid)
{
    vsf_dlist_init(&__vsf_linux.process_list);
    vsf_dlist_init(&proc->thread_list);
    vsf_dlist_init(&proc->child_list);
    vsf_dlist_init(&proc->sig.handler_list);
    proc->id.pid = pid;
    proc->id.gid = gid;
    proc->working_dir = "/";
    thr->process = proc;
    thr->flag.feature.is_stack_owner = 1;
    thr->on_terminate = (vsf_eda_on_terminate_t)vsf_linux_thread_on_terminate;
    vsf_dlist_add_to_tail(vsf_linux_thread_t, thread_node, &proc->thread_list, thr);
    vsf_dlist_add_to_tail(vsf_linux_process_t, process_node, &__vsf_linux.process_list, proc);
    s_cur_eda = &thr->use_as__vsf_eda_t;
}

static void verify_create_process_ids(vsf_linux_process_t *root)
{
    vsf_linux_process_t *child = vsf_linux_create_process(0, 0, 0);
    __CPROVER_assume(child != NULL);
    __CPROVER_assert(child->id.ppid == root->id.pid, "child ppid equals parent pid");
    __CPROVER_assert(child->id.gid == root->id.gid, "child gid equals parent gid");
}

static void verify_pipe2_flags(void)
{
    int fds[2] = { -1, -1 };
    int rc = pipe2(fds, O_NONBLOCK | O_CLOEXEC);
    __CPROVER_assert(rc == 0, "pipe2 succeeds");
    __CPROVER_assert((s_fl_flags[fds[0]] & O_NONBLOCK) != 0, "pipe2 sets O_NONBLOCK in F_SETFL rd");
    __CPROVER_assert((s_fl_flags[fds[1]] & O_NONBLOCK) != 0, "pipe2 sets O_NONBLOCK in F_SETFL wr");
    __CPROVER_assert((s_fd_flags[fds[0]] & FD_CLOEXEC) != 0, "pipe2 preserves FD_CLOEXEC");
    __CPROVER_assert((s_fd_flags[fds[0]] & O_NONBLOCK) == 0, "pipe2 does not put O_NONBLOCK in F_SETFD");
}

static void verify_sigaction_null_act(vsf_linux_process_t *root)
{
    struct sigaction oldact;
    oldact.sa_handler = __dummy_handler;
    oldact.sa_flags = 0x5A;
    int rc = sigaction(SIGUSR1, NULL, &oldact);
    __CPROVER_assert(rc == 0, "sigaction(NULL act) succeeds");
    __CPROVER_assert(oldact.sa_handler == SIG_DFL, "unregistered handler reports SIG_DFL");
    __CPROVER_assert(oldact.sa_flags == 0, "unregistered flags zeroed");
    __CPROVER_assert(vsf_dlist_is_empty(&root->sig.handler_list), "query does not allocate handler");

    struct sigaction act = { 0 };
    act.sa_handler = __dummy_handler;
    act.sa_flags = SA_RESTART;
    __CPROVER_assert(sigaction(SIGUSR1, &act, &oldact) == 0, "sigaction install succeeds");
    struct sigaction q = { 0 };
    __CPROVER_assert(sigaction(SIGUSR1, NULL, &q) == 0, "sigaction re-query succeeds");
    __CPROVER_assert(q.sa_handler == __dummy_handler, "re-query matches installed handler");
}

static void verify_waitpid_wnohang(vsf_linux_process_t *root)
{
    static vsf_linux_process_t child;
    child.id.pid = root->id.pid + 1;
    child.id.ppid = root->id.pid;
    child.parent_process = root;
    child.status = PID_STATUS_RUNNING;
    vsf_dlist_add_to_tail(vsf_linux_process_t, child_node, &root->child_list, &child);
    vsf_dlist_add_to_tail(vsf_linux_process_t, process_node, &__vsf_linux.process_list, &child);

    int status = -1;
    s_wfe_called = false;
    s_disallow_wfe = true;
    pid_t r_any = vsf_linux_waitpid(-1, &status, WNOHANG, true);
    __CPROVER_assert(r_any == 0, "waitpid(-1, WNOHANG) returns 0 for running child");
    __CPROVER_assert(!s_wfe_called, "waitpid(-1, WNOHANG) does not block");

    pid_t r_pid = vsf_linux_waitpid(child.id.pid, &status, WNOHANG, true);
    __CPROVER_assert(r_pid == 0, "waitpid(cpid, WNOHANG) returns 0 for running child");
    __CPROVER_assert(!s_wfe_called, "waitpid(cpid, WNOHANG) does not block");
    s_disallow_wfe = false;
}

static void verify_sigprocmask_deliver(vsf_linux_process_t *root)
{
    int sig = __nondet_int();
    __CPROVER_assume(sig >= 1 && sig <= 30);

    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, sig);
    __CPROVER_assert(sigprocmask(SIG_BLOCK, &set, NULL) == 0, "SIG_BLOCK succeeds");
    root->sig.pending.sig[0] = (1ULL << sig);
    s_sig_deliver_cnt = 0;
    s_last_sig_idx = -1;

    __CPROVER_assert(sigprocmask(SIG_UNBLOCK, &set, NULL) == 0, "SIG_UNBLOCK succeeds");
    __CPROVER_assert(s_sig_deliver_cnt == 1u, "unblocking delivers pending signal");
    __CPROVER_assert(s_last_sig_idx == sig - 1, "delivered signal index matches");
}

int main(void)
{
    static vsf_linux_process_t root;
    static vsf_linux_thread_t root_thr;
    pid_t pid = __nondet_int();
    pid_t gid = __nondet_int();
    __CPROVER_assume(pid >= 1 && pid <= 100);
    __CPROVER_assume(gid >= 1 && gid <= 100);
    __init_root_proc(&root, &root_thr, pid, gid);

    int branch = __nondet_int();
    if (branch == 0) {
        verify_create_process_ids(&root);
    } else if (branch == 1) {
        verify_pipe2_flags();
    } else if (branch == 2) {
        verify_sigaction_null_act(&root);
    } else if (branch == 3) {
        verify_waitpid_wnohang(&root);
    } else {
        verify_sigprocmask_deliver(&root);
    }
    return 0;
}
