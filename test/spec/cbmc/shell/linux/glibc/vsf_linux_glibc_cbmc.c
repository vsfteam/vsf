/* @cbmc-json {"name": "vsf_linux_glibc", "group": "shell", "cfg_dir": "test/spec/cbmc/shell/linux/glibc/cfg", "sources": ["source/utilities/template/vsf_list.c"], "flags": ["-std=gnu11", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-D__LINUX__", "-D__CPU_X64__", "-Dstrtol=__wrap_strtol", "-Dstrtoll=__wrap_strtoll", "-Dstrtoul=__wrap_strtoul", "-Dstrtoull=__wrap_strtoull", "-Dstrtod=__wrap_strtod"], "unwind": 24, "lower_plooc": true, "mutants": [{"name": "revert_sem_timedwait_errno", "file": "source/shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c", "find": "            errno = ETIMEDOUT;\n            return -1;", "replace": "            return -ETIMEDOUT;"}, {"name": "revert_stdio_ftell_unget", "file": "source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdio.c", "find": "    if ((pos > 0) && (sfd->unget_buff != EOF)) {\n        pos--;\n    }", "replace": ""}, {"name": "revert_stdlib_clearenv_free", "file": "source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c", "find": "        __free_ex(process, process->__environ);", "replace": "        __free_ex(process, env);"}, {"name": "revert_pthread_abstime_zero", "file": "source/shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c", "find": "        if (now_tick >= due_tick) {\n            return 0;\n        }", "replace": "        if (now_tick >= due_tick) {\n            return -1;\n        }"}, {"name": "revert_pthread_rwlock_init_max0", "file": "source/shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c", "find": "    vsf_eda_sync_init(&rwlock->rdsync, 0, VSF_SYNC_MAX | VSF_SYNC_AUTO_RST);", "replace": "    vsf_eda_sync_init(&rwlock->rdsync, 0, VSF_SYNC_AUTO_RST);"}]} */
/* Direct-link CBMC bounded proof for PR #412 real source files:
 *   - source/shell/sys/linux/lib/glibc/vsf_linux_glibc_ctype.c
 *   - source/shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c
 *   - source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdio.c
 *   - source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c
 *   - source/shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"
#include <unistd.h>
#include <fcntl.h>
#include <spawn.h>
#define vsf_mutex_t vsf_sync_owner_t
#include <pthread.h>
#undef vsf_mutex_t
#define use_as__vsf_mutex_t use_as__vsf_sync_owner_t
#include <semaphore.h>
#include <simple_libc/stdio.h>
#include <simple_libc/stdlib.h>
#include <simple_libc/time.h>
#include <errno.h>

typedef struct __cbmc_blk_t {
    size_t size;
    uint8_t data[];
} __cbmc_blk_t;

static int __cbmc_errno = 0;
static struct timespec __cbmc_now = { .tv_sec = 10, .tv_nsec = 0 };
static vsf_eda_t __cbmc_eda1, __cbmc_eda2;
static vsf_eda_t *__cbmc_cur_eda = &__cbmc_eda1;
static vsf_linux_process_t __cbmc_proc;
static vsf_linux_thread_t __cbmc_thr;
static vsf_linux_thread_t *__cbmc_cur_thr = &__cbmc_thr;
static vsf_sync_reason_t __cbmc_sync_reason = VSF_SYNC_TIMEOUT;
static bool __cbmc_fail_alloc = false;
static size_t __cbmc_live_allocs = 0;

static vsf_linux_fd_t __cbmc_fd;
static vsf_linux_fd_priv_t __cbmc_fd_priv;
static const vsf_linux_fd_op_t __cbmc_fd_op = { .priv_size = sizeof(vsf_linux_fd_priv_t) };
static uint8_t __cbmc_file_buf[16];
static size_t __cbmc_file_len = 0;
static off64_t __cbmc_file_pos = 0;
static bool __cbmc_lseek_fail = false;

const vsf_linux_thread_op_t __vsf_linux_main_op = { .priv_size = 0 };

static struct _reent __cbmc_reent;
struct _reent * __vsf_linux_getreent(void) { return &__cbmc_reent; }
int * __vsf_linux_errno(void) { return &__cbmc_reent._errno; }
vsf_sched_lock_status_t vsf_eda_sched_lock(void) { return 0; }
void vsf_eda_sched_unlock(vsf_sched_lock_status_t orig) { (void)orig; }
vsf_gint_state_t vsf_disable_interrupt(void) { return 1; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t s) { return s; }
vsf_systimer_tick_t vsf_systimer_get_tick(void) { return 1000; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t us) { return (vsf_systimer_tick_t)us; }
vsf_eda_t * vsf_eda_get_cur(void) { return __cbmc_cur_eda; }
vsf_linux_process_t * vsf_linux_get_cur_process(void) { return &__cbmc_proc; }
vsf_linux_thread_t * vsf_linux_get_cur_thread(void) { return __cbmc_cur_thr; }
vsf_linux_thread_t * vsf_linux_get_thread(pid_t pid, int tid) { (void)pid; (void)tid; return __cbmc_cur_thr; }
vsf_linux_thread_t * vsf_linux_create_thread(vsf_linux_process_t *p, const vsf_linux_thread_op_t *op, int ss, void *st) { (void)p; (void)op; (void)ss; (void)st; return NULL; }
int vsf_linux_start_thread(vsf_linux_thread_t *t, vsf_prio_t pr) { (void)t; (void)pr; return 0; }
int vsf_linux_wait_thread(int tid, int *rv) { (void)tid; (void)rv; return 0; }
void vsf_linux_detach_thread(vsf_linux_thread_t *t) { (void)t; }
int vsf_linux_cancel_thread(int tid) { (void)tid; return 0; }
void vsf_thread_exit(void) {}
vsf_evt_t vsf_thread_wait(void) { return VSF_EVT_SYNC; }
void vsf_thread_wfe(vsf_evt_t e) { (void)e; }
vsf_err_t vsf_eda_post_evt(vsf_eda_t *e, vsf_evt_t ev) { (void)e; (void)ev; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *s, uint_fast16_t cur, uint_fast16_t max)
{
    s->cur_union.cur_value = cur;
    s->max_union.max_value = max;
    vsf_dlist_init(&s->pending_list);
    if (s->cur_union.bits.has_owner) {
        ((vsf_sync_owner_t *)s)->eda_owner = NULL;
    }
    return VSF_ERR_NONE;
}
void __vsf_eda_sync_pend(vsf_sync_t *sync, vsf_eda_t *eda, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    vsf_dlist_queue_enqueue(vsf_eda_t, pending_node, &sync->pending_list, eda);
}
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *s, vsf_timeout_tick_t timeout)
{
    if (s->cur_union.bits.cur > 0) {
        s->cur_union.bits.cur--;
        if (s->cur_union.bits.has_owner) {
            ((vsf_sync_owner_t *)s)->eda_owner = __cbmc_cur_eda;
        }
        return VSF_ERR_NONE;
    }
    (void)timeout;
    return VSF_ERR_NOT_READY;
}
vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *s, vsf_timeout_tick_t t, vsf_eda_t *e) { (void)e; return vsf_eda_sync_decrease(s, t); }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *s)
{
    if (s->cur_union.bits.has_owner) {
        ((vsf_sync_owner_t *)s)->eda_owner = NULL;
    }
    if (s->cur_union.bits.cur >= s->max_union.bits.max) {
        return VSF_ERR_OVERRUN;
    }
    vsf_eda_t *w = NULL;
    vsf_dlist_queue_dequeue(vsf_eda_t, pending_node, &s->pending_list, w);
    if (w == NULL) {
        s->cur_union.bits.cur++;
    }
    return VSF_ERR_NONE;
}
vsf_err_t vsf_eda_sync_increase_ex(vsf_sync_t *s, vsf_eda_t *e) { (void)e; return vsf_eda_sync_increase(s); }
void vsf_eda_sync_cancel(vsf_sync_t *s) { (void)s; }
vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *s, vsf_evt_t e) { (void)s; (void)e; return __cbmc_sync_reason; }
int clock_gettime(clockid_t id, struct timespec *tp) { (void)id; *tp = __cbmc_now; return 0; }

#undef malloc
#undef free
extern void *malloc(size_t);
extern void free(void *);

void * vsf_linux_process_heap_malloc(vsf_linux_process_t *p, size_t size)
{
    (void)p;
    if (__cbmc_fail_alloc) {
        return NULL;
    }
    __cbmc_blk_t *blk = (__cbmc_blk_t *)malloc(sizeof(__cbmc_blk_t) + size);
    __CPROVER_assume(blk != NULL);
    blk->size = size;
    __cbmc_live_allocs++;
    return blk->data;
}
void * vsf_linux_process_heap_malloc_aligned(vsf_linux_process_t *p, size_t size, size_t a) { (void)a; return vsf_linux_process_heap_malloc(p, size); }
void vsf_linux_process_heap_free(vsf_linux_process_t *p, void *ptr)
{
    (void)p;
    if (ptr != NULL) {
        __cbmc_blk_t *blk = (__cbmc_blk_t *)((uint8_t *)ptr - sizeof(__cbmc_blk_t));
        __CPROVER_assert(__cbmc_live_allocs > 0, "no invalid/double free");
        __cbmc_live_allocs--;
        free(blk);
    }
}
#define malloc                          VSF_LINUX_LIBC_WRAPPER(malloc)
#define free                            VSF_LINUX_LIBC_WRAPPER(free)
size_t vsf_linux_process_heap_size(vsf_linux_process_t *p, void *ptr)
{
    (void)p;
    __cbmc_blk_t *blk = (__cbmc_blk_t *)((uint8_t *)ptr - sizeof(__cbmc_blk_t));
    return blk->size;
}
void * vsf_heap_malloc_imp(uint_fast32_t size) { return vsf_linux_process_heap_malloc(NULL, size); }
void vsf_heap_free_imp(void *ptr) { vsf_linux_process_heap_free(NULL, ptr); }
uint_fast32_t vsf_heap_size(uint8_t *ptr) { return (uint_fast32_t)vsf_linux_process_heap_size(NULL, ptr); }
void * vsf_linux_malloc_res(size_t size) { return vsf_linux_process_heap_malloc(NULL, size); }
void vsf_linux_free_res(void *ptr) { vsf_linux_process_heap_free(NULL, ptr); }

vsf_linux_fd_t * vsf_linux_fd_get(int fd) { return (fd == __cbmc_fd.fd) ? &__cbmc_fd : NULL; }
int __vsf_linux_fd_close_ex(vsf_linux_process_t *p, int fd) { (void)p; (void)fd; return 0; }
int isatty(int fd) { (void)fd; return 0; }
int open(const char *p, int f, ...) { (void)p; (void)f; return -1; }
int close(int fd) { (void)fd; return 0; }
int unlink(const char *p) { (void)p; return 0; }
int mkdir(const char *p, mode_t m) { (void)p; (void)m; return 0; }
int vsf_linux_kill_process(pid_t pid, int sig) { (void)pid; (void)sig; return 0; }
void vsf_linux_exit_process(int s, bool _exit) { (void)s; (void)_exit; }
pid_t getpid(void) { return 1; }
int raise(int s) { (void)s; return 0; }
int posix_spawn(pid_t *p, const char *path, const posix_spawn_file_actions_t *a, const posix_spawnattr_t *at, char *const argv[], char *const envp[]) { (void)p; (void)path; (void)a; (void)at; (void)argv; (void)envp; return -1; }
pid_t waitpid(pid_t p, int *s, int o) { (void)p; (void)s; (void)o; return -1; }
int stat(const char *p, struct stat *b) { (void)p; (void)b; return -1; }
int fstat(int fd, struct stat *b) { (void)fd; (void)b; return -1; }
int getrandom(void *b, size_t l, unsigned int f) { (void)b; (void)l; (void)f; return 0; }
int vsf_linux_generate_path(char *o, int l, char *d, char *i) { (void)o; (void)l; (void)d; (void)i; return 0; }
int vsf_linux_fs_get_executable(const char *p, vsf_linux_main_entry_t *e) { (void)p; (void)e; return -1; }
void vsf_linux_trigger_init(vsf_linux_trigger_t *t) { (void)t; }
int vsf_linux_trigger_pend(vsf_linux_trigger_t *t, vsf_timeout_tick_t to) { (void)t; (void)to; return 0; }
int vsf_linux_trigger_signal(vsf_linux_trigger_t *t, int s) { (void)t; (void)s; return 0; }
int vsnprintf(char *b, size_t s, const char *f, va_list ap) { (void)f; (void)ap; if (s) b[0] = '\0'; return 0; }
int snprintf(char *b, size_t s, const char *f, ...) { (void)f; if (s) b[0] = '\0'; return 0; }
int vsscanf(const char *s, const char *f, va_list ap) { (void)s; (void)f; (void)ap; return 0; }
ssize_t write(int fd, const void *buf, size_t cnt) { (void)fd; (void)buf; return (ssize_t)cnt; }
ssize_t read(int fd, void *buf, size_t cnt)
{
    if ((fd != __cbmc_fd.fd) || ((size_t)__cbmc_file_pos >= __cbmc_file_len)) {
        return 0;
    }
    size_t avail = __cbmc_file_len - (size_t)__cbmc_file_pos;
    if (cnt > avail) cnt = avail;
    memcpy(buf, __cbmc_file_buf + __cbmc_file_pos, cnt);
    __cbmc_file_pos += (off64_t)cnt;
    return (ssize_t)cnt;
}
off64_t lseek64(int fd, off64_t off, int whence)
{
    if (__cbmc_lseek_fail || (fd != __cbmc_fd.fd)) {
        return -1;
    }
    off64_t npos = __cbmc_file_pos;
    if (whence == SEEK_SET) npos = off;
    else if (whence == SEEK_CUR) npos += off;
    else if (whence == SEEK_END) npos = (off64_t)__cbmc_file_len + off;
    if (npos < 0) return -1;
    __cbmc_file_pos = npos;
    return npos;
}
off_t lseek(int fd, off_t off, int whence) { return (off_t)lseek64(fd, (off64_t)off, whence); }

#include "shell/sys/linux/lib/glibc/vsf_linux_glibc_ctype.c"
#include "shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c"
#include "shell/sys/linux/lib/glibc/vsf_linux_glibc_stdio.c"
#include "shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c"
#include "shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c"

static void __cbmc_verify_sem(void)
{
    sem_t sem;
    sem_init(&sem, 0, 0);
    struct timespec past = { .tv_sec = 5, .tv_nsec = 0 };
    errno = 0;
    int rc = sem_timedwait(&sem, &past);
    __CPROVER_assert(rc == -1 && errno == ETIMEDOUT, "expired sem_timedwait sets errno");

    struct timespec future = { .tv_sec = 20, .tv_nsec = 0 };
    __cbmc_sync_reason = VSF_SYNC_TIMEOUT;
    errno = 0;
    rc = sem_timedwait(&sem, &future);
    __CPROVER_assert(rc == -1 && errno == ETIMEDOUT, "timeout sem_timedwait sets errno");
}

static void __cbmc_verify_stdio(void)
{
    memcpy(__cbmc_file_buf, "ABCD", 4);
    __cbmc_file_len = 4;
    __cbmc_file_pos = 2;
    __cbmc_lseek_fail = false;
    __cbmc_fd.fd = 3;
    __cbmc_fd.unget_buff = EOF;
    __cbmc_fd.op = &__cbmc_fd_op;
    __cbmc_fd.priv = &__cbmc_fd_priv;
    FILE *f = (FILE *)&__cbmc_fd;

    __CPROVER_assert(ftello64(f) == 2, "ftell before ungetc");
    __CPROVER_assert(ungetc('X', f) == 'X', "ungetc ok");
    __CPROVER_assert(ftello64(f) == 1, "ftell accounts for ungetc");
    __CPROVER_assert(fseeko64(f, 1, SEEK_CUR) == 0, "fseek SEEK_CUR ok");
    __CPROVER_assert(__cbmc_fd.unget_buff == EOF && ftello64(f) == 2, "fseek clears unget and adjusts");

    ungetc('Z', f);
    __cbmc_lseek_fail = true;
    __CPROVER_assert(fseeko64(f, 0, SEEK_CUR) == -1 && __cbmc_fd.unget_buff == 'Z', "failed fseek keeps unget");
    __cbmc_lseek_fail = false;
}

static void __cbmc_verify_stdlib(void)
{
    size_t base = __cbmc_live_allocs;
    uint8_t *p = (uint8_t *)malloc(8);
    __CPROVER_assert(p != NULL, "malloc ok");
    p[0] = 0x5Au;
    __cbmc_fail_alloc = true;
    void *p2 = realloc(p, 64);
    __cbmc_fail_alloc = false;
    __CPROVER_assert(p2 == NULL && p[0] == 0x5Au && __cbmc_live_allocs == base + 1, "realloc OOM preserves ptr");
    free(p);
    __CPROVER_assert(__cbmc_live_allocs == base, "free zero leak");

    char *end = NULL;
    errno = 0;
    long long v = strtoll("-9223372036854775808", &end, 10);
    __CPROVER_assert(v == LLONG_MIN && errno == 0 && *end == '\0', "LLONG_MIN exact");

    errno = 0;
    long lv = strtol("99999999999999999999", &end, 10);
    __CPROVER_assert(lv == LONG_MAX && errno == ERANGE, "strtol overflow ERANGE");

    __CPROVER_assert(__setenv_ex(&__cbmc_proc, "K", "V", 1) == 0, "setenv ok");
    __CPROVER_assert(__clearenv_ex(&__cbmc_proc) == 0 && __cbmc_proc.__environ == NULL, "clearenv ok");
    __CPROVER_assert(__cbmc_live_allocs == base, "clearenv zero leak");
}

static void __cbmc_verify_pthread(void)
{
    pthread_mutex_t mtx;
    pthread_mutex_init(&mtx, NULL);
    mtx.eda_owner = &__cbmc_eda2;
    mtx.cur_union.bits.cur = 0;
    struct timespec past = { .tv_sec = 5, .tv_nsec = 0 };
    __cbmc_sync_reason = VSF_SYNC_GET;
    __CPROVER_assert(pthread_mutex_timedlock(&mtx, &past) == ETIMEDOUT, "expired mutex timedlock returns ETIMEDOUT");

    pthread_rwlock_t rw;
    pthread_rwlock_init(&rw, NULL);
    __CPROVER_assert(rw.rdsync.max_union.bits.max > 0u && rw.wrsync.max_union.bits.max > 0u, "rwlock sync max > 0");
    __cbmc_cur_eda = &__cbmc_eda1;
    __CPROVER_assert(pthread_rwlock_wrlock(&rw) == 0, "wrlock ok");
    vsf_dlist_queue_enqueue(vsf_eda_t, pending_node, &rw.wrsync.pending_list, &__cbmc_eda2);
    rw.wrpend = 1;
    __CPROVER_assert(pthread_rwlock_unlock(&rw) == 0, "unlock ok");
    __CPROVER_assert(vsf_dlist_is_empty(&rw.wrsync.pending_list), "waiter dequeued on unlock");
    __CPROVER_assert(!vsf_dlist_is_in(vsf_eda_t, pending_node, &rw.wrlist, &__cbmc_eda1), "unlocker not re-enqueued");
}

int main(void)
{
    __cbmc_verify_sem();
    __cbmc_verify_stdio();
    __cbmc_verify_stdlib();
    __cbmc_verify_pthread();
    return 0;
}
