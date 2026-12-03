#define __VSF_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_FS_CLASS_INHERIT__
#define __VSF_EDA_CLASS_INHERIT__

#include <errno.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/fs/vsf_fs.h"
#include "component/mal/vsf_mal.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/include/unistd.h"
#include "shell/sys/linux/include/sys/sysinfo.h"
#include "linux_fs_diff_stub.h"

#define MOCK_MAX_FILES      64
#define MOCK_MAX_DATA       4096

typedef struct mock_file_node_t {
    vk_vfs_file_t vfs;
    bool used;
    char path[256];
    char name_buf[64];
    uint8_t data[MOCK_MAX_DATA];
    uint64_t data_len;
    int parent_idx;
} mock_file_node_t;

static mock_file_node_t g_files[MOCK_MAX_FILES];
static uintptr_t g_eda_ret = 0;
static vsf_linux_process_t g_proc;
static char g_proc_path[256] = "/bin/test_app";
static int g_res_alloc_live = 0;
static linux_fs_trigger_pend_hook_t g_trig_hook = NULL;
static void *g_trig_hook_ctx = NULL;
static int g_trig_signal_count = 0;
static vsf_eda_t g_kernel_task;

vk_fs_op_t vk_vfs_op = { 0 };

void linux_fs_diff_assert_hook(int expr, const char *file, int line)
{
    if (!expr) {
        fprintf(stderr, "VSF_ASSERT failed at %s:%d\n", file, line);
        abort();
    }
}

void linux_fs_diff_set_trigger_hook(linux_fs_trigger_pend_hook_t hook, void *ctx)
{
    g_trig_hook = hook;
    g_trig_hook_ctx = ctx;
}

int linux_fs_diff_get_trigger_signal_count(void)
{
    return g_trig_signal_count;
}

void linux_fs_diff_reset_trigger_signal_count(void)
{
    g_trig_signal_count = 0;
}

int linux_fs_diff_get_res_alloc_live(void)
{
    return g_res_alloc_live;
}

void linux_fs_diff_set_proc_path(const char *path)
{
    snprintf(g_proc_path, sizeof(g_proc_path), "%s", path);
    snprintf(g_proc.path, sizeof(g_proc.path), "%s", g_proc_path);
}

static int mock_find_path(const char *path)
{
    for (int i = 0; i < MOCK_MAX_FILES; i++) {
        if (g_files[i].used && strcmp(g_files[i].path, path) == 0) {
            return i;
        }
    }
    return -1;
}

static void mock_normalize_path(char *dst, size_t dst_sz, const char *parent_path, const char *name)
{
    if (name == NULL || name[0] == '\0') {
        snprintf(dst, dst_sz, "%s", parent_path ? parent_path : "/");
    } else if (name[0] == '/') {
        snprintf(dst, dst_sz, "%s", name);
    } else if (parent_path == NULL || strcmp(parent_path, "/") == 0) {
        snprintf(dst, dst_sz, "/%s", name);
    } else {
        snprintf(dst, dst_sz, "%s/%s", parent_path, name);
    }
    size_t len = strlen(dst);
    while (len > 1 && dst[len - 1] == '/') {
        dst[--len] = '\0';
    }
}

static int mock_alloc_node(const char *path, vk_file_attr_t attr, int parent_idx)
{
    for (int i = 0; i < MOCK_MAX_FILES; i++) {
        if (!g_files[i].used) {
            memset(&g_files[i], 0, sizeof(g_files[i]));
            g_files[i].used = true;
            snprintf(g_files[i].path, sizeof(g_files[i].path), "%s", path);
            const char *slash = strrchr(path, '/');
            snprintf(g_files[i].name_buf, sizeof(g_files[i].name_buf), "%s",
                     (slash && slash[1]) ? (slash + 1) : path);
            g_files[i].vfs.name = g_files[i].name_buf;
            g_files[i].vfs.attr = attr;
            g_files[i].vfs.fsop = &vk_vfs_op;
            g_files[i].vfs.parent = (parent_idx >= 0) ? &g_files[parent_idx].vfs.use_as__vk_file_t : NULL;
            g_files[i].parent_idx = parent_idx;
            return i;
        }
    }
    return -1;
}

int linux_fs_diff_get_vfs_file_ref(const char *path)
{
    int idx = mock_find_path(path);
    if (idx < 0) {
        return -1;
    }
    return (int)g_files[idx].vfs.ref;
}

void linux_fs_diff_reset_env(void)
{
    memset(g_files, 0, sizeof(g_files));
    memset(&g_proc, 0, sizeof(g_proc));
    vsf_dlist_init(&g_proc.fd_list);
    g_proc.working_dir = strdup("/");
    snprintf(g_proc.path, sizeof(g_proc.path), "%s", g_proc_path);
    g_eda_ret = 0;
    g_trig_hook = NULL;
    g_trig_hook_ctx = NULL;
    g_trig_signal_count = 0;
    mock_alloc_node("/", VSF_FILE_ATTR_DIRECTORY | VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE, -1);
}

void linux_fs_diff_cleanup_env(void)
{
    free(g_proc.working_dir);
    g_proc.working_dir = NULL;
}

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    return malloc(size ? size : 1);
}

void *vsf_heap_realloc_imp(void *buffer, uint_fast32_t size)
{
    if (size == 0) {
        free(buffer);
        return NULL;
    }
    return realloc(buffer, size);
}

void vsf_heap_free_imp(void *buffer)
{
    free(buffer);
}

void *vsf_linux_malloc_res(size_t size)
{
    void *p = malloc(size ? size : 1);
    if (p != NULL) {
        memset(p, 0xA5, size ? size : 1);
        g_res_alloc_live++;
    }
    return p;
}

void vsf_linux_free_res(void *ptr)
{
    if (ptr != NULL) {
        g_res_alloc_live--;
        free(ptr);
    }
}

void *____malloc_ex(vsf_linux_process_t *process, size_t size, const char *file, const char *func, int line)
{
    (void)process;
    (void)file;
    (void)func;
    (void)line;
    return malloc(size ? size : 1);
}

void *____calloc_ex(vsf_linux_process_t *process, size_t n, size_t size, const char *file, const char *func, int line)
{
    (void)process;
    (void)file;
    (void)func;
    (void)line;
    return calloc(n ? n : 1, size ? size : 1);
}

void ____free_ex(vsf_linux_process_t *process, void *ptr, const char *file, const char *func, int line)
{
    (void)process;
    (void)file;
    (void)func;
    (void)line;
    free(ptr);
}

vsf_linux_process_t *vsf_linux_get_cur_process(void)
{
    return &g_proc;
}

vsf_linux_process_t *vsf_linux_get_real_process(vsf_linux_process_t *process)
{
    return process ? process : &g_proc;
}

vsf_eda_t *vsf_linux_get_kernel_task(void)
{
    return &g_kernel_task;
}

int vsf_linux_generate_path(char *path_out, int path_out_len, char *dir, char *path_in)
{
    const char *base = dir ? dir : (g_proc.working_dir ? g_proc.working_dir : "/");
    mock_normalize_path(path_out, (size_t)path_out_len, base, path_in);
    return 0;
}

void vsf_linux_trigger_init(vsf_linux_trigger_t *trig)
{
    memset(trig, 0, sizeof(*trig));
}

int vsf_linux_trigger_pend(vsf_linux_trigger_t *trig, vsf_timeout_tick_t timeout)
{
    if (g_trig_hook != NULL) {
        return g_trig_hook(trig, (int64_t)timeout, g_trig_hook_ctx);
    }
    return -1;
}

int vsf_linux_trigger_signal(vsf_linux_trigger_t *trig, int sig)
{
    (void)trig;
    (void)sig;
    g_trig_signal_count++;
    return 0;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return 0;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t origlevel)
{
    (void)origlevel;
}

uintptr_t vsf_eda_get_return_value(void)
{
    return g_eda_ret;
}

vsf_err_t vsf_eda_post_evt_msg(vsf_eda_t *pthis, vsf_evt_t evt, void *msg)
{
    (void)pthis;
    (void)evt;
    (void)msg;
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)(time_us / 1000);
}

vsf_systimer_tick_t vsf_systimer_get_tick(void)
{
    return 1;
}

char *vk_file_getfilename(char *path)
{
    char *slash = strrchr(path, '/');
    return slash ? (slash + 1) : path;
}

vk_file_t *vk_file_get_parent(vk_file_t *file)
{
    if (file == NULL) {
        return NULL;
    }
    if (file->parent != NULL) {
        file->parent->ref++;
    }
    return file->parent;
}

uint32_t vk_file_get_ref(vk_file_t *file)
{
    return file ? file->ref : 0;
}

uint64_t vk_file_tell(vk_file_t *file)
{
    return file ? file->pos : 0;
}

vsf_err_t vk_file_open(vk_file_t *dir, const char *name, vk_file_t **file)
{
    char full[256];
    const char *dir_path = "/";
    if (dir != NULL) {
        mock_file_node_t *dn = (mock_file_node_t *)dir;
        dir_path = dn->path;
    }
    mock_normalize_path(full, sizeof(full), dir_path, name);
    int idx = mock_find_path(full);
    if (idx < 0) {
        *file = NULL;
        g_eda_ret = (uintptr_t)VSF_ERR_NOT_AVAILABLE;
        return VSF_ERR_NOT_AVAILABLE;
    }
    g_files[idx].vfs.ref++;
    *file = &g_files[idx].vfs.use_as__vk_file_t;
    g_eda_ret = (uintptr_t)VSF_ERR_NONE;
    return VSF_ERR_NONE;
}

vsf_err_t vk_file_close(vk_file_t *file)
{
    if (file != NULL && file->ref > 0) {
        file->ref--;
    }
    g_eda_ret = (uintptr_t)VSF_ERR_NONE;
    return VSF_ERR_NONE;
}

vsf_err_t vk_file_create(vk_file_t *dir, const char *name, vk_file_attr_t attr)
{
    char full[256];
    const char *dir_path = "/";
    int parent_idx = 0;
    if (dir != NULL) {
        mock_file_node_t *dn = (mock_file_node_t *)dir;
        dir_path = dn->path;
        parent_idx = (int)(dn - g_files);
    }
    mock_normalize_path(full, sizeof(full), dir_path, name);
    if (mock_find_path(full) >= 0) {
        g_eda_ret = (uintptr_t)VSF_ERR_ALREADY_EXISTS;
        return VSF_ERR_ALREADY_EXISTS;
    }
    int idx = mock_alloc_node(full, attr, parent_idx);
    if (idx < 0) {
        g_eda_ret = (uintptr_t)VSF_ERR_NOT_ENOUGH_RESOURCES;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    g_eda_ret = (uintptr_t)VSF_ERR_NONE;
    return VSF_ERR_NONE;
}

vsf_err_t vk_file_unlink(vk_file_t *dir, const char *name)
{
    char full[256];
    const char *dir_path = "/";
    if (dir != NULL) {
        mock_file_node_t *dn = (mock_file_node_t *)dir;
        dir_path = dn->path;
    }
    mock_normalize_path(full, sizeof(full), dir_path, name);
    int idx = mock_find_path(full);
    if (idx < 0) {
        g_eda_ret = (uintptr_t)VSF_ERR_NOT_AVAILABLE;
        return VSF_ERR_NOT_AVAILABLE;
    }
    g_files[idx].used = false;
    g_eda_ret = (uintptr_t)VSF_ERR_NONE;
    return VSF_ERR_NONE;
}

vsf_err_t vk_file_rename(vk_file_t *olddir, const char *oldname, vk_file_t *newdir, const char *newname)
{
    (void)olddir;
    (void)oldname;
    (void)newdir;
    (void)newname;
    g_eda_ret = (uintptr_t)VSF_ERR_NONE;
    return VSF_ERR_NONE;
}

vsf_err_t vk_file_seek(vk_file_t *file, int64_t offset, vk_file_whence_t whence)
{
    int64_t base = 0;
    if (whence == VSF_FILE_SEEK_SET) {
        base = 0;
    } else if (whence == VSF_FILE_SEEK_CUR) {
        base = (int64_t)file->pos;
    } else if (whence == VSF_FILE_SEEK_END) {
        base = (int64_t)file->size;
    } else {
        g_eda_ret = (uintptr_t)VSF_ERR_INVALID_PARAMETER;
        return VSF_ERR_INVALID_PARAMETER;
    }
    if ((offset > 0 && base > INT64_MAX - offset) || (offset < 0 && base < INT64_MIN - offset)) {
        g_eda_ret = (uintptr_t)VSF_ERR_INVALID_PARAMETER;
        return VSF_ERR_INVALID_PARAMETER;
    }
    int64_t target = base + offset;
    if (target < 0) {
        g_eda_ret = (uintptr_t)VSF_ERR_INVALID_PARAMETER;
        return VSF_ERR_INVALID_PARAMETER;
    }
    file->pos = (uint64_t)target;
    g_eda_ret = (uintptr_t)VSF_ERR_NONE;
    return VSF_ERR_NONE;
}

vsf_err_t vk_file_read(vk_file_t *file, uint8_t *buff, uint_fast32_t size)
{
    mock_file_node_t *node = (mock_file_node_t *)file;
    if (file->pos >= file->size) {
        g_eda_ret = 0;
        return VSF_ERR_NONE;
    }
    uint64_t avail = file->size - file->pos;
    uint_fast32_t to_read = (avail < size) ? (uint_fast32_t)avail : size;
    memcpy(buff, node->data + file->pos, to_read);
    file->pos += to_read;
    g_eda_ret = (uintptr_t)to_read;
    return VSF_ERR_NONE;
}

vsf_err_t vk_file_write(vk_file_t *file, uint8_t *buff, uint_fast32_t size)
{
    mock_file_node_t *node = (mock_file_node_t *)file;
    if (file->pos >= MOCK_MAX_DATA) {
        g_eda_ret = (uintptr_t)(intptr_t)-1;
        return VSF_ERR_FAIL;
    }
    uint64_t space = MOCK_MAX_DATA - file->pos;
    uint_fast32_t to_write = (space < size) ? (uint_fast32_t)space : size;
    memcpy(node->data + file->pos, buff, to_write);
    file->pos += to_write;
    if (file->pos > file->size) {
        file->size = file->pos;
        node->data_len = file->size;
    }
    g_eda_ret = (uintptr_t)to_write;
    return VSF_ERR_NONE;
}

vsf_err_t vk_file_setsize(vk_file_t *file, uint64_t size)
{
    mock_file_node_t *node = (mock_file_node_t *)file;
    if (size > MOCK_MAX_DATA) {
        g_eda_ret = (uintptr_t)(intptr_t)-1;
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (size > file->size) {
        memset(node->data + file->size, 0, (size_t)(size - file->size));
    }
    file->size = size;
    node->data_len = size;
    g_eda_ret = 0;
    return VSF_ERR_NONE;
}

vsf_err_t vk_fs_mount(vk_file_t *dir, const vk_fs_op_t *fsop, void *fsinfo)
{
    (void)dir;
    (void)fsop;
    (void)fsinfo;
    g_eda_ret = (uintptr_t)VSF_ERR_NONE;
    return VSF_ERR_NONE;
}

vsf_err_t vk_fs_unmount(vk_file_t *dir)
{
    (void)dir;
    g_eda_ret = (uintptr_t)VSF_ERR_NONE;
    return VSF_ERR_NONE;
}

static struct _reent g_reent;

struct _reent *__vsf_linux_getreent(void)
{
    return &g_reent;
}

void *vsf_linux_process_heap_malloc(vsf_linux_process_t *process, size_t size)
{
    (void)process;
    return malloc(size ? size : 1);
}

void *vsf_linux_process_heap_calloc(vsf_linux_process_t *process, size_t n, size_t size)
{
    (void)process;
    return calloc(n ? n : 1, size ? size : 1);
}

void vsf_linux_process_heap_free(vsf_linux_process_t *process, void *ptr)
{
    (void)process;
    free(ptr);
}

uint_fast64_t get_unaligned_cpu64(const void *p)
{
    uint64_t v = 0;
    memcpy(&v, p, sizeof(v));
    return v;
}

void put_unaligned_cpu64(uint_fast64_t val, void *p)
{
    uint64_t v = (uint64_t)val;
    memcpy(p, &v, sizeof(v));
}

#undef stderr
extern FILE *stderr;
FILE *__vsf_linux_stderr(void)
{
    return stderr;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    g_eda_ret = return_value;
    return true;
}

uint_fast32_t vk_mal_blksz(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op)
{
    (void)pthis;
    (void)addr;
    (void)size;
    (void)op;
    return 512;
}

vsf_err_t vk_mal_read(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, uint8_t *buff)
{
    (void)pthis;
    (void)addr;
    (void)size;
    (void)buff;
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t vk_mal_write(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, uint8_t *buff)
{
    (void)pthis;
    (void)addr;
    (void)size;
    (void)buff;
    return VSF_ERR_NOT_SUPPORT;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    if (a == 0) {
        return -1;
    }
    return (int_fast8_t)__builtin_ctzl((unsigned long)a);
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

int isatty(int fd)
{
    (void)fd;
    return 0;
}

int usleep(int micro_seconds)
{
    (void)micro_seconds;
    return 0;
}

int sigprocmask(int how, const sigset_t *set, sigset_t *oldset)
{
    (void)how;
    (void)set;
    if (oldset != NULL) {
        memset(oldset, 0, sizeof(*oldset));
    }
    return 0;
}

int sysinfo(struct sysinfo *info)
{
    memset(info, 0, sizeof(*info));
    info->totalram = 64 * 1024 * 1024;
    info->freeram = 32 * 1024 * 1024;
    return 0;
}
