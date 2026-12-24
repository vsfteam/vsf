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

#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#include "shell/sys/linux/vsf_linux.h"

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/eventfd.h>
#include <sys/epoll.h>
#include <string.h>

/*============================ PROTOTYPES ====================================*/

extern void vsf_linux_fs_test_set_cur_eda(vsf_eda_t *eda);
extern void vsf_linux_fs_test_fail_malloc_after(int pass_count);
extern void vsf_linux_fs_test_set_poison_malloc(bool enable);
extern void vsf_linux_fs_test_set_trig_pend_ret(int ret);
extern void vsf_linux_fs_test_reset_vfs(void);
extern void vsf_linux_fs_test_reset_file_counters(void);
extern uint32_t vsf_linux_fs_test_get_file_open_cnt(void);
extern uint32_t vsf_linux_fs_test_get_file_close_cnt(void);
extern int __vsf_linux_fd_create_ex(vsf_linux_process_t *process, vsf_linux_fd_t **sfd,
        const vsf_linux_fd_op_t *op, int fd_min, vsf_linux_fd_priv_t *priv);
extern int vsf_linux_vfs_init(void);

typedef struct test_epollfd_priv_t {
    implement(vsf_linux_fd_priv_t)
    vsf_dlist_t fd_list;
    vsf_dlist_t rdy_list;
    vsf_linux_trigger_t *trigger;
} test_epollfd_priv_t;

static void __vsf_test_linux_fs_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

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
        vsf_linux_fs_test_reset_vfs();

        vsf_linux_stdio_stream_t stdio_stream = {
            .in  = &s_in.use_as__vsf_stream_t,
            .out = &s_out.use_as__vsf_stream_t,
            .err = &s_err.use_as__vsf_stream_t,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_linux_init(&stdio_stream));

        __s_root_proc = vsf_linux_get_process(0);
        VSF_TEST_ASSERT_CTX(ctx, __s_root_proc != NULL);
        if (__s_root_proc->working_dir == NULL) {
            __s_root_proc->working_dir = strdup("/");
        }
        if (__s_root_proc->path[0] == '\0') {
            strcpy(__s_root_proc->path, "/dev/null");
        }
        vsf_dlist_peek_head(vsf_linux_thread_t, thread_node, &__s_root_proc->thread_list, __s_root_thread);
        VSF_TEST_ASSERT_CTX(ctx, __s_root_thread != NULL);
        vsf_linux_fs_test_set_cur_eda(&__s_root_thread->use_as__vsf_eda_t);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_vfs_init(), 0);
        __s_linux_inited = true;
    }
    vsf_linux_fs_test_set_cur_eda(&__s_root_thread->use_as__vsf_eda_t);
    vsf_linux_fs_test_fail_malloc_after(0);
    vsf_linux_fs_test_set_poison_malloc(false);
    vsf_linux_fs_test_set_trig_pend_ret(0);
}

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_shell_linux_fs = {
    .name          = "shell.linux.fs",
    .tags          = "unit,shell,linux,fs",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 9u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_linux_fs_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_fs);

/*============================ IMPLEMENTATION ================================*/

static void __test_dup2_dup3_and_fcntl(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int fd1 = eventfd(0, EFD_CLOEXEC);
    int fd2 = eventfd(0, 0);
    VSF_TEST_ASSERT_CTX(ctx, (fd1 >= 0) && (fd2 >= 0) && (fd1 != fd2));

    vsf_linux_fd_t *sfd1 = vsf_linux_fd_get(fd1);
    vsf_linux_fd_t *sfd2 = vsf_linux_fd_get(fd2);
    VSF_TEST_ASSERT_CTX(ctx, (sfd1 != NULL) && (sfd2 != NULL));
    vsf_linux_fd_priv_t *priv1 = sfd1->priv;
    VSF_TEST_ASSERT_EQ_CTX(ctx, priv1->ref, 1);

    /* dup2(fd1, fd1) is a no-op and must not deref or alter FD_CLOEXEC */
    VSF_TEST_ASSERT_EQ_CTX(ctx, dup2(fd1, fd1), fd1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, priv1->ref, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(fd1, F_GETFD, 0) & FD_CLOEXEC, FD_CLOEXEC);

    /* Invalid oldfd / out-of-range newfd fail with EBADF */
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, dup2(99, fd2), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EBADF);
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, dup2(fd1, VSF_LINUX_CFG_FD_BITMAP_SIZE), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EBADF);

    /* dup2 onto occupied fd2 closes old priv2, shares priv1, clears FD_CLOEXEC */
    VSF_TEST_ASSERT_EQ_CTX(ctx, dup2(fd1, fd2), fd2);
    VSF_TEST_ASSERT_CTX(ctx, sfd2->priv == priv1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, priv1->ref, 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(fd2, F_GETFD, 0) & FD_CLOEXEC, 0);

    /* F_DUPFD must never clobber an already occupied target fd */
    int fd3 = fcntl(fd1, F_DUPFD, fd2);
    VSF_TEST_ASSERT_CTX(ctx, (fd3 > fd2) && (vsf_linux_fd_get(fd3)->priv == priv1));
    VSF_TEST_ASSERT_EQ_CTX(ctx, priv1->ref, 3);

    /* F_SETFD must overwrite fd_flags (clearing FD_CLOEXEC), not OR-only */
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(fd1, F_SETFD, 0), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(fd1, F_GETFD, 0), 0);

    /* dup3 validates self/invalid flags and applies O_CLOEXEC on res > 0 */
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, dup3(fd1, fd1, 0), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EINVAL);
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, dup3(fd1, fd2, O_SYNC), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EINVAL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dup3(fd1, fd2, O_CLOEXEC), fd2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(fd2, F_GETFD, 0) & FD_CLOEXEC, FD_CLOEXEC);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(fd1, F_GETFD, 0) & FD_CLOEXEC, 0);

    close(fd3);
    close(fd2);
    close(fd1);
}

static void __test_fd_create_bounds_and_oom_cleanup(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int fd1 = eventfd(1, 0);
    VSF_TEST_ASSERT_CTX(ctx, fd1 >= 0);
    vsf_linux_fd_t *sfd1 = vsf_linux_fd_get(fd1);
    vsf_linux_fd_priv_t *priv1 = sfd1->priv;
    VSF_TEST_ASSERT_EQ_CTX(ctx, priv1->ref, 1);

    /* Out-of-bounds fd_min must return -1 (EMFILE) and not leak priv1->ref */
    vsf_linux_fd_t *out_sfd = (vsf_linux_fd_t *)(uintptr_t)0x1;
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, __vsf_linux_fd_create_ex(NULL, &out_sfd, sfd1->op,
        VSF_LINUX_CFG_FD_BITMAP_SIZE, priv1), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EMFILE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, priv1->ref, 1);
    VSF_TEST_ASSERT_CTX(ctx, out_sfd == (vsf_linux_fd_t *)(uintptr_t)0x1);

    /* Full fd table returns -1 (EMFILE) instead of asserting */
    int fds[VSF_LINUX_CFG_FD_BITMAP_SIZE];
    int count = 0;
    while (count < VSF_LINUX_CFG_FD_BITMAP_SIZE) {
        int f = dup(fd1);
        if (f < 0) {
            VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EMFILE);
            break;
        }
        fds[count++] = f;
    }
    VSF_TEST_ASSERT_CTX(ctx, count > 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, priv1->ref, 1 + count);

    for (int i = 0; i < count; i++) {
        close(fds[i]);
    }
    close(fd1);
}

static void __test_eventfd_flags_and_semaphore(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int efd = eventfd(3, EFD_SEMAPHORE | EFD_NONBLOCK | EFD_CLOEXEC);
    VSF_TEST_ASSERT_CTX(ctx, efd >= 0);

    vsf_linux_fd_t *sfd = vsf_linux_fd_get(efd);
    VSF_TEST_ASSERT_CTX(ctx, sfd != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(efd, F_GETFD, 0) & FD_CLOEXEC, FD_CLOEXEC);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(efd, F_GETFL, 0) & O_NONBLOCK, O_NONBLOCK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_fd_get_status(sfd->priv, POLLIN), POLLIN);

    eventfd_t val = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, eventfd_read(efd, &val), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, val, (eventfd_t)1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_fd_get_status(sfd->priv, POLLIN), POLLIN);

    VSF_TEST_ASSERT_EQ_CTX(ctx, eventfd_read(efd, &val), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, val, (eventfd_t)1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, eventfd_read(efd, &val), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, val, (eventfd_t)1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_fd_get_status(sfd->priv, POLLIN), 0);

    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, eventfd_read(efd, &val), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EAGAIN);

    close(efd);
}

static void __test_fs_cache_write_truncate_and_append(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int fd = open("/cache_test.bin", O_CREAT | O_RDWR | O_TRUNC, 0666);
    VSF_TEST_ASSERT_CTX(ctx, fd >= 0);

    uint8_t init_data[48];
    for (int i = 0; i < (int)sizeof(init_data); i++) {
        init_data[i] = (uint8_t)i;
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, write(fd, init_data, sizeof(init_data)), (ssize_t)sizeof(init_data));
    VSF_TEST_ASSERT_EQ_CTX(ctx, lseek(fd, 0, SEEK_SET), 0);

    /* Small read (<32) populates 64B cache, advancing vk_file pos to 48 */
    uint8_t tmp[4] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, read(fd, tmp, 4), 4);
    VSF_TEST_ASSERT_EQ_CTX(ctx, memcmp(tmp, init_data, 4), 0);

    /* write() must sync vk_file pos back to 4 and invalidate cache */
    uint8_t patch[2] = { 0xAA, 0xBB };
    VSF_TEST_ASSERT_EQ_CTX(ctx, write(fd, patch, 2), 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lseek(fd, 0, SEEK_SET), 0);

    uint8_t verify[8] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, read(fd, verify, 8), 8);
    VSF_TEST_ASSERT_EQ_CTX(ctx, verify[4], 0xAA);
    VSF_TEST_ASSERT_EQ_CTX(ctx, verify[5], 0xBB);
    VSF_TEST_ASSERT_EQ_CTX(ctx, verify[6], 6);

    /* ftruncate() after cached read must sync pos=8 and invalidate stale cache */
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftruncate(fd, 10), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lseek(fd, 0, SEEK_CUR), 8);
    uint8_t tail[8] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, read(fd, tail, sizeof(tail)), 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, tail[0], 8);
    VSF_TEST_ASSERT_EQ_CTX(ctx, tail[1], 9);
    close(fd);

    /* O_APPEND must preserve seek-to-end instead of resetting file->pos = 0 */
    int app_fd = open("/cache_test.bin", O_RDWR | O_APPEND, 0666);
    VSF_TEST_ASSERT_CTX(ctx, app_fd >= 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lseek(app_fd, 0, SEEK_CUR), 10);
    uint8_t extra[2] = { 0xCC, 0xDD };
    VSF_TEST_ASSERT_EQ_CTX(ctx, write(app_fd, extra, 2), 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lseek(app_fd, 10, SEEK_SET), 10);
    VSF_TEST_ASSERT_EQ_CTX(ctx, read(app_fd, tail, 2), 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, tail[0], 0xCC);
    VSF_TEST_ASSERT_EQ_CTX(ctx, tail[1], 0xDD);
    close(app_fd);
}

static void __test_epoll_multi_ready_mod_and_timeout(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int efd1 = eventfd(1, EFD_NONBLOCK);
    int efd2 = eventfd(2, EFD_NONBLOCK);
    int epfd = epoll_create1(EPOLL_CLOEXEC);
    VSF_TEST_ASSERT_CTX(ctx, (efd1 >= 0) && (efd2 >= 0) && (epfd >= 0));
    VSF_TEST_ASSERT_EQ_CTX(ctx, fcntl(epfd, F_GETFD, 0) & FD_CLOEXEC, FD_CLOEXEC);

    struct epoll_event ev1 = { .events = EPOLLIN, .data.fd = efd1 };
    struct epoll_event ev2 = { .events = EPOLLIN, .data.fd = efd2 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, epoll_ctl(epfd, EPOLL_CTL_ADD, efd1, &ev1), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, epoll_ctl(epfd, EPOLL_CTL_ADD, efd2, &ev2), 0);

    /* epoll_wait must populate events[0] and events[1], not overwrite slot 0 */
    struct epoll_event out[2] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, epoll_wait(epfd, out, 2, 0), 2);
    VSF_TEST_ASSERT_CTX(ctx, out[0].data.fd != out[1].data.fd);
    VSF_TEST_ASSERT_CTX(ctx, (out[0].data.fd == efd1) || (out[0].data.fd == efd2));
    VSF_TEST_ASSERT_CTX(ctx, (out[1].data.fd == efd1) || (out[1].data.fd == efd2));

    /* EPOLL_CTL_MOD updates callback->pendind_events and drops stale ready node */
    int efd3 = eventfd(1, EFD_NONBLOCK);
    VSF_TEST_ASSERT_CTX(ctx, efd3 >= 0);
    struct epoll_event ev3 = { .events = EPOLLIN, .data.fd = efd3 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, epoll_ctl(epfd, EPOLL_CTL_ADD, efd3, &ev3), 0);
    ev3.events = EPOLLERR;
    VSF_TEST_ASSERT_EQ_CTX(ctx, epoll_ctl(epfd, EPOLL_CTL_MOD, efd3, &ev3), 0);
    vsf_linux_fd_t *sfd3 = vsf_linux_fd_get(efd3);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sfd3->priv->events_callback[0].pendind_events, (short)EPOLLERR);
    VSF_TEST_ASSERT_EQ_CTX(ctx, epoll_wait(epfd, out, 2, 0), 0);

    /* Timeout path in epoll_wait must clear epoll_priv->trigger (no dangling stack ptr) */
    vsf_linux_fs_test_set_trig_pend_ret(-1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, epoll_wait(epfd, out, 2, 10), 0);
    test_epollfd_priv_t *ep_priv = (test_epollfd_priv_t *)vsf_linux_fd_get(epfd)->priv;
    VSF_TEST_ASSERT_CTX(ctx, ep_priv->trigger == NULL);

    close(epfd);
    close(efd3);
    close(efd2);
    close(efd1);
}

static uint32_t __s_cb0_hits = 0;
static uint32_t __s_cb1_hits = 0;
static void __test_event_cb0(vsf_linux_fd_priv_t *priv, void *param, short events, vsf_protect_t orig)
{
    (void)priv; (void)param; (void)events;
    __s_cb0_hits++;
    vsf_unprotect_sched(orig);
}
static void __test_event_cb1(vsf_linux_fd_priv_t *priv, void *param, short events, vsf_protect_t orig)
{
    (void)priv; (void)param; (void)events;
    __s_cb1_hits++;
    vsf_unprotect_sched(orig);
}

static void __test_set_events_both_callbacks(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);
    int fd = eventfd(0, 0);
    VSF_TEST_ASSERT_CTX(ctx, fd >= 0);
    vsf_linux_fd_t *sfd = vsf_linux_fd_get(fd);
    vsf_linux_fd_priv_t *priv = sfd->priv;

    __s_cb0_hits = 0;
    __s_cb1_hits = 0;
    vsf_protect_t orig = vsf_protect_sched();
        vsf_linux_fd_priv_callback_t *cb0 = vsf_linux_fd_claim_calback(priv);
        vsf_linux_fd_priv_callback_t *cb1 = vsf_linux_fd_claim_calback(priv);
        cb0->pendind_events = POLLIN;
        cb0->cb = __test_event_cb0;
        cb1->pendind_events = POLLIN;
        cb1->cb = __test_event_cb1;
        vsf_linux_fd_set_events(priv, POLLIN, orig);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_cb0_hits, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_cb1_hits, 1u);

    orig = vsf_protect_sched();
        vsf_linux_fd_release_calback(priv, cb0);
        vsf_linux_fd_release_calback(priv, cb1);
    vsf_unprotect_sched(orig);
    close(fd);
}

static void __test_pipe_init_zeroes_and_eof_waits_for_drain(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    vsf_linux_fs_test_set_poison_malloc(true);
    int fds[2] = { -1, -1 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, pipe(fds), 0);
    vsf_linux_fs_test_set_poison_malloc(false);

    vsf_linux_pipe_priv_t *rx_priv = (vsf_linux_pipe_priv_t *)vsf_linux_fd_get(fds[0])->priv;
    vsf_queue_stream_t *q = (vsf_queue_stream_t *)rx_priv->stream_rx;
    VSF_TEST_ASSERT_CTX(ctx, q != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_stream_get_data_size(&q->use_as__vsf_stream_t), 0u);

    VSF_TEST_ASSERT_EQ_CTX(ctx, write(fds[1], "abc", 3), 3);
    close(fds[1]);

    /* TX disconnected, but 3 bytes remain -> must NOT report EOF yet */
    vsf_linux_fd_t *sfd_rx = vsf_linux_fd_get(fds[0]);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sfd_rx->op->fn_eof(sfd_rx), 0);

    char buf[4] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, read(fds[0], buf, 3), 3);
    VSF_TEST_ASSERT_EQ_CTX(ctx, memcmp(buf, "abc", 3), 0);
    VSF_TEST_ASSERT_NE_CTX(ctx, sfd_rx->op->fn_eof(sfd_rx), 0);

    close(fds[0]);
}

static void __test_vfs_meminfo_partial_read(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int full_fd = open("/proc/meminfo", O_RDONLY);
    VSF_TEST_ASSERT_CTX(ctx, full_fd >= 0);
    char full_buf[512] = { 0 };
    ssize_t full_len = read(full_fd, full_buf, sizeof(full_buf) - 1);
    VSF_TEST_ASSERT_CTX(ctx, full_len > 64);
    close(full_fd);

    int part_fd = open("/proc/meminfo", O_RDONLY);
    VSF_TEST_ASSERT_CTX(ctx, part_fd >= 0);
    char part_buf[512] = { 0 };
    ssize_t pos = 0;
    while (pos < full_len) {
        ssize_t n = read(part_fd, part_buf + pos, 11);
        VSF_TEST_ASSERT_CTX(ctx, n >= 0);
        if (n == 0) {
            break;
        }
        pos += n;
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, pos, full_len);
    VSF_TEST_ASSERT_EQ_CTX(ctx, memcmp(part_buf, full_buf, (size_t)full_len), 0);
    close(part_fd);
}

static void __test_devfs_procfs_close_no_leak(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    const char *paths[] = { "/dev/null", "/dev/zero", "/dev/tty", "/proc/self/exe", "/proc/meminfo" };
    vsf_linux_fs_test_reset_file_counters();
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        int fd = open(paths[i], O_RDONLY | O_NOFOLLOW);
        VSF_TEST_ASSERT_CTX(ctx, fd >= 0);
        vsf_linux_fd_t *sfd = vsf_linux_fd_get(fd);
        VSF_TEST_ASSERT_CTX(ctx, sfd != NULL);
        VSF_TEST_ASSERT_CTX(ctx, sfd->op->fn_close == __vsf_linux_fs_close);
        VSF_TEST_ASSERT_EQ_CTX(ctx, close(fd), 0);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_fs_test_get_file_open_cnt(), 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_fs_test_get_file_close_cnt(), 5u);

    /* __vsf_linux_fs_close with priv->file == NULL must not crash */
    vsf_linux_fs_priv_t null_priv = { 0 };
    vsf_linux_fd_t null_sfd = { .priv = &null_priv.use_as__vsf_linux_fd_priv_t };
    VSF_TEST_ASSERT_EQ_CTX(ctx, __vsf_linux_fs_close(&null_sfd), 0);
}

static void __vsf_test_linux_fs_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0: __test_dup2_dup3_and_fcntl(ctx); break;
    case 1: __test_fd_create_bounds_and_oom_cleanup(ctx); break;
    case 2: __test_eventfd_flags_and_semaphore(ctx); break;
    case 3: __test_fs_cache_write_truncate_and_append(ctx); break;
    case 4: __test_epoll_multi_ready_mod_and_timeout(ctx); break;
    case 5: __test_set_events_both_callbacks(ctx); break;
    case 6: __test_pipe_init_zeroes_and_eof_waits_for_drain(ctx); break;
    case 7: __test_vfs_meminfo_partial_read(ctx); break;
    case 8: __test_devfs_procfs_close_no_leak(ctx); break;
    default: VSF_TEST_ASSERT_CTX(ctx, false); break;
    }
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}
