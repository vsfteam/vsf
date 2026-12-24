/* @acsl-json {"unit": "shell_linux_fs", "description": "Linux FS dup2/dup3/cache-sync/close/eventfd/stream-eof/set_events/meminfo Plan-2 WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_LINUX_FS", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc"], "wp_args": ["-no-frama-c-stdlib", "-acsl-import", "test/spec/acsl/shell/sys/linux/kernel/fs/linux_fs_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["dup2", "dup3", "__vsf_linux_fs_write", "__vsf_linux_fs_setsize", "__vsf_linux_fs_close", "__vsf_linux_eventfd_read", "__vsf_linux_stream_eof", "vsf_linux_fd_set_events", "__vsf_linux_proc_meminfo_show_value"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "revert_dup2_self_noop", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "old": "    if (oldfd == newfd) {\n        return newfd;\n    }", "new": "    if (0) {\n        return newfd;\n    }"}, {"name": "revert_dup3_res_check", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "old": "    if (res >= 0) {\n        fcntl(newfd, F_SETFD, (flags & O_CLOEXEC) ? FD_CLOEXEC : 0);\n    }", "new": "    if (0 == res) {\n        fcntl(newfd, F_SETFD, (flags & O_CLOEXEC) ? FD_CLOEXEC : 0);\n    }"}, {"name": "revert_fs_write_cache_sync", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "old": "#if VSF_LINUX_CFG_FS_CACHE_SIZE > 0\n    if (priv->cache_size > 0) {\n        if (priv->cache_offset < priv->cache_size) {\n            if (VSF_ERR_NONE != vk_file_seek(file, priv->cache_pos + priv->cache_offset, VSF_FILE_SEEK_SET)) {\n                return -1;\n            }\n        }\n        priv->cache_size = 0;\n        priv->cache_offset = 0;\n    }\n#endif\n\n    while (count > 0) {", "new": "    while (count > 0) {"}, {"name": "revert_fs_setsize_cache_sync", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "old": "#if VSF_LINUX_CFG_FS_CACHE_SIZE > 0\n    if (priv->cache_size > 0) {\n        if (priv->cache_offset < priv->cache_size) {\n            vk_file_seek(file, priv->cache_pos + priv->cache_offset, VSF_FILE_SEEK_SET);\n        }\n        priv->cache_size = 0;\n        priv->cache_offset = 0;\n    }\n#endif\n\n    if (file->size != size) {", "new": "    if (file->size != size) {"}, {"name": "revert_fs_close_null_guard", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "old": "    if (priv->file != NULL) {\n        priv->file->attr &= ~VSF_FILE_ATTR_EXCL;\n    }", "new": "    priv->file->attr &= ~VSF_FILE_ATTR_EXCL;"}, {"name": "revert_eventfd_sem", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "old": "    if (priv->efd_flags & EFD_SEMAPHORE) {\n        counter = 1;\n        priv->counter--;\n    }", "new": "    if (priv->flags & EFD_SEMAPHORE) {\n        priv->counter--;\n    }"}, {"name": "revert_stream_eof_drain", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "old": "    return !vsf_stream_is_tx_connected(priv->stream_rx) && !vsf_stream_get_data_size(priv->stream_rx);", "new": "    return !vsf_stream_is_tx_connected(priv->stream_rx);"}, {"name": "revert_set_events_else_if", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "old": "    if (!locked) {\n        orig = vsf_protect_sched();\n        locked = true;\n    }\n    if (    (priv->events_callback[1].cb != NULL)", "new": "    else if (    (priv->events_callback[1].cb != NULL)"}, {"name": "revert_meminfo_pos_cnt", "file": "source/shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.c", "old": "    ctx->pos += cnt;", "new": "    ctx->pos += cur_size;"}]} */
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_FS_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_FS_CLASS_IMPLEMENT

#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/sysinfo.h>
#include <unistd.h>
#include <string.h>

/* Thin Plan-2 WP proof driver: all function contracts live in linux_fs_contracts.acsl,
 * zero /*@ annotations in source/. */

unsigned int acsl_deref_calls;
unsigned int acsl_ref_calls;
unsigned int acsl_create_calls;
int acsl_create_ret;
int acsl_dup2_ret;
unsigned int acsl_fcntl_setfd_calls;
int acsl_fcntl_setfd_arg;
unsigned int acsl_seek_calls;
uint64_t acsl_seek_pos;
vsf_err_t acsl_seek_ret;
unsigned int acsl_clear_status_calls;
unsigned int acsl_trig_pend_ret;
unsigned int acsl_stream_tx_connected;
unsigned int acsl_stream_data_size;
int acsl_snprintf_cnt;
unsigned int acsl_cb0_calls;
unsigned int acsl_cb1_calls;
int acsl_errno_val;
struct _reent acsl_reent;
vsf_linux_fd_t *acsl_sfd_old;
vsf_linux_fd_t *acsl_sfd_target;

void acsl_fd_cb0(vsf_linux_fd_priv_t *priv, void *param, short events, vsf_protect_t orig)
{
    (void)priv; (void)param; (void)events; (void)orig;
    acsl_cb0_calls++;
}

void acsl_fd_cb1(vsf_linux_fd_priv_t *priv, void *param, short events, vsf_protect_t orig)
{
    (void)priv; (void)param; (void)events; (void)orig;
    acsl_cb1_calls++;
}

int acsl_snprintf(char *str, size_t size, const char *fmt, unsigned long val);
#undef snprintf
#define snprintf acsl_snprintf

void acsl_put_unaligned_cpu64(uint_fast64_t val, void *p);
#undef put_unaligned_cpu64
#define put_unaligned_cpu64 acsl_put_unaligned_cpu64

#include "shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.c"
#include "shell/sys/linux/kernel/fs/vsf_linux_fs.c"
