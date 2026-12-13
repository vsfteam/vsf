#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#include "shell/sys/linux/vsf_linux_cfg.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/include/simple_libc/string.h"
#include "shell/sys/linux/include/simple_libc/stdlib.h"
#include "shell/sys/linux/include/simple_libc/stdio.h"
#include "shell/sys/linux/include/unistd.h"
#include "shell/sys/linux/include/fcntl.h"
#include "shell/sys/linux/include/pthread.h"
#include "shell/sys/linux/include/errno.h"

#include "linux_proc_sig_diff_runtime.h"

static int g_assert_hits = 0;
static bool g_assert_trap = false;
static vsf_eda_t *g_cur_eda = NULL;
static int g_wfe_count = 0;
static int g_signal_count = 0;
static int g_last_signal = -1;
static int g_irq_lock_depth = 0;
static uint64_t g_systimer_tick = 100;
static int g_fd_close_count = 0;
static vsf_sync_reason_t g_trig_pend_reason = VSF_SYNC_GET;

void linux_proc_sig_diff_assert(int expr, const char *file, int line)
{
    if (!expr) {
        if (g_assert_trap) {
            g_assert_hits++;
            return;
        }
        host_abort(file, line);
    }
}

void rt_reset(void)
{
    g_assert_hits = 0;
    g_assert_trap = false;
    g_cur_eda = NULL;
    g_wfe_count = 0;
    g_signal_count = 0;
    g_last_signal = -1;
    g_irq_lock_depth = 0;
    g_systimer_tick = 100;
    g_fd_close_count = 0;
    g_trig_pend_reason = VSF_SYNC_GET;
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

void rt_set_cur_eda(vsf_eda_t *eda)
{
    g_cur_eda = eda;
}

int rt_get_wfe_count(void)
{
    return g_wfe_count;
}

void rt_reset_wfe_count(void)
{
    g_wfe_count = 0;
}

int rt_get_signal_count(void)
{
    return g_signal_count;
}

int rt_get_last_signal(void)
{
    return g_last_signal;
}

void rt_reset_signal_log(void)
{
    g_signal_count = 0;
    g_last_signal = -1;
}

int rt_get_irq_lock_depth(void)
{
    return g_irq_lock_depth;
}

void rt_reset_irq_lock_depth(void)
{
    g_irq_lock_depth = 0;
}

void rt_set_systimer_tick(uint64_t tick)
{
    g_systimer_tick = tick;
}

int rt_get_fd_close_count(void)
{
    return g_fd_close_count;
}

void rt_reset_fd_close_count(void)
{
    g_fd_close_count = 0;
}

void rt_set_trig_pend_reason(vsf_sync_reason_t reason)
{
    g_trig_pend_reason = reason;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    g_irq_lock_depth++;
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    g_irq_lock_depth--;
    return level;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return 0;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t origlevel)
{
    (void)origlevel;
}

int_fast8_t __vsf_arch_ffz(uintalu_t val)
{
    for (int i = 0; i < (int)(sizeof(uintalu_t) << 3); i++) {
        if ((val & ((uintalu_t)1 << i)) == 0) {
            return (int_fast8_t)i;
        }
    }
    return -1;
}

int_fast32_t __vsf_bitmap_ffz(uintalu_t *bitmap_ptr, int_fast32_t bit_num)
{
    const int bits = (int)(sizeof(uintalu_t) << 3);
    for (int_fast32_t i = 0; i < bit_num; i++) {
        if ((bitmap_ptr[i / bits] & ((uintalu_t)1 << (i % bits))) == 0) {
            return i;
        }
    }
    return -1;
}

void *vsf_heap_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return host_malloc(size);
}

void *vsf_heap_malloc(uint_fast32_t size)
{
    return host_malloc(size);
}

void *vsf_heap_realloc_aligned(void *buffer, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return host_realloc(buffer, size);
}

void *vsf_heap_realloc(void *buffer, uint_fast32_t size)
{
    return host_realloc(buffer, size);
}

void vsf_heap_free(void *buffer)
{
    host_free(buffer);
}

uint_fast32_t vsf_heap_size(uint8_t *buffer)
{
    (void)buffer;
    return 0;
}

void vsf_heap_statistics(vsf_heap_statistics_t *statistics)
{
    if (statistics != NULL) {
        memset(statistics, 0, sizeof(*statistics));
    }
}

void __vsf_heap_init(vsf_heap_t *heap)
{
    (void)heap;
}

void __vsf_heap_add_buffer(vsf_heap_t *heap, uint8_t *buffer, uint_fast32_t size)
{
    (void)heap;
    (void)buffer;
    (void)size;
}

void *__vsf_heap_malloc_aligned(vsf_heap_t *heap, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)heap;
    (void)alignment;
    return host_malloc(size);
}

void *__vsf_heap_realloc_aligned(vsf_heap_t *heap, void *buffer, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)heap;
    (void)alignment;
    return host_realloc(buffer, size);
}

void __vsf_heap_free(vsf_heap_t *heap, void *buffer)
{
    (void)heap;
    host_free(buffer);
}

size_t __vsf_heap_size(vsf_heap_t *heap, void *buffer)
{
    (void)heap;
    (void)buffer;
    return 0;
}

void *____malloc_ex(vsf_linux_process_t *process, size_t size, const char *file, const char *func, int line)
{
    (void)process;
    (void)file;
    (void)func;
    (void)line;
    return host_malloc(size);
}

void *____calloc_ex(vsf_linux_process_t *process, size_t n, size_t size, const char *file, const char *func, int line)
{
    (void)process;
    (void)file;
    (void)func;
    (void)line;
    return host_calloc(n, size);
}

void __free_ex(vsf_linux_process_t *process, void *ptr)
{
    (void)process;
    host_free(ptr);
}

char *____strdup_ex(vsf_linux_process_t *process, const char *str, const char *file, const char *func, int line)
{
    (void)process;
    (void)file;
    (void)func;
    (void)line;
    if (str == NULL) {
        return NULL;
    }
    size_t len = strlen(str) + 1;
    char *p = (char *)host_malloc(len);
    if (p != NULL) {
        memcpy(p, str, len);
    }
    return p;
}

int __putenv_ex(vsf_linux_process_t *process, char *string)
{
    (void)process;
    host_free(string);
    return 0;
}

const vsf_linux_fd_op_t vsf_linux_term_fdop = { 0 };
const char __vsf_linux_ctype[257] = { 0 };

vsf_prio_t __vsf_eda_get_cur_priority(vsf_eda_t *eda)
{
    (void)eda;
    return vsf_prio_0;
}

vsf_err_t __vsf_eda_set_priority(vsf_eda_t *eda, vsf_prio_t priority)
{
    (void)eda;
    (void)priority;
    return VSF_ERR_NONE;
}

void vsf_thread_yield(void)
{
}

void *__vsf_linux_get_fs_ex(vsf_linux_process_t *process, int fd)
{
    (void)process;
    (void)fd;
    return NULL;
}

void ____vsf_linux_fd_delete_ex(vsf_linux_process_t *process, vsf_linux_fd_t *sfd)
{
    (void)process;
    (void)sfd;
}

int vsf_linux_chdir(vsf_linux_process_t *process, char *pathname)
{
    (void)process;
    (void)pathname;
    return 0;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return g_cur_eda;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    (void)pthis;
    (void)evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_start(vsf_eda_t *pthis, vsf_eda_cfg_t *cfg)
{
    (void)pthis;
    (void)cfg;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_thread_start(vsf_thread_t *thread, vsf_thread_cb_t *thread_cb, vsf_prio_t priority)
{
    (void)thread;
    (void)thread_cb;
    (void)priority;
    return VSF_ERR_NONE;
}

void vsf_thread_wfe(vsf_evt_t evt)
{
    (void)evt;
    g_wfe_count++;
}

void vsf_thread_exit(void)
{
    host_abort(__FILE__, __LINE__);
}

void vsf_thread_signal(vsf_thread_t *thread, int sig)
{
    (void)thread;
    g_signal_count++;
    g_last_signal = sig;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *sync, uint_fast16_t cur, uint_fast16_t max)
{
    sync->cur_union.cur_value = cur;
    sync->max_union.max_value = max;
    vsf_dlist_init(&sync->pending_list);
    return VSF_ERR_NONE;
}

void vsf_eda_sync_cancel(vsf_sync_t *sync)
{
    sync->cur_union.bits.cur = 0;
    vsf_dlist_init(&sync->pending_list);
}

vsf_err_t vsf_eda_sync_increase_isr(vsf_sync_t *sync)
{
    if (sync->cur_union.bits.cur < sync->max_union.bits.max) {
        sync->cur_union.bits.cur++;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *sync)
{
    return vsf_eda_sync_increase_isr(sync);
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *sync, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    if (sync->cur_union.bits.cur > 0) {
        sync->cur_union.bits.cur--;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_READY;
}

vsf_sync_reason_t __vsf_thread_wait_for_sync(vsf_sync_t *sync, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    if (sync->cur_union.bits.cur > 0) {
        sync->cur_union.bits.cur = 0;
        return VSF_SYNC_GET;
    }
    return g_trig_pend_reason;
}

vsf_systimer_tick_t vsf_systimer_get_tick(void)
{
    return (vsf_systimer_tick_t)g_systimer_tick;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return g_systimer_tick >= (uint64_t)due;
}

vsf_systimer_tick_t vsf_systimer_get_duration(vsf_systimer_tick_t from, vsf_systimer_tick_t to)
{
    return to > from ? to - from : 0;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms * 1000;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)time_us;
}

uint_fast32_t vsf_systimer_tick_to_us(vsf_systimer_tick_t tick)
{
    return (uint_fast32_t)tick;
}

void vsf_callback_timer_init(vsf_callback_timer_t *timer)
{
    (void)timer;
}

vsf_err_t vsf_callback_timer_add(vsf_callback_timer_t *timer, uint_fast32_t tick)
{
    (void)timer;
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_callback_timer_remove(vsf_callback_timer_t *timer)
{
    (void)timer;
    return VSF_ERR_NONE;
}

bool __vsf_linux_is_pthread_ctx(vsf_linux_thread_t *thread)
{
    (void)thread;
    return false;
}

int pthread_create(pthread_t *tidp, const pthread_attr_t *attr,
        void *(*start_rtn)(void *), void *arg)
{
    (void)tidp;
    (void)attr;
    (void)start_rtn;
    (void)arg;
    return 0;
}

int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *mattr)
{
    (void)mutex;
    (void)mattr;
    return 0;
}

int pthread_mutex_lock(pthread_mutex_t *mutex)
{
    (void)mutex;
    return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
    (void)mutex;
    return 0;
}

int ____vsf_linux_fd_close_ex(vsf_linux_process_t *process, vsf_linux_fd_t *sfd)
{
    vsf_dlist_remove(vsf_linux_fd_t, fd_node, &process->fd_list, sfd);
    g_fd_close_count++;
    host_free(sfd->priv);
    host_free(sfd);
    return 0;
}

int __vsf_linux_fd_close_ex(vsf_linux_process_t *process, int fd)
{
    (void)process;
    (void)fd;
    return 0;
}

int __vsf_linux_fd_create_ex(vsf_linux_process_t *process, vsf_linux_fd_t **sfd,
        const vsf_linux_fd_op_t *op, int fd_min, vsf_linux_fd_priv_t *priv)
{
    (void)process;
    (void)sfd;
    (void)op;
    (void)fd_min;
    (void)priv;
    return -1;
}

vsf_linux_fd_t *__vsf_linux_fd_get_ex(vsf_linux_process_t *process, int fd)
{
    (void)process;
    (void)fd;
    return NULL;
}

vsf_linux_fd_t *vsf_linux_fd_get(int fd)
{
    (void)fd;
    return NULL;
}

int vsf_linux_fd_create(vsf_linux_fd_t **sfd, const vsf_linux_fd_op_t *op)
{
    (void)sfd;
    (void)op;
    return -1;
}

void vsf_linux_fd_release_calback(vsf_linux_fd_priv_t *priv, vsf_linux_fd_priv_callback_t *cb)
{
    (void)priv;
    (void)cb;
}

int vsf_linux_fd_get_feature(int fd, uint_fast32_t *feature)
{
    (void)fd;
    (void)feature;
    return -1;
}

int vsf_linux_fd_add_feature(int fd, uint_fast32_t feature)
{
    (void)fd;
    (void)feature;
    return -1;
}

int vsf_linux_fd_get_target(int fd, void **target)
{
    (void)fd;
    (void)target;
    return -1;
}

int vsf_linux_fd_bind_target(int fd, void *target, vsf_param_eda_evthandler_t peda_read, vsf_param_eda_evthandler_t peda_write)
{
    (void)fd;
    (void)target;
    (void)peda_read;
    (void)peda_write;
    return -1;
}

vsf_linux_fd_t *vsf_linux_rx_pipe(vsf_queue_stream_t *queue_stream)
{
    (void)queue_stream;
    return NULL;
}

vsf_linux_fd_t *vsf_linux_tx_pipe(vsf_linux_pipe_priv_t *priv_rx)
{
    (void)priv_rx;
    return NULL;
}

int open(const char *pathname, int flags, ...)
{
    (void)pathname;
    (void)flags;
    return -1;
}

int openat(int dirfd, const char *pathname, int flags, ...)
{
    (void)dirfd;
    (void)pathname;
    (void)flags;
    return -1;
}

int close(int fd)
{
    (void)fd;
    return 0;
}

int unlink(const char *pathname)
{
    (void)pathname;
    return -1;
}

ssize_t read(int fd, void *buf, size_t count)
{
    (void)fd;
    (void)buf;
    (void)count;
    return -1;
}

off_t lseek(int fd, off_t offset, int whence)
{
    (void)fd;
    (void)offset;
    (void)whence;
    return -1;
}

int dup2(int oldfd, int newfd)
{
    (void)oldfd;
    (void)newfd;
    return -1;
}

int fcntl(int fd, int cmd, ...)
{
    (void)fd;
    (void)cmd;
    return 0;
}

int ioctl(int fd, unsigned long request, ...)
{
    (void)fd;
    (void)request;
    return -1;
}

int mkdir(const char *pathname, mode_t mode)
{
    (void)pathname;
    (void)mode;
    return 0;
}

int chdir(const char *path)
{
    (void)path;
    return 0;
}

int fchdir(int fd)
{
    (void)fd;
    return 0;
}

int vsf_linux_fs_init(void)
{
    return 0;
}

const vsf_linux_fd_op_t vsf_linux_stream_fdop = { 0 };

void vsf_linux_stream_evt(vsf_linux_stream_priv_t *priv, vsf_protect_t orig, short event, bool is_ready)
{
    (void)priv;
    (void)orig;
    (void)event;
    (void)is_ready;
}

uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    (void)ptr;
    return 0;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    (void)size;
    return 0;
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    (void)size;
    return 0;
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    (void)stream;
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    (void)stream;
}
