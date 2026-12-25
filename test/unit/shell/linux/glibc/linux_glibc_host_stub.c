/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"

#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <spawn.h>
#include <byteswap.h>
#include <simple_libc/stdio.h>
#include <simple_libc/stdlib.h>
#include <simple_libc/time.h>
#include <errno.h>
#include <setjmp.h>
#include <stdarg.h>
#include <string.h>

extern _Noreturn void vsf_linux_glibc_host_abort(void);
extern _Noreturn void vsf_linux_glibc_host_trap_jump(int code);

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct __glibc_test_blk_t {
    size_t size;
    uint8_t data[];
} __glibc_test_blk_t;

/*============================ PROTOTYPES ====================================*/

extern void * vsf_linux_glibc_host_malloc(size_t size);
extern void * vsf_linux_glibc_host_realloc(void *ptr, size_t size);
extern void vsf_linux_glibc_host_free(void *ptr);
extern int vsf_linux_glibc_host_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);

/*============================ LOCAL VARIABLES ===============================*/

static uint32_t __s_sched_depth = 0;
static int __s_errno = 0;
static vsf_systimer_tick_t __s_tick = 1000;
static struct timespec __s_now = { .tv_sec = 10, .tv_nsec = 0 };

static vsf_eda_t __s_default_eda;
static vsf_eda_t *__s_cur_eda = &__s_default_eda;
static vsf_linux_process_t __s_cur_process;
static vsf_linux_thread_t __s_default_thread;
static vsf_linux_thread_t *__s_cur_thread = &__s_default_thread;
static vsf_linux_thread_t *__s_last_created_thread = NULL;

static vsf_sync_reason_t __s_next_sync_reason = VSF_SYNC_GET;
static bool __s_force_mutex_pend = false;
static bool __s_fail_next_alloc = false;
static size_t __s_live_allocs = 0;

static bool __s_trap_enabled = false;
static int __s_exit_called = 0;
static int __s_exit_code = 0;

/* Mock fd table for stdio ungetc/fseek/ftell/fgets tests */
static vsf_linux_fd_t __s_mock_fds[8];
static uint8_t __s_mock_file_buf[64];
static size_t __s_mock_file_len = 0;
static off64_t __s_mock_file_pos = 0;
static bool __s_mock_lseek_fail = false;
static vsf_linux_fd_priv_t __s_mock_fd_priv;
static const vsf_linux_fd_op_t __s_mock_fd_op = { .priv_size = sizeof(vsf_linux_fd_priv_t) };

const vsf_linux_thread_op_t __vsf_linux_main_op = {
    .priv_size = 0,
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

void vsf_linux_glibc_test_reset(void)
{
    __s_sched_depth = 0;
    __s_errno = 0;
    __s_tick = 1000;
    __s_now.tv_sec = 10;
    __s_now.tv_nsec = 0;
    memset(&__s_default_eda, 0, sizeof(__s_default_eda));
    __s_cur_eda = &__s_default_eda;
    memset(&__s_cur_process, 0, sizeof(__s_cur_process));
    vsf_dlist_init(&__s_cur_process.thread_list);
    memset(&__s_default_thread, 0, sizeof(__s_default_thread));
    __s_default_thread.process = &__s_cur_process;
    __s_cur_thread = &__s_default_thread;
    __s_next_sync_reason = VSF_SYNC_GET;
    __s_force_mutex_pend = false;
    __s_fail_next_alloc = false;
    __s_trap_enabled = false;
    __s_exit_called = 0;
    __s_exit_code = 0;
    __s_mock_lseek_fail = false;
    memset(__s_mock_fds, 0, sizeof(__s_mock_fds));
}

void vsf_linux_glibc_test_set_cur_eda(vsf_eda_t *eda)
{
    __s_cur_eda = eda;
}

void vsf_linux_glibc_test_set_cur_thread(vsf_linux_thread_t *thread)
{
    __s_cur_thread = thread;
}

vsf_linux_thread_t * vsf_linux_glibc_test_get_last_created_thread(void)
{
    return __s_last_created_thread;
}

vsf_linux_process_t * vsf_linux_glibc_test_get_process(void)
{
    return &__s_cur_process;
}

void vsf_linux_glibc_test_set_sync_behavior(bool force_mutex_pend, vsf_sync_reason_t reason)
{
    __s_force_mutex_pend = force_mutex_pend;
    __s_next_sync_reason = reason;
}

void vsf_linux_glibc_test_set_fail_next_alloc(bool fail)
{
    __s_fail_next_alloc = fail;
}

void vsf_linux_glibc_test_reset_live_allocs(void)
{
    __s_live_allocs = 0;
}

size_t vsf_linux_glibc_test_get_live_allocs(void)
{
    return __s_live_allocs;
}

void vsf_linux_glibc_test_enable_trap(bool enable)
{
    __s_trap_enabled = enable;
    if (enable) {
        __s_exit_called = 0;
    }
}

int vsf_linux_glibc_test_was_exit_called(int *code_out)
{
    if (code_out != NULL) {
        *code_out = __s_exit_code;
    }
    return __s_exit_called;
}

FILE * vsf_linux_glibc_test_setup_mem_file(int fd, const void *data, size_t len)
{
    VSF_LINUX_ASSERT((fd >= 0) && (fd < 8) && (len <= sizeof(__s_mock_file_buf)));
    memcpy(__s_mock_file_buf, data, len);
    __s_mock_file_len = len;
    __s_mock_file_pos = 0;
    __s_mock_lseek_fail = false;
    memset(&__s_mock_fds[fd], 0, sizeof(__s_mock_fds[fd]));
    memset(&__s_mock_fd_priv, 0, sizeof(__s_mock_fd_priv));
    __s_mock_fds[fd].fd = fd;
    __s_mock_fds[fd].op = &__s_mock_fd_op;
    __s_mock_fds[fd].priv = &__s_mock_fd_priv;
    __s_mock_fds[fd].unget_buff = EOF;
    return (FILE *)&__s_mock_fds[fd];
}

void vsf_linux_glibc_test_set_lseek_fail(bool fail)
{
    __s_mock_lseek_fail = fail;
}

/* --- Arch / systimer stubs --- */

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return (vsf_sched_lock_status_t)__s_sched_depth++; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t origlevel) { __s_sched_depth = (uint32_t)origlevel; }
vsf_systimer_tick_t vsf_systimer_get(void) { return __s_tick; }
vsf_systimer_tick_t vsf_systimer_get_tick(void) { return __s_tick; }
bool vsf_systimer_is_due(vsf_systimer_tick_t due) { return __s_tick >= due; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms) { return (vsf_systimer_tick_t)time_ms; }
vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us) { return (vsf_systimer_tick_t)time_us; }
vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick) { return tick; }
vsf_systimer_tick_t vsf_systimer_tick_to_us(vsf_systimer_tick_t tick) { return tick; }

/* --- Heap stubs --- */

void * __vsf_heap_malloc_aligned_imp(vsf_heap_t *heap, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)heap; (void)alignment;
    return vsf_linux_process_heap_malloc(NULL, size);
}

void * __vsf_heap_realloc_aligned_imp(vsf_heap_t *heap, void *buffer, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)heap; (void)alignment;
    return vsf_linux_process_heap_realloc(NULL, buffer, size);
}

void __vsf_heap_free_imp(vsf_heap_t *heap, void *buffer)
{
    (void)heap;
    vsf_linux_process_heap_free(NULL, buffer);
}

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    return vsf_linux_process_heap_malloc(NULL, size);
}

void vsf_heap_free_imp(void *buffer)
{
    vsf_linux_process_heap_free(NULL, buffer);
}

void * vsf_linux_process_heap_malloc(vsf_linux_process_t *process, size_t size)
{
    (void)process;
    if (__s_fail_next_alloc) {
        __s_fail_next_alloc = false;
        return NULL;
    }
    __glibc_test_blk_t *blk = (__glibc_test_blk_t *)vsf_linux_glibc_host_malloc(sizeof(*blk) + size);
    if (blk != NULL) {
        blk->size = size;
        __s_live_allocs++;
        return blk->data;
    }
    return NULL;
}

void * vsf_linux_process_heap_malloc_aligned(vsf_linux_process_t *process, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return vsf_linux_process_heap_malloc(process, size);
}

void * vsf_linux_process_heap_calloc(vsf_linux_process_t *process, size_t n, size_t size)
{
    size_t total = n * size;
    void *ptr = vsf_linux_process_heap_malloc(process, total);
    if (ptr != NULL) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void vsf_linux_process_heap_free(vsf_linux_process_t *process, void *buffer)
{
    (void)process;
    if (buffer != NULL) {
        __glibc_test_blk_t *blk = (__glibc_test_blk_t *)((uint8_t *)buffer - offsetof(__glibc_test_blk_t, data));
        __s_live_allocs--;
        vsf_linux_glibc_host_free(blk);
    }
}

size_t vsf_linux_process_heap_size(vsf_linux_process_t *process, void *buffer)
{
    (void)process;
    if (buffer == NULL) {
        return 0;
    }
    __glibc_test_blk_t *blk = (__glibc_test_blk_t *)((uint8_t *)buffer - offsetof(__glibc_test_blk_t, data));
    return blk->size;
}

void * vsf_linux_process_heap_realloc(vsf_linux_process_t *process, void *buffer, uint_fast32_t size)
{
    if (buffer == NULL) {
        return vsf_linux_process_heap_malloc(process, size);
    }
    if (size == 0) {
        vsf_linux_process_heap_free(process, buffer);
        return NULL;
    }
    if (__s_fail_next_alloc) {
        __s_fail_next_alloc = false;
        return NULL;
    }
    __glibc_test_blk_t *blk = (__glibc_test_blk_t *)((uint8_t *)buffer - offsetof(__glibc_test_blk_t, data));
    __glibc_test_blk_t *new_blk = (__glibc_test_blk_t *)vsf_linux_glibc_host_realloc(blk, sizeof(*blk) + size);
    if (new_blk != NULL) {
        new_blk->size = size;
        return new_blk->data;
    }
    return NULL;
}

char * vsf_linux_process_heap_strdup(vsf_linux_process_t *process, char *str)
{
    if (str == NULL) {
        return NULL;
    }
    size_t len = strlen(str);
    char *copy = (char *)vsf_linux_process_heap_malloc(process, len + 1);
    if (copy != NULL) {
        memcpy(copy, str, len + 1);
    }
    return copy;
}

/* --- Kernel EDA / Sync stubs --- */

vsf_eda_t * vsf_eda_get_cur(void)
{
    return __s_cur_eda;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max)
{
    memset(this_ptr, 0, sizeof(*this_ptr));
    this_ptr->cur_union.bits.cur = cur;
    this_ptr->max_union.bits.max = max;
    vsf_dlist_init(&this_ptr->pending_list);
    return VSF_ERR_NONE;
}

void __vsf_eda_sync_pend(vsf_sync_t *sync, vsf_eda_t *eda, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    if ((sync != NULL) && (eda != NULL)) {
        vsf_dlist_queue_enqueue(vsf_eda_t, pending_node, &sync->pending_list, eda);
    }
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    if (this_ptr != NULL) {
        this_ptr->cur_union.bits.cur++;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase_ex(vsf_sync_t *this_ptr, vsf_eda_t *eda)
{
    (void)eda;
    return vsf_eda_sync_increase(this_ptr);
}

vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout, vsf_eda_t *eda)
{
    (void)eda; (void)timeout;
    if (this_ptr != NULL) {
        if (this_ptr->cur_union.bits.cur > 0) {
            this_ptr->cur_union.bits.cur--;
            return VSF_ERR_NONE;
        }
    }
    return VSF_ERR_NOT_READY;
}

vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr; (void)evt;
    return __s_next_sync_reason;
}

void vsf_eda_sync_cancel(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
}

vsf_err_t vsf_eda_mutex_enter_ex(vsf_mutex_t *this_ptr, vsf_timeout_tick_t timeout, vsf_eda_t *eda)
{
    (void)timeout;
    if (__s_force_mutex_pend || (this_ptr->eda_owner != NULL)) {
        return VSF_ERR_NOT_READY;
    }
    this_ptr->eda_owner = eda;
    return VSF_ERR_NONE;
}

vsf_evt_t vsf_thread_wait(void)
{
    return VSF_EVT_USER;
}

void vsf_thread_wfe(vsf_evt_t evt)
{
    (void)evt;
}

void vsf_thread_exit(void)
{
    if ((__s_cur_thread != NULL) && (__s_cur_thread->op != NULL) && (__s_cur_thread->op->on_terminate != NULL)) {
        __s_cur_thread->op->on_terminate(__s_cur_thread);
    }
    if (__s_trap_enabled) {
        vsf_linux_glibc_host_trap_jump(1);
    }
    vsf_linux_glibc_host_abort();
}

/* --- VSF Linux runtime stubs --- */

int * __vsf_linux_errno(void)
{
    return &__s_errno;
}

vsf_linux_process_t * vsf_linux_get_cur_process(void)
{
    return &__s_cur_process;
}

vsf_linux_process_t * vsf_linux_resources_process(void)
{
    return &__s_cur_process;
}

vsf_linux_thread_t * vsf_linux_get_cur_thread(void)
{
    return __s_cur_thread;
}

vsf_linux_thread_t * vsf_linux_get_thread(pid_t pid, int tid)
{
    (void)pid; (void)tid;
    return __s_cur_thread;
}

int vsf_linux_wait_thread(int tid, int *retval)
{
    (void)tid;
    if (retval != NULL) {
        *retval = 0;
    }
    return 0;
}

void vsf_linux_detach_thread(vsf_linux_thread_t *thread)
{
    (void)thread;
}

vsf_linux_thread_t * vsf_linux_create_thread(vsf_linux_process_t *process,
                                             const vsf_linux_thread_op_t *op,
                                             int stack_size, void *stack)
{
    (void)stack_size; (void)stack;
    if (process == NULL) {
        process = &__s_cur_process;
    }
    vsf_linux_thread_t *thread = (vsf_linux_thread_t *)vsf_linux_process_heap_calloc(
        process, 1, sizeof(vsf_linux_thread_t) + (op != NULL ? op->priv_size : 0));
    if (thread != NULL) {
        thread->op = op;
        thread->tid = 1;
        __s_last_created_thread = thread;
    }
    return thread;
}

int vsf_linux_start_thread(vsf_linux_thread_t *thread, vsf_prio_t priority)
{
    (void)thread; (void)priority;
    return 0;
}

int vsf_linux_trigger_signal(vsf_linux_trigger_t *trig, int sig)
{
    (void)trig; (void)sig;
    return 0;
}

int clock_gettime(clockid_t clk_id, struct timespec *tp)
{
    (void)clk_id;
    if (tp != NULL) {
        *tp = __s_now;
    }
    return 0;
}

void vsf_linux_exit_process(int status, bool _exit)
{
    (void)_exit;
    __s_exit_called = 1;
    __s_exit_code = status;
    if (__s_trap_enabled) {
        vsf_linux_glibc_host_trap_jump(2);
    }
    vsf_linux_glibc_host_abort();
}

struct _reent * __vsf_linux_getreent(void)
{
    return &__s_cur_thread->__reent;
}

void vsf_linux_thread_on_terminate(vsf_linux_thread_t *thread) { (void)thread; }
vsf_err_t __vsf_eda_set_base_priority(vsf_eda_t *this_ptr, vsf_prio_t priority) { (void)this_ptr; (void)priority; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout) { return vsf_eda_sync_decrease_ex(this_ptr, timeout, __s_cur_eda); }
void vsf_eda_sync_force_reset(vsf_sync_t *this_ptr) { (void)this_ptr; }
vsf_err_t __vsf_eda_sync_increase_ex(vsf_sync_t *this_ptr, vsf_eda_t *eda, bool force) { (void)force; return vsf_eda_sync_increase_ex(this_ptr, eda); }
int vsf_linux_tls_alloc(void (*destructor)(void *)) { (void)destructor; return -1; }
void vsf_linux_tls_free(int idx) { (void)idx; }
vsf_linux_localstorage_t * vsf_linux_tls_get(int idx) { (void)idx; return NULL; }
int pipe(int pipefd[2]) { (void)pipefd; return -1; }
int __vsf_linux_fd_create_ex(vsf_linux_process_t *p, vsf_linux_fd_t **s, const vsf_linux_fd_op_t *o, int fd, vsf_linux_fd_priv_t *priv)
{
    (void)p; (void)s; (void)o; (void)fd; (void)priv; return -1;
}
void vsf_linux_delete_process(vsf_linux_process_t *p) { (void)p; }
int __vsf_linux_fs_rename(const char *o, const char *n) { (void)o; (void)n; return -1; }
vk_file_t * __vsf_linux_get_fs_ex(vsf_linux_process_t *p, int fd) { (void)p; (void)fd; return NULL; }
vsf_err_t vk_file_rename(vk_file_t *olddir, const char *oldname, vk_file_t *newdir, const char *newname)
{
    (void)olddir; (void)oldname; (void)newdir; (void)newname;
    return VSF_ERR_FAIL;
}
uintptr_t vsf_eda_get_return_value(void) { return 0; }
int unlink(const char *pathname) { (void)pathname; return -1; }
int unlinkat(int dirfd, const char *pathname, int flags) { (void)dirfd; (void)pathname; (void)flags; return -1; }
int rmdir(const char *pathname) { (void)pathname; return -1; }
int vsf_linux_generate_path(char *po, int pl, char *d, char *pi) { (void)po; (void)pl; (void)d; (void)pi; return -1; }
bool vsf_linux_is_inited(void) { return false; }
vsf_linux_process_t * vsf_linux_get_real_process(vsf_linux_process_t *p) { return p != NULL ? p : &__s_cur_process; }
uintptr_t vsf_linux_set_process_reg(uintptr_t reg) { return reg; }
bool __vsf_arch_before_entry(void) { return false; }
uint_fast32_t vsf_heap_size(uint8_t *buffer) { return (uint_fast32_t)vsf_linux_process_heap_size(NULL, buffer); }
int posix_spawn(pid_t *pid, const char *path, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *attr, char * const argv[], char * const envp[])
{
    (void)pid; (void)path; (void)fa; (void)attr; (void)argv; (void)envp; return -1;
}
uint64_t bswap_64(uint64_t x) { return __builtin_bswap64(x); }
int mkdir(const char *pathname, mode_t mode) { (void)pathname; (void)mode; return -1; }
char * ____strdup_ex(vsf_linux_process_t *process, const char *str, const char *file, const char *func, int line)
{
    (void)file; (void)func; (void)line;
    return vsf_linux_process_heap_strdup(process, (char *)str);
}

vsf_linux_fd_t * vsf_linux_fd_get(int fd)
{
    if ((fd >= 0) && (fd < 8)) {
        return &__s_mock_fds[fd];
    }
    return NULL;
}

int open(const char *pathname, int flags, ...) { (void)pathname; (void)flags; return -1; }
int close(int fd) { (void)fd; return 0; }
int isatty(int fd) { (void)fd; return 0; }

ssize_t read(int fd, void *buf, size_t count)
{
    (void)fd;
    if ((buf == NULL) || (__s_mock_file_pos < 0) || ((size_t)__s_mock_file_pos >= __s_mock_file_len)) {
        return 0;
    }
    size_t avail = __s_mock_file_len - (size_t)__s_mock_file_pos;
    size_t to_read = (count < avail) ? count : avail;
    memcpy(buf, &__s_mock_file_buf[__s_mock_file_pos], to_read);
    __s_mock_file_pos += (off64_t)to_read;
    return (ssize_t)to_read;
}

ssize_t write(int fd, const void *buf, size_t count)
{
    (void)fd; (void)buf;
    return (ssize_t)count;
}

off64_t lseek64(int fd, off64_t offset, int whence)
{
    (void)fd;
    if (__s_mock_lseek_fail) {
        __s_errno = EINVAL;
        return -1;
    }
    off64_t next = __s_mock_file_pos;
    if (whence == SEEK_SET) {
        next = offset;
    } else if (whence == SEEK_CUR) {
        next = __s_mock_file_pos + offset;
    } else if (whence == SEEK_END) {
        next = (off64_t)__s_mock_file_len + offset;
    } else {
        return -1;
    }
    if ((next < 0) || ((size_t)next > __s_mock_file_len)) {
        __s_errno = EINVAL;
        return -1;
    }
    __s_mock_file_pos = next;
    return next;
}

off_t lseek(int fd, off_t offset, int whence)
{
    return (off_t)lseek64(fd, offset, whence);
}

int vsnprintf(char *str, size_t size, const char *format, va_list ap)
{
    return vsf_linux_glibc_host_vsnprintf(str, size, format, ap);
}

vsf_linux_process_t * vsf_linux_create_process(int stack_size, int heap_size, int priv_size)
{
    (void)stack_size; (void)heap_size; (void)priv_size;
    return NULL;
}
int vsf_linux_start_process(vsf_linux_process_t *process) { (void)process; return -1; }
int __vsf_linux_get_exe(char *p, int l, char *c, vsf_linux_main_entry_t *e, bool u)
{
    (void)p; (void)l; (void)c; (void)e; (void)u;
    return -1;
}
int __vsf_linux_process_parse_arg(vsf_linux_process_t *process, vsf_linux_process_arg_t *arg, char * const * argv)
{
    (void)process; (void)arg; (void)argv;
    return 0;
}
int vsf_linux_fd_create(vsf_linux_fd_t **sfd, const vsf_linux_fd_op_t *op) { (void)sfd; (void)op; return -1; }
void vsf_linux_fd_delete(int fd) { (void)fd; }
const vsf_linux_fd_op_t __vsf_linux_fs_fdop = { .priv_size = 0 };
int chdir(const char *path) { (void)path; return 0; }
exec_ret_t execvp(const char *file, char * const argv[]) { (void)file; (void)argv; return -1; }
pid_t waitpid(pid_t pid, int *status, int options) { (void)pid; (void)status; (void)options; return -1; }
int sigaction(int signum, const struct sigaction *act, struct sigaction *oldact) { (void)signum; (void)act; (void)oldact; return 0; }
int kill(pid_t pid, int sig) { (void)pid; (void)sig; return 0; }
unsigned int sleep(unsigned int seconds) { (void)seconds; return 0; }
int usleep(int micro_seconds) { (void)micro_seconds; return 0; }
int nanosleep(const struct timespec *req, struct timespec *rem) { (void)req; (void)rem; return 0; }
int gettimeofday(struct timeval *tv, struct timezone *tz) { (void)tv; (void)tz; return 0; }
long sysconf(int name) { (void)name; return -1; }
int __vsf_linux_merge_env(vsf_linux_process_t *p, char **e) { (void)p; (void)e; return 0; }
int vsf_linux_merge_env(vsf_linux_process_t *p, char **e) { (void)p; (void)e; return 0; }
void vsf_linux_free_env(vsf_linux_process_t *p) { (void)p; }
