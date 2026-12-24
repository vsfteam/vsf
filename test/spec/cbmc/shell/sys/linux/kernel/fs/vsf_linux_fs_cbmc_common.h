#ifndef VSF_LINUX_FS_CBMC_COMMON_H
#define VSF_LINUX_FS_CBMC_COMMON_H

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_FS_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#include "vsf.h"
#ifdef VSF_LINUX_CBMC_SMALL_DIRENT
#   include "shell/sys/linux/include/sys/types.h"
#   define __VSF_LINUX_DIRENT_H__
struct dirent {
    ino_t d_ino;
    off_t d_off;
    unsigned short d_reclen;
    unsigned char d_type;
    char d_name[8];
};
struct dirent64 {
    ino64_t d_ino;
    off64_t d_off;
    unsigned short d_reclen;
    unsigned char d_type;
    char d_name[8];
};
typedef struct vsf_linux_fd_t DIR;
DIR * opendir(const char *name);
DIR * fdopendir(int fd);
struct dirent * readdir(DIR *dir);
struct dirent64 * readdir64(DIR *dir);
int readdir_r(DIR *dirp, struct dirent *entry, struct dirent **result);
int readdir64_r(DIR *dirp, struct dirent64 *entry, struct dirent64 **result);
void rewinddir(DIR *dir);
long telldir(DIR *dir);
void seekdir(DIR *dir, long loc);
int closedir(DIR *dir);
int scandir(const char *dir, struct dirent ***namelist,
              int (*filter)(const struct dirent *),
              int (*compare)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **a, const struct dirent **b);
int versionsort(const struct dirent **a, const struct dirent **b);
int scandir64(const char *dir, struct dirent64 ***namelist,
              int (*filter)(const struct dirent64 *),
              int (*compare)(const struct dirent64 **, const struct dirent64 **));
int alphasort64(const struct dirent64 **a, const struct dirent64 **b);
int versionsort64(const struct dirent64 **a, const struct dirent64 **b);
#endif
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/sysinfo.h>
#include <unistd.h>
#include <string.h>

extern int __vsf_linux_fd_create_ex(vsf_linux_process_t *process, vsf_linux_fd_t **sfd,
        const vsf_linux_fd_op_t *op, int fd_min, vsf_linux_fd_priv_t *priv);
extern int vsf_linux_open(int dirfd, const char *pathname, int flags, mode_t mode);
extern int vsf_linux_devfs_init(void);

int vsf_linux_devfs_init(void) { return 0; }
int sysinfo(struct sysinfo *info) { memset(info, 0, sizeof(*info)); info->totalram = 4096 * 1024; info->freeram = 2048 * 1024; return 0; }
int vsf_snprintf(char *s, size_t n, const char *fmt, ...) { (void)fmt; if (n > 0) { s[0] = 'M'; if (n > 1) { s[1] = '\0'; } } return 10; }
int __cbmc_snprintf(char *s, size_t n, const char *fmt, ...) { (void)fmt; if (n > 0) { s[0] = 'M'; if (n > 1) { s[1] = '\0'; } } return 10; }
#undef snprintf
#define snprintf __cbmc_snprintf
#include "shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.c"

#include <stdlib.h>

static bool __s_poison_alloc = false;
static struct _reent __s_reent;
#define __s_errno (__s_reent._errno)
static vsf_linux_process_t __s_proc;
static vsf_linux_thread_t __s_thread;
static uintptr_t __s_eda_ret = 0;
static int __s_trig_pend_ret = 0;
static uint64_t __s_last_seek_pos = 0;
static uint32_t __s_seek_calls = 0;
static uint32_t __s_setsize_calls = 0;
static uint32_t __s_cb0_hits = 0;
static uint32_t __s_cb1_hits = 0;
static vk_vfs_file_t __s_mock_file;
vk_fs_op_t vk_vfs_op = { 0 };
static uint32_t __s_stream_data_sz = 0;
static bool __s_stream_tx_conn = true;
const vsf_stream_op_t vsf_queue_stream_op = { 0 };

extern void * __CPROVER_allocate(size_t size, _Bool zero);

static void * __cbmc_alloc(size_t size, bool zero_init)
{
    void *p = __CPROVER_allocate(size, 1);
    if (__s_poison_alloc && !zero_init) {
        ((vsf_stream_t *)p)->rx.data_notified = true;
    }
    return p;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

struct _reent * __vsf_linux_getreent(void) { return &__s_reent; }
int * __errno(void) { return &__s_errno; }
void put_unaligned_cpu64(uint_fast64_t val, void *p) { uint64_t v = (uint64_t)val; memcpy(p, &v, sizeof(v)); }
uint_fast64_t get_unaligned_cpu64(const void *p) { uint64_t v = 0; memcpy(&v, p, sizeof(v)); return v; }
vsf_linux_process_t * vsf_linux_get_cur_process(void) { return &__s_proc; }
vsf_linux_process_t * vsf_linux_get_real_process(vsf_linux_process_t *p) { return (p != NULL) ? p : &__s_proc; }
vsf_linux_thread_t * vsf_linux_get_cur_thread(void) { return &__s_thread; }
void * vsf_linux_process_heap_malloc(vsf_linux_process_t *p, size_t sz) { (void)p; return __cbmc_alloc(sz, false); }
void * vsf_linux_process_heap_calloc(vsf_linux_process_t *p, size_t n, size_t sz) { (void)p; return __cbmc_alloc(n * sz, true); }
void vsf_linux_process_heap_free(vsf_linux_process_t *p, void *ptr) { (void)p; free(ptr); }
void * vsf_linux_malloc_res(size_t sz) { return __cbmc_alloc(sz, false); }
void vsf_linux_free_res(void *ptr) { free(ptr); }
void * __vsf_heap_malloc_aligned(vsf_heap_t *h, uint_fast32_t sz, uint_fast32_t al) { (void)h; (void)al; return __cbmc_alloc(sz, false); }
void __vsf_heap_free(vsf_heap_t *h, void *ptr) { (void)h; free(ptr); }
void * vsf_heap_malloc_imp(uint_fast32_t sz) { return __cbmc_alloc(sz, false); }
void vsf_heap_free_imp(void *ptr) { free(ptr); }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t orig) { (void)orig; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t us) { return (vsf_systimer_tick_t)us; }
uintptr_t vsf_eda_get_return_value(void) { return __s_eda_ret; }
void vsf_linux_trigger_init(vsf_linux_trigger_t *t) { memset(t, 0, sizeof(*t)); }
int vsf_linux_trigger_pend(vsf_linux_trigger_t *t, vsf_timeout_tick_t to) { (void)t; (void)to; return __s_trig_pend_ret; }
int vsf_linux_trigger_signal(vsf_linux_trigger_t *t, int sig) { (void)t; (void)sig; return 0; }
int vsf_linux_generate_path(char *path_out, int path_out_len, char *dir, char *path_in)
{
    (void)dir;
    if ((path_out == NULL) || (path_in == NULL) || (path_out_len < 4)) { return -1; }
    path_out[0] = '/'; path_out[1] = 'f'; path_out[2] = '\0';
    return 0;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    if (a == 0u) { return -1; }
    int_fast8_t idx = 0;
    if ((a & 0x0000FFFFu) == 0u) { a >>= 16; idx += 16; }
    if ((a & 0x000000FFu) == 0u) { a >>= 8;  idx += 8; }
    if ((a & 0x0000000Fu) == 0u) { a >>= 4;  idx += 4; }
    if ((a & 0x00000003u) == 0u) { a >>= 2;  idx += 2; }
    if ((a & 0x00000001u) == 0u) { idx += 1; }
    return idx;
}
int_fast8_t __vsf_arch_ffz(uintalu_t a) { return __vsf_arch_ffs(~a); }
int_fast8_t vsf_ffz32(uint_fast32_t v) { return __vsf_arch_ffs((uintalu_t)~v); }

vsf_err_t vk_file_open(vk_file_t *d, const char *n, vk_file_t **f) { (void)d; (void)n; *f = &__s_mock_file.use_as__vk_file_t; __s_eda_ret = 0; return VSF_ERR_NONE; }
vsf_err_t vk_file_create(vk_file_t *d, const char *n, vk_file_attr_t a) { (void)d; (void)n; (void)a; __s_eda_ret = 0; return VSF_ERR_NONE; }
vsf_err_t vk_file_unlink(vk_file_t *d, const char *n) { (void)d; (void)n; __s_eda_ret = 0; return VSF_ERR_NONE; }
vsf_err_t vk_file_close(vk_file_t *f) { (void)f; __s_eda_ret = 0; return VSF_ERR_NONE; }
vsf_err_t vk_file_read(vk_file_t *f, uint8_t *b, uint_fast32_t sz) { (void)f; (void)b; __s_eda_ret = sz; return VSF_ERR_NONE; }
vsf_err_t vk_file_write(vk_file_t *f, uint8_t *b, uint_fast32_t sz) { (void)f; (void)b; f->pos += sz; __s_eda_ret = sz; return VSF_ERR_NONE; }
vsf_err_t vk_file_seek(vk_file_t *f, int64_t off, vk_file_whence_t w)
{
    if (w == VSF_FILE_SEEK_SET) { f->pos = (uint64_t)off; }
    else if (w == VSF_FILE_SEEK_CUR) { f->pos += (uint64_t)off; }
    else if (w == VSF_FILE_SEEK_END) { f->pos = f->size + (uint64_t)off; }
    __s_last_seek_pos = f->pos;
    __s_seek_calls++;
    return VSF_ERR_NONE;
}
uint64_t vk_file_tell(vk_file_t *f) { return f->pos; }
vsf_err_t vk_file_setsize(vk_file_t *f, uint_fast64_t sz) { f->size = sz; __s_setsize_calls++; __s_eda_ret = 0; return VSF_ERR_NONE; }
uint32_t vk_file_get_ref(vk_file_t *f) { (void)f; return 1; }
char * vk_file_getfilename(char *p) { return p; }
vsf_err_t vk_file_rename(vk_file_t *o, const char *on, vk_file_t *n, const char *nn) { (void)o; (void)on; (void)n; (void)nn; return VSF_ERR_NONE; }
vk_file_t * vk_file_get_parent(vk_file_t *f) { (void)f; return NULL; }
void * vk_file_direct_access(vk_file_t *f) { (void)f; return NULL; }
vsf_err_t vk_file_mount(vk_file_t *d, const vk_fs_op_t *o, void *i) { (void)d; (void)o; (void)i; return VSF_ERR_NONE; }
vsf_err_t vk_file_unmount(vk_file_t *d) { (void)d; return VSF_ERR_NONE; }

vsf_err_t vsf_stream_init(vsf_stream_t *s) { (void)s; return VSF_ERR_NONE; }
uint_fast32_t vsf_stream_read(vsf_stream_t *s, uint8_t *b, uint_fast32_t sz) { (void)s; (void)b; (void)sz; return 0; }
uint_fast32_t vsf_stream_write(vsf_stream_t *s, uint8_t *b, uint_fast32_t sz) { (void)s; (void)b; (void)sz; return 0; }
uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *s) { (void)s; return __s_stream_data_sz; }
uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *s) { (void)s; return 64; }
bool vsf_stream_is_tx_connected(vsf_stream_t *s) { (void)s; return __s_stream_tx_conn; }
bool vsf_stream_is_rx_connected(vsf_stream_t *s) { (void)s; return true; }
void vsf_stream_connect_rx(vsf_stream_t *s) { (void)s; }
void vsf_stream_connect_tx(vsf_stream_t *s) { (void)s; }
void vsf_stream_disconnect_rx(vsf_stream_t *s) { (void)s; }
void vsf_stream_disconnect_tx(vsf_stream_t *s) { (void)s; }
void vsf_stream_set_rx_threshold(vsf_stream_t *s, uint_fast32_t th) { (void)s; (void)th; }
void vsf_stream_set_tx_threshold(vsf_stream_t *s, uint_fast32_t th) { (void)s; (void)th; }

static vsf_linux_fd_t *__cbmc_fd_tbl[VSF_LINUX_CFG_FD_BITMAP_SIZE];

static void __reset_env(void)
{
    __s_poison_alloc = false;
    memset(&__s_reent, 0, sizeof(__s_reent));
    memset(__cbmc_fd_tbl, 0, sizeof(__cbmc_fd_tbl));
    memset(&__s_proc, 0, sizeof(__s_proc));
    memset(&__s_thread, 0, sizeof(__s_thread));
    memset(&__s_mock_file, 0, sizeof(__s_mock_file));
    vsf_dlist_init(&__s_proc.fd_list);
    __s_eda_ret = 0;
    __s_trig_pend_ret = 0;
    __s_last_seek_pos = 0;
    __s_seek_calls = 0;
    __s_setsize_calls = 0;
    __s_cb0_hits = 0;
    __s_cb1_hits = 0;
    __s_stream_data_sz = 0;
    __s_stream_tx_conn = true;
}

#undef vsf_dlist_add_to_tail
#define vsf_dlist_add_to_tail(__type, __member, __list_ptr, __item_ptr)       \
    do {                                                                        \
        if (__builtin_types_compatible_p(__type, vsf_linux_fd_t)) {             \
            vsf_linux_fd_t *__cbmc_sfd = (vsf_linux_fd_t *)(__item_ptr);        \
            if ((__cbmc_sfd->fd >= 0) && (__cbmc_sfd->fd < VSF_LINUX_CFG_FD_BITMAP_SIZE)) { \
                __cbmc_fd_tbl[__cbmc_sfd->fd] = __cbmc_sfd;                     \
            }                                                                   \
        }                                                                       \
        __vsf_dlist_add_to_tail(__type, __member, (__list_ptr), (__item_ptr));\
    } while (0)

#undef vsf_dlist_remove
#define vsf_dlist_remove(__type, __member, __list_ptr, __item_ptr)            \
    do {                                                                        \
        if (__builtin_types_compatible_p(__type, vsf_linux_fd_t)) {             \
            vsf_linux_fd_t *__cbmc_sfd = (vsf_linux_fd_t *)(__item_ptr);        \
            if ((__cbmc_sfd->fd >= 0) && (__cbmc_sfd->fd < VSF_LINUX_CFG_FD_BITMAP_SIZE)) { \
                __cbmc_fd_tbl[__cbmc_sfd->fd] = NULL;                           \
            }                                                                   \
        }                                                                       \
        __vsf_dlist_remove(__type, __member, (__list_ptr), (__item_ptr));     \
    } while (0)

#undef __vsf_dlist_foreach_unsafe
static const int fd = -1;
#define __vsf_dlist_foreach_unsafe(__type, __member, __list_ptr)                \
    for (   __type *_ = __builtin_choose_expr(                                  \
                __builtin_types_compatible_p(__type, vsf_linux_fd_t),           \
                (__type *)(((fd >= 0) && (fd < VSF_LINUX_CFG_FD_BITMAP_SIZE)) ? __cbmc_fd_tbl[fd] : NULL), \
                (NULL == (__list_ptr)->head ? NULL :                            \
                    __vsf_dlist_get_host(__type, __member, (__list_ptr)->head))); \
            _ != NULL;                                                          \
            _ = __builtin_choose_expr(                                          \
                __builtin_types_compatible_p(__type, vsf_linux_fd_t),           \
                (__type *)NULL,                                                 \
                (NULL == _->__member.next ? NULL :                              \
                    __vsf_dlist_get_host(__type, __member, _->__member.next))))

#undef calloc
#define calloc(__n, __sz)   __cbmc_alloc((size_t)(__n) * (size_t)(__sz), true)

#include "shell/sys/linux/kernel/fs/vsf_linux_fs.c"

int pipe(int pipefd[2])
{
    vsf_linux_fd_t *sfd_rx = vsf_linux_rx_pipe(NULL);
    if (NULL == sfd_rx) {
        return -1;
    }
    vsf_linux_fd_t *sfd_tx = vsf_linux_tx_pipe((vsf_linux_pipe_priv_t *)sfd_rx->priv);
    if (NULL == sfd_tx) {
        close(sfd_rx->fd);
        return -1;
    }
    pipefd[0] = sfd_rx->fd;
    pipefd[1] = sfd_tx->fd;
    return 0;
}

#endif
