/* @acsl-json {"unit": "shell_linux_proc_sig", "description": "Linux shell proc/sig fixes (ppid/gid, pipe2 O_NONBLOCK, sigaction NULL act, waitpid WNOHANG, sigprocmask unblock) WP/RTE + revert mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/shell/linux/proc_sig/cfg", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-Dstrlcpy=__wrap_strlcpy", "-Dstrscpy=__wrap_strscpy"], "wp_args": ["-no-frama-c-stdlib", "-acsl-import", "test/spec/acsl/shell/linux/proc_sig/linux_proc_sig_contracts.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["__wrap_pipe2", "__wrap_sigaction", "vsf_linux_waitpid", "__wrap_sigprocmask", "vsf_linux_create_process"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "revert_ppid", "file": "source/shell/sys/linux/vsf_linux.c", "old": "        process->id.ppid = cur_process->id.pid;", "new": "        ((void)0);"}, {"name": "revert_gid", "file": "source/shell/sys/linux/vsf_linux.c", "old": "        process->id.gid = cur_process->id.gid;", "new": "        ((void)0);"}, {"name": "revert_pipe2_nonblock", "file": "source/shell/sys/linux/vsf_linux.c", "old": "            fcntl(pipefd[0], F_SETFL, fcntl(pipefd[0], F_GETFL) | O_NONBLOCK);", "new": "            fcntl(pipefd[0], F_SETFD, O_NONBLOCK);"}, {"name": "revert_sigaction_null_act", "file": "source/shell/sys/linux/vsf_linux.c", "old": "    if (act != NULL) {", "new": "    if (1) {"}, {"name": "revert_waitpid_wnohang_pid", "file": "source/shell/sys/linux/vsf_linux.c", "old": "    if (options & ~WNOHANG) {", "new": "    if (options != 0) {"}, {"name": "revert_sigprocmask_deliver", "file": "source/shell/sys/linux/vsf_linux.c", "old": "        if (((how == SIG_UNBLOCK) || (how == SIG_SETMASK)) && (deliverable != 0)) {", "new": "        if ((how == SIG_BLOCK) && (deliverable != 0)) {"}]} */

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#include "vsf_acsl_linux_proc_cfg.h"
#include "vsf.h"
#undef ITIMER_REAL
#undef ITIMER_VIRTUAL
#undef ITIMER_PROF
#define set wp_sigset_p
#include <signal.h>
#undef set
#include "shell/sys/linux/vsf_linux.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int wp_pipe_fd0_fd;
int wp_pipe_fd1_fd;
int wp_pipe_fd0_fl;
int wp_pipe_fd1_fl;
uint32_t wp_sig_deliver_cnt;
uint32_t wp_calloc_cnt;
vsf_linux_process_t *wp_cur_proc;
vsf_linux_thread_t *wp_cur_thr;
vsf_linux_process_t *wp_child_proc;
vsf_linux_sig_handler_t *wp_sig_slot;
char *wp_strdup_buf;

extern int wp_fcntl_3(int fd, int cmd, int arg);
#define __WP_FCNTL_SEL(_1, _2, _3, NAME, ...)   NAME
#define __WP_FCNTL_2(fd, cmd)                   wp_fcntl_3((fd), (cmd), 0)
#define __WP_FCNTL_3(fd, cmd, arg)              wp_fcntl_3((fd), (cmd), (arg))
#undef fcntl
#define fcntl(...) __WP_FCNTL_SEL(__VA_ARGS__, __WP_FCNTL_3, __WP_FCNTL_2)(__VA_ARGS__)

#define set wp_sigset_p
#include "shell/sys/linux/vsf_linux.c"
#undef set
#undef fcntl
