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

#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.h"
#include "linux_fs_integ_priv.h"
#include "linux_fs_integ_ramfs.h"

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/eventfd.h>
#include <sys/epoll.h>
#include <string.h>
#include <stdio.h>

extern int __vsf_linux_fd_create_ex(vsf_linux_process_t *process, vsf_linux_fd_t **sfd,
        const vsf_linux_fd_op_t *op, int fd_min, vsf_linux_fd_priv_t *priv);

typedef struct integ_epollfd_priv_t {
    implement(vsf_linux_fd_priv_t)
    vsf_dlist_t fd_list;
    vsf_dlist_t rdy_list;
    vsf_linux_trigger_t *trigger;
} integ_epollfd_priv_t;

static uint8_t g_stdio_in_buf[64];
static uint8_t g_stdio_out_buf[4096];
static uint8_t g_stdio_err_buf[4096];
static vsf_mem_stream_t g_stdio_in = { VSF_MEM_STREAM_INIT(g_stdio_in_buf, sizeof(g_stdio_in_buf)) };
static vsf_mem_stream_t g_stdio_out = { VSF_MEM_STREAM_INIT(g_stdio_out_buf, sizeof(g_stdio_out_buf)) };
static vsf_mem_stream_t g_stdio_err = { VSF_MEM_STREAM_INIT(g_stdio_err_buf, sizeof(g_stdio_err_buf)) };

#define INTEG_CHECK(res, cond)                                                  \
    do {                                                                        \
        if (!(cond)) {                                                          \
            (res)->passed = false;                                              \
            (res)->fail_line = __LINE__;                                        \
            snprintf((res)->fail_msg, sizeof((res)->fail_msg), "%s", #cond);    \
            return;                                                             \
        }                                                                       \
    } while (0)

#define INTEG_CHECK_EQ(res, actual, expected)                                   \
    do {                                                                        \
        long long _a = (long long)(actual);                                     \
        long long _e = (long long)(expected);                                   \
        if (_a != _e) {                                                         \
            (res)->passed = false;                                              \
            (res)->fail_line = __LINE__;                                        \
            snprintf((res)->fail_msg, sizeof((res)->fail_msg),                  \
                     "%s == %lld (expected %lld)", #actual, _a, _e);            \
            return;                                                             \
        }                                                                       \
    } while (0)

static void check_dup2_dup3_fcntl(linux_fs_integ_result_t *res)
{
    int fd1 = eventfd(0, EFD_CLOEXEC);
    int fd2 = eventfd(0, 0);
    INTEG_CHECK(res, (fd1 >= 0) && (fd2 >= 0) && (fd1 != fd2));

    vsf_linux_fd_t *sfd1 = vsf_linux_fd_get(fd1);
    vsf_linux_fd_t *sfd2 = vsf_linux_fd_get(fd2);
    INTEG_CHECK(res, (sfd1 != NULL) && (sfd2 != NULL));
    vsf_linux_fd_priv_t *priv1 = sfd1->priv;
    INTEG_CHECK_EQ(res, priv1->ref, 1);

    INTEG_CHECK_EQ(res, dup2(fd1, fd1), fd1);
    INTEG_CHECK_EQ(res, priv1->ref, 1);
    INTEG_CHECK_EQ(res, fcntl(fd1, F_GETFD, 0) & FD_CLOEXEC, FD_CLOEXEC);

    errno = 0;
    INTEG_CHECK_EQ(res, dup2(99, fd2), -1);
    INTEG_CHECK_EQ(res, errno, EBADF);
    errno = 0;
    INTEG_CHECK_EQ(res, dup2(fd1, VSF_LINUX_CFG_FD_BITMAP_SIZE), -1);
    INTEG_CHECK_EQ(res, errno, EBADF);

    INTEG_CHECK_EQ(res, dup2(fd1, fd2), fd2);
    INTEG_CHECK(res, sfd2->priv == priv1);
    INTEG_CHECK_EQ(res, priv1->ref, 2);
    INTEG_CHECK_EQ(res, fcntl(fd2, F_GETFD, 0) & FD_CLOEXEC, 0);

    int fd3 = fcntl(fd1, F_DUPFD, fd2);
    INTEG_CHECK(res, (fd3 > fd2) && (vsf_linux_fd_get(fd3)->priv == priv1));
    INTEG_CHECK_EQ(res, priv1->ref, 3);

    INTEG_CHECK_EQ(res, fcntl(fd1, F_SETFD, 0), 0);
    INTEG_CHECK_EQ(res, fcntl(fd1, F_GETFD, 0), 0);

    errno = 0;
    INTEG_CHECK_EQ(res, dup3(fd1, fd1, 0), -1);
    INTEG_CHECK_EQ(res, errno, EINVAL);
    errno = 0;
    INTEG_CHECK_EQ(res, dup3(fd1, fd2, O_SYNC), -1);
    INTEG_CHECK_EQ(res, errno, EINVAL);
    INTEG_CHECK_EQ(res, dup3(fd1, fd2, O_CLOEXEC), fd2);
    INTEG_CHECK_EQ(res, fcntl(fd2, F_GETFD, 0) & FD_CLOEXEC, FD_CLOEXEC);
    INTEG_CHECK_EQ(res, fcntl(fd1, F_GETFD, 0) & FD_CLOEXEC, 0);

    close(fd3);
    close(fd2);
    close(fd1);
}

static void check_fd_create_bounds(linux_fs_integ_result_t *res)
{
    int fd1 = eventfd(1, 0);
    INTEG_CHECK(res, fd1 >= 0);
    vsf_linux_fd_t *sfd1 = vsf_linux_fd_get(fd1);
    INTEG_CHECK(res, sfd1 != NULL);
    vsf_linux_fd_priv_t *priv1 = sfd1->priv;
    INTEG_CHECK_EQ(res, priv1->ref, 1);

    vsf_linux_fd_t *out_sfd = (vsf_linux_fd_t *)(uintptr_t)0x1;
    errno = 0;
    INTEG_CHECK_EQ(res, __vsf_linux_fd_create_ex(NULL, &out_sfd, sfd1->op,
        VSF_LINUX_CFG_FD_BITMAP_SIZE, priv1), -1);
    INTEG_CHECK_EQ(res, errno, EMFILE);
    INTEG_CHECK_EQ(res, priv1->ref, 1);
    INTEG_CHECK(res, out_sfd == (vsf_linux_fd_t *)(uintptr_t)0x1);

    int fds[VSF_LINUX_CFG_FD_BITMAP_SIZE];
    int count = 0;
    while (count < VSF_LINUX_CFG_FD_BITMAP_SIZE) {
        int f = dup(fd1);
        if (f < 0) {
            INTEG_CHECK_EQ(res, errno, EMFILE);
            break;
        }
        fds[count++] = f;
    }
    INTEG_CHECK(res, count > 0);
    INTEG_CHECK_EQ(res, priv1->ref, 1 + count);

    for (int i = 0; i < count; i++) {
        close(fds[i]);
    }
    close(fd1);
}

typedef struct efd_writer_arg_t {
    int efd;
    eventfd_t val;
    int write_rc;
} efd_writer_arg_t;

static void *efd_writer_thread(void *arg)
{
    efd_writer_arg_t *w = (efd_writer_arg_t *)arg;
    usleep(15000);
    w->write_rc = eventfd_write(w->efd, w->val);
    return NULL;
}

static void check_eventfd_flags_and_blocking(linux_fs_integ_result_t *res)
{
    int efd = eventfd(3, EFD_SEMAPHORE | EFD_NONBLOCK | EFD_CLOEXEC);
    INTEG_CHECK(res, efd >= 0);

    vsf_linux_fd_t *sfd = vsf_linux_fd_get(efd);
    INTEG_CHECK(res, sfd != NULL);
    INTEG_CHECK_EQ(res, fcntl(efd, F_GETFD, 0) & FD_CLOEXEC, FD_CLOEXEC);
    INTEG_CHECK_EQ(res, fcntl(efd, F_GETFL, 0) & O_NONBLOCK, O_NONBLOCK);
    INTEG_CHECK_EQ(res, vsf_linux_fd_get_status(sfd->priv, POLLIN), POLLIN);

    eventfd_t val = 0;
    INTEG_CHECK_EQ(res, eventfd_read(efd, &val), 0);
    INTEG_CHECK_EQ(res, val, 1);
    INTEG_CHECK_EQ(res, vsf_linux_fd_get_status(sfd->priv, POLLIN), POLLIN);
    INTEG_CHECK_EQ(res, eventfd_read(efd, &val), 0);
    INTEG_CHECK_EQ(res, val, 1);
    INTEG_CHECK_EQ(res, eventfd_read(efd, &val), 0);
    INTEG_CHECK_EQ(res, val, 1);
    INTEG_CHECK_EQ(res, vsf_linux_fd_get_status(sfd->priv, POLLIN), 0);

    errno = 0;
    INTEG_CHECK_EQ(res, eventfd_read(efd, &val), -1);
    INTEG_CHECK_EQ(res, errno, EAGAIN);
    close(efd);

    /* Blocking semaphore eventfd woken by another real VSF Linux thread */
    int befd = eventfd(0, EFD_SEMAPHORE);
    INTEG_CHECK(res, befd >= 0);
    efd_writer_arg_t warg = { .efd = befd, .val = 2, .write_rc = -1 };
    pthread_t tid;
    INTEG_CHECK_EQ(res, pthread_create(&tid, NULL, efd_writer_thread, &warg), 0);

    val = 0;
    INTEG_CHECK_EQ(res, eventfd_read(befd, &val), 0);
    INTEG_CHECK_EQ(res, val, 1);
    INTEG_CHECK_EQ(res, eventfd_read(befd, &val), 0);
    INTEG_CHECK_EQ(res, val, 1);
    INTEG_CHECK_EQ(res, pthread_join(tid, NULL), 0);
    INTEG_CHECK_EQ(res, warg.write_rc, 0);
    close(befd);
}

static void check_fs_cache_write_truncate_append(linux_fs_integ_result_t *res)
{
    linux_fs_ramfs_reset();

    int fd = open("/ram/cache.bin", O_CREAT | O_RDWR | O_TRUNC, 0666);
    INTEG_CHECK(res, fd >= 0);

    uint8_t init_data[48];
    for (int i = 0; i < (int)sizeof(init_data); i++) {
        init_data[i] = (uint8_t)i;
    }
    INTEG_CHECK_EQ(res, write(fd, init_data, sizeof(init_data)), (ssize_t)sizeof(init_data));
    INTEG_CHECK_EQ(res, lseek(fd, 0, SEEK_SET), 0);

    /* Small read (<32) populates 64B cache, advancing vk_file pos to 48 */
    uint8_t tmp[4] = { 0 };
    INTEG_CHECK_EQ(res, read(fd, tmp, 4), 4);
    INTEG_CHECK_EQ(res, memcmp(tmp, init_data, 4), 0);

    /* write() must sync vk_file pos back to 4 and invalidate cache */
    uint8_t patch[2] = { 0xAA, 0xBB };
    INTEG_CHECK_EQ(res, write(fd, patch, 2), 2);
    INTEG_CHECK_EQ(res, lseek(fd, 0, SEEK_SET), 0);

    uint8_t verify[8] = { 0 };
    INTEG_CHECK_EQ(res, read(fd, verify, 8), 8);
    INTEG_CHECK_EQ(res, verify[4], 0xAA);
    INTEG_CHECK_EQ(res, verify[5], 0xBB);
    INTEG_CHECK_EQ(res, verify[6], 6);

    /* ftruncate() after cached read must sync pos=8 and invalidate cache */
    INTEG_CHECK_EQ(res, ftruncate(fd, 10), 0);
    INTEG_CHECK_EQ(res, lseek(fd, 0, SEEK_CUR), 8);
    uint8_t tail[8] = { 0 };
    INTEG_CHECK_EQ(res, read(fd, tail, sizeof(tail)), 2);
    INTEG_CHECK_EQ(res, tail[0], 8);
    INTEG_CHECK_EQ(res, tail[1], 9);
    close(fd);

    /* O_APPEND must preserve seek-to-end instead of resetting file->pos = 0 */
    int app_fd = open("/ram/cache.bin", O_RDWR | O_APPEND, 0666);
    INTEG_CHECK(res, app_fd >= 0);
    INTEG_CHECK_EQ(res, lseek(app_fd, 0, SEEK_CUR), 10);
    uint8_t extra[2] = { 0xCC, 0xDD };
    INTEG_CHECK_EQ(res, write(app_fd, extra, 2), 2);
    INTEG_CHECK_EQ(res, lseek(app_fd, 10, SEEK_SET), 10);
    INTEG_CHECK_EQ(res, read(app_fd, tail, 2), 2);
    INTEG_CHECK_EQ(res, tail[0], 0xCC);
    INTEG_CHECK_EQ(res, tail[1], 0xDD);
    close(app_fd);
}

static void check_epoll_multi_ready_and_mod(linux_fs_integ_result_t *res)
{
    int efd1 = eventfd(1, EFD_NONBLOCK);
    int efd2 = eventfd(2, EFD_NONBLOCK);
    int epfd = epoll_create1(EPOLL_CLOEXEC);
    INTEG_CHECK(res, (efd1 >= 0) && (efd2 >= 0) && (epfd >= 0));
    INTEG_CHECK_EQ(res, fcntl(epfd, F_GETFD, 0) & FD_CLOEXEC, FD_CLOEXEC);

    struct epoll_event ev1 = { .events = EPOLLIN, .data.fd = efd1 };
    struct epoll_event ev2 = { .events = EPOLLIN, .data.fd = efd2 };
    INTEG_CHECK_EQ(res, epoll_ctl(epfd, EPOLL_CTL_ADD, efd1, &ev1), 0);
    INTEG_CHECK_EQ(res, epoll_ctl(epfd, EPOLL_CTL_ADD, efd2, &ev2), 0);

    struct epoll_event out[2] = { 0 };
    INTEG_CHECK_EQ(res, epoll_wait(epfd, out, 2, 0), 2);
    INTEG_CHECK(res, out[0].data.fd != out[1].data.fd);
    INTEG_CHECK(res, (out[0].data.fd == efd1) || (out[0].data.fd == efd2));
    INTEG_CHECK(res, (out[1].data.fd == efd1) || (out[1].data.fd == efd2));

    int efd3 = eventfd(1, EFD_NONBLOCK);
    INTEG_CHECK(res, efd3 >= 0);
    struct epoll_event ev3 = { .events = EPOLLIN, .data.fd = efd3 };
    INTEG_CHECK_EQ(res, epoll_ctl(epfd, EPOLL_CTL_ADD, efd3, &ev3), 0);
    ev3.events = EPOLLERR;
    INTEG_CHECK_EQ(res, epoll_ctl(epfd, EPOLL_CTL_MOD, efd3, &ev3), 0);
    vsf_linux_fd_t *sfd3 = vsf_linux_fd_get(efd3);
    INTEG_CHECK_EQ(res, sfd3->priv->events_callback[0].pendind_events, (short)EPOLLERR);
    INTEG_CHECK_EQ(res, epoll_wait(epfd, out, 2, 0), 0);

    close(epfd);
    close(efd3);
    close(efd2);
    close(efd1);
}

typedef struct epoll_waiter_arg_t {
    int epfd;
    int ready_cnt;
    int ready_fd;
} epoll_waiter_arg_t;

static void *epoll_waiter_thread(void *arg)
{
    epoll_waiter_arg_t *w = (epoll_waiter_arg_t *)arg;
    struct epoll_event ev = { 0 };
    w->ready_cnt = epoll_wait(w->epfd, &ev, 1, 2000);
    w->ready_fd = (w->ready_cnt > 0) ? ev.data.fd : -1;
    return NULL;
}

static void check_epoll_timeout_and_dual_callbacks(linux_fs_integ_result_t *res)
{
    int efd = eventfd(0, EFD_NONBLOCK);
    int ep1 = epoll_create1(0);
    int ep2 = epoll_create1(0);
    INTEG_CHECK(res, (efd >= 0) && (ep1 >= 0) && (ep2 >= 0));

    struct epoll_event ev = { .events = EPOLLIN, .data.fd = efd };
    INTEG_CHECK_EQ(res, epoll_ctl(ep1, EPOLL_CTL_ADD, efd, &ev), 0);
    INTEG_CHECK_EQ(res, epoll_ctl(ep2, EPOLL_CTL_ADD, efd, &ev), 0);

    /* Real kernel timer timeout must clear epoll_priv->trigger (no dangling ptr) */
    struct epoll_event out[2] = { 0 };
    INTEG_CHECK_EQ(res, epoll_wait(ep1, out, 2, 20), 0);
    integ_epollfd_priv_t *ep1_priv = (integ_epollfd_priv_t *)vsf_linux_fd_get(ep1)->priv;
    INTEG_CHECK(res, ep1_priv->trigger == NULL);

    /* Both epoll instances watch the same efd -> both callbacks[0..1] must wake */
    epoll_waiter_arg_t w1 = { .epfd = ep1, .ready_cnt = -1, .ready_fd = -1 };
    epoll_waiter_arg_t w2 = { .epfd = ep2, .ready_cnt = -1, .ready_fd = -1 };
    pthread_t t1, t2;
    INTEG_CHECK_EQ(res, pthread_create(&t1, NULL, epoll_waiter_thread, &w1), 0);
    INTEG_CHECK_EQ(res, pthread_create(&t2, NULL, epoll_waiter_thread, &w2), 0);

    usleep(20000);
    INTEG_CHECK_EQ(res, eventfd_write(efd, 1), 0);

    INTEG_CHECK_EQ(res, pthread_join(t1, NULL), 0);
    INTEG_CHECK_EQ(res, pthread_join(t2, NULL), 0);
    INTEG_CHECK_EQ(res, w1.ready_cnt, 1);
    INTEG_CHECK_EQ(res, w1.ready_fd, efd);
    INTEG_CHECK_EQ(res, w2.ready_cnt, 1);
    INTEG_CHECK_EQ(res, w2.ready_fd, efd);

    close(ep2);
    close(ep1);
    close(efd);
}

typedef struct pipe_writer_arg_t {
    int wfd;
    ssize_t written;
} pipe_writer_arg_t;

static void *pipe_writer_thread(void *arg)
{
    pipe_writer_arg_t *w = (pipe_writer_arg_t *)arg;
    usleep(10000);
    w->written = write(w->wfd, "vsf-pipe", 8);
    close(w->wfd);
    return NULL;
}

static void check_pipe_thread_and_eof_drain(linux_fs_integ_result_t *res)
{
    int fds[2] = { -1, -1 };
    INTEG_CHECK_EQ(res, pipe(fds), 0);

    vsf_linux_pipe_priv_t *rx_priv = (vsf_linux_pipe_priv_t *)vsf_linux_fd_get(fds[0])->priv;
    vsf_queue_stream_t *q = (vsf_queue_stream_t *)rx_priv->stream_rx;
    INTEG_CHECK(res, q != NULL);
    INTEG_CHECK_EQ(res, vsf_stream_get_data_size(&q->use_as__vsf_stream_t), 0);

    pipe_writer_arg_t warg = { .wfd = fds[1], .written = -1 };
    pthread_t tid;
    INTEG_CHECK_EQ(res, pthread_create(&tid, NULL, pipe_writer_thread, &warg), 0);
    INTEG_CHECK_EQ(res, pthread_join(tid, NULL), 0);
    INTEG_CHECK_EQ(res, warg.written, 8);

    /* TX end is now closed, but 8 unread bytes remain -> fn_eof MUST be 0 */
    vsf_linux_fd_t *sfd_rx = vsf_linux_fd_get(fds[0]);
    INTEG_CHECK_EQ(res, sfd_rx->op->fn_eof(sfd_rx), 0);

    char buf[16] = { 0 };
    INTEG_CHECK_EQ(res, read(fds[0], buf, 8), 8);
    INTEG_CHECK_EQ(res, memcmp(buf, "vsf-pipe", 8), 0);
    INTEG_CHECK(res, sfd_rx->op->fn_eof(sfd_rx) != 0);
    INTEG_CHECK_EQ(res, read(fds[0], buf, 8), 0);

    close(fds[0]);
}

static void check_vfs_devfs_procfs_and_close(linux_fs_integ_result_t *res)
{
    int full_fd = open("/proc/meminfo", O_RDONLY);
    INTEG_CHECK(res, full_fd >= 0);
    char full_buf[512] = { 0 };
    ssize_t full_len = read(full_fd, full_buf, sizeof(full_buf) - 1);
    INTEG_CHECK(res, full_len > 64);
    close(full_fd);

    int part_fd = open("/proc/meminfo", O_RDONLY);
    INTEG_CHECK(res, part_fd >= 0);
    char part_buf[512] = { 0 };
    ssize_t pos = 0;
    while (pos < full_len) {
        ssize_t n = read(part_fd, part_buf + pos, 11);
        INTEG_CHECK(res, n >= 0);
        if (n == 0) {
            break;
        }
        pos += n;
    }
    INTEG_CHECK_EQ(res, pos, full_len);
    INTEG_CHECK_EQ(res, memcmp(part_buf, full_buf, (size_t)full_len), 0);
    close(part_fd);

    const char *paths[] = {
        "/dev/null", "/dev/zero", "/dev/tty", "/proc/self/exe", "/proc/meminfo"
    };
    vsf_heap_statistics_t heap_before = { 0 };
    vsf_heap_statistics_t heap_after = { 0 };
    vsf_heap_statistics(&heap_before);

    for (int round = 0; round < 4; round++) {
        for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
            int fd = open(paths[i], O_RDONLY | O_NOFOLLOW);
            INTEG_CHECK(res, fd >= 0);
            vsf_linux_fd_t *sfd = vsf_linux_fd_get(fd);
            INTEG_CHECK(res, sfd != NULL);
            INTEG_CHECK(res, sfd->op->fn_close == __vsf_linux_fs_close);
            vsf_linux_fs_priv_t *fs_priv = (vsf_linux_fs_priv_t *)sfd->priv;
            vk_file_t *vf = fs_priv->file;
            INTEG_CHECK(res, vf != NULL);
            uint32_t ref_open = vk_file_get_ref(vf);
            INTEG_CHECK(res, ref_open >= 1u);
            INTEG_CHECK_EQ(res, close(fd), 0);
            INTEG_CHECK_EQ(res, vk_file_get_ref(vf), ref_open - 1u);
        }
    }

    vsf_heap_statistics(&heap_after);
    INTEG_CHECK_EQ(res, heap_after.used_size, heap_before.used_size);
}

static int linux_fs_integ_init_main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    linux_fs_integ_notify_init_ready();

    for (;;) {
        uint16_t case_idx = 0u;
        int action = linux_fs_integ_poll_cmd(&case_idx);
        if (action < 0) {
            break;
        }
        if (action == 0) {
            usleep(1000);
            continue;
        }

        linux_fs_integ_result_t res;
        memset(&res, 0, sizeof(res));
        res.passed = true;

        switch (case_idx) {
        case 0: check_dup2_dup3_fcntl(&res); break;
        case 1: check_fd_create_bounds(&res); break;
        case 2: check_eventfd_flags_and_blocking(&res); break;
        case 3: check_fs_cache_write_truncate_append(&res); break;
        case 4: check_epoll_multi_ready_and_mod(&res); break;
        case 5: check_epoll_timeout_and_dual_callbacks(&res); break;
        case 6: check_pipe_thread_and_eof_drain(&res); break;
        case 7: check_vfs_devfs_procfs_and_close(&res); break;
        default:
            res.passed = false;
            res.fail_line = __LINE__;
            snprintf(res.fail_msg, sizeof(res.fail_msg), "unknown case %u", (unsigned)case_idx);
            break;
        }
        linux_fs_integ_complete_cmd(&res);
    }

    linux_fs_integ_notify_init_exited();
    return 0;
}

int vsf_linux_create_fhs(void)
{
    if (vsf_linux_vfs_init() != 0) {
        return -1;
    }
    if (mkdir("/ram", 0) != 0) {
        return -1;
    }
    if (mount(NULL, "/ram", &g_linux_fs_ramfs_op, 0, linux_fs_ramfs_get_info()) != 0) {
        return -1;
    }
    if (mkdir(VSF_LINUX_CFG_BIN_PATH, 0) != 0) {
        return -1;
    }
    if (vsf_linux_fs_bind_executable(VSF_LINUX_CFG_BIN_PATH "/init", linux_fs_integ_init_main) < 0) {
        return -1;
    }
    return 0;
}

void linux_fs_integ_boot_linux(void)
{
    vsf_stream_init(&g_stdio_in.use_as__vsf_stream_t);
    vsf_stream_init(&g_stdio_out.use_as__vsf_stream_t);
    vsf_stream_init(&g_stdio_err.use_as__vsf_stream_t);

    vsf_linux_stdio_stream_t stdio_stream = {
        .in  = &g_stdio_in.use_as__vsf_stream_t,
        .out = &g_stdio_out.use_as__vsf_stream_t,
        .err = &g_stdio_err.use_as__vsf_stream_t,
    };
    vsf_err_t err = vsf_linux_init(&stdio_stream);
    VSF_ASSERT(err == VSF_ERR_NONE);
}
