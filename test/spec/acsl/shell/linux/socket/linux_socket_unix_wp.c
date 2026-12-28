/* @acsl-json {"unit": "shell_linux_socket_unix", "description": "Linux shell socketpair fail cleanup and unix socket write OOM / fini listener & stream cleanup WP/RTE + revert mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/shell/linux/socket/cfg", "-Itest/unit/shell/linux/socket/mock", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-Dstrlcpy=__wrap_strlcpy", "-Dstrscpy=__wrap_strscpy"], "wp_args": ["-no-frama-c-stdlib", "-acsl-import", "test/spec/acsl/shell/linux/socket/linux_socket_unix_contracts.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["__wrap_socketpair", "__vsf_linux_socket_unix_write", "__vsf_linux_socket_unix_fini"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "revert_socketpair_fail_cleanup", "file": "source/shell/sys/linux/kernel/socket/vsf_linux_socket.c", "old": "    if (((vsf_linux_socket_op_t *)sfd[0]->op)->fn_socketpair(sfd[0], sfd[1]) != 0) {\n        goto fail;\n    }\n    return 0;", "new": "    return ((vsf_linux_socket_op_t *)sfd[0]->op)->fn_socketpair(sfd[0], sfd[1]);"}, {"name": "revert_unix_write_oom", "file": "source/shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c", "old": "        if (NULL == tx_msg) {", "new": "        if (NULL == priv->target) {"}, {"name": "revert_unix_fini_listener", "file": "source/shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c", "old": "        priv->rw.listener = NULL;", "new": "        ((void)0);"}]} */

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_SOCKET_CLASS_INHERIT__
#include "vsf_acsl_linux_socket_cfg.h"
#include "vsf.h"
#undef ITIMER_REAL
#undef ITIMER_VIRTUAL
#undef ITIMER_PROF
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/kernel/socket/vsf_linux_socket.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

uint32_t wp_close_cnt;
void *wp_malloc_ret;
vsf_linux_fd_t *wp_fd0;
vsf_linux_fd_t *wp_fd1;
struct msghdr *wp_tx_msg_ptr;

#include "shell/sys/linux/kernel/socket/vsf_linux_socket.c"
#include "shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c"
