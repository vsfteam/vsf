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

#include "component/test/vsf_test/vsf_test.h"

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_IMPLEMENT
#include "shell/sys/linux/vsf_linux.h"
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/sysinfo.h>
#include <errno.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_linux_proc_test_set_cur_eda(vsf_eda_t *eda);
extern void vsf_linux_proc_test_reset_signal_spy(void);
extern uint32_t vsf_linux_proc_test_get_signal_spy(vsf_thread_t **thread_out, int *sig_idx_out);

static void __vsf_test_linux_proc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static void __test_sig_handler(int sig)
{
    (void)sig;
}

static bool __s_linux_inited = false;
static vsf_linux_process_t *__s_root_proc = NULL;
static vsf_linux_thread_t *__s_root_thread = NULL;

static void __ensure_linux_root_context(vsf_test_ctx_t *ctx)
{
    if (!__s_linux_inited) {
        static uint8_t s_buf_in[16], s_buf_out[16], s_buf_err[16];
        static vsf_mem_stream_t s_in = { VSF_MEM_STREAM_INIT(s_buf_in, sizeof(s_buf_in)) };
        static vsf_mem_stream_t s_out = { VSF_MEM_STREAM_INIT(s_buf_out, sizeof(s_buf_out)) };
        static vsf_mem_stream_t s_err = { VSF_MEM_STREAM_INIT(s_buf_err, sizeof(s_buf_err)) };
        vsf_stream_init(&s_in.use_as__vsf_stream_t);
        vsf_stream_init(&s_out.use_as__vsf_stream_t);
        vsf_stream_init(&s_err.use_as__vsf_stream_t);
        vsf_linux_stdio_stream_t stdio_stream = {
            .in  = &s_in.use_as__vsf_stream_t,
            .out = &s_out.use_as__vsf_stream_t,
            .err = &s_err.use_as__vsf_stream_t,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_linux_init(&stdio_stream));

        __s_root_proc = vsf_linux_get_process(0);
        VSF_TEST_ASSERT_CTX(ctx, __s_root_proc != NULL);
        __s_root_proc->id.pid = 10;
        __s_root_proc->id.gid = 10;
        if (__s_root_proc->working_dir == NULL) {
            __s_root_proc->working_dir = strdup("/");
        }
        vsf_dlist_peek_head(vsf_linux_thread_t, thread_node, &__s_root_proc->thread_list, __s_root_thread);
        VSF_TEST_ASSERT_CTX(ctx, __s_root_thread != NULL);
        __s_linux_inited = true;
    }
    vsf_linux_proc_test_set_cur_eda(&__s_root_thread->use_as__vsf_eda_t);
}

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_shell_linux_proc = {
    .name          = "shell.linux.proc",
    .tags          = "unit,shell,linux,proc",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 6u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_linux_proc_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_proc);

/*============================ IMPLEMENTATION ================================*/

static void __test_process_ids_inherited(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    vsf_linux_process_t *child = vsf_linux_create_process(0, 0, 0);
    VSF_TEST_ASSERT_CTX(ctx, child != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, child->id.ppid, __s_root_proc->id.pid);
    VSF_TEST_ASSERT_EQ_CTX(ctx, child->id.gid, __s_root_proc->id.gid);
    VSF_TEST_ASSERT_NE_CTX(ctx, child->id.pid, __s_root_proc->id.pid);

    vsf_linux_detach_process(child);
    vsf_linux_delete_process(child);
}

static void __test_pipe2_nonblock(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int pipefd[2] = { -1, -1 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, pipe2(pipefd, O_NONBLOCK), 0);
    VSF_TEST_ASSERT_CTX(ctx, (pipefd[0] >= 0) && (pipefd[1] >= 0));

    /* O_NONBLOCK must be on file status flags (F_GETFL), NOT fd flags (F_GETFD) */
    VSF_TEST_ASSERT_CTX(ctx, (fcntl(pipefd[0], F_GETFL) & O_NONBLOCK) != 0);
    VSF_TEST_ASSERT_CTX(ctx, (fcntl(pipefd[1], F_GETFL) & O_NONBLOCK) != 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(pipefd[0], F_GETFD) & FD_CLOEXEC, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(pipefd[1], F_GETFD) & FD_CLOEXEC, 0);

    /* Non-blocking read on empty pipe must return -1 with EAGAIN without blocking */
    char ch = 0;
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, read(pipefd[0], &ch, 1), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EAGAIN);

    close(pipefd[0]);
    close(pipefd[1]);

    /* Both O_CLOEXEC and O_NONBLOCK together */
    int pipefd2[2] = { -1, -1 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, pipe2(pipefd2, O_CLOEXEC | O_NONBLOCK), 0);
    VSF_TEST_ASSERT_CTX(ctx, (fcntl(pipefd2[0], F_GETFD) & FD_CLOEXEC) != 0);
    VSF_TEST_ASSERT_CTX(ctx, (fcntl(pipefd2[0], F_GETFL) & O_NONBLOCK) != 0);
    close(pipefd2[0]);
    close(pipefd2[1]);
}

static void __test_sigaction_query_and_install(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    /* Query default handler with act == NULL must succeed and report SIG_DFL */
    struct sigaction oldact;
    memset(&oldact, 0xCC, sizeof(oldact));
    VSF_TEST_ASSERT_EQ_CTX(ctx, sigaction(SIGUSR1, NULL, &oldact), 0);
    VSF_TEST_ASSERT_CTX(ctx, oldact.sa_handler == SIG_DFL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oldact.sa_flags, 0);

    /* Install handler and query back with act == NULL */
    struct sigaction act = { 0 };
    act.sa_handler = __test_sig_handler;
    act.sa_flags = SA_RESTART;
    sigemptyset(&act.sa_mask);
    sigaddset(&act.sa_mask, SIGUSR2);

    VSF_TEST_ASSERT_EQ_CTX(ctx, sigaction(SIGUSR1, &act, &oldact), 0);
    VSF_TEST_ASSERT_CTX(ctx, oldact.sa_handler == SIG_DFL);

    struct sigaction queried = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, sigaction(SIGUSR1, NULL, &queried), 0);
    VSF_TEST_ASSERT_CTX(ctx, queried.sa_handler == __test_sig_handler);
    VSF_TEST_ASSERT_EQ_CTX(ctx, queried.sa_flags, SA_RESTART);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sigismember(&queried.sa_mask, SIGUSR2), 1);
}

static void __test_waitpid_wnohang(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    /* No children with WNOHANG -> 0 */
    int status = -1;
    VSF_TEST_ASSERT_EQ_CTX(ctx, waitpid(-1, &status, WNOHANG), 0);

    /* Running child with WNOHANG (both pid = -1 and specific pid) -> 0 */
    vsf_linux_process_t *child = vsf_linux_create_process(0, 0, 0);
    VSF_TEST_ASSERT_CTX(ctx, child != NULL);
    child->status = PID_STATUS_RUNNING;
    VSF_TEST_ASSERT_EQ_CTX(ctx, waitpid(-1, &status, WNOHANG), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, waitpid(child->id.pid, &status, WNOHANG), 0);

    /* Exited child (status == 0) with WNOHANG -> child pid and exit status */
    pid_t cpid = child->id.pid;
    vsf_linux_thread_t *cthread = NULL;
    vsf_dlist_remove_head(vsf_linux_thread_t, thread_node, &child->thread_list, cthread);
    if (cthread != NULL) {
        vsf_linux_process_heap_free(child, cthread);
    }
    vsf_linux_cleanup_process(child);
    child->status = 0;
    child->exit_status = 42;
    VSF_TEST_ASSERT_EQ_CTX(ctx, waitpid(cpid, &status, WNOHANG), cpid);
    VSF_TEST_ASSERT_EQ_CTX(ctx, status, 42);
}

static void __test_sigprocmask_unblock_pending(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    sigset_t blk, empty, old;
    sigemptyset(&blk);
    sigemptyset(&empty);
    sigaddset(&blk, SIGUSR1);

    VSF_TEST_ASSERT_EQ_CTX(ctx, sigprocmask(SIG_BLOCK, &blk, &old), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sigismember(&__s_root_proc->sig.mask, SIGUSR1), 1);

    /* Mark SIGUSR1 pending while masked */
    __s_root_proc->sig.pending.sig[0] |= 1ULL << SIGUSR1;
    vsf_linux_proc_test_reset_signal_spy();

    /* SIG_UNBLOCK must deliver pending SIGUSR1 */
    VSF_TEST_ASSERT_EQ_CTX(ctx, sigprocmask(SIG_UNBLOCK, &blk, &old), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sigismember(&old, SIGUSR1), 1);
    vsf_thread_t *sig_thread = NULL;
    int sig_idx = -1;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_proc_test_get_signal_spy(&sig_thread, &sig_idx), 1u);
    VSF_TEST_ASSERT_CTX(ctx, sig_thread == &__s_root_thread->use_as__vsf_thread_t);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sig_idx, SIGUSR1 - 1);

    /* SIG_SETMASK unblocking pending SIGUSR2 must also deliver */
    sigset_t blk2;
    sigemptyset(&blk2);
    sigaddset(&blk2, SIGUSR2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sigprocmask(SIG_BLOCK, &blk2, NULL), 0);
    __s_root_proc->sig.pending.sig[0] = 1ULL << SIGUSR2;
    vsf_linux_proc_test_reset_signal_spy();

    VSF_TEST_ASSERT_EQ_CTX(ctx, sigprocmask(SIG_SETMASK, &empty, NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_proc_test_get_signal_spy(&sig_thread, &sig_idx), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sig_idx, SIGUSR2 - 1);
    __s_root_proc->sig.pending.sig[0] = 0;
}

static void __test_sysinfo_initialized(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    struct sysinfo info;
    memset(&info, 0xAA, sizeof(info));
    VSF_TEST_ASSERT_EQ_CTX(ctx, sysinfo(&info), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, info.mem_unit, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, info.totalram, 65536u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, info.freeram, 65536u - 1234u);
    VSF_TEST_ASSERT_CTX(ctx, info.procs >= 1u);
}

static void __vsf_test_linux_proc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0: __test_process_ids_inherited(ctx); break;
    case 1: __test_pipe2_nonblock(ctx); break;
    case 2: __test_sigaction_query_and_install(ctx); break;
    case 3: __test_waitpid_wnohang(ctx); break;
    case 4: __test_sigprocmask_unblock_pending(ctx); break;
    case 5: __test_sysinfo_initialized(ctx); break;
    default: VSF_TEST_ASSERT_CTX(ctx, false); break;
    }
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}
