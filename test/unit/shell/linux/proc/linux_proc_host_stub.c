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
#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include <simple_libc/stdio.h>
#include <simple_libc/stdlib.h>
#include <stdarg.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

extern void * vsf_linux_proc_host_malloc(size_t size);
extern void * vsf_linux_proc_host_realloc(void *ptr, size_t size);
extern void vsf_linux_proc_host_free(void *ptr);
extern int vsf_linux_proc_host_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);

/*============================ LOCAL VARIABLES ===============================*/

static uint32_t __s_sched_depth = 0;
static vsf_systimer_tick_t __s_tick = 5000;
static vsf_eda_t *__s_cur_eda = NULL;

static uint32_t __s_thread_signal_cnt = 0;
static vsf_thread_t *__s_last_signal_thread = NULL;
static int __s_last_signal_idx = -1;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

void vsf_linux_proc_test_set_cur_eda(vsf_eda_t *eda)
{
    __s_cur_eda = eda;
}

void vsf_linux_proc_test_reset_signal_spy(void)
{
    __s_thread_signal_cnt = 0;
    __s_last_signal_thread = NULL;
    __s_last_signal_idx = -1;
}

uint32_t vsf_linux_proc_test_get_signal_spy(vsf_thread_t **thread_out, int *sig_idx_out)
{
    if (thread_out != NULL) {
        *thread_out = __s_last_signal_thread;
    }
    if (sig_idx_out != NULL) {
        *sig_idx_out = __s_last_signal_idx;
    }
    return __s_thread_signal_cnt;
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

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)(sizeof(uintalu_t) * 8); i++) {
        if ((a & ((uintalu_t)1 << i)) != 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1 << i)) == 0) {
            return i;
        }
    }
    return -1;
}

/* --- Heap stubs --- */

void * __vsf_heap_malloc_aligned(vsf_heap_t *heap, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)heap; (void)alignment;
    return vsf_linux_proc_host_malloc(size);
}

void * __vsf_heap_malloc_aligned_imp(vsf_heap_t *heap, uint_fast32_t size, uint_fast32_t alignment)
{
    return __vsf_heap_malloc_aligned(heap, size, alignment);
}

void * __vsf_heap_realloc_aligned_imp(vsf_heap_t *heap, void *buffer, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)heap; (void)alignment;
    if (buffer == NULL) {
        return vsf_linux_proc_host_malloc(size);
    }
    if (size == 0) {
        vsf_linux_proc_host_free(buffer);
        return NULL;
    }
    return vsf_linux_proc_host_realloc(buffer, size);
}

void __vsf_heap_free(vsf_heap_t *heap, void *buffer)
{
    (void)heap;
    if (buffer != NULL) {
        vsf_linux_proc_host_free(buffer);
    }
}

void __vsf_heap_free_imp(vsf_heap_t *heap, void *buffer)
{
    __vsf_heap_free(heap, buffer);
}

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    return vsf_linux_proc_host_malloc(size);
}

void * vsf_heap_realloc_imp(void *buffer, uint_fast32_t size)
{
    return __vsf_heap_realloc_aligned_imp(NULL, buffer, size, 1);
}

void vsf_heap_free_imp(void *buffer)
{
    vsf_linux_proc_host_free(buffer);
}

void vsf_heap_statistics_imp(vsf_heap_statistics_t *statistics)
{
    if (statistics != NULL) {
        statistics->all_size = 65536;
        statistics->used_size = 1234;
    }
}

void vsf_heap_statistics(vsf_heap_statistics_t *statistics)
{
    vsf_heap_statistics_imp(statistics);
}

void * vsf_heap_malloc_aligned_imp(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return vsf_linux_proc_host_malloc(size);
}

void * __vsf_heap_realloc_aligned(vsf_heap_t *heap, void *buffer, uint_fast32_t size, uint_fast32_t alignment)
{
    return __vsf_heap_realloc_aligned_imp(heap, buffer, size, alignment);
}

uint_fast32_t __vsf_heap_size(vsf_heap_t *heap, void *buffer) { (void)heap; (void)buffer; return 0; }
uint_fast32_t vsf_heap_size(uint8_t *buffer) { (void)buffer; return 0; }

void __vsf_heap_init(vsf_heap_t *heap) { (void)heap; }
void __vsf_heap_add_buffer(vsf_heap_t *heap, uint8_t *buffer, uint_fast32_t size) { (void)heap; (void)buffer; (void)size; }
uint_fast32_t __vsf_heap_size_imp(vsf_heap_t *heap, void *buffer) { (void)heap; (void)buffer; return 0; }

/* --- Kernel EDA / Thread / Sync stubs --- */

vsf_eda_t * vsf_eda_get_cur(void)
{
    return __s_cur_eda;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t pri, vsf_eda_feature_t feature)
{
    (void)this_ptr; (void)pri; (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_evt_ex(vsf_eda_t *this_ptr, vsf_evt_t evt, bool force) { (void)this_ptr; (void)evt; (void)force; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }
void * vsf_eda_get_cur_msg(void) { return NULL; }
uintptr_t vsf_eda_get_return_value(void) { return 0; }
vsf_err_t __vsf_eda_set_base_priority(vsf_eda_t *this_ptr, vsf_prio_t priority) { (void)this_ptr; (void)priority; return VSF_ERR_NONE; }
vsf_err_t __vsf_eda_call_eda(uintptr_t evthandler, uintptr_t param, size_t local_size) { (void)evthandler; (void)param; (void)local_size; return VSF_ERR_NONE; }

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max)
{
    memset(this_ptr, 0, sizeof(*this_ptr));
    this_ptr->cur_union.bits.cur = cur;
    this_ptr->max_union.bits.max = max;
    vsf_dlist_init(&this_ptr->pending_list);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase_ex(vsf_sync_t *this_ptr, vsf_eda_t *eda) { (void)this_ptr; (void)eda; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase_isr(vsf_sync_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout) { (void)this_ptr; (void)timeout; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout, vsf_eda_t *eda) { (void)this_ptr; (void)timeout; (void)eda; return VSF_ERR_NONE; }
vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_SYNC_GET; }
void vsf_eda_sync_cancel(vsf_sync_t *this_ptr) { (void)this_ptr; }
void vsf_eda_sync_force_reset(vsf_sync_t *this_ptr) { (void)this_ptr; }

vsf_err_t vsf_eda_mutex_enter_ex(vsf_mutex_t *this_ptr, vsf_timeout_tick_t timeout, vsf_eda_t *eda) { (void)this_ptr; (void)timeout; (void)eda; return VSF_ERR_NONE; }

vsf_err_t vsf_thread_start(vsf_thread_t *this_ptr, vsf_thread_cb_t *cb, vsf_prio_t priority)
{
    (void)cb; (void)priority;
    if (this_ptr != NULL) {
        this_ptr->flag.feature.is_stack_owner = 1;
    }
    return VSF_ERR_NONE;
}

vsf_evt_t vsf_thread_wait(void) { return VSF_EVT_USER; }
void vsf_thread_wfe(vsf_evt_t evt) { (void)evt; }
uintptr_t vsf_thread_wait_for_msg(void) { return 0; }
vsf_sync_reason_t __vsf_thread_wait_for_sync(vsf_sync_t *sync, vsf_timeout_tick_t timeout) { (void)sync; (void)timeout; return VSF_SYNC_GET; }
void vsf_thread_delay(vsf_systimer_tick_t tick) { (void)tick; }
vsf_systimer_tick_t vsf_teda_get_timer_due(vsf_teda_t *this_ptr) { (void)this_ptr; return 0; }
vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *this_ptr, vsf_systimer_tick_t tick) { (void)this_ptr; (void)tick; return VSF_ERR_NONE; }
vsf_err_t vsf_teda_cancel_timer(void) { return VSF_ERR_NONE; }
vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }

void vsf_thread_signal(vsf_thread_t *thread, int sig)
{
    __s_thread_signal_cnt++;
    __s_last_signal_thread = thread;
    __s_last_signal_idx = sig;
}

/* --- FS / Libc / Pool stubs --- */

void vk_fs_init(void) {}
vsf_err_t vk_file_open(vk_file_t *dir, const char *name, vk_file_t **file) { (void)dir; (void)name; (void)file; return VSF_ERR_FAIL; }
vsf_err_t vk_file_create(vk_file_t *dir, const char *name, vk_file_attr_t attr) { (void)dir; (void)name; (void)attr; return VSF_ERR_FAIL; }
vsf_err_t vk_file_unlink(vk_file_t *dir, const char *name) { (void)dir; (void)name; return VSF_ERR_FAIL; }
vsf_err_t vk_file_close(vk_file_t *file) { (void)file; return VSF_ERR_NONE; }
vsf_err_t vk_file_read(vk_file_t *file, uint8_t *buff, uint_fast32_t size) { (void)file; (void)buff; (void)size; return VSF_ERR_FAIL; }
vsf_err_t vk_file_write(vk_file_t *file, uint8_t *buff, uint_fast32_t size) { (void)file; (void)buff; (void)size; return VSF_ERR_FAIL; }
vsf_err_t vk_file_setpos(vk_file_t *file, uint_fast64_t offset) { (void)file; (void)offset; return VSF_ERR_FAIL; }
vsf_err_t vk_file_setsize(vk_file_t *file, uint_fast64_t size) { (void)file; (void)size; return VSF_ERR_FAIL; }
void * vk_file_direct_access(vk_file_t *file) { (void)file; return NULL; }
vsf_err_t vk_file_mount(vk_file_t *dir, const vk_fs_op_t *fsop, void *fsinfo) { (void)dir; (void)fsop; (void)fsinfo; return VSF_ERR_FAIL; }
vsf_err_t vk_file_unmount(vk_file_t *dir) { (void)dir; return VSF_ERR_FAIL; }

void vsf_linux_glibc_init(void) {}
int vsf_linux_vfs_init(void) { return 0; }
int __vsf_linux_vfs_init(void) { return 0; }

char * __wrap_strdup(const char *s)
{
    size_t len = strlen(s) + 1;
    char *p = vsf_linux_proc_host_malloc(len);
    if (p != NULL) {
        memcpy(p, s, len);
    }
    return p;
}

char * __wrap_getenv(const char *name) { (void)name; return NULL; }
int __putenv_ex(vsf_linux_process_t *process, char *string) { (void)process; (void)string; return 0; }

void * malloc(size_t size) { return vsf_linux_proc_host_malloc(size); }
void * calloc(size_t n, size_t size)
{
    size_t total = n * size;
    void *p = vsf_linux_proc_host_malloc(total);
    if (p != NULL) {
        memset(p, 0, total);
    }
    return p;
}
void * realloc(void *p, size_t size) { return vsf_linux_proc_host_realloc(p, size); }
void free(void *p) { vsf_linux_proc_host_free(p); }
int vsnprintf(char *str, size_t size, const char *format, va_list ap) { return vsf_linux_proc_host_vsnprintf(str, size, format, ap); }

size_t strlcpy(char *dst, const char *src, size_t dsize)
{
    size_t srclen = strlen(src);
    if (dsize > 0) {
        size_t copylen = (srclen >= dsize) ? (dsize - 1) : srclen;
        memcpy(dst, src, copylen);
        dst[copylen] = '\0';
    }
    return srclen;
}

ssize_t strscpy(char *dest, const char *src, size_t n)
{
    if ((dest == NULL) || (src == NULL) || (n == 0)) {
        return -1;
    }
    size_t i = 0;
    while ((i + 1 < n) && (src[i] != '\0')) {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
    return (src[i] == '\0') ? (ssize_t)i : -1;
}

static vsf_protect_t __stub_protect_enter(void) { return 0; }
static void __stub_protect_leave(vsf_protect_t orig) { (void)orig; }
const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __stub_protect_enter,
    .leave = __stub_protect_leave,
};

vsf_systimer_tick_t vsf_systimer_get_elapsed(vsf_systimer_tick_t from_time)
{
    return __s_tick - from_time;
}

uint32_t vsf_systimer_get_freq(void) { return 1000; }
void vsf_arch_shutdown(void) {}
void vsf_arch_reset(void) {}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
bool __vsf_eda_return(uintptr_t return_value) { (void)return_value; return false; }
vsf_err_t __vsf_eda_post_evt_ex(vsf_eda_t *this_ptr, vsf_evt_t evt, bool force) { (void)this_ptr; (void)evt; (void)force; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_evt_msg(vsf_eda_t *this_ptr, vsf_evt_t evt, void *msg) { (void)this_ptr; (void)evt; (void)msg; return VSF_ERR_NONE; }
vsf_err_t __vsf_eda_sync_pend(vsf_sync_t *sync, vsf_eda_t *eda, vsf_timeout_tick_t timeout) { (void)sync; (void)eda; (void)timeout; return VSF_ERR_NONE; }
vsf_err_t vsf_callback_timer_add_due(vsf_callback_timer_t *timer, vsf_systimer_tick_t due) { (void)timer; (void)due; return VSF_ERR_NONE; }
vsf_err_t vsf_callback_timer_remove(vsf_callback_timer_t *timer) { (void)timer; return VSF_ERR_NONE; }
void vsf_thread_exit(void) { while (1) {} }
void vsf_thread_yield(void) {}
void longjmp(jmp_buf env, int val) { (void)env; (void)val; while (1) {} }

bool __vsf_linux_is_pthread_ctx(void) { return false; }
int setitimer(int which, const struct itimerval *new_value, struct itimerval *old_value) { (void)which; (void)new_value; (void)old_value; return 0; }
int clock_gettime(clockid_t clockid, struct timespec *tp)
{
    (void)clockid;
    if (tp != NULL) {
        tp->tv_sec = 0;
        tp->tv_nsec = 0;
    }
    return 0;
}
vsf_systimer_tick_t vsf_linux_timespec2tick(const struct timespec *ts)
{
    return (ts != NULL) ? (vsf_systimer_tick_t)(ts->tv_sec * 1000 + ts->tv_nsec / 1000000) : 0;
}

int printf(const char *format, ...) { (void)format; return 0; }
int fprintf(FILE *stream, const char *format, ...) { (void)stream; (void)format; return 0; }
FILE * __vsf_linux_stderr(void) { return NULL; }

const char __vsf_linux_ctype[1 + 256] = { 0 };
int strverscmp(const char *s1, const char *s2) { return strcmp(s1, s2); }

uint64_t get_unaligned_cpu64(const void *p)
{
    uint64_t v = 0;
    memcpy(&v, p, sizeof(v));
    return v;
}
void put_unaligned_cpu64(uint64_t v, void *p)
{
    memcpy(p, &v, sizeof(v));
}

vk_fs_op_t vk_vfs_op = { 0 };
uint64_t vk_file_tell(vk_file_t *file) { (void)file; return 0; }
vsf_err_t vk_file_seek(vk_file_t *file, int64_t offset, vk_file_whence_t whence) { (void)file; (void)offset; (void)whence; return VSF_ERR_FAIL; }
uint32_t vk_file_get_ref(vk_file_t *file) { (void)file; return 0; }
char * vk_file_getfilename(char *path)
{
    char *slash = strrchr(path, '/');
    return (slash != NULL) ? slash + 1 : path;
}
vsf_err_t vk_file_rename(vk_file_t *olddir, const char *oldname, vk_file_t *newdir, const char *newname) { (void)olddir; (void)oldname; (void)newdir; (void)newname; return VSF_ERR_FAIL; }
vk_file_t * vk_file_get_parent(vk_file_t *file) { (void)file; return NULL; }
vsf_err_t vk_fs_mount(vk_file_t *dir, const vk_fs_op_t *fsop, void *fsdata) { (void)dir; (void)fsop; (void)fsdata; return VSF_ERR_FAIL; }
vsf_err_t vk_fs_unmount(vk_file_t *dir) { (void)dir; return VSF_ERR_FAIL; }


