#ifndef LINUX_FS_DIFF_STUB_H
#define LINUX_FS_DIFF_STUB_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

typedef int (*linux_fs_trigger_pend_hook_t)(void *trig, int64_t timeout, void *ctx);

void linux_fs_diff_reset_env(void);
void linux_fs_diff_set_trigger_hook(linux_fs_trigger_pend_hook_t hook, void *ctx);
int linux_fs_diff_get_trigger_signal_count(void);
void linux_fs_diff_reset_trigger_signal_count(void);
int linux_fs_diff_get_vfs_file_ref(const char *path);
int linux_fs_diff_get_res_alloc_live(void);
void linux_fs_diff_set_proc_path(const char *path);
void linux_fs_diff_cleanup_env(void);

#endif
