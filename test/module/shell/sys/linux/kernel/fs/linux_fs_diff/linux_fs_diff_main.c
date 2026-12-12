#define __VSF_LINUX_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_FS_CLASS_INHERIT__

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/include/unistd.h"
#include "shell/sys/linux/include/fcntl.h"
#include "shell/sys/linux/include/poll.h"
#include "shell/sys/linux/include/sys/epoll.h"
#include "shell/sys/linux/include/sys/eventfd.h"
#include "shell/sys/linux/include/sys/select.h"
#include "shell/sys/linux/include/sys/stat.h"
#include "shell/sys/linux/kernel/fs/vsf_linux_fs.h"
#include "shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.h"
#include "linux_fs_diff_stub.h"


static int g_fails = 0;
static int g_bugs_repro = 0;
static uint32_t g_rng = 0x13579BDFu;

static uint32_t rng_next(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (%s:%d)\n", (msg), __FILE__, __LINE__); \
        g_fails++; \
    } \
} while (0)

#define REPRO_BUG(id, cond, detail) do { \
    if (cond) { \
        printf("BUG_REPRO [%s]: %s\n", (id), (detail)); \
        g_bugs_repro++; \
    } else { \
        fprintf(stderr, "FAIL: expected bug %s did not reproduce (%s)\n", (id), (detail)); \
        g_fails++; \
    } \
} while (0)

static int g_dummy_close_calls = 0;
static int dummy_close(vsf_linux_fd_t *sfd)
{
    (void)sfd;
    g_dummy_close_calls++;
    return 0;
}

static const vsf_linux_fd_op_t g_dummy_fdop = {
    .priv_size = sizeof(vsf_linux_fd_priv_t),
    .fn_close  = dummy_close,
};

static void test_fd_table_diff(void)
{
    linux_fs_diff_reset_env();
    int live_before = linux_fs_diff_get_res_alloc_live();

    enum { MAX_SLOTS = 8 };
    int fd_to_id[MAX_SLOTS];
    int id_ref[MAX_SLOTS];
    int next_id = 0;
    for (int i = 0; i < MAX_SLOTS; i++) {
        fd_to_id[i] = -1;
        id_ref[i] = 0;
    }

    int ops_done = 0;
    for (int step = 0; step < 2000; step++) {
        uint32_t r = rng_next() % 100;
        int open_cnt = 0;
        for (int i = 0; i < MAX_SLOTS; i++) {
            if (fd_to_id[i] >= 0) {
                open_cnt++;
            }
        }
        if (r < 40 && open_cnt < MAX_SLOTS) {
            int expected_fd = -1;
            for (int i = 0; i < MAX_SLOTS; i++) {
                if (fd_to_id[i] < 0) {
                    expected_fd = i;
                    break;
                }
            }
            vsf_linux_fd_t *sfd = NULL;
            int fd = vsf_linux_fd_create(&sfd, &g_dummy_fdop);
            CHECK(fd == expected_fd, "fd_create allocates lowest free fd");
            int id = next_id++ % MAX_SLOTS;
            for (int k = 0; k < MAX_SLOTS; k++) {
                if (id_ref[k] == 0) {
                    id = k;
                    break;
                }
            }
            fd_to_id[fd] = id;
            id_ref[id] = 1;
            ops_done++;
        } else if (r < 65 && open_cnt > 0 && open_cnt < MAX_SLOTS) {
            int oldfd = -1;
            for (int i = 0; i < MAX_SLOTS; i++) {
                if (fd_to_id[i] >= 0) {
                    oldfd = i;
                    break;
                }
            }
            int expected_fd = -1;
            for (int i = 0; i < MAX_SLOTS; i++) {
                if (fd_to_id[i] < 0) {
                    expected_fd = i;
                    break;
                }
            }
            int newfd = dup(oldfd);
            CHECK(newfd == expected_fd, "dup allocates lowest free fd");
            fd_to_id[newfd] = fd_to_id[oldfd];
            id_ref[fd_to_id[oldfd]]++;
            ops_done++;
        } else if (r < 85 && open_cnt >= 2) {
            int oldfd = -1, newfd = -1;
            for (int i = 0; i < MAX_SLOTS; i++) {
                if (fd_to_id[i] >= 0) {
                    if (oldfd < 0) oldfd = i;
                    else if (newfd < 0) { newfd = i; break; }
                }
            }
            int ret = dup2(oldfd, newfd);
            CHECK(ret == newfd, "dup2(distinct) returns newfd");
            id_ref[fd_to_id[newfd]]--;
            fd_to_id[newfd] = fd_to_id[oldfd];
            id_ref[fd_to_id[oldfd]]++;
            ops_done++;
        } else if (open_cnt > 0) {
            int pick = (int)(rng_next() % MAX_SLOTS);
            for (int k = 0; k < MAX_SLOTS; k++) {
                int fd = (pick + k) % MAX_SLOTS;
                if (fd_to_id[fd] >= 0) {
                    int ret = close(fd);
                    CHECK(ret == 0, "close open fd returns 0");
                    id_ref[fd_to_id[fd]]--;
                    fd_to_id[fd] = -1;
                    ops_done++;
                    break;
                }
            }
        }
    }

    for (int i = 0; i < MAX_SLOTS; i++) {
        if (fd_to_id[i] >= 0) {
            CHECK(close(i) == 0, "final close returns 0");
            id_ref[fd_to_id[i]]--;
            fd_to_id[i] = -1;
        }
    }
    CHECK(linux_fs_diff_get_res_alloc_live() == live_before, "no priv leak after fd_table_diff");
    printf("PASS fd_table_diff: ops=%d\n", ops_done);

    g_dummy_close_calls = 0;
    vsf_linux_fd_t *sfd_self = NULL;
    int fd_self = vsf_linux_fd_create(&sfd_self, &g_dummy_fdop);
    CHECK(fd_self >= 0, "create fd for dup2 self-dup check");
    vsf_linux_fd_priv_t *saved_priv = sfd_self->priv;
    int dup2_self_ret = dup2(fd_self, fd_self);
    CHECK(dup2_self_ret == fd_self && g_dummy_close_calls == 0 && saved_priv->ref == 1,
          "dup2(fd,fd) returns fd without closing or UAF");
    close(fd_self);

    vsf_linux_fd_t *s0 = NULL, *s1 = NULL;
    int f0 = vsf_linux_fd_create(&s0, &g_dummy_fdop);
    int f1 = vsf_linux_fd_create(&s1, &g_dummy_fdop);
    vsf_linux_fd_priv_t *p0 = s0->priv;
    vsf_linux_fd_priv_t *p1 = s1->priv;
    int fdup = fcntl(f0, F_DUPFD, f1);
    CHECK(fdup > f1 && vsf_linux_fd_get(f1)->priv == p1 && vsf_linux_fd_get(fdup)->priv == p0,
          "fcntl(F_DUPFD, minfd) allocates lowest unused >= minfd without clobbering");
    close(fdup);
    close(f0);
    close(f1);

    vsf_linux_fd_t *s_d3 = NULL;
    int fd_d3 = vsf_linux_fd_create(&s_d3, &g_dummy_fdop);
    int fd_d3_new = dup3(fd_d3, 5, O_CLOEXEC);
    int fl_d3 = fcntl(fd_d3_new, F_GETFD, 0);
    CHECK(fd_d3_new == 5 && (fl_d3 & FD_CLOEXEC) != 0,
          "dup3 sets FD_CLOEXEC for O_CLOEXEC");
    errno = 0;
    int fd_d3_bad = dup3(fd_d3, 5, O_NONBLOCK);
    CHECK(fd_d3_bad == -1 && errno == EINVAL && vsf_linux_fd_get(5) != NULL,
          "dup3 rejects invalid flags with EINVAL without replacing newfd");
    fcntl(fd_d3, F_SETFD, FD_CLOEXEC);
    fcntl(fd_d3, F_SETFD, 0);
    int fl_after_clear = fcntl(fd_d3, F_GETFD, 0);
    CHECK((fl_after_clear & FD_CLOEXEC) == 0,
          "fcntl(F_SETFD, 0) clears FD_CLOEXEC");
    errno = 0;
    int ref_before_emfile = s_d3->priv->ref;
    int fdup_oob = fcntl(fd_d3, F_DUPFD, VSF_LINUX_CFG_FD_BITMAP_SIZE);
    CHECK(fdup_oob == -1 && errno == EMFILE && s_d3->priv->ref == ref_before_emfile,
          "fcntl(F_DUPFD, >=BITMAP_SIZE) returns EMFILE and rolls back ref");
    close(fd_d3);
    close(fd_d3_new);

    CHECK(linux_fs_diff_get_res_alloc_live() == live_before, "no priv leak after fd probes");
    linux_fs_diff_cleanup_env();
}

static void test_pipe_diff(void)
{
    linux_fs_diff_reset_env();
    int live_before = linux_fs_diff_get_res_alloc_live();

    vsf_linux_fd_t *sfd_rx = vsf_linux_rx_pipe(NULL);
    CHECK(sfd_rx != NULL, "vsf_linux_rx_pipe");
    vsf_linux_pipe_priv_t *rx_priv = (vsf_linux_pipe_priv_t *)sfd_rx->priv;
    uint8_t raw_ticktock = 0xFF;
    memcpy(&raw_ticktock, &rx_priv->stream_rx->is_ticktock_read, sizeof(raw_ticktock));
    CHECK(raw_ticktock == 0, "__vsf_linux_rx_pipe_init zero-initializes vsf_queue_stream_t");
    vsf_linux_fd_t *sfd_tx = vsf_linux_tx_pipe(rx_priv);
    CHECK(sfd_tx != NULL, "vsf_linux_tx_pipe");
    int rfd = sfd_rx->fd;
    int wfd = sfd_tx->fd;
    fcntl(rfd, F_SETFL, O_NONBLOCK);

    errno = 0;
    off64_t seek_ret = lseek64(rfd, 0, SEEK_CUR);
    CHECK(seek_ret == (off64_t)-1 && errno == ESPIPE, "lseek64 on pipe returns ESPIPE");

    uint8_t ref_q[4096];
    size_t q_head = 0, q_tail = 0;
    uint8_t next_byte = 1;
    int total_written = 0, total_read = 0;

    for (int step = 0; step < 500; step++) {
        uint32_t r = rng_next() % 100;
        if (r < 55 && (q_tail - q_head) < 256) {
            uint8_t wbuf[16];
            size_t n = 1 + (rng_next() % 16);
            for (size_t i = 0; i < n; i++) {
                wbuf[i] = next_byte++;
                ref_q[q_tail % sizeof(ref_q)] = wbuf[i];
                q_tail++;
            }
            ssize_t wr = write(wfd, wbuf, n);
            CHECK(wr == (ssize_t)n, "pipe write succeeds");
            total_written += (int)wr;
        } else {
            uint8_t rbuf[16];
            size_t n = 1 + (rng_next() % 16);
            errno = 0;
            ssize_t rd = read(rfd, rbuf, n);
            if (q_tail == q_head) {
                CHECK(rd == -1 && errno == EAGAIN, "pipe nonblock empty read returns EAGAIN");
            } else {
                CHECK(rd > 0 && (size_t)rd <= (q_tail - q_head), "pipe read returns available bytes");
                for (ssize_t i = 0; i < rd; i++) {
                    CHECK(rbuf[i] == ref_q[q_head % sizeof(ref_q)], "pipe byte FIFO match");
                    q_head++;
                }
                total_read += (int)rd;
            }
        }
    }

    uint8_t tail_byte = 0x5A;
    CHECK(write(wfd, &tail_byte, 1) == 1, "write tail byte before closing tx");
    ref_q[q_tail % sizeof(ref_q)] = tail_byte;
    q_tail++;
    CHECK(close(wfd) == 0, "close pipe tx end");

    int eof_before_drain = sfd_rx->op->fn_eof(sfd_rx);
    CHECK(eof_before_drain == 0 && (q_tail > q_head),
          "__vsf_linux_stream_eof returns 0 while unread buffered bytes remain");

    while (q_head < q_tail) {
        uint8_t b = 0;
        ssize_t rd = read(rfd, &b, 1);
        CHECK(rd == 1 && b == ref_q[q_head % sizeof(ref_q)], "drain remaining pipe bytes after tx close");
        q_head++;
        total_read++;
    }
    CHECK(sfd_rx->op->fn_eof(sfd_rx) == 1, "__vsf_linux_stream_eof returns 1 after drain");
    uint8_t eof_buf = 0;
    CHECK(read(rfd, &eof_buf, 1) == 0, "read returns 0 (EOF) after tx close & drain");
    CHECK(close(rfd) == 0, "close pipe rx end");

    vsf_linux_fd_t *rx2 = vsf_linux_rx_pipe(NULL);
    vsf_linux_pipe_priv_t *rx2_priv = (vsf_linux_pipe_priv_t *)rx2->priv;
    vsf_linux_fd_t *tx2 = vsf_linux_tx_pipe(rx2_priv);
    int rfd2 = rx2->fd, wfd2 = tx2->fd;
    CHECK(close(rfd2) == 0, "close rx end first");
    errno = 0;
    ssize_t epipe_ret = write(wfd2, "x", 1);
    CHECK(epipe_ret == -1 && errno == EPIPE, "write after rx close returns -1 with EPIPE");
    CHECK(close(wfd2) == 0, "close tx end second");

    CHECK(linux_fs_diff_get_res_alloc_live() == live_before, "no stream/priv leak after pipe_diff");
    printf("PASS pipe_diff: written=%d read=%d\n", total_written, total_read);
    linux_fs_diff_cleanup_env();
}

static void test_cache_and_lseek_diff(void)
{
    linux_fs_diff_reset_env();
    int live_before = linux_fs_diff_get_res_alloc_live();

    int fd = open("/cache_test.bin", O_CREAT | O_RDWR, 0666);
    CHECK(fd >= 0, "create /cache_test.bin");
    uint8_t init_data[64];
    for (int i = 0; i < 64; i++) {
        init_data[i] = (uint8_t)(0x20 + i);
    }
    CHECK(write(fd, init_data, sizeof(init_data)) == 64, "write 64B init data");
    CHECK(lseek64(fd, 0, SEEK_SET) == 0, "rewind to 0");

    int64_t ref_pos = 0;
    int64_t ref_size = 64;
    for (int step = 0; step < 2000; step++) {
        uint32_t r = rng_next() % 100;
        if (r < 55) {
            size_t cnt = (rng_next() % 2 == 0) ? (1 + (rng_next() % 7)) : (8 + (rng_next() % 12));
            uint8_t rbuf[32];
            ssize_t got = read(fd, rbuf, cnt);
            int64_t avail = (ref_pos < ref_size) ? (ref_size - ref_pos) : 0;
            ssize_t exp = (avail < (int64_t)cnt) ? (ssize_t)avail : (ssize_t)cnt;
            CHECK(got == exp, "cached read count matches oracle");
            if (got > 0) {
                CHECK(memcmp(rbuf, init_data + ref_pos, (size_t)got) == 0, "cached read data matches oracle");
                ref_pos += got;
            }
        } else {
            int whence_pick = (int)(rng_next() % 3);
            int whence = (whence_pick == 0) ? SEEK_SET : (whence_pick == 1 ? SEEK_CUR : SEEK_END);
            int64_t delta = (int64_t)(rng_next() % 41) - 20;
            int64_t base = (whence == SEEK_SET) ? 0 : (whence == SEEK_CUR ? ref_pos : ref_size);
            int64_t target = base + delta;
            errno = 0;
            off64_t got = lseek64(fd, delta, whence);
            if (target < 0) {
                CHECK(got == (off64_t)-1 && errno == EINVAL, "lseek64 negative target returns EINVAL");
            } else {
                CHECK(got == target, "lseek64 target matches oracle");
                ref_pos = target;
            }
        }
    }
    errno = 0;
    CHECK(lseek64(99, 0, SEEK_SET) == (off64_t)-1 && errno == EBADF, "lseek64 invalid fd EBADF");
    CHECK(close(fd) == 0, "close /cache_test.bin");
    printf("PASS cache_lseek_diff: steps=2000\n");

    int fd_w = open("/cache_write.bin", O_CREAT | O_RDWR, 0666);
    uint8_t winit[17] = "ABCDEFGHIJKLMNOP";
    CHECK(write(fd_w, winit, 16) == 16, "write 16B");
    CHECK(lseek64(fd_w, 0, SEEK_SET) == 0, "seek 0");
    uint8_t b0 = 0, b1 = 0;
    CHECK(read(fd_w, &b0, 1) == 1 && b0 == 'A', "read 1B fills FS_CACHE");
    uint8_t patch = 'Z';
    CHECK(write(fd_w, &patch, 1) == 1, "write 1B while FS_CACHE active");
    CHECK(lseek64(fd_w, 1, SEEK_SET) == 1, "seek 1");
    CHECK(read(fd_w, &b1, 1) == 1, "read byte at offset 1");
    CHECK(b1 == 'Z', "__vsf_linux_fs_write syncs logical pos and invalidates FS_CACHE");
    CHECK(close(fd_w) == 0, "close /cache_write.bin");

    int fd_t = open("/cache_trunc.bin", O_CREAT | O_RDWR, 0666);
    CHECK(write(fd_t, winit, 16) == 16, "write 16B");
    CHECK(lseek64(fd_t, 0, SEEK_SET) == 0, "seek 0");
    CHECK(read(fd_t, &b0, 1) == 1 && b0 == 'A', "read 1B fills FS_CACHE");
    CHECK(ftruncate(fd_t, 1) == 0, "ftruncate to 1B");
    ssize_t stale_rd = read(fd_t, &b1, 1);
    CHECK(stale_rd == 0, "ftruncate invalidates FS_CACHE and returns EOF");
    CHECK(close(fd_t) == 0, "close /cache_trunc.bin");

    int fd_a = open("/append_test.bin", O_CREAT | O_RDWR, 0666);
    CHECK(write(fd_a, "HELLO", 5) == 5, "write HELLO");
    CHECK(close(fd_a) == 0, "close append seed");
    fd_a = open("/append_test.bin", O_RDWR | O_APPEND, 0666);
    off64_t append_pos = lseek64(fd_a, 0, SEEK_CUR);
    CHECK(append_pos == 5, "open(O_APPEND) preserves end-of-file offset");
    CHECK(close(fd_a) == 0, "close append_test");

    CHECK(linux_fs_diff_get_res_alloc_live() == live_before, "no leak after cache_lseek_diff");
    linux_fs_diff_cleanup_env();
}

typedef struct poll_close_ctx_t {
    int fd_to_close;
} poll_close_ctx_t;

static int hook_close_fd_on_pend(void *trig, int64_t timeout, void *ctx)
{
    (void)trig;
    (void)timeout;
    poll_close_ctx_t *p = (poll_close_ctx_t *)ctx;
    close(p->fd_to_close);
    return -1;
}

static int hook_timeout_on_pend(void *trig, int64_t timeout, void *ctx)
{
    (void)trig;
    (void)timeout;
    (void)ctx;
    return -1;
}

static int g_cb_slot0_hits = 0;
static int g_cb_slot1_hits = 0;

static void test_cb0(vsf_linux_fd_priv_t *priv, void *param, short events, vsf_protect_t orig)
{
    (void)priv;
    (void)param;
    (void)events;
    g_cb_slot0_hits++;
    vsf_unprotect_sched(orig);
}

static void test_cb1(vsf_linux_fd_priv_t *priv, void *param, short events, vsf_protect_t orig)
{
    (void)priv;
    (void)param;
    (void)events;
    g_cb_slot1_hits++;
    vsf_unprotect_sched(orig);
}

static void test_cb0_close_fd(vsf_linux_fd_priv_t *priv, void *param, short events, vsf_protect_t orig)
{
    (void)priv;
    (void)events;
    int *pfd = (int *)param;
    g_cb_slot0_hits++;
    vsf_unprotect_sched(orig);
    close(*pfd);
}

static void test_poll_select_epoll_diff(void)
{
    linux_fs_diff_reset_env();
    int live_before = linux_fs_diff_get_res_alloc_live();

    vsf_linux_fd_t *s1 = NULL, *s2 = NULL;
    int fd1 = vsf_linux_fd_create(&s1, &g_dummy_fdop);
    int fd2 = vsf_linux_fd_create(&s2, &g_dummy_fdop);
    int epfd = epoll_create1(0);
    CHECK(epfd >= 0, "epoll_create1");

    struct epoll_event ev1 = { .events = EPOLLIN, .data.u32 = 0x1111 };
    struct epoll_event ev2 = { .events = EPOLLIN, .data.u32 = 0x2222 };
    CHECK(epoll_ctl(epfd, EPOLL_CTL_ADD, fd1, &ev1) == 0, "epoll_ctl ADD fd1");
    CHECK(epoll_ctl(epfd, EPOLL_CTL_ADD, fd2, &ev2) == 0, "epoll_ctl ADD fd2");

    vsf_linux_fd_set_events(s1->priv, POLLIN, vsf_protect_sched());
    vsf_linux_fd_set_events(s2->priv, POLLIN, vsf_protect_sched());

    struct epoll_event out[2];
    memset(out, 0xAA, sizeof(out));
    int n = epoll_wait(epfd, out, 2, 0);
    CHECK(n == 2 && out[0].data.u32 == 0x1111 && out[1].data.u32 == 0x2222,
          "epoll_wait writes events[ret] without overwriting slot 0");

    linux_fs_diff_set_trigger_hook(hook_timeout_on_pend, NULL);
    int n_to = epoll_wait(epfd, out, 2, 10);
    vsf_linux_fd_t *ep_sfd = vsf_linux_fd_get(epfd);
    typedef struct epoll_priv_peek_t {
        implement(vsf_linux_fd_priv_t)
        vsf_dlist_t rdy_list;
        vsf_dlist_t fd_list;
        vsf_linux_trigger_t *trigger;
    } epoll_priv_peek_t;
    epoll_priv_peek_t *ep_peek = (epoll_priv_peek_t *)ep_sfd->priv;
    CHECK(n_to == 0 && ep_peek->trigger == NULL,
          "epoll_wait clears epoll_priv->trigger on timeout");
    linux_fs_diff_set_trigger_hook(NULL, NULL);

    struct epoll_event mod_ev = { .events = EPOLLOUT, .data.u32 = 0x3333 };
    CHECK(epoll_ctl(epfd, EPOLL_CTL_MOD, fd1, &mod_ev) == 0, "epoll_ctl MOD fd1->EPOLLOUT");
    vsf_linux_fd_set_events(s1->priv, POLLOUT, vsf_protect_sched());
    int n_mod = epoll_wait(epfd, out, 2, 0);
    CHECK(n_mod == 1 && out[0].data.u32 == 0x3333 && (out[0].events & EPOLLOUT),
          "EPOLL_CTL_MOD updates callback->pendind_events");

    vsf_linux_fd_set_events(s1->priv, POLLOUT, vsf_protect_sched());
    struct epoll_event mod_clear = { .events = EPOLLPRI, .data.u32 = 0x4444 };
    CHECK(epoll_ctl(epfd, EPOLL_CTL_MOD, fd1, &mod_clear) == 0, "epoll_ctl MOD fd1->EPOLLPRI");
    int n_mod_stale = epoll_wait(epfd, out, 2, 0);
    CHECK(n_mod_stale == 0, "EPOLL_CTL_MOD removes stale ready node when events no longer match");

    poll_close_ctx_t ep_close_ctx = { .fd_to_close = epfd };
    linux_fs_diff_set_trigger_hook(hook_close_fd_on_pend, &ep_close_ctx);
    int n_ep_close = epoll_wait(epfd, out, 2, 10);
    linux_fs_diff_set_trigger_hook(NULL, NULL);
    CHECK(n_ep_close == 0 && vsf_linux_fd_get(epfd) == NULL,
          "epoll_wait holds epoll_priv ref across wait when epfd is closed concurrently");

    vsf_linux_fd_t *s_race = NULL;
    int fd_race = vsf_linux_fd_create(&s_race, &g_dummy_fdop);
    vsf_linux_fd_priv_callback_t *rcb0 = vsf_linux_fd_claim_calback(s_race->priv);
    vsf_linux_fd_priv_callback_t *rcb1 = vsf_linux_fd_claim_calback(s_race->priv);
    CHECK(rcb0 != NULL && rcb1 != NULL, "claim race callback slots");
    rcb0->pendind_events = POLLIN;
    rcb0->param = &fd_race;
    rcb0->cb = test_cb0_close_fd;
    rcb1->pendind_events = POLLIN;
    rcb1->cb = test_cb1;
    g_cb_slot0_hits = 0;
    g_cb_slot1_hits = 0;
    vsf_linux_fd_set_events(s_race->priv, POLLIN, vsf_protect_sched());
    CHECK(g_cb_slot0_hits == 1 && g_cb_slot1_hits == 1 && vsf_linux_fd_get(fd_race) == NULL,
          "vsf_linux_fd_set_events holds priv ref when cb0 closes fd");

    vsf_linux_fd_priv_callback_t *cb0 = vsf_linux_fd_claim_calback(s1->priv);
    vsf_linux_fd_priv_callback_t *cb1 = vsf_linux_fd_claim_calback(s1->priv);
    CHECK(cb0 != NULL && cb1 != NULL, "claim both callback slots");
    cb0->pendind_events = POLLIN;
    cb0->cb = test_cb0;
    cb1->pendind_events = POLLIN;
    cb1->cb = test_cb1;
    g_cb_slot0_hits = 0;
    g_cb_slot1_hits = 0;
    vsf_linux_fd_set_events(s1->priv, POLLIN, vsf_protect_sched());
    CHECK(g_cb_slot0_hits == 1 && g_cb_slot1_hits == 1,
          "vsf_linux_fd_set_events notifies both callback slots");
    vsf_linux_fd_release_calback(s1->priv, cb0);
    vsf_linux_fd_release_calback(s1->priv, cb1);

    vsf_linux_fd_clear_status(s1->priv, POLLIN | POLLOUT, vsf_protect_sched());
    int fd1_dup = dup(fd1);
    CHECK(fd1_dup >= 0, "dup fd1 before poll close race");
    poll_close_ctx_t pctx = { .fd_to_close = fd1_dup };
    linux_fs_diff_set_trigger_hook(hook_close_fd_on_pend, &pctx);
    struct pollfd pfd = { .fd = fd1_dup, .events = POLLIN, .revents = 0 };
    int pret = poll(&pfd, 1, 10);
    linux_fs_diff_set_trigger_hook(NULL, NULL);
    bool slot_leaked = (s1->priv->events_callback[0].cb != NULL || s1->priv->events_callback[1].cb != NULL);
    CHECK(pret == 0 && !slot_leaked,
          "concurrent close during poll releases callback slot");

    vsf_linux_fd_set_events(s2->priv, POLLIN, vsf_protect_sched());
    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(fd2, &rfds);
    struct timeval tv = { .tv_sec = 0, .tv_usec = 0 };
    int sret = select(fd2 + 1, &rfds, NULL, NULL, &tv);
    CHECK(sret == 1 && FD_ISSET(fd2, &rfds), "select reports ready fd2");

    int efd = eventfd(2, EFD_SEMAPHORE | EFD_NONBLOCK);
    CHECK(efd >= 0, "eventfd(2, EFD_SEMAPHORE|EFD_NONBLOCK)");
    vsf_linux_fd_t *esfd = vsf_linux_fd_get(efd);
    uint64_t val = 0;
    ssize_t efd_rd1 = read(efd, &val, sizeof(val));
    CHECK(efd_rd1 == 8 && val == 1 && vsf_linux_fd_get_status(esfd->priv, POLLIN),
          "eventfd EFD_SEMAPHORE first read returns 1 and keeps POLLIN");
    val = 0;
    ssize_t efd_rd2 = read(efd, &val, sizeof(val));
    CHECK(efd_rd2 == 8 && val == 1 && !vsf_linux_fd_get_status(esfd->priv, POLLIN),
          "eventfd EFD_SEMAPHORE second read returns 1 and clears POLLIN");
    errno = 0;
    ssize_t efd_rd3 = read(efd, &val, sizeof(val));
    CHECK(efd_rd3 == -1 && errno == EAGAIN,
          "eventfd EFD_NONBLOCK empty read returns EAGAIN");
    CHECK(close(efd) == 0, "close eventfd");

    CHECK(close(fd1) == 0, "close fd1");
    CHECK(close(fd2) == 0, "close fd2");
    CHECK(linux_fs_diff_get_res_alloc_live() == live_before, "no leak after poll_select_epoll_diff");
    printf("PASS poll_select_epoll_diff\n");
    linux_fs_diff_cleanup_env();
}

static void test_vfs_and_devfs_diff(void)
{
    linux_fs_diff_reset_env();
    int live_before = linux_fs_diff_get_res_alloc_live();

    CHECK(vsf_linux_vfs_init() == 0, "vsf_linux_vfs_init succeeds");

    int ref_null_before = linux_fs_diff_get_vfs_file_ref("/dev/null");
    int fd_null = open("/dev/null", O_RDWR);
    CHECK(fd_null >= 0, "open /dev/null");
    uint8_t buf[16];
    CHECK(read(fd_null, buf, sizeof(buf)) == 0, "/dev/null read returns 0");
    CHECK(write(fd_null, "abc", 3) == 3, "/dev/null write returns count");
    struct stat st;
    CHECK(fstat(fd_null, &st) == 0 && S_ISCHR(st.st_mode), "/dev/null fstat S_IFCHR");
    CHECK(close(fd_null) == 0, "close /dev/null");
    int ref_null_after = linux_fs_diff_get_vfs_file_ref("/dev/null");
    CHECK(ref_null_after == ref_null_before,
          "devfs/vfs close releases vk_file_t ref");

    int fd_zero = open("/dev/zero", O_RDWR);
    CHECK(fd_zero >= 0, "open /dev/zero");
    memset(buf, 0xFF, sizeof(buf));
    CHECK(read(fd_zero, buf, sizeof(buf)) == (ssize_t)sizeof(buf), "/dev/zero read returns count");
    for (size_t i = 0; i < sizeof(buf); i++) {
        CHECK(buf[i] == 0, "/dev/zero fills zeros");
    }
    CHECK(close(fd_zero) == 0, "close /dev/zero");

    int fd_mem = open("/proc/meminfo", O_RDONLY);
    CHECK(fd_mem >= 0, "open /proc/meminfo");
    char full_mem[512];
    memset(full_mem, 0, sizeof(full_mem));
    ssize_t full_len = read(fd_mem, full_mem, sizeof(full_mem) - 1);
    CHECK(full_len > 32, "/proc/meminfo full read > 32B");
    CHECK(lseek64(fd_mem, 5, SEEK_SET) == 5, "seek /proc/meminfo to 5");
    char part_mem[512];
    memset(part_mem, 0, sizeof(part_mem));
    ssize_t part_len = read(fd_mem, part_mem, sizeof(part_mem) - 1);
    CHECK(part_len == full_len - 5 && memcmp(part_mem, full_mem + 5, (size_t)(full_len - 5)) == 0,
          "/proc/meminfo mid-line offset read matches full output");
    CHECK(close(fd_mem) == 0, "close /proc/meminfo");

    linux_fs_diff_set_proc_path("/bin/demo");
    int fd_exe = open("/proc/self/exe", O_RDONLY);
    CHECK(fd_exe >= 0, "open /proc/self/exe");
    char exe_buf[64];
    memset(exe_buf, 0, sizeof(exe_buf));
    ssize_t exe_len = read(fd_exe, exe_buf, sizeof(exe_buf));
    CHECK(exe_len == (ssize_t)(strlen("/bin/demo") + 1) && strcmp(exe_buf, "/bin/demo") == 0, "/proc/self/exe read");
    CHECK(close(fd_exe) == 0, "close /proc/self/exe");

    CHECK(linux_fs_diff_get_res_alloc_live() == live_before, "no priv leak after vfs_and_devfs_diff");
    printf("PASS vfs_and_devfs_diff\n");
    linux_fs_diff_cleanup_env();
}

int main(void)
{
    test_fd_table_diff();
    test_pipe_diff();
    test_cache_and_lseek_diff();
    test_poll_select_epoll_diff();
    test_vfs_and_devfs_diff();

    printf("SUMMARY: fails=%d bugs_reproduced=%d\n", g_fails, g_bugs_repro);
    return g_fails == 0 ? 0 : 1;
}
