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
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_SOCKET_CLASS_INHERIT__
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/kernel/socket/vsf_linux_socket.h"
#include "linux_socket_integ_ipc.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "lwip/api.h"

/*============================ PROTOTYPES ====================================*/

extern void linux_socket_integ_lwip_reset(void);
extern struct netconn * linux_socket_integ_lwip_alloc_tcp_conn(void);
extern void linux_socket_integ_lwip_set_accept(struct netconn *newconn, err_t accept_err, err_t peer_err);
extern void linux_socket_integ_lwip_push_tcp_pbuf(struct pbuf *p);
extern void linux_socket_integ_lwip_set_udp_netbuf(struct netbuf *nb);
extern void linux_socket_integ_lwip_set_getaddrinfo(int ret, struct addrinfo *res, bool touch_pai);
extern uint32_t linux_socket_integ_lwip_netconn_new_cnt(void);
extern uint32_t linux_socket_integ_lwip_netconn_delete_cnt(void);
extern uint32_t linux_socket_integ_lwip_netbuf_delete_cnt(void);
extern uint32_t linux_socket_integ_lwip_pbuf_free_full_cnt(void);
extern uint32_t linux_socket_integ_lwip_igmp_join_cnt(void);
extern uint32_t linux_socket_integ_lwip_igmp_leave_cnt(u32_t *if_out, u32_t *multi_out);

/* Private layout prefix of vsf_linux_socket_unix_priv_t for backlog inspection */
typedef struct integ_unix_priv_prefix_t {
    implement(vsf_linux_socket_priv_t)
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
            struct integ_unix_priv_prefix_t *listener;
        } rw;
    };
} integ_unix_priv_prefix_t;

typedef struct integ_pair_arg_t {
    int fd;
    ssize_t rd;
    ssize_t wr;
    char rx[8];
} integ_pair_arg_t;

typedef struct integ_unix_cli_arg_t {
    const char *path;
    int connect_rc;
    ssize_t wr;
    ssize_t rd;
    char rx[8];
} integ_unix_cli_arg_t;

/*============================ THREAD HELPERS ================================*/

static void * __socketpair_peer_thread(void *arg)
{
    integ_pair_arg_t *p = (integ_pair_arg_t *)arg;
    p->rd = read(p->fd, p->rx, 4);
    p->wr = write(p->fd, "PONG", 4);
    return NULL;
}

static void * __unix_client_thread(void *arg)
{
    integ_unix_cli_arg_t *c = (integ_unix_cli_arg_t *)arg;
    int cfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (cfd < 0) {
        c->connect_rc = -1;
        return NULL;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, c->path);
    c->connect_rc = connect(cfd, (struct sockaddr *)&addr, sizeof(addr));
    if (c->connect_rc == 0) {
        c->wr = write(cfd, "HI!!", 4);
        c->rd = read(cfd, c->rx, 4);
    }
    close(cfd);
    return NULL;
}

/*============================ SCENARIOS =====================================*/

static void __exec_scenario_socketpair(linux_socket_integ_result_t *res)
{
    int bad_sv[2] = { -1, -1 };
    int bad_rc = socketpair(AF_INET, SOCK_STREAM, 0, bad_sv);
    bool bad0_closed = (bad_sv[0] >= 0) && (vsf_linux_fd_get(bad_sv[0]) == NULL);
    bool bad1_closed = (bad_sv[1] >= 0) && (vsf_linux_fd_get(bad_sv[1]) == NULL);

    int sv[2] = { -1, -1 };
    int ok_rc = socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    if (ok_rc != 0) {
        return;
    }

    integ_pair_arg_t peer = { .fd = sv[1], .rd = -1, .wr = -1 };
    pthread_t th;
    int pth_rc = pthread_create(&th, NULL, __socketpair_peer_thread, &peer);
    ssize_t wr = write(sv[0], "PING", 4);
    char rx[8] = { 0 };
    ssize_t rd = read(sv[0], rx, 4);
    pthread_join(th, NULL);

    close(sv[0]);
    close(sv[1]);

    res->val[0] = bad_rc;
    res->val[1] = bad0_closed ? 1 : 0;
    res->val[2] = bad1_closed ? 1 : 0;
    res->val[3] = ok_rc;
    res->val[4] = pth_rc;
    res->val[5] = wr;
    res->val[6] = rd;
    res->val[7] = peer.rd;
    res->val[8] = peer.wr;
    res->val[9] = (vsf_linux_fd_get(sv[0]) == NULL && vsf_linux_fd_get(sv[1]) == NULL) ? 1 : 0;
    memcpy(res->text, rx, 4);
    memcpy(res->text + 4, peer.rx, 4);
    res->ok = true;
}

static void __exec_scenario_unix_listen_backlog(linux_socket_integ_result_t *res)
{
    int lfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (lfd < 0) {
        return;
    }
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, "/tmp/vsf_integ.sock");

    int bind_rc = bind(lfd, (struct sockaddr *)&addr, sizeof(addr));
    int listen_rc = listen(lfd, 2);
    integ_unix_priv_prefix_t *lpriv = (integ_unix_priv_prefix_t *)vsf_linux_fd_get(lfd)->priv;

    integ_unix_cli_arg_t cli = { .path = "/tmp/vsf_integ.sock", .connect_rc = -1, .wr = -1, .rd = -1 };
    pthread_t th;
    pthread_create(&th, NULL, __unix_client_thread, &cli);

    int afd = accept(lfd, NULL, NULL);
    int backlog_after_accept = lpriv->listener.backlog;

    char srv_rx[8] = { 0 };
    ssize_t srv_rd = (afd >= 0) ? read(afd, srv_rx, 4) : -1;
    ssize_t srv_wr = (afd >= 0) ? write(afd, "OKAY", 4) : -1;
    pthread_join(th, NULL);

    integ_unix_priv_prefix_t *apriv = (afd >= 0) ? (integ_unix_priv_prefix_t *)vsf_linux_fd_get(afd)->priv : NULL;
    int shut1 = (afd >= 0) ? shutdown(afd, SHUT_RDWR) : -1;
    int backlog_after_shut1 = lpriv->listener.backlog;
    bool listener_cleared = (apriv != NULL) && (apriv->rw.listener == NULL);
    int shut2 = (afd >= 0) ? shutdown(afd, SHUT_RDWR) : -1;
    if (afd >= 0) {
        close(afd);
    }
    int backlog_after_close = lpriv->listener.backlog;
    close(lfd);

    res->val[0] = bind_rc;
    res->val[1] = listen_rc;
    res->val[2] = cli.connect_rc;
    res->val[3] = (afd >= 0) ? 1 : 0;
    res->val[4] = backlog_after_accept;
    res->val[5] = srv_rd;
    res->val[6] = srv_wr;
    res->val[7] = shut1;
    res->val[8] = backlog_after_shut1;
    res->val[9] = listener_cleared ? 1 : 0;
    res->val[10] = shut2;
    res->val[11] = backlog_after_close;
    memcpy(res->text, srv_rx, 4);
    memcpy(res->text + 4, cli.rx, 4);
    res->ok = true;
}

static void __exec_scenario_unix_sendmsg_cmsg(linux_socket_integ_result_t *res)
{
    int sv[2] = { -1, -1 };
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
        return;
    }

    int pfd[2] = { -1, -1 };
    int pipe_rc = pipe(pfd);
    char tx_data[4] = { 'A', 'B', 'C', 'D' };
    struct iovec tx_iov = { .iov_base = tx_data, .iov_len = 4 };
    char tx_ctrl[CMSG_SPACE(sizeof(int))] = { 0 };
    struct msghdr tx_msg = {
        .msg_iov        = &tx_iov,
        .msg_iovlen     = 1,
        .msg_control    = tx_ctrl,
        .msg_controllen = sizeof(tx_ctrl),
    };
    struct cmsghdr *cmsg = CMSG_FIRSTHDR(&tx_msg);
    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS;
    cmsg->cmsg_len = CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(cmsg), &pfd[0], sizeof(int));

    /* Before PR #414, __vsf_linux_socket_unix_write checked NULL == priv->target
     * and ALWAYS returned -1 while leaking tx_msg! */
    ssize_t sent = sendmsg(sv[0], &tx_msg, 0);

    char rx_data[8] = { 0 };
    ssize_t recvd = read(sv[1], rx_data, 4);
    /* Clear tx_msg attached to sv[0] via non-cmsg read cleanup or direct free on close */
    vsf_linux_fd_t *sfd0 = vsf_linux_fd_get(sv[0]);
    vsf_linux_socket_priv_t *p0 = (vsf_linux_socket_priv_t *)sfd0->priv;
    bool target_was_set = (p0->target != NULL);
    if (p0->target != NULL) {
        __free_ex(vsf_linux_resources_process(), p0->target);
        p0->target = NULL;
    }

    if (pipe_rc == 0) {
        close(pfd[0]);
        close(pfd[1]);
    }
    close(sv[0]);
    close(sv[1]);

    res->val[0] = pipe_rc;
    res->val[1] = sent;
    res->val[2] = recvd;
    res->val[3] = target_was_set ? 1 : 0;
    memcpy(res->text, rx_data, 4);
    res->ok = true;
}

static void __exec_scenario_lwip_close_leak_and_delete(linux_socket_integ_result_t *res)
{
    linux_socket_integ_lwip_reset();
    int tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    uint8_t tcp_data[6] = { 'A', 'B', 'C', 'D', 'E', 'F' };
    struct pbuf p = { .next = NULL, .payload = tcp_data, .tot_len = 6, .len = 6 };
    linux_socket_integ_lwip_push_tcp_pbuf(&p);

    char out[4] = { 0 };
    ssize_t tcp_rd = recv(tcp_fd, out, 2, 0);
    close(tcp_fd);
    uint32_t tcp_pbuf_freed = linux_socket_integ_lwip_pbuf_free_full_cnt();
    uint32_t tcp_del_cnt = linux_socket_integ_lwip_netconn_delete_cnt();

    linux_socket_integ_lwip_reset();
    int udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    uint8_t udp_data[4] = { 1, 2, 3, 4 };
    struct pbuf up = { .next = NULL, .payload = udp_data, .tot_len = 4, .len = 4 };
    struct netbuf unb = { .p = &up, .ptr = &up, .addr = { 0x0100007fU }, .port = 5555 };
    linux_socket_integ_lwip_set_udp_netbuf(&unb);

    char uout[4] = { 0 };
    ssize_t udp_rd = recvfrom(udp_fd, uout, 4, MSG_PEEK, NULL, NULL);
    close(udp_fd);

    res->val[0] = (tcp_fd >= 0) ? 1 : 0;
    res->val[1] = tcp_rd;
    res->val[2] = tcp_pbuf_freed;
    res->val[3] = tcp_del_cnt;
    res->val[4] = (udp_fd >= 0) ? 1 : 0;
    res->val[5] = udp_rd;
    res->val[6] = linux_socket_integ_lwip_netbuf_delete_cnt();
    res->val[7] = linux_socket_integ_lwip_netconn_delete_cnt();
    memcpy(res->text, out, 2);
    res->ok = true;
}

static void __exec_scenario_lwip_mcast_and_accept(linux_socket_integ_result_t *res)
{
    linux_socket_integ_lwip_reset();
    int udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct ip_mreq m1 = { .imr_multiaddr = { .s_addr = 0x010101efU }, .imr_interface = { .s_addr = 0x0a01a8c0U } };
    struct ip_mreq m2 = { .imr_multiaddr = { .s_addr = 0x020202efU }, .imr_interface = { .s_addr = 0x0a01a8c0U } };
    int add1 = setsockopt(udp_fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &m1, sizeof(m1));
    int add2 = setsockopt(udp_fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &m2, sizeof(m2));
    int drop1 = setsockopt(udp_fd, IPPROTO_IP, IP_DROP_MEMBERSHIP, &m1, sizeof(m1));
    u32_t left_if = 0, left_multi = 0;
    uint32_t leave_after_drop = linux_socket_integ_lwip_igmp_leave_cnt(&left_if, &left_multi);
    close(udp_fd);
    uint32_t leave_after_close = linux_socket_integ_lwip_igmp_leave_cnt(NULL, NULL);

    linux_socket_integ_lwip_reset();
    int srv_fd = socket(AF_INET, SOCK_STREAM, 0);
    struct netconn *bad_conn = linux_socket_integ_lwip_alloc_tcp_conn();
    linux_socket_integ_lwip_set_accept(bad_conn, ERR_OK, ERR_CONN);
    struct sockaddr_in peer;
    socklen_t peerlen = sizeof(peer);
    int bad_acc = accept(srv_fd, (struct sockaddr *)&peer, &peerlen);
    uint32_t new_after_bad = linux_socket_integ_lwip_netconn_new_cnt();
    uint32_t del_after_bad = linux_socket_integ_lwip_netconn_delete_cnt();

    struct netconn *good_conn = linux_socket_integ_lwip_alloc_tcp_conn();
    linux_socket_integ_lwip_set_accept(good_conn, ERR_OK, ERR_OK);
    peerlen = sizeof(peer);
    int cli_fd = accept(srv_fd, (struct sockaddr *)&peer, &peerlen);
    uint32_t new_after_good = linux_socket_integ_lwip_netconn_new_cnt();
    close(cli_fd);
    close(srv_fd);

    res->val[0] = (add1 == 0 && add2 == 0 && drop1 == 0) ? 1 : 0;
    res->val[1] = leave_after_drop;
    res->val[2] = (left_if == m1.imr_interface.s_addr && left_multi == m1.imr_multiaddr.s_addr) ? 1 : 0;
    res->val[3] = leave_after_close;
    res->val[4] = bad_acc;
    res->val[5] = new_after_bad;
    res->val[6] = del_after_bad;
    res->val[7] = (cli_fd >= 0 && cli_fd == srv_fd + 1) ? 1 : 0;
    res->val[8] = new_after_good;
    res->val[9] = peer.sin_family;
    res->val[10] = linux_socket_integ_lwip_netconn_delete_cnt();
    res->ok = true;
}

static void __exec_scenario_lwip_recv_and_getaddrinfo(linux_socket_integ_result_t *res)
{
    linux_socket_integ_lwip_reset();
    int tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    uint8_t c1[] = "Hello ";
    uint8_t c2[] = "World!";
    struct pbuf p1 = { .next = NULL, .payload = c1, .tot_len = 6, .len = 6 };
    struct pbuf p2 = { .next = NULL, .payload = c2, .tot_len = 6, .len = 6 };
    linux_socket_integ_lwip_push_tcp_pbuf(&p1);
    linux_socket_integ_lwip_push_tcp_pbuf(&p2);

    char rx[16] = { 0 };
    ssize_t n = recvfrom(tcp_fd, rx, 12, MSG_WAITALL, NULL, NULL);
    close(tcp_fd);

    struct addrinfo *sentinel = (struct addrinfo *)(uintptr_t)0xDEADBEEF;
    linux_socket_integ_lwip_set_getaddrinfo(EAI_NONAME, sentinel, true);
    struct addrinfo *ai_res = NULL;
    int err1 = getaddrinfo("bad.example", NULL, NULL, &ai_res);
    int err2 = getaddrinfo("bad.example", NULL, NULL, NULL);

    struct sockaddr sa0 = { 0 };
    uint8_t *sa_bytes = (uint8_t *)&sa0.sa_family;
    sa_bytes[0] = sizeof(struct sockaddr_in);
    sa_bytes[1] = AF_INET;
    struct addrinfo ai0 = {
        .ai_family = AF_INET,
        .ai_addrlen = sizeof(struct sockaddr_in),
        .ai_addr = &sa0,
        .ai_next = NULL,
    };
    linux_socket_integ_lwip_set_getaddrinfo(0, &ai0, false);
    ai_res = NULL;
    int ok_gai = getaddrinfo("ok.example", NULL, NULL, &ai_res);

    res->val[0] = n;
    res->val[1] = err1;
    res->val[2] = (err2 == EAI_NONAME) ? 1 : 0;
    res->val[3] = ok_gai;
    res->val[4] = (ai_res == &ai0) ? 1 : 0;
    res->val[5] = sa0.sa_family;
    memcpy(res->text, rx, 12);
    res->ok = true;
}

/*============================ /bin/init DISPATCH ============================*/

static int __linux_socket_integ_init_main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    linux_socket_integ_host_notify_ready();

    while (true) {
        uint32_t case_idx = 0u;
        int cmd = linux_socket_integ_host_poll_req(&case_idx);
        if (cmd < 0) {
            break;
        }
        if (cmd == 0) {
            usleep(1000);
            continue;
        }

        linux_socket_integ_result_t res;
        memset(&res, 0, sizeof(res));
        switch (case_idx) {
        case 0u: __exec_scenario_socketpair(&res); break;
        case 1u: __exec_scenario_unix_listen_backlog(&res); break;
        case 2u: __exec_scenario_unix_sendmsg_cmsg(&res); break;
        case 3u: __exec_scenario_lwip_close_leak_and_delete(&res); break;
        case 4u: __exec_scenario_lwip_mcast_and_accept(&res); break;
        case 5u: __exec_scenario_lwip_recv_and_getaddrinfo(&res); break;
        default: break;
        }
        linux_socket_integ_host_notify_done(&res);
    }

    linux_socket_integ_host_notify_init_exit();
    return 0;
}

int vsf_linux_create_fhs(void)
{
    int err = vsf_linux_vfs_init();
    if (err != 0) {
        return err;
    }
    if ((mkdir("/bin", 0) != 0) || (mkdir("/tmp", 0) != 0)) {
        return -1;
    }
    return (vsf_linux_fs_bind_executable("/bin/init", __linux_socket_integ_init_main) < 0) ? -1 : 0;
}

bool linux_socket_integ_boot_linux(void)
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
