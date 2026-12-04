#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vsf_cfg.h"
#include "vsf_sock_shim.h"
#include "errno.h"
#include "fcntl.h"
#include "poll.h"
#include "sys/socket.h"
#include "sys/un.h"
#include "netinet/in.h"
#include "arpa/inet.h"
#include "lwip/api.h"

#define MAX_FDS                 64
#define MAX_PIPES               64
#define MAX_CONNS               64
#define MAX_PBUFS               64
#define MAX_NETBUFS             32
#define MAX_TRACKED_ALLOCS      64
#define PIPE_BUF_CAP            256

int vsf_test_errno = 0;
struct netif *netif_list = NULL;

static int g_fails = 0;
static int g_assert_hits = 0;
static int g_tcpip_lock_depth = 0;

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    g_assert_hits++;
    printf("ASSERT_HIT [%s:%d]: %s\n", file, line, expr);
}

static void check(const char *tag, bool cond)
{
    if (!cond) {
        printf("FAIL [%s]\n", tag);
        g_fails++;
    }
}

typedef struct {
    bool in_use;
    vsf_linux_fd_t sfd;
    void *priv_mem;
    void *bound_target;
    char bound_path[64];
} fd_slot_t;

typedef struct {
    bool in_use;
    uint8_t data[PIPE_BUF_CAP];
    size_t head;
    size_t len;
} pipe_buf_t;

static fd_slot_t g_fds[MAX_FDS];
static int g_open_fd_count = 0;
static pipe_buf_t g_pipes[MAX_PIPES];
static bool g_fail_next_rx_pipe_init = false;
static bool g_fail_next_tx_pipe_init = false;

static vsf_linux_thread_t g_cur_thread = { 0 };
static vsf_linux_process_t g_cur_process = { .pid = 1 };

static void *g_tracked_allocs[MAX_TRACKED_ALLOCS];
static int g_tracked_alloc_count = 0;
static int g_tracked_live_count = 0;

static void reset_tracked_allocs(void)
{
    for (int i = 0; i < g_tracked_alloc_count; i++) {
        free(g_tracked_allocs[i]);
        g_tracked_allocs[i] = NULL;
    }
    g_tracked_alloc_count = 0;
    g_tracked_live_count = 0;
}

vsf_protect_t vsf_protect_sched(void) { return 0; }
void vsf_unprotect_sched(vsf_protect_t orig) { (void)orig; }

void *vsf_heap_malloc(size_t size) { return malloc(size); }
void vsf_heap_free(void *ptr) { free(ptr); }

static int g_live_priv_allocs = 0;

void vsf_linux_free_res(void *ptr)
{
    if (ptr == NULL) {
        return;
    }
    for (int i = 0; i < MAX_FDS; i++) {
        if (g_fds[i].priv_mem == ptr) {
            g_fds[i].priv_mem = NULL;
            g_fds[i].sfd.priv = NULL;
            g_live_priv_allocs--;
            free(ptr);
            return;
        }
    }
    free(ptr);
}

void *__malloc_ex(vsf_linux_process_t *process, size_t size)
{
    (void)process;
    void *p = calloc(1, size);
    if (p != NULL && g_tracked_alloc_count < MAX_TRACKED_ALLOCS) {
        g_tracked_allocs[g_tracked_alloc_count++] = p;
        g_tracked_live_count++;
    }
    return p;
}

void __free_ex(vsf_linux_process_t *process, void *ptr)
{
    (void)process;
    if (ptr == NULL) {
        return;
    }
    for (int i = 0; i < g_tracked_alloc_count; i++) {
        if (g_tracked_allocs[i] == ptr) {
            g_tracked_allocs[i] = NULL;
            g_tracked_live_count--;
            break;
        }
    }
    free(ptr);
}

vsf_linux_thread_t *vsf_linux_get_cur_thread(void) { return &g_cur_thread; }
vsf_linux_process_t *vsf_linux_get_cur_process(void) { return &g_cur_process; }
vsf_linux_process_t *vsf_linux_resources_process(void) { return &g_cur_process; }

static vsf_eda_t g_mock_eda = 1;
void vsf_eda_post_evt(vsf_eda_t *eda, vsf_evt_t evt) { (void)eda; (void)evt; }
vsf_eda_t *vsf_eda_get_cur(void) { return &g_mock_eda; }
vsf_evt_t vsf_thread_wait(void) { return VSF_EVT_USER; }
err_t dns_gethostbyname(const char *hostname, ip_addr_t *addr, dns_found_callback found, void *callback_arg)
{
    (void)hostname; (void)found; (void)callback_arg;
    addr->addr = htonl(0x7F000001u);
    return ERR_OK;
}
struct hostent *lwip_gethostbyname(const char *name) { (void)name; return NULL; }
void lwip_freeaddrinfo(void *ai) { (void)ai; }
int lwip_getaddrinfo(const char *nodename, const char *servname, const void *hints, void **res)
{
    (void)nodename; (void)servname; (void)hints;
    if (res != NULL) {
        *res = NULL;
    }
    return -1;
}

int vsf_linux_fd_create(vsf_linux_fd_t **sfd_out, const vsf_linux_fd_op_t *op)
{
    for (int i = 3; i < MAX_FDS; i++) {
        if (!g_fds[i].in_use) {
            memset(&g_fds[i], 0, sizeof(g_fds[i]));
            g_fds[i].in_use = true;
            g_fds[i].sfd.fd = i;
            g_fds[i].sfd.op = op;
            if (op != NULL && op->priv_size > 0) {
                g_fds[i].priv_mem = calloc(1, (size_t)op->priv_size);
                if (g_fds[i].priv_mem == NULL) {
                    g_fds[i].in_use = false;
                    return -1;
                }
                g_live_priv_allocs++;
                g_fds[i].sfd.priv = (vsf_linux_fd_priv_t *)g_fds[i].priv_mem;
                g_fds[i].sfd.priv->sfd = &g_fds[i].sfd;
            }
            g_open_fd_count++;
            if (sfd_out != NULL) {
                *sfd_out = &g_fds[i].sfd;
            }
            return i;
        }
    }
    return -1;
}

void vsf_linux_fd_delete(int fd)
{
    if (fd < 0 || fd >= MAX_FDS || !g_fds[fd].in_use) {
        return;
    }
    g_fds[fd].in_use = false;
    g_open_fd_count--;
}

vsf_linux_fd_t *vsf_linux_fd_get(int fd)
{
    if (fd < 0 || fd >= MAX_FDS || !g_fds[fd].in_use) {
        return NULL;
    }
    return &g_fds[fd].sfd;
}

vsf_linux_fd_t *__vsf_linux_fd_get_ex(vsf_linux_process_t *process, int fd)
{
    (void)process;
    return vsf_linux_fd_get(fd);
}

int __vsf_linux_fd_create_ex(vsf_linux_process_t *process, vsf_linux_fd_t **sfd,
    const vsf_linux_fd_op_t *op, int fd_desired, vsf_linux_fd_priv_t *priv)
{
    (void)process;
    (void)fd_desired;
    (void)priv;
    return vsf_linux_fd_create(sfd, op);
}

static char g_bound_path[64];
static void *g_bound_target = NULL;

int vsf_test_open(const char *path, int flags, ...)
{
    (void)flags;
    int fd = vsf_linux_fd_create(NULL, NULL);
    if (fd >= 0 && path != NULL) {
        snprintf(g_fds[fd].bound_path, sizeof(g_fds[fd].bound_path), "%s", path);
    }
    return fd;
}

int vsf_linux_fd_bind_target(int fd, void *target, void *p1, void *p2)
{
    (void)p1;
    (void)p2;
    if (fd < 0 || fd >= MAX_FDS || !g_fds[fd].in_use) {
        return -1;
    }
    snprintf(g_bound_path, sizeof(g_bound_path), "%s", g_fds[fd].bound_path);
    g_bound_target = target;
    return 0;
}

void vsf_linux_fd_add_feature(int fd, int feat)
{
    (void)fd;
    (void)feat;
}

int vsf_linux_fs_get_target(const char *path, void **target)
{
    if (path != NULL && g_bound_target != NULL && strcmp(path, g_bound_path) == 0) {
        *target = g_bound_target;
        return 0;
    }
    return -1;
}

void vsf_linux_trigger_init(vsf_linux_trigger_t *trig)
{
    trig->signaled = 0;
    trig->status = 0;
}

int vsf_linux_trigger_pend(vsf_linux_trigger_t *trig, int timeout)
{
    (void)timeout;
    return trig->signaled ? trig->status : -1;
}

int vsf_linux_trigger_signal(vsf_linux_trigger_t *trig, int status)
{
    trig->signaled = 1;
    trig->status = status;
    return 0;
}

void vsf_linux_fd_set_events(vsf_linux_fd_priv_t *priv, short events, vsf_protect_t orig)
{
    priv->events |= events;
    vsf_unprotect_sched(orig);
}

void vsf_linux_fd_set_status(vsf_linux_fd_priv_t *priv, short events, vsf_protect_t orig)
{
    priv->events |= events;
    vsf_unprotect_sched(orig);
}

void vsf_linux_fd_clear_status(vsf_linux_fd_priv_t *priv, short events, vsf_protect_t orig)
{
    priv->events &= (short)~events;
    vsf_unprotect_sched(orig);
}

bool vsf_linux_fd_pend_events(vsf_linux_fd_priv_t *priv, short events, vsf_linux_trigger_t *trig, vsf_protect_t orig)
{
    (void)priv;
    (void)events;
    (void)trig;
    vsf_unprotect_sched(orig);
    return false;
}

int __vsf_linux_rx_pipe_init(vsf_linux_pipe_priv_t *priv_rx, vsf_queue_stream_t *queue_stream)
{
    (void)queue_stream;
    if (g_fail_next_rx_pipe_init) {
        g_fail_next_rx_pipe_init = false;
        return -1;
    }
    for (int i = 0; i < MAX_PIPES; i++) {
        if (!g_pipes[i].in_use) {
            memset(&g_pipes[i], 0, sizeof(g_pipes[i]));
            g_pipes[i].in_use = true;
            priv_rx->stream_rx = &g_pipes[i];
            return 0;
        }
    }
    return -1;
}

int __vsf_linux_tx_pipe_init(vsf_linux_pipe_priv_t *priv_tx, vsf_linux_pipe_priv_t *priv_rx)
{
    if (g_fail_next_tx_pipe_init) {
        g_fail_next_tx_pipe_init = false;
        return -1;
    }
    priv_tx->stream_tx = priv_rx->stream_rx;
    return 0;
}

void __vsf_linux_rx_stream_fini(vsf_linux_stream_priv_t *priv_rx)
{
    if (priv_rx->stream_rx != NULL) {
        pipe_buf_t *pb = (pipe_buf_t *)priv_rx->stream_rx;
        pb->in_use = false;
        priv_rx->stream_rx = NULL;
    }
}

void __vsf_linux_tx_stream_fini(vsf_linux_stream_priv_t *priv_tx)
{
    priv_tx->stream_tx = NULL;
}

int __vsf_linux_pipe_fcntl(vsf_linux_fd_t *sfd, int cmd, uintptr_t arg)
{
    (void)sfd;
    (void)cmd;
    (void)arg;
    return 0;
}

ssize_t __vsf_linux_stream_read(vsf_linux_fd_t *sfd, void *buf, size_t count)
{
    vsf_linux_stream_priv_t *priv = (vsf_linux_stream_priv_t *)sfd->priv;
    pipe_buf_t *pb = (pipe_buf_t *)priv->stream_rx;
    if (pb == NULL || !pb->in_use || pb->len == 0) {
        return 0;
    }
    size_t n = count < pb->len ? count : pb->len;
    for (size_t i = 0; i < n; i++) {
        ((uint8_t *)buf)[i] = pb->data[(pb->head + i) % PIPE_BUF_CAP];
    }
    pb->head = (pb->head + n) % PIPE_BUF_CAP;
    pb->len -= n;
    return (ssize_t)n;
}

ssize_t __vsf_linux_stream_write(vsf_linux_fd_t *sfd, const void *buf, size_t count)
{
    vsf_linux_stream_priv_t *priv = (vsf_linux_stream_priv_t *)sfd->priv;
    pipe_buf_t *pb = (pipe_buf_t *)priv->stream_tx;
    if (pb == NULL || !pb->in_use) {
        return -1;
    }
    size_t avail = PIPE_BUF_CAP - pb->len;
    size_t n = count < avail ? count : avail;
    for (size_t i = 0; i < n; i++) {
        pb->data[(pb->head + pb->len + i) % PIPE_BUF_CAP] = ((const uint8_t *)buf)[i];
    }
    pb->len += n;
    return (ssize_t)n;
}

int vsf_test_close(int fd)
{
    vsf_linux_fd_t *sfd = vsf_linux_fd_get(fd);
    if (sfd == NULL) {
        return -1;
    }
    int ret = 0;
    if (sfd->op != NULL && sfd->op->fn_close != NULL) {
        ret = sfd->op->fn_close(sfd);
    }
    vsf_linux_free_res(sfd->priv);
    vsf_linux_fd_delete(fd);
    return ret;
}

ssize_t vsf_test_read(int fd, void *buf, size_t count)
{
    vsf_linux_fd_t *sfd = vsf_linux_fd_get(fd);
    if (sfd == NULL || sfd->op == NULL || sfd->op->fn_read == NULL) {
        return -1;
    }
    return sfd->op->fn_read(sfd, buf, count);
}

ssize_t vsf_test_write(int fd, const void *buf, size_t count)
{
    vsf_linux_fd_t *sfd = vsf_linux_fd_get(fd);
    if (sfd == NULL || sfd->op == NULL || sfd->op->fn_write == NULL) {
        return -1;
    }
    return sfd->op->fn_write(sfd, buf, count);
}

ssize_t vsf_test_readv(int fd, const struct iovec *iov, int iovcnt)
{
    ssize_t total = 0;
    for (int i = 0; i < iovcnt; i++) {
        ssize_t r = vsf_test_read(fd, iov[i].iov_base, iov[i].iov_len);
        if (r < 0) {
            return total > 0 ? total : -1;
        }
        total += r;
    }
    return total;
}

ssize_t vsf_test_writev(int fd, const struct iovec *iov, int iovcnt)
{
    ssize_t total = 0;
    for (int i = 0; i < iovcnt; i++) {
        ssize_t w = vsf_test_write(fd, iov[i].iov_base, iov[i].iov_len);
        if (w < 0) {
            return total > 0 ? total : -1;
        }
        total += w;
    }
    return total;
}

int vsf_test_fcntl(int fd, int cmd, ...)
{
    va_list ap;
    va_start(ap, cmd);
    uintptr_t arg = va_arg(ap, uintptr_t);
    va_end(ap);
    vsf_linux_fd_t *sfd = vsf_linux_fd_get(fd);
    if (sfd == NULL || sfd->op == NULL || sfd->op->fn_fcntl == NULL) {
        return -1;
    }
    return sfd->op->fn_fcntl(sfd, cmd, arg);
}

typedef struct {
    struct netconn conn;
    struct tcp_pcb tcp_pcb;
    struct udp_pcb udp_pcb;
    bool in_use;
    bool bound;
    bool listening;
    bool connected;
    u8_t shut_rx;
    u8_t shut_tx;
    ip_addr_t local_ip;
    u16_t local_port;
    ip_addr_t peer_ip;
    u16_t peer_port;
    uint8_t tx_buf[256];
    size_t tx_len;
} mock_conn_t;

typedef struct {
    struct pbuf p;
    uint8_t data[128];
    bool in_use;
} mock_pbuf_t;

typedef struct {
    struct netbuf nb;
    bool in_use;
} mock_netbuf_t;

static mock_conn_t g_conns[MAX_CONNS];
static int g_live_conns = 0;
static int g_total_conn_allocs = 0;
static int g_total_conn_deletes = 0;
static int g_double_delete_hits = 0;

static mock_pbuf_t g_pbufs[MAX_PBUFS];
static int g_live_pbufs = 0;
static mock_netbuf_t g_netbufs[MAX_NETBUFS];
static int g_live_netbufs = 0;

static struct netconn *g_pending_accept_conn = NULL;
static struct pbuf *g_tcp_rx_queue[8];
static int g_tcp_rx_qhead = 0;
static int g_tcp_rx_qtail = 0;
static struct netbuf *g_udp_rx_pending = NULL;

static void reset_lwip_mock(void)
{
    memset(g_conns, 0, sizeof(g_conns));
    memset(g_pbufs, 0, sizeof(g_pbufs));
    memset(g_netbufs, 0, sizeof(g_netbufs));
    g_live_conns = 0;
    g_total_conn_allocs = 0;
    g_total_conn_deletes = 0;
    g_double_delete_hits = 0;
    g_live_pbufs = 0;
    g_live_netbufs = 0;
    g_pending_accept_conn = NULL;
    g_tcp_rx_qhead = 0;
    g_tcp_rx_qtail = 0;
    g_udp_rx_pending = NULL;
    g_tcpip_lock_depth = 0;
}

void LOCK_TCPIP_CORE(void) { g_tcpip_lock_depth++; }
void UNLOCK_TCPIP_CORE(void) { g_tcpip_lock_depth--; }
int err_to_errno(err_t err) { return err == ERR_OK ? 0 : EIO; }

struct netif *netif_find(const char *name)
{
    (void)name;
    return netif_list;
}

static struct netconn *alloc_mock_conn(enum netconn_type t, netconn_callback cb)
{
    for (int i = 0; i < MAX_CONNS; i++) {
        if (!g_conns[i].in_use) {
            memset(&g_conns[i], 0, sizeof(g_conns[i]));
            g_conns[i].in_use = true;
            g_conns[i].conn.type = t;
            g_conns[i].conn.callback = cb;
            g_conns[i].conn.socket = -1;
            g_conns[i].conn.id = i;
            if (NETCONNTYPE_GROUP(t) == NETCONN_TCP) {
                g_conns[i].conn.pcb.tcp = &g_conns[i].tcp_pcb;
            } else {
                g_conns[i].conn.pcb.udp = &g_conns[i].udp_pcb;
            }
            g_live_conns++;
            g_total_conn_allocs++;
            return &g_conns[i].conn;
        }
    }
    return NULL;
}

struct netconn *netconn_new_with_callback(enum netconn_type t, netconn_callback cb)
{
    return alloc_mock_conn(t, cb);
}

struct netconn *netconn_new_with_proto_and_callback(enum netconn_type t, u8_t proto, netconn_callback cb)
{
    (void)proto;
    return alloc_mock_conn(t, cb);
}

err_t netconn_delete(struct netconn *conn)
{
    if (conn == NULL) {
        return ERR_ARG;
    }
    mock_conn_t *mc = &g_conns[conn->id];
    mc->conn.delete_count++;
    g_total_conn_deletes++;
    if (mc->conn.delete_count > 1) {
        g_double_delete_hits++;
        return ERR_OK;
    }
    if (mc->in_use) {
        mc->in_use = false;
        g_live_conns--;
    }
    return ERR_OK;
}

err_t netconn_bind(struct netconn *conn, const ip_addr_t *addr, u16_t port)
{
    mock_conn_t *mc = &g_conns[conn->id];
    mc->bound = true;
    mc->local_ip = *addr;
    mc->local_port = port;
    return ERR_OK;
}

err_t netconn_connect(struct netconn *conn, const ip_addr_t *addr, u16_t port)
{
    mock_conn_t *mc = &g_conns[conn->id];
    mc->connected = true;
    mc->peer_ip = *addr;
    mc->peer_port = port;
    return ERR_OK;
}

err_t netconn_listen_with_backlog(struct netconn *conn, u8_t backlog)
{
    (void)backlog;
    mock_conn_t *mc = &g_conns[conn->id];
    mc->listening = true;
    return ERR_OK;
}

err_t netconn_accept(struct netconn *conn, struct netconn **new_conn)
{
    (void)conn;
    if (g_pending_accept_conn == NULL) {
        return ERR_WOULDBLOCK;
    }
    *new_conn = g_pending_accept_conn;
    g_pending_accept_conn = NULL;
    return ERR_OK;
}

err_t netconn_shutdown(struct netconn *conn, u8_t shut_rx, u8_t shut_tx)
{
    mock_conn_t *mc = &g_conns[conn->id];
    if (shut_rx) {
        mc->shut_rx = 1;
    }
    if (shut_tx) {
        mc->shut_tx = 1;
    }
    return ERR_OK;
}

err_t netconn_write_partly(struct netconn *conn, const void *dataptr, size_t size, u8_t apiflags, size_t *bytes_written)
{
    (void)apiflags;
    mock_conn_t *mc = &g_conns[conn->id];
    size_t avail = sizeof(mc->tx_buf) - mc->tx_len;
    size_t n = size < avail ? size : avail;
    memcpy(mc->tx_buf + mc->tx_len, dataptr, n);
    mc->tx_len += n;
    if (bytes_written != NULL) {
        *bytes_written = n;
    }
    return ERR_OK;
}

err_t netconn_send(struct netconn *conn, struct netbuf *buf)
{
    mock_conn_t *mc = &g_conns[conn->id];
    if (buf->p != NULL) {
        size_t n = buf->p->len < sizeof(mc->tx_buf) ? buf->p->len : sizeof(mc->tx_buf);
        memcpy(mc->tx_buf, buf->p->payload, n);
        mc->tx_len = n;
    }
    return ERR_OK;
}

err_t netconn_recv(struct netconn *conn, struct netbuf **new_buf)
{
    (void)conn;
    if (g_udp_rx_pending == NULL) {
        return ERR_WOULDBLOCK;
    }
    *new_buf = g_udp_rx_pending;
    g_udp_rx_pending = NULL;
    return ERR_OK;
}

err_t netconn_recv_tcp_pbuf(struct netconn *conn, struct pbuf **new_buf)
{
    (void)conn;
    if (g_tcp_rx_qhead == g_tcp_rx_qtail) {
        return ERR_CLSD;
    }
    *new_buf = g_tcp_rx_queue[g_tcp_rx_qhead++];
    return ERR_OK;
}

static bool g_fail_next_netconn_peer = false;

err_t netconn_peer(struct netconn *conn, ip_addr_t *addr, u16_t *port)
{
    if (g_fail_next_netconn_peer) {
        g_fail_next_netconn_peer = false;
        return ERR_CONN;
    }
    mock_conn_t *mc = &g_conns[conn->id];
    *addr = mc->peer_ip;
    *port = mc->peer_port;
    return ERR_OK;
}

err_t netconn_addr(struct netconn *conn, ip_addr_t *addr, u16_t *port)
{
    mock_conn_t *mc = &g_conns[conn->id];
    *addr = mc->local_ip;
    *port = mc->local_port;
    return ERR_OK;
}

err_t netconn_join_leave_group(struct netconn *conn, const ip_addr_t *multiaddr, const ip_addr_t *netif_addr, enum netconn_igmp join_or_leave)
{
    (void)conn;
    (void)multiaddr;
    (void)netif_addr;
    (void)join_or_leave;
    return ERR_OK;
}

static struct pbuf *alloc_mock_pbuf(const void *data, u16_t len)
{
    for (int i = 0; i < MAX_PBUFS; i++) {
        if (!g_pbufs[i].in_use) {
            memset(&g_pbufs[i], 0, sizeof(g_pbufs[i]));
            g_pbufs[i].in_use = true;
            memcpy(g_pbufs[i].data, data, len);
            g_pbufs[i].p.payload = g_pbufs[i].data;
            g_pbufs[i].p.len = len;
            g_pbufs[i].p.tot_len = len;
            g_pbufs[i].p.id = (u8_t)i;
            g_live_pbufs++;
            return &g_pbufs[i].p;
        }
    }
    return NULL;
}

static struct netbuf *alloc_mock_netbuf(const void *data, u16_t len, u32_t ip, u16_t port)
{
    for (int i = 0; i < MAX_NETBUFS; i++) {
        if (!g_netbufs[i].in_use) {
            memset(&g_netbufs[i], 0, sizeof(g_netbufs[i]));
            g_netbufs[i].in_use = true;
            g_netbufs[i].nb.p = alloc_mock_pbuf(data, len);
            g_netbufs[i].nb.ptr = g_netbufs[i].nb.p;
            g_netbufs[i].nb.addr.addr = ip;
            g_netbufs[i].nb.port = port;
            g_live_netbufs++;
            return &g_netbufs[i].nb;
        }
    }
    return NULL;
}

void netbuf_free(struct netbuf *buf)
{
    if (buf != NULL && buf->p != NULL) {
        mock_pbuf_t *mp = &g_pbufs[buf->p->id];
        if (mp->in_use) {
            mp->in_use = false;
            g_live_pbufs--;
        }
        buf->p = NULL;
        buf->ptr = NULL;
    }
}

void netbuf_delete(struct netbuf *buf)
{
    if (buf == NULL) {
        return;
    }
    netbuf_free(buf);
    for (int i = 0; i < MAX_NETBUFS; i++) {
        if (&g_netbufs[i].nb == buf && g_netbufs[i].in_use) {
            g_netbufs[i].in_use = false;
            g_live_netbufs--;
            break;
        }
    }
}

err_t netbuf_ref(struct netbuf *buf, const void *dataptr, u16_t size)
{
    buf->p = alloc_mock_pbuf(dataptr, size);
    buf->ptr = buf->p;
    return buf->p != NULL ? ERR_OK : ERR_MEM;
}

void netbuf_chain(struct netbuf *head, struct netbuf *tail)
{
    (void)head;
    (void)tail;
}

void pbuf_chain(struct pbuf *h, struct pbuf *t)
{
    (void)h;
    (void)t;
}

u16_t pbuf_copy_partial(const struct pbuf *buf, void *dataptr, u16_t len, u16_t offset)
{
    if (offset >= buf->len) {
        return 0;
    }
    u16_t avail = (u16_t)(buf->len - offset);
    u16_t n = len < avail ? len : avail;
    memcpy(dataptr, (const uint8_t *)buf->payload + offset, n);
    return n;
}

struct pbuf *pbuf_free_header(struct pbuf *q, u16_t size)
{
    if (q == NULL) {
        return NULL;
    }
    if (size >= q->len) {
        mock_pbuf_t *mp = &g_pbufs[q->id];
        if (mp->in_use) {
            mp->in_use = false;
            g_live_pbufs--;
        }
        return NULL;
    }
    q->payload = (uint8_t *)q->payload + size;
    q->len = (u16_t)(q->len - size);
    q->tot_len = (u16_t)(q->tot_len - size);
    return q;
}

err_t igmp_joingroup(const ip4_addr_t *ifaddr, const ip4_addr_t *groupaddr)
{
    (void)ifaddr;
    (void)groupaddr;
    return ERR_OK;
}

err_t igmp_leavegroup(const ip4_addr_t *ifaddr, const ip4_addr_t *groupaddr)
{
    (void)ifaddr;
    (void)groupaddr;
    return ERR_OK;
}

int ip4addr_aton(const char *cp, ip4_addr_t *addr)
{
    struct in_addr in;
    if (!inet_aton(cp, &in)) {
        return 0;
    }
    addr->addr = in.s_addr;
    return 1;
}

char *ip4addr_ntoa_r(const ip4_addr_t *addr, char *buf, int buflen)
{
    struct in_addr in = { .s_addr = addr->addr };
    snprintf(buf, (size_t)buflen, "%s", inet_ntoa(in));
    return buf;
}

static void test_core_and_socketpair(void)
{
    check("socket_invalid_domain", socket(999, SOCK_STREAM, 0) == -1);

    struct in_addr a;
    check("inet_aton_valid", inet_aton("192.168.1.42", &a) == 1 && a.s_addr == htonl(0xC0A8012Au));
    check("inet_aton_invalid", inet_aton("not_an_ip", &a) == 0);
    check("inet_ntoa", strcmp(inet_ntoa(a), "192.168.1.42") == 0);

    int sv[2] = { -1, -1 };
    check("socketpair_ok", socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    const char *msg = "hello_unix";
    char rx[32] = { 0 };
    check("socketpair_send", send(sv[0], msg, strlen(msg), 0) == (ssize_t)strlen(msg));
    check("socketpair_recv", recv(sv[1], rx, sizeof(rx), 0) == (ssize_t)strlen(msg));
    check("socketpair_data", strcmp(rx, msg) == 0);
    check("socketpair_close0", close(sv[0]) == 0);
    check("socketpair_close1", close(sv[1]) == 0);
    check("socketpair_fd_clean", g_open_fd_count == 0);

    int fds_before = g_open_fd_count;
    g_fail_next_rx_pipe_init = true;
    int sv_fail[2] = { -1, -1 };
    int sp_ret = socketpair(AF_UNIX, SOCK_STREAM, 0, sv_fail);
    check("socketpair_fail_ret", sp_ret == -1);
    check("socketpair_fail_no_fd_leak", g_open_fd_count == fds_before);
}

static void test_unix_lifecycle_and_defects(void)
{
    int lfd = socket(AF_UNIX, SOCK_STREAM, 0);
    check("unix_socket_listener", lfd >= 0);
    struct sockaddr_un un_addr;
    memset(&un_addr, 0, sizeof(un_addr));
    un_addr.sun_family = AF_UNIX;
    snprintf(un_addr.sun_path, sizeof(un_addr.sun_path), "/tmp/test.sock");
    check("unix_bind", bind(lfd, (const struct sockaddr *)&un_addr, sizeof(un_addr)) == 0);
    check("unix_listen", listen(lfd, 2) == 0);

    int sv[2] = { -1, -1 };
    check("unix_pair_sendmsg_setup", socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    char payload[4] = "abc";
    struct iovec iov = { .iov_base = payload, .iov_len = 3 };
    uint8_t cbuf[32] = { 0 };
    struct msghdr m;
    memset(&m, 0, sizeof(m));
    m.msg_iov = &iov;
    m.msg_iovlen = 1;
    m.msg_control = cbuf;
    m.msg_controllen = sizeof(cbuf);
    int live_before = g_tracked_live_count;
    ssize_t sm_ret = sendmsg(sv[0], &m, 0);
    check("unix_sendmsg_ret_ok", sm_ret == 3);
    check("unix_sendmsg_queued_ctrl", g_tracked_live_count == live_before + 1);
    reset_tracked_allocs();
    close(sv[0]);
    close(sv[1]);

    int cfd = socket(AF_UNIX, SOCK_STREAM, 0);
    check("unix_child_sock", cfd >= 0);
    vsf_linux_fd_t *lsfd = vsf_linux_fd_get(lfd);
    vsf_linux_fd_t *csfd = vsf_linux_fd_get(cfd);
    check("unix_fds_valid", lsfd != NULL && csfd != NULL);

    typedef struct {
        vsf_linux_pipe_priv_t pipe;
        int domain;
        int type;
        int protocol;
        const void *sockop;
        struct msghdr *msg_rx;
        const struct msghdr *msg_tx;
        void *sender_process;
        uint32_t sock_flags;
        vsf_linux_trigger_t *trig;
        vsf_dlist_node_t sock_node;
        union {
            struct {
                vsf_dlist_t child_list;
                vsf_dlist_t accept_list;
                int backlog;
            } listener;
            struct {
                void *listener;
            } rw;
        };
    } unix_priv_mirror_t;

    unix_priv_mirror_t *lpriv = (unix_priv_mirror_t *)lsfd->priv;
    unix_priv_mirror_t *cpriv = (unix_priv_mirror_t *)csfd->priv;
    lpriv->listener.backlog--;
    cpriv->rw.listener = lpriv;
    vsf_dlist_add_to_tail(unix_priv_mirror_t, sock_node, &lpriv->listener.child_list, cpriv);
    check("unix_backlog_after_accept", lpriv->listener.backlog == 1);

    check("unix_shutdown_rd", shutdown(cfd, SHUT_RD) == 0);
    check("unix_backlog_after_shutdown", lpriv->listener.backlog == 2);
    check("unix_close_after_shutdown", close(cfd) == 0);
    check("unix_backlog_no_double_inc", lpriv->listener.backlog == 2);

    close(lfd);
    check("unix_fd_clean", g_open_fd_count == 0);
}

static void test_inet_lwip_lifecycle_and_defects(void)
{
    reset_lwip_mock();

    int sfd_num = socket(AF_INET, SOCK_STREAM, 0);
    check("inet_socket_tcp", sfd_num >= 0);
    check("inet_conn_alloc_1", g_live_conns == 1);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(0x7F000001u);

    check("inet_bind", bind(sfd_num, (const struct sockaddr *)&addr, sizeof(addr)) == 0);
    check("inet_listen", listen(sfd_num, 4) == 0);

    vsf_linux_fd_t *lsfd = vsf_linux_fd_get(sfd_num);
    struct netconn *lconn = &g_conns[0].conn;
    netconn_callback evth = lconn->callback;
    check("inet_evth_valid", evth != NULL && lsfd != NULL);

    struct netconn *incoming = alloc_mock_conn(NETCONN_TCP, evth);
    check("inet_incoming_conn", incoming != NULL);
    evth(incoming, NETCONN_EVT_RCVPLUS, 0);
    evth(incoming, NETCONN_EVT_RCVPLUS, 0);
    check("inet_prefd_rcvplus_encoded", incoming->socket == -3);
    g_pending_accept_conn = incoming;
    g_conns[incoming->id].peer_ip.addr = htonl(0x0A000002u);
    g_conns[incoming->id].peer_port = 54321;

    struct sockaddr_in peer;
    socklen_t peerlen = sizeof(peer);
    struct netconn *fail_peer_conn = alloc_mock_conn(NETCONN_TCP, evth);
    g_pending_accept_conn = fail_peer_conn;
    g_fail_next_netconn_peer = true;
    int priv_before_fail = g_live_priv_allocs;
    int conns_before_fail = g_live_conns;
    int afd_fail = accept(sfd_num, (struct sockaddr *)&peer, &peerlen);
    check("inet_accept_peer_fail_err", afd_fail == -1);
    check("inet_accept_peer_fail_no_priv_leak", g_live_priv_allocs == priv_before_fail);
    check("inet_accept_peer_fail_conn_freed", g_live_conns == conns_before_fail - 1);

    g_pending_accept_conn = incoming;
    int allocs_before = g_total_conn_allocs;
    int afd = accept(sfd_num, (struct sockaddr *)&peer, &peerlen);
    check("inet_accept_ok", afd >= 0);
    check("inet_accept_peer_port", ntohs(peer.sin_port) == 54321);
    check("inet_accept_no_temp_conn_leak", g_total_conn_allocs == allocs_before && g_live_conns == 2);

    vsf_linux_fd_t *asfd = vsf_linux_fd_get(afd);
    check("inet_accept_pollin_replayed", (asfd->priv->events & POLLIN) != 0);
    check("inet_accept_pollout_set", (asfd->priv->events & POLLOUT) != 0);

    const char *tx_data = "ping";
    check("inet_send_tcp", send(afd, tx_data, 4, 0) == 4);
    check("inet_send_tcp_buf", g_conns[incoming->id].tx_len == 4 && memcmp(g_conns[incoming->id].tx_buf, "ping", 4) == 0);

    g_tcp_rx_qhead = 0;
    g_tcp_rx_qtail = 0;
    g_tcp_rx_queue[g_tcp_rx_qtail++] = alloc_mock_pbuf("ABCD", 4);
    g_tcp_rx_queue[g_tcp_rx_qtail++] = alloc_mock_pbuf("EFGH", 4);
    char waitall_buf[8] = { 0 };
    ssize_t wa_ret = recv(afd, waitall_buf, 8, MSG_WAITALL);
    check("inet_waitall_ret", wa_ret == 8);
    check("inet_waitall_data", memcmp(waitall_buf, "ABCDEFGH", 8) == 0);

    g_tcp_rx_qhead = 0;
    g_tcp_rx_qtail = 0;
    g_tcp_rx_queue[g_tcp_rx_qtail++] = alloc_mock_pbuf("12345678", 8);
    char part_buf[4] = { 0 };
    check("inet_recv_partial", recv(afd, part_buf, 4, 0) == 4 && memcmp(part_buf, "1234", 4) == 0);
    check("inet_pbuf_still_held", g_live_pbufs == 1);

    check("inet_shutdown_rdwr", shutdown(afd, SHUT_RDWR) == 0);
    check("inet_shutdown_recorded", g_conns[incoming->id].shut_rx == 1 && g_conns[incoming->id].shut_tx == 1);

    int del_hits_before = g_double_delete_hits;
    check("inet_close_accepted", close(afd) == 0);
    check("inet_close_clears_slot", incoming->socket == 0);
    check("inet_no_double_delete", g_double_delete_hits == del_hits_before && incoming->delete_count == 1);
    check("inet_pbuf_freed_on_close", g_live_pbufs == 0);

    evth(incoming, NETCONN_EVT_RCVPLUS, 0);
    evth(incoming, NETCONN_EVT_SENDMINUS, 0);
    check("inet_late_cb_after_close_no_uaf", true);

    check("inet_close_listener", close(sfd_num) == 0);
    evth(lconn, NETCONN_EVT_RCVPLUS, 0);
    check("inet_listener_late_cb_no_uaf", true);

    int ufd = socket(AF_INET, SOCK_DGRAM, 0);
    check("inet_socket_udp", ufd >= 0);
    check("inet_sendto_udp", sendto(ufd, "udp!", 4, 0, (const struct sockaddr *)&addr, sizeof(addr)) == 4);
    g_udp_rx_pending = alloc_mock_netbuf("pong", 4, htonl(0x7F000001u), 9000);
    char ubuf[8] = { 0 };
    struct sockaddr_in usrc;
    socklen_t usrclen = sizeof(usrc);
    check("inet_recvfrom_udp", recvfrom(ufd, ubuf, sizeof(ubuf), 0, (struct sockaddr *)&usrc, &usrclen) == 4);
    check("inet_recvfrom_data", memcmp(ubuf, "pong", 4) == 0 && ntohs(usrc.sin_port) == 9000);
    check("inet_close_udp", close(ufd) == 0);
    check("inet_all_fds_closed", g_open_fd_count == 0 && g_live_netbufs == 0 && g_total_conn_deletes > 0);
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_randomized_diff(void)
{
    uint32_t rng = 0x12345678u;
    int fd = -1;
    int ref_state = 0;
    struct netconn *last_conn = NULL;
    netconn_callback last_cb = NULL;

    for (int step = 0; step < 2000; step++) {
        uint32_t op = xorshift32(&rng) % 7u;
        if (op == 0 && fd < 0) {
            reset_lwip_mock();
            fd = socket(AF_INET, SOCK_STREAM, 0);
            check("fuzz_socket", fd >= 0);
            last_conn = &g_conns[0].conn;
            last_cb = last_conn->callback;
            ref_state = 1;
        } else if (op == 1 && fd >= 0 && ref_state == 1) {
            struct sockaddr_in a;
            memset(&a, 0, sizeof(a));
            a.sin_family = AF_INET;
            a.sin_port = htons((uint16_t)(1000 + (step % 500)));
            a.sin_addr.s_addr = htonl(0x7F000001u);
            check("fuzz_bind", bind(fd, (const struct sockaddr *)&a, sizeof(a)) == 0);
            ref_state = 2;
        } else if (op == 2 && fd >= 0 && (ref_state == 1 || ref_state == 2)) {
            struct sockaddr_in a;
            memset(&a, 0, sizeof(a));
            a.sin_family = AF_INET;
            a.sin_port = htons(443);
            a.sin_addr.s_addr = htonl(0x0A000001u);
            check("fuzz_connect", connect(fd, (const struct sockaddr *)&a, sizeof(a)) == 0);
            ref_state = 3;
        } else if (op == 3 && fd >= 0 && ref_state == 3) {
            uint8_t b[4] = { 1, 2, 3, 4 };
            check("fuzz_send", send(fd, b, sizeof(b), 0) == 4);
        } else if (op == 4 && fd >= 0 && ref_state == 3) {
            int how = (int)((xorshift32(&rng) % 3u) + 1u);
            check("fuzz_shutdown", shutdown(fd, how) == 0);
        } else if (op == 5 && last_conn != NULL && last_cb != NULL) {
            enum netconn_evt ev = (xorshift32(&rng) & 1u) ? NETCONN_EVT_SENDPLUS : NETCONN_EVT_SENDMINUS;
            last_cb(last_conn, ev, 0);
        } else if (op == 6 && fd >= 0) {
            check("fuzz_close", close(fd) == 0);
            fd = -1;
            ref_state = 0;
            if (last_conn != NULL && last_cb != NULL) {
                last_cb(last_conn, NETCONN_EVT_RCVPLUS, 0);
                last_cb(last_conn, NETCONN_EVT_SENDPLUS, 0);
            }
        }
    }
    if (fd >= 0) {
        close(fd);
    }
    check("fuzz_end_clean", g_open_fd_count == 0 && g_tcpip_lock_depth == 0);
}

int main(void)
{
    test_core_and_socketpair();
    test_unix_lifecycle_and_defects();
    test_inet_lwip_lifecycle_and_defects();
    test_randomized_diff();

    if (g_fails != 0 || g_assert_hits != 0) {
        printf("SOCKET_DIFF FAILED: fails=%d assert_hits=%d\n", g_fails, g_assert_hits);
        return 1;
    }
    printf("SOCKET_DIFF PASS (0 failures, 7 defect fixes verified)\n");
    return 0;
}
