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
#define __VSF_LINUX_CLASS_IMPLEMENT
#include "shell/sys/linux/vsf_linux.h"
#include "linux_proc_sig_integ_ipc.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

/*============================ LOCAL VARIABLES ===============================*/

static volatile pid_t s_child_ids_pid = 0;
static volatile pid_t s_child_ids_ppid = 0;
static volatile pid_t s_child_ids_gid = 0;
static volatile bool s_child_ids_ran = false;

static volatile bool s_wait_child_started = false;
static volatile bool s_wait_child_release = false;

static volatile int s_sigusr1_count = 0;
static volatile int s_sigusr1_last = 0;
static volatile int s_sigusr2_count = 0;
static volatile int s_sigusr2_last = 0;

/*============================ IMPLEMENTATION ================================*/

static void __sig_usr1_handler(int sig)
{
    s_sigusr1_last = sig;
    s_sigusr1_count++;
}

static void __sig_usr2_handler(int sig)
{
    s_sigusr2_last = sig;
    s_sigusr2_count++;
}

static int __child_ids_entry(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    s_child_ids_pid = getpid();
    s_child_ids_ppid = getppid();
    s_child_ids_gid = getpgrp();
    s_child_ids_ran = true;
    return 7;
}

static int __child_wait_gate_entry(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    s_wait_child_started = true;
    while (!s_wait_child_release) {
        usleep(2000);
    }
    return 42;
}

static void __exec_scenario_process_ids(linux_proc_sig_result_t *res)
{
    setpgid(0, 0);
    pid_t parent_pid = getpid();
    pid_t parent_gid = getpgrp();
    s_child_ids_pid = 0;
    s_child_ids_ppid = 0;
    s_child_ids_gid = 0;
    s_child_ids_ran = false;

    vsf_linux_process_t *child = vsf_linux_create_process(0, 0, 0);
    if (NULL == child) {
        return;
    }
    child->ctx.entry = __child_ids_entry;
    pid_t expected_cpid = child->id.pid;
    if (vsf_linux_start_process(child) < 0) {
        vsf_linux_delete_process(child);
        return;
    }

    int status = -1;
    pid_t reaped = waitpid(expected_cpid, &status, 0);
    res->val[0] = (int64_t)parent_pid;
    res->val[1] = (int64_t)parent_gid;
    res->val[2] = s_child_ids_ran ? 1 : 0;
    res->val[3] = (int64_t)s_child_ids_pid;
    res->val[4] = (int64_t)s_child_ids_ppid;
    res->val[5] = (int64_t)s_child_ids_gid;
    res->val[6] = (int64_t)reaped;
    res->val[7] = (int64_t)expected_cpid;
    res->val[8] = WIFEXITED(status) ? 1 : 0;
    res->val[9] = (int64_t)WEXITSTATUS(status);
    res->ok = true;
}

static void __exec_scenario_pipe2_nonblock(linux_proc_sig_result_t *res)
{
    int fds[2] = { -1, -1 };
    int rc1 = pipe2(fds, O_NONBLOCK | O_CLOEXEC);
    if (rc1 != 0) {
        return;
    }

    res->val[0] = (int64_t)rc1;
    res->val[1] = (int64_t)((fcntl(fds[0], F_GETFL) & O_NONBLOCK) != 0);
    res->val[2] = (int64_t)((fcntl(fds[1], F_GETFL) & O_NONBLOCK) != 0);
    res->val[3] = (int64_t)((fcntl(fds[0], F_GETFD) & FD_CLOEXEC) != 0);
    res->val[4] = (int64_t)((fcntl(fds[1], F_GETFD) & FD_CLOEXEC) != 0);

    char ch = 0;
    errno = 0;
    ssize_t empty_rd = read(fds[0], &ch, 1);
    res->val[5] = (int64_t)empty_rd;
    res->val[6] = (int64_t)errno;

    ssize_t wr = write(fds[1], "PQ", 2);
    char buf[4] = { 0 };
    ssize_t rd = read(fds[0], buf, 2);
    res->val[7] = (int64_t)wr;
    res->val[8] = (int64_t)rd;
    memcpy(res->text, buf, 3);

    close(fds[0]);
    close(fds[1]);

    int fds2[2] = { -1, -1 };
    int rc2 = pipe2(fds2, O_NONBLOCK);
    res->val[9] = (int64_t)rc2;
    res->val[10] = (int64_t)((fcntl(fds2[0], F_GETFL) & O_NONBLOCK) != 0);
    res->val[11] = (int64_t)(fcntl(fds2[0], F_GETFD) & FD_CLOEXEC);
    if (rc2 == 0) {
        close(fds2[0]);
        close(fds2[1]);
    }
    res->ok = true;
}

static void __exec_scenario_sigaction_query_install(linux_proc_sig_result_t *res)
{
    struct sigaction oldact;
    memset(&oldact, 0xCC, sizeof(oldact));
    int rc_query = sigaction(SIGUSR1, NULL, &oldact);

    s_sigusr1_count = 0;
    s_sigusr1_last = 0;
    struct sigaction act = { 0 };
    act.sa_handler = __sig_usr1_handler;
    act.sa_flags = SA_RESTART;
    sigemptyset(&act.sa_mask);
    sigaddset(&act.sa_mask, SIGUSR2);
    int rc_set = sigaction(SIGUSR1, &act, &oldact);

    struct sigaction queried = { 0 };
    int rc_re_query = sigaction(SIGUSR1, NULL, &queried);
    int rc_kill = kill(getpid(), SIGUSR1);
    usleep(10000);

    struct sigaction dfl = { 0 };
    dfl.sa_handler = SIG_DFL;
    (void)sigaction(SIGUSR1, &dfl, NULL);

    res->val[0] = (int64_t)rc_query;
    res->val[1] = (oldact.sa_handler == SIG_DFL) ? 1 : 0;
    res->val[2] = (int64_t)rc_set;
    res->val[3] = (int64_t)rc_re_query;
    res->val[4] = (queried.sa_handler == __sig_usr1_handler) ? 1 : 0;
    res->val[5] = (int64_t)queried.sa_flags;
    res->val[6] = (int64_t)sigismember(&queried.sa_mask, SIGUSR2);
    res->val[7] = (int64_t)rc_kill;
    res->val[8] = (int64_t)s_sigusr1_count;
    res->val[9] = (int64_t)s_sigusr1_last;
    res->ok = true;
}

static void __exec_scenario_waitpid_wnohang(linux_proc_sig_result_t *res)
{
    int status = -1;
    pid_t no_child_ret = waitpid(-1, &status, WNOHANG);

    s_wait_child_started = false;
    s_wait_child_release = false;
    vsf_linux_process_t *child = vsf_linux_create_process(0, 0, 0);
    if (NULL == child) {
        return;
    }
    child->ctx.entry = __child_wait_gate_entry;
    pid_t cpid = child->id.pid;
    if (vsf_linux_start_process(child) < 0) {
        vsf_linux_delete_process(child);
        return;
    }

    for (int i = 0; (i < 500) && !s_wait_child_started; i++) {
        usleep(2000);
    }

    pid_t live_any = waitpid(-1, &status, WNOHANG);
    pid_t live_pid = waitpid(cpid, &status, WNOHANG);
    s_wait_child_release = true;

    pid_t reaped = 0;
    for (int i = 0; i < 500; i++) {
        reaped = waitpid(cpid, &status, WNOHANG);
        if (reaped != 0) {
            break;
        }
        usleep(2000);
    }

    res->val[0] = (int64_t)no_child_ret;
    res->val[1] = s_wait_child_started ? 1 : 0;
    res->val[2] = (int64_t)live_any;
    res->val[3] = (int64_t)live_pid;
    res->val[4] = (int64_t)reaped;
    res->val[5] = (int64_t)cpid;
    res->val[6] = WIFEXITED(status) ? 1 : 0;
    res->val[7] = (int64_t)WEXITSTATUS(status);
    res->ok = true;
}

static void __exec_scenario_sigprocmask_deliver(linux_proc_sig_result_t *res)
{
    struct sigaction act1 = { 0 };
    struct sigaction act2 = { 0 };
    act1.sa_handler = __sig_usr1_handler;
    act2.sa_handler = __sig_usr2_handler;
    sigaction(SIGUSR1, &act1, NULL);
    sigaction(SIGUSR2, &act2, NULL);

    s_sigusr1_count = 0;
    s_sigusr1_last = 0;
    s_sigusr2_count = 0;
    s_sigusr2_last = 0;

    sigset_t blk1, blk2, empty, old;
    sigemptyset(&blk1);
    sigemptyset(&blk2);
    sigemptyset(&empty);
    sigaddset(&blk1, SIGUSR1);
    sigaddset(&blk2, SIGUSR2);

    int rc_blk1 = sigprocmask(SIG_BLOCK, &blk1, NULL);
    int rc_kill1 = kill(getpid(), SIGUSR1);
    usleep(10000);
    int count_while_blocked = s_sigusr1_count;

    int rc_unblk1 = sigprocmask(SIG_UNBLOCK, &blk1, &old);
    usleep(10000);
    int count_after_unblock = s_sigusr1_count;

    int rc_blk2 = sigprocmask(SIG_BLOCK, &blk2, NULL);
    int rc_kill2 = kill(getpid(), SIGUSR2);
    usleep(10000);
    int count2_while_blocked = s_sigusr2_count;
    int rc_setmask = sigprocmask(SIG_SETMASK, &empty, NULL);
    usleep(10000);

    res->val[0] = (int64_t)rc_blk1;
    res->val[1] = (int64_t)rc_kill1;
    res->val[2] = (int64_t)count_while_blocked;
    res->val[3] = (int64_t)rc_unblk1;
    res->val[4] = (int64_t)sigismember(&old, SIGUSR1);
    res->val[5] = (int64_t)count_after_unblock;
    res->val[6] = (int64_t)s_sigusr1_last;
    res->val[7] = (int64_t)rc_blk2;
    res->val[8] = (int64_t)rc_kill2;
    res->val[9] = (int64_t)count2_while_blocked;
    res->val[10] = (int64_t)rc_setmask;
    res->val[11] = ((int64_t)s_sigusr2_count << 8) | (int64_t)s_sigusr2_last;
    res->ok = true;
}

static int __linux_proc_sig_init_main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    linux_proc_sig_host_notify_ready();

    while (true) {
        uint32_t case_idx = 0u;
        int cmd = linux_proc_sig_host_poll_req(&case_idx);
        if (cmd < 0) {
            break;
        }
        if (cmd == 0) {
            usleep(1000);
            continue;
        }

        linux_proc_sig_result_t res;
        memset(&res, 0, sizeof(res));
        switch (case_idx) {
        case 0u: __exec_scenario_process_ids(&res); break;
        case 1u: __exec_scenario_pipe2_nonblock(&res); break;
        case 2u: __exec_scenario_sigaction_query_install(&res); break;
        case 3u: __exec_scenario_waitpid_wnohang(&res); break;
        case 4u: __exec_scenario_sigprocmask_deliver(&res); break;
        default: break;
        }
        linux_proc_sig_host_notify_done(&res);
    }

    linux_proc_sig_host_notify_init_exit();
    return 0;
}

int vsf_linux_create_fhs(void)
{
    int err = vsf_linux_vfs_init();
    if (err != 0) {
        return err;
    }
    if (mkdir("/bin", 0) != 0) {
        return -1;
    }
    return (vsf_linux_fs_bind_executable("/bin/init", __linux_proc_sig_init_main) < 0) ? -1 : 0;
}

bool linux_proc_sig_boot_linux(void)
{
    static uint8_t s_in_buf[64], s_out_buf[256], s_err_buf[256];
    static vsf_mem_stream_t s_in = { VSF_MEM_STREAM_INIT(s_in_buf, sizeof(s_in_buf)) };
    static vsf_mem_stream_t s_out = { VSF_MEM_STREAM_INIT(s_out_buf, sizeof(s_out_buf)) };
    static vsf_mem_stream_t s_err = { VSF_MEM_STREAM_INIT(s_err_buf, sizeof(s_err_buf)) };

    vsf_stream_init(&s_in.use_as__vsf_stream_t);
    vsf_stream_init(&s_out.use_as__vsf_stream_t);
    vsf_stream_init(&s_err.use_as__vsf_stream_t);
    vsf_linux_stdio_stream_t stdio_stream = {
        .in  = &s_in.use_as__vsf_stream_t,
        .out = &s_out.use_as__vsf_stream_t,
        .err = &s_err.use_as__vsf_stream_t,
    };
    return VSF_ERR_NONE == vsf_linux_init(&stdio_stream);
}
