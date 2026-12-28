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
#define __VSF_LINUX_SOCKET_CLASS_INHERIT__
#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/kernel/socket/vsf_linux_socket.h"

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <string.h>

#include "lwip/api.h"

/*============================ PROTOTYPES ====================================*/

extern void vsf_linux_socket_test_set_cur_eda(vsf_eda_t *eda);
extern void vsf_linux_socket_test_fail_malloc_after(int pass_count);
extern void vsf_linux_socket_test_reset_lwip_mock(void);
extern struct netconn * vsf_linux_socket_test_alloc_tcp_conn(void);
extern void vsf_linux_socket_test_set_accept_result(struct netconn *newconn, err_t accept_err, err_t peer_err);
extern void vsf_linux_socket_test_push_tcp_pbuf(struct pbuf *p);
extern void vsf_linux_socket_test_set_udp_netbuf(struct netbuf *nb);
extern void vsf_linux_socket_test_set_getaddrinfo_result(int ret, struct addrinfo *res, bool touch_pai);
extern uint32_t vsf_linux_socket_test_get_netconn_new_cnt(void);
extern uint32_t vsf_linux_socket_test_get_netconn_delete_cnt(void);
extern uint32_t vsf_linux_socket_test_get_netbuf_delete_cnt(void);
extern uint32_t vsf_linux_socket_test_get_pbuf_free_full_cnt(void);
extern uint32_t vsf_linux_socket_test_get_igmp_join_cnt(void);
extern uint32_t vsf_linux_socket_test_get_igmp_leave_cnt(u32_t *if_out, u32_t *multi_out);

/* Private struct prefix mirrors vsf_linux_socket_unix.c for shutdown/fini backlog test */
typedef struct test_unix_priv_prefix_t {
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
            struct test_unix_priv_prefix_t *listener;
        } rw;
    };
} test_unix_priv_prefix_t;

/* Private struct mirrors vsf_linux_socket_inet_lwip.c for last.netbuf/pbuf close leak check */
typedef struct test_inet_priv_t {
    implement(vsf_linux_socket_priv_t)
    struct netconn *conn;
    vsf_dlist_t     group_list;
    struct {
        struct netbuf *netbuf;
        struct pbuf   *pbuf;
    } last;
    uint16_t        rxcnt;
} test_inet_priv_t;

static void __vsf_test_linux_socket_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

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
        vsf_dlist_peek_head(vsf_linux_thread_t, thread_node, &__s_root_proc->thread_list, __s_root_thread);
        VSF_TEST_ASSERT_CTX(ctx, __s_root_thread != NULL);
        __s_linux_inited = true;
    }
    vsf_linux_socket_test_set_cur_eda(&__s_root_thread->use_as__vsf_eda_t);
    vsf_linux_socket_test_reset_lwip_mock();
    vsf_linux_socket_test_fail_malloc_after(0);
}

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_shell_linux_socket = {
    .name          = "shell.linux.socket",
    .tags          = "unit,shell,linux,socket",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 8u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_linux_socket_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_socket);

/*============================ IMPLEMENTATION ================================*/

static void __close_unix_pair_safely(int sv[2])
{
    vsf_linux_fd_t *sfd0 = vsf_linux_fd_get(sv[0]);
    vsf_linux_fd_t *sfd1 = vsf_linux_fd_get(sv[1]);
    void *q0 = NULL, *q1 = NULL;
    if (sfd0 != NULL) {
        vsf_linux_pipe_priv_t *p0 = (vsf_linux_pipe_priv_t *)sfd0->priv;
        if (p0->stream_rx_allocated) {
            q0 = p0->stream_rx;
            p0->stream_rx_allocated = false;
        }
    }
    if (sfd1 != NULL) {
        vsf_linux_pipe_priv_t *p1 = (vsf_linux_pipe_priv_t *)sfd1->priv;
        if (p1->stream_rx_allocated) {
            q1 = p1->stream_rx;
            p1->stream_rx_allocated = false;
        }
    }
    close(sv[0]);
    close(sv[1]);
    vsf_linux_free_res(q0);
    vsf_linux_free_res(q1);
}

static void __test_socketpair_fail_closes_both_fds(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    /* Case A: domain without fn_socketpair (AF_INET) closes both sv[0] and sv[1] */
    int sv[2] = { -1, -1 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, socketpair(AF_INET, SOCK_STREAM, 0, sv), -1);
    VSF_TEST_ASSERT_CTX(ctx, (sv[0] >= 0) && (sv[1] >= 0));
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_fd_get(sv[0]) == NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_fd_get(sv[1]) == NULL);

    /* Case B: AF_UNIX socketpair succeeds */
    int ok_sv[2] = { -1, -1 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, socketpair(AF_UNIX, SOCK_STREAM, 0, ok_sv), 0);
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_fd_get(ok_sv[0]) != NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_fd_get(ok_sv[1]) != NULL);
    __close_unix_pair_safely(ok_sv);
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_fd_get(ok_sv[0]) == NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_fd_get(ok_sv[1]) == NULL);

    /* Case C: Fail on allocation after sv[0] & sv[1] sockets are created (inside fn_socketpair) */
    int fail_sv[2] = { -1, -1 };
    vsf_linux_socket_test_fail_malloc_after(5);
    VSF_TEST_ASSERT_EQ_CTX(ctx, socketpair(AF_UNIX, SOCK_STREAM, 0, fail_sv), -1);
    vsf_linux_socket_test_fail_malloc_after(0);
    VSF_TEST_ASSERT_CTX(ctx, (fail_sv[0] >= 0) && (fail_sv[1] >= 0));
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_fd_get(fail_sv[0]) == NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_fd_get(fail_sv[1]) == NULL);
}

static void __test_unix_sendmsg_oom(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int sv[2] = { -1, -1 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, socketpair(AF_UNIX, SOCK_STREAM, 0, sv), 0);

    char data[4] = { 'a', 'b', 'c', 'd' };
    struct iovec iov = { .iov_base = data, .iov_len = sizeof(data) };
    char ctrl[CMSG_SPACE(sizeof(int))] = { 0 };
    struct msghdr msg = {
        .msg_iov        = &iov,
        .msg_iovlen     = 1,
        .msg_control    = ctrl,
        .msg_controllen = sizeof(ctrl),
    };

    /* Inject OOM for tx_msg inside __vsf_linux_socket_unix_write */
    vsf_linux_socket_test_fail_malloc_after(1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sendmsg(sv[0], &msg, 0), -1);
    vsf_linux_socket_test_fail_malloc_after(0);

    __close_unix_pair_safely(sv);
}

static void __test_unix_fini_clears_listener(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int sv[2] = { -1, -1 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, socketpair(AF_UNIX, SOCK_STREAM, 0, sv), 0);

    test_unix_priv_prefix_t listener;
    memset(&listener, 0, sizeof(listener));
    vsf_dlist_init(&listener.listener.child_list);
    listener.listener.backlog = 1;

    vsf_linux_fd_t *sfd = vsf_linux_fd_get(sv[0]);
    VSF_TEST_ASSERT_CTX(ctx, sfd != NULL);
    test_unix_priv_prefix_t *child = (test_unix_priv_prefix_t *)sfd->priv;
    void *q0 = child->stream_rx;
    child->stream_rx_allocated = false;
    vsf_linux_pipe_priv_t *p1 = (vsf_linux_pipe_priv_t *)vsf_linux_fd_get(sv[1])->priv;
    void *q1 = p1->stream_rx;
    p1->stream_rx_allocated = false;

    child->rw.listener = &listener;
    vsf_dlist_add_to_tail(test_unix_priv_prefix_t, sock_node, &listener.listener.child_list, child);

    /* First shutdown(SHUT_RDWR) detaches from listener and increments backlog once */
    VSF_TEST_ASSERT_EQ_CTX(ctx, shutdown(sv[0], SHUT_RDWR), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, listener.listener.backlog, 2);
    VSF_TEST_ASSERT_CTX(ctx, child->rw.listener == NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_dlist_is_empty(&listener.listener.child_list));

    /* Second shutdown/close must NOT double-increment backlog or double-remove */
    VSF_TEST_ASSERT_EQ_CTX(ctx, shutdown(sv[0], SHUT_RDWR), 0);
    close(sv[0]);
    VSF_TEST_ASSERT_EQ_CTX(ctx, listener.listener.backlog, 2);
    close(sv[1]);
    vsf_linux_free_res(q0);
    vsf_linux_free_res(q1);
}

static void __test_lwip_close_single_delete_and_leak_free(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    /* Case A: TCP socket with leftover priv->last.pbuf freed cleanly & netconn_delete called once */
    int tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    VSF_TEST_ASSERT_CTX(ctx, tcp_fd >= 0);

    uint8_t tcp_data[6] = { 'A', 'B', 'C', 'D', 'E', 'F' };
    struct pbuf p = { .next = NULL, .payload = tcp_data, .tot_len = 6, .len = 6 };
    vsf_linux_socket_test_push_tcp_pbuf(&p);

    char out[2] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, recv(tcp_fd, out, 2, 0), 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, out[0], 'A');
    VSF_TEST_ASSERT_EQ_CTX(ctx, out[1], 'B');

    vsf_linux_fd_t *sfd = vsf_linux_fd_get(tcp_fd);
    test_inet_priv_t *priv = (test_inet_priv_t *)sfd->priv;
    VSF_TEST_ASSERT_CTX(ctx, priv->last.pbuf != NULL);

    close(tcp_fd);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_pbuf_free_full_cnt(), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_netconn_delete_cnt(), 1u);

    /* Case B: UDP socket with leftover priv->last.netbuf from MSG_PEEK freed on close */
    vsf_linux_socket_test_reset_lwip_mock();
    int udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    VSF_TEST_ASSERT_CTX(ctx, udp_fd >= 0);

    uint8_t udp_data[4] = { 1, 2, 3, 4 };
    struct pbuf up = { .next = NULL, .payload = udp_data, .tot_len = 4, .len = 4 };
    struct netbuf unb = { .p = &up, .ptr = &up, .addr = { 0x0100007fU }, .port = 5555 };
    vsf_linux_socket_test_set_udp_netbuf(&unb);

    char uout[4] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, recvfrom(udp_fd, uout, sizeof(uout), MSG_PEEK, NULL, NULL), 4);
    sfd = vsf_linux_fd_get(udp_fd);
    priv = (test_inet_priv_t *)sfd->priv;
    VSF_TEST_ASSERT_CTX(ctx, priv->last.netbuf == &unb);

    close(udp_fd);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_netbuf_delete_cnt(), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_netconn_delete_cnt(), 1u);
}

static void __test_lwip_setsockopt_drop_membership(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    VSF_TEST_ASSERT_CTX(ctx, udp_fd >= 0);

    struct ip_mreq mreq1 = {
        .imr_multiaddr = { .s_addr = 0x010101efU }, /* 239.1.1.1 */
        .imr_interface = { .s_addr = 0x0a01a8c0U }, /* 192.168.1.10 */
    };
    struct ip_mreq mreq2 = {
        .imr_multiaddr = { .s_addr = 0x020202efU }, /* 239.2.2.2 */
        .imr_interface = { .s_addr = 0x0a01a8c0U },
    };

    VSF_TEST_ASSERT_EQ_CTX(ctx, setsockopt(udp_fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq1, sizeof(mreq1)), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, setsockopt(udp_fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq2, sizeof(mreq2)), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_igmp_join_cnt(), 2u);

    /* Drop group 1: must match list node `&_->ip4.*` instead of NULL `group` and leave igmp */
    VSF_TEST_ASSERT_EQ_CTX(ctx, setsockopt(udp_fd, IPPROTO_IP, IP_DROP_MEMBERSHIP, &mreq1, sizeof(mreq1)), 0);
    u32_t left_if = 0, left_multi = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_igmp_leave_cnt(&left_if, &left_multi), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, left_if, mreq1.imr_interface.s_addr);
    VSF_TEST_ASSERT_EQ_CTX(ctx, left_multi, mreq1.imr_multiaddr.s_addr);

    /* Close automatically leaves remaining group 2 */
    close(udp_fd);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_igmp_leave_cnt(NULL, &left_multi), 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, left_multi, mreq2.imr_multiaddr.s_addr);
}

static void __test_lwip_accept_direct_fd_and_peer_fail_cleanup(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int srv_fd = socket(AF_INET, SOCK_STREAM, 0);
    VSF_TEST_ASSERT_CTX(ctx, srv_fd >= 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_netconn_new_cnt(), 1u);

    /* Case A: netconn_peer fails -> clean up newconn, sfd->priv, and newsock fd, no netconn leak */
    struct netconn *bad_conn = vsf_linux_socket_test_alloc_tcp_conn();
    vsf_linux_socket_test_set_accept_result(bad_conn, ERR_OK, ERR_CONN);

    struct sockaddr_in peer;
    socklen_t peerlen = sizeof(peer);
    VSF_TEST_ASSERT_EQ_CTX(ctx, accept(srv_fd, (struct sockaddr *)&peer, &peerlen), SOCKET_ERROR);
    /* accept must not call socket() / netconn_new* */
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_netconn_new_cnt(), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_netconn_delete_cnt(), 1u);

    /* Verify freed fd slot is immediately reused and no extra netconn is created in accept */
    struct netconn *good_conn = vsf_linux_socket_test_alloc_tcp_conn();
    vsf_linux_socket_test_set_accept_result(good_conn, ERR_OK, ERR_OK);
    peerlen = sizeof(peer);
    int cli_fd = accept(srv_fd, (struct sockaddr *)&peer, &peerlen);
    VSF_TEST_ASSERT_CTX(ctx, cli_fd >= 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, cli_fd, srv_fd + 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_netconn_new_cnt(), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, peer.sin_family, AF_INET);

    close(cli_fd);
    close(srv_fd);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_socket_test_get_netconn_delete_cnt(), 3u);
}

static void __test_lwip_recv_advances_buffer(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    int tcp_fd = socket(AF_INET, SOCK_STREAM, 0);
    VSF_TEST_ASSERT_CTX(ctx, tcp_fd >= 0);

    uint8_t c1[] = "Hello ";
    uint8_t c2[] = "World!";
    struct pbuf p1 = { .next = NULL, .payload = c1, .tot_len = 6, .len = 6 };
    struct pbuf p2 = { .next = NULL, .payload = c2, .tot_len = 6, .len = 6 };
    vsf_linux_socket_test_push_tcp_pbuf(&p1);
    vsf_linux_socket_test_push_tcp_pbuf(&p2);

    char rx[13];
    memset(rx, 0xCC, sizeof(rx));
    rx[12] = '\0';
    ssize_t n = recvfrom(tcp_fd, rx, 12, MSG_WAITALL, NULL, NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, n, 12);
    VSF_TEST_ASSERT_EQ_CTX(ctx, memcmp(rx, "Hello World!", 12), 0);

    close(tcp_fd);
}

static void __test_lwip_getaddrinfo_error_and_sa_family(vsf_test_ctx_t *ctx)
{
    __ensure_linux_root_context(ctx);

    /* Case A: error return with sentinel non-NULL *pai and pai == NULL must not dereference */
    struct addrinfo *sentinel = (struct addrinfo *)(uintptr_t)0xDEADBEEF;
    vsf_linux_socket_test_set_getaddrinfo_result(EAI_NONAME, sentinel, true);
    struct addrinfo *res = NULL;
    VSF_TEST_ASSERT_EQ_CTX(ctx, getaddrinfo("bad.example", NULL, NULL, &res), EAI_NONAME);
    VSF_TEST_ASSERT_CTX(ctx, res == sentinel);
    VSF_TEST_ASSERT_EQ_CTX(ctx, getaddrinfo("bad.example", NULL, NULL, NULL), EAI_NONAME);

    /* Case B: success (0) converts lwip (sa_len, sa_family) byte[1] into linux sa_family */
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
    vsf_linux_socket_test_set_getaddrinfo_result(0, &ai0, false);
    res = NULL;
    VSF_TEST_ASSERT_EQ_CTX(ctx, getaddrinfo("ok.example", NULL, NULL, &res), 0);
    VSF_TEST_ASSERT_CTX(ctx, res == &ai0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sa0.sa_family, AF_INET);
}

static void __vsf_test_linux_socket_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0: __test_socketpair_fail_closes_both_fds(ctx); break;
    case 1: __test_unix_sendmsg_oom(ctx); break;
    case 2: __test_unix_fini_clears_listener(ctx); break;
    case 3: __test_lwip_close_single_delete_and_leak_free(ctx); break;
    case 4: __test_lwip_setsockopt_drop_membership(ctx); break;
    case 5: __test_lwip_accept_direct_fd_and_peer_fail_cleanup(ctx); break;
    case 6: __test_lwip_recv_advances_buffer(ctx); break;
    case 7: __test_lwip_getaddrinfo_error_and_sa_family(ctx); break;
    default: VSF_TEST_ASSERT_CTX(ctx, false); break;
    }
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}
