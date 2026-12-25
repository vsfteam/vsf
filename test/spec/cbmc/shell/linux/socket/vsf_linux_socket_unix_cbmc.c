/* @cbmc-json {"name": "vsf_linux_socket_unix", "group": "shell", "cfg_dir": "test/spec/cbmc/shell/linux/socket/cfg", "sources": ["source/utilities/template/vsf_list.c"], "flags": ["-std=gnu11", "-Itest/unit/shell/linux/socket/mock", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-Dstrlcpy=__wrap_strlcpy", "-Dstrscpy=__wrap_strscpy", "-DVSF_LINUX_SOCKET_USE_INET=DISABLED"], "unwind": 6, "flatten_plooc": true, "mutants": [{"name": "revert_socketpair_fail_cleanup", "file": "source/shell/sys/linux/kernel/socket/vsf_linux_socket.c", "find": "    if (((vsf_linux_socket_op_t *)sfd[0]->op)->fn_socketpair(sfd[0], sfd[1]) != 0) {\n        goto fail;\n    }\n    return 0;", "replace": "    return ((vsf_linux_socket_op_t *)sfd[0]->op)->fn_socketpair(sfd[0], sfd[1]);"}, {"name": "revert_unix_write_oom", "file": "source/shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c", "find": "        if (NULL == tx_msg) {", "replace": "        if (NULL == priv->target) {"}, {"name": "revert_unix_fini_listener", "file": "source/shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c", "find": "        priv->rw.listener = NULL;", "replace": "        ((void)0);"}, {"name": "revert_unix_fini_clear_rx", "file": "source/shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c", "find": "        priv->stream_rx = NULL;\n        priv->stream_rx_allocated = false;", "replace": "        ((void)0);"}]} */

/* Direct-link CBMC proof for real vsf_linux_socket.c + vsf_linux_socket_unix.c (PR #414). */

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_SOCKET_CLASS_INHERIT__
#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/kernel/socket/vsf_linux_socket.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static vsf_linux_fd_t s_fds[2];
static bool s_fd_used[2];
static uint8_t s_fd_next = 0;
static uint8_t s_tx_msg_buf[128] __attribute__((aligned(8)));
static bool s_fail_next_malloc = false;
static bool s_fail_rx_pipe_init = false;
static uint32_t s_rx_fini_cnt = 0;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t l) { return l; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t o) { (void)o; }
int * __vsf_linux_errno(void) { static int e = 0; return &e; }
vsf_linux_process_t * vsf_linux_get_cur_process(void) { static vsf_linux_process_t p; return &p; }
vsf_linux_process_t * vsf_linux_resources_process(void) { return vsf_linux_get_cur_process(); }

void * vsf_linux_process_heap_malloc(vsf_linux_process_t *p, size_t sz)
{
    (void)p; (void)sz;
    if (s_fail_next_malloc) { s_fail_next_malloc = false; return NULL; }
    return s_tx_msg_buf;
}
void vsf_linux_process_heap_free(vsf_linux_process_t *p, void *ptr) { (void)p; (void)ptr; }

int vsf_linux_fd_create(vsf_linux_fd_t **sfd_out, const vsf_linux_fd_op_t *op);

vsf_linux_fd_t * vsf_linux_fd_get(int fd) { return (fd >= 0 && fd < 2 && s_fd_used[fd]) ? &s_fds[fd] : NULL; }
void vsf_linux_fd_delete(int fd) { if (fd >= 0 && fd < 2 && s_fd_used[fd]) { s_fds[fd].priv = NULL; s_fd_used[fd] = false; } }
int __wrap_close(int fd)
{
    vsf_linux_fd_t *sfd = vsf_linux_fd_get(fd);
    if (sfd == NULL) { return -1; }
    vsf_linux_fd_delete(fd);
    return 0;
}

ssize_t __wrap_readv(int fd, const struct iovec *iov, int iovcnt) { (void)fd; (void)iov; (void)iovcnt; return 0; }
ssize_t __wrap_writev(int fd, const struct iovec *iov, int iovcnt) { (void)fd; (void)iov; (void)iovcnt; return 0; }
int __wrap_open(const char *p, int f, ...) { (void)p; (void)f; return -1; }
int vsf_linux_fd_bind_target(int fd, void *t, void *r, void *w) { (void)fd; (void)t; (void)r; (void)w; return 0; }
int vsf_linux_fd_add_feature(int fd, uint_fast32_t f) { (void)fd; (void)f; return 0; }
int vsf_linux_fs_get_target(const char *p, void **t) { (void)p; (void)t; return -1; }
void vsf_linux_trigger_init(vsf_linux_trigger_t *t) { (void)t; }
int vsf_linux_trigger_pend(vsf_linux_trigger_t *t, vsf_timeout_tick_t to) { (void)t; (void)to; return 0; }
int vsf_linux_trigger_signal(vsf_linux_trigger_t *t, int r) { (void)t; (void)r; return 0; }
void vsf_linux_fd_set_status(vsf_linux_fd_priv_t *p, short s, vsf_protect_t o) { (void)p; (void)s; (void)o; }
void vsf_linux_fd_clear_status(vsf_linux_fd_priv_t *p, short s, vsf_protect_t o) { (void)p; (void)s; (void)o; }
short vsf_linux_fd_get_status(vsf_linux_fd_priv_t *p, short s) { (void)p; (void)s; return 0; }
void vsf_linux_fd_set_events(vsf_linux_fd_priv_t *p, short e, vsf_protect_t o) { (void)p; (void)e; (void)o; }
short vsf_linux_fd_pend_events(vsf_linux_fd_priv_t *p, short e, vsf_linux_trigger_t *t, vsf_protect_t o, vsf_timeout_tick_t to) { (void)p; (void)e; (void)t; (void)o; (void)to; return 1; }
int __vsf_linux_rx_pipe_init(vsf_linux_pipe_priv_t *p, vsf_queue_stream_t *q) { (void)p; (void)q; return s_fail_rx_pipe_init ? -1 : 0; }
int __vsf_linux_tx_pipe_init(vsf_linux_pipe_priv_t *t, vsf_linux_pipe_priv_t *r) { (void)t; (void)r; return 0; }
void __vsf_linux_rx_stream_fini(vsf_linux_stream_priv_t *p)
{
    if ((p->stream_rx != NULL) && p->stream_rx_allocated) {
        s_rx_fini_cnt++;
    }
}
void __vsf_linux_tx_stream_fini(vsf_linux_stream_priv_t *p) { (void)p; }
int __vsf_linux_pipe_fcntl(vsf_linux_fd_t *s, int c, uintptr_t a) { (void)s; (void)c; (void)a; return 0; }
ssize_t __vsf_linux_stream_read(vsf_linux_fd_t *s, void *b, size_t c) { (void)s; (void)b; return (ssize_t)c; }
ssize_t __vsf_linux_stream_write(vsf_linux_fd_t *s, const void *b, size_t c) { (void)s; (void)b; return (ssize_t)c; }
int __vsf_linux_fd_create_ex(vsf_linux_process_t *p, vsf_linux_fd_t **s, const vsf_linux_fd_op_t *o, int d, vsf_linux_fd_priv_t *pr) { (void)p; (void)s; (void)o; (void)d; (void)pr; return -1; }
vsf_linux_fd_t * __vsf_linux_fd_get_ex(vsf_linux_process_t *p, int fd) { (void)p; return vsf_linux_fd_get(fd); }

#include "shell/sys/linux/kernel/socket/vsf_linux_socket.c"
/* CBMC 6.11 cannot dereference pointers across byte_extract on union arms;
 * listener and rw in vsf_linux_socket_unix_priv_t are disjoint socket roles. */
#define union struct
#include "shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c"
#undef union

static vsf_linux_socket_unix_priv_t s_unix_priv_pool[2];

int vsf_linux_fd_create(vsf_linux_fd_t **sfd_out, const vsf_linux_fd_op_t *op)
{
    if (s_fd_next >= 2) { return -1; }
    int i = s_fd_next++;
    s_fd_used[i] = true;
    s_fds[i].fd = i;
    s_fds[i].op = op;
    s_fds[i].priv = (vsf_linux_fd_priv_t *)&s_unix_priv_pool[i];
    if (sfd_out != NULL) { *sfd_out = &s_fds[i]; }
    return i;
}

static int __nondet_int(void)
{
    int v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void verify_socketpair_fail(void)
{
    int sv[2] = { -1, -1 };
    s_fail_rx_pipe_init = true;
    __CPROVER_assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == -1, "socketpair fails");
    __CPROVER_assert(vsf_linux_fd_get(sv[0]) == NULL && vsf_linux_fd_get(sv[1]) == NULL, "fds closed on fail");
}

static void verify_unix_write_and_fini(void)
{
    static vsf_linux_fd_t sfd;
    static vsf_linux_socket_unix_priv_t priv;
    static vsf_linux_socket_unix_priv_t listener;
    static vsf_stream_t fake_rx;
    sfd.priv = (vsf_linux_fd_priv_t *)&priv;

    char data[2] = { 'X', 'Y' };
    char ctrl[8] = { 0 };
    struct msghdr msg = { .msg_control = ctrl, .msg_controllen = sizeof(ctrl) };
    priv.msg_tx = &msg;

    s_fail_next_malloc = true;
    __CPROVER_assert(__vsf_linux_socket_unix_write(&sfd, data, 2) == -1, "OOM returns -1");
    __CPROVER_assert(__vsf_linux_socket_unix_write(&sfd, data, 2) == 2, "normal write succeeds");
    priv.target = NULL;

    vsf_dlist_init(&listener.listener.child_list);
    vsf_dlist_add_to_tail(vsf_linux_socket_unix_priv_t, sock_node, &listener.listener.child_list, &priv);
    listener.listener.backlog = 1;
    priv.rw.listener = &listener;
    priv.stream_rx = &fake_rx;
    priv.stream_rx_allocated = true;

    __CPROVER_assert(__vsf_linux_socket_unix_fini(&priv.use_as__vsf_linux_socket_priv_t, SHUT_RDWR) == 0, "fini 1");
    __CPROVER_assert(listener.listener.backlog == 2 && priv.rw.listener == NULL, "backlog inc once & listener cleared");
    __CPROVER_assert(priv.stream_rx == NULL && !priv.stream_rx_allocated, "stream_rx cleared");
    __CPROVER_assert(s_rx_fini_cnt == 1u, "stream_rx freed once");

    __CPROVER_assert(__vsf_linux_socket_unix_fini(&priv.use_as__vsf_linux_socket_priv_t, SHUT_RDWR) == 0, "fini 2");
    __CPROVER_assert(listener.listener.backlog == 2 && s_rx_fini_cnt == 1u, "idempotent second fini");
}

int main(void)
{
    if (__nondet_int()) {
        verify_socketpair_fail();
    } else {
        verify_unix_write_and_fini();
    }
    return 0;
}
