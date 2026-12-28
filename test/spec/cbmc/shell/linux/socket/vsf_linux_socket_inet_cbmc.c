/* @cbmc-json {"name": "vsf_linux_socket_inet", "group": "shell", "cfg_dir": "test/spec/cbmc/shell/linux/socket/cfg", "sources": ["source/utilities/template/vsf_list.c"], "flags": ["-std=gnu11", "-Itest/unit/shell/linux/socket/mock", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-Dstrlcpy=__wrap_strlcpy", "-Dstrscpy=__wrap_strscpy", "-Dgetaddrinfo=__wrap_getaddrinfo", "-Dfreeaddrinfo=__wrap_freeaddrinfo", "-Dgethostbyname=__wrap_gethostbyname"], "unwind": 6, "flatten_plooc": true, "mutants": [{"name": "revert_netconn_prepare_delete", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "find": "err_t netconn_prepare_delete(struct netconn *conn)\n{\n    return ERR_OK;\n}", "replace": "err_t netconn_prepare_delete(struct netconn *conn)\n{\n    return netconn_delete(conn);\n}"}, {"name": "revert_setsockopt_drop_mcast", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "find": "ip4_addr_cmp(&_->ip4.if_addr, &if_addr)", "replace": "ip4_addr_cmp(&group->ip4.if_addr, &if_addr)"}, {"name": "revert_accept_peer_cleanup", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "find": "            netconn_delete(newconn);\n            vsf_linux_free_res(sfd->priv);\n            sfd->priv = NULL;", "replace": "            ((void)0);"}, {"name": "revert_recv_advance_buf", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "find": "    buffer = (uint8_t *)buffer + curlen;", "replace": "    ((void)0);"}, {"name": "revert_close_free_netbuf", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "find": "    if (priv->last.netbuf != NULL) {\n        netbuf_delete(priv->last.netbuf);", "replace": "    if (0 && (priv->last.netbuf != NULL)) {\n        netbuf_delete(priv->last.netbuf);"}, {"name": "revert_getaddrinfo_guard", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "find": "    if ((0 == result) && (pai != NULL)) {", "replace": "    if (1) {"}]} */

/* Direct-link CBMC proof for real vsf_linux_socket_inet_lwip.c (PR #414). */

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_SOCKET_CLASS_INHERIT__
#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/kernel/socket/vsf_linux_socket.h"

#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "lwip/api.h"
#include "lwip/igmp.h"
#include "lwip/dns.h"

static vsf_linux_fd_t s_fds[2];
static bool s_fd_used[2];
static uint8_t s_fd_next = 0;
static uint8_t s_res_idx = 0;
static uint8_t s_heap_idx = 0;

static uint32_t s_netconn_del_cnt = 0;
static uint32_t s_netbuf_del_cnt = 0;
static uint32_t s_igmp_leave_cnt = 0;
static err_t s_peer_err = ERR_OK;
static struct netconn *s_accept_conn = NULL;
static struct pbuf *s_tcp_rx[2];
static uint8_t s_tcp_rx_idx = 0;
static int s_gai_ret = 0;
static void *s_gai_out = NULL;
struct netif *netif_list = NULL;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t l) { return l; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t o) { (void)o; }
vsf_systimer_tick_t vsf_systimer_get_tick(void) { return 0; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return ms; }
vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t us) { return us; }
int * __vsf_linux_errno(void) { static int e = 0; return &e; }
void * vsf_linux_malloc_res(size_t sz);
void vsf_linux_free_res(void *ptr) { (void)ptr; }
void * vsf_heap_malloc_aligned_imp(uint_fast32_t sz, uint_fast32_t align);
void * vsf_heap_malloc_imp(uint_fast32_t sz);
void vsf_heap_free_imp(void *ptr) { (void)ptr; }
void vsf_linux_trigger_init(vsf_linux_trigger_t *t) { (void)t; }
static void __cbmc_netconn_cb(struct netconn *c, enum netconn_evt e, u16_t l) { (void)c; (void)e; (void)l; }

int vsf_linux_fd_create(vsf_linux_fd_t **sfd_out, const vsf_linux_fd_op_t *op);
vsf_linux_fd_t * vsf_linux_fd_get(int fd) { return (fd >= 0 && fd < 2 && s_fd_used[fd]) ? &s_fds[fd] : NULL; }
void vsf_linux_fd_delete(int fd) { if (fd >= 0 && fd < 2 && s_fd_used[fd]) { s_fds[fd].priv = NULL; s_fd_used[fd] = false; } }
void vsf_linux_fd_set_status(vsf_linux_fd_priv_t *p, short s, vsf_protect_t o) { (void)p; (void)s; (void)o; }
void vsf_linux_fd_clear_status(vsf_linux_fd_priv_t *p, short s, vsf_protect_t o) { (void)p; (void)s; (void)o; }
short vsf_linux_fd_get_status(vsf_linux_fd_priv_t *p, short s) { (void)p; (void)s; return 0; }
void vsf_linux_fd_set_events(vsf_linux_fd_priv_t *p, short e, vsf_protect_t o) { (void)p; (void)e; (void)o; }
short vsf_linux_fd_pend_events(vsf_linux_fd_priv_t *p, short e, vsf_linux_trigger_t *t, vsf_protect_t o, vsf_timeout_tick_t to) { (void)p; (void)e; (void)t; (void)o; (void)to; return 1; }
int __vsf_linux_fd_get_feature(vsf_linux_fd_t *s, uint_fast32_t *f) { (void)s; if (f) { *f = 0; } return 0; }
int __vsf_linux_fd_set_feature(vsf_linux_fd_t *s, uint_fast32_t f) { (void)s; (void)f; return 0; }
int __vsf_linux_fd_add_feature(vsf_linux_fd_t *s, uint_fast32_t f) { (void)s; (void)f; return 0; }
int __vsf_linux_socket_stat(vsf_linux_fd_t *s, struct stat *b) { (void)s; (void)b; return 0; }

struct netconn * netconn_new_with_callback(enum netconn_type t, netconn_callback cb) { (void)t; (void)cb; return NULL; }
struct netconn * netconn_new_with_proto_and_callback(enum netconn_type t, u8_t pr, netconn_callback cb) { (void)t; (void)pr; (void)cb; return NULL; }
err_t netconn_delete(struct netconn *c) { (void)c; s_netconn_del_cnt++; return ERR_OK; }
err_t netconn_bind(struct netconn *c, const ip_addr_t *a, u16_t p) { (void)c; (void)a; (void)p; return ERR_OK; }
err_t netconn_connect(struct netconn *c, const ip_addr_t *a, u16_t p) { (void)c; (void)a; (void)p; return ERR_OK; }
err_t netconn_listen_with_backlog(struct netconn *c, u8_t b) { (void)c; (void)b; return ERR_OK; }
err_t netconn_shutdown(struct netconn *c, u8_t r, u8_t t) { (void)c; (void)r; (void)t; return ERR_OK; }
err_t netconn_send(struct netconn *c, struct netbuf *b) { (void)c; (void)b; return ERR_OK; }
err_t netconn_write_partly(struct netconn *c, const void *d, size_t s, u8_t f, size_t *w) { (void)c; (void)d; (void)f; if (w) { *w = s; } return ERR_OK; }
err_t netconn_accept(struct netconn *c, struct netconn **n) { (void)c; *n = s_accept_conn; s_accept_conn = NULL; return (*n != NULL) ? ERR_OK : ERR_WOULDBLOCK; }
err_t netconn_peer(struct netconn *c, ip_addr_t *a, u16_t *p) { (void)c; if (s_peer_err != ERR_OK) { return s_peer_err; } if (a) { a->addr = 0x0100007fU; } if (p) { *p = 1234; } return ERR_OK; }
err_t netconn_addr(struct netconn *c, ip_addr_t *a, u16_t *p) { (void)c; if (a) { a->addr = 0x0100007fU; } if (p) { *p = 8080; } return ERR_OK; }
err_t netconn_recv(struct netconn *c, struct netbuf **b) { (void)c; (void)b; return ERR_WOULDBLOCK; }
err_t netconn_recv_tcp_pbuf(struct netconn *c, struct pbuf **b) { (void)c; if (s_tcp_rx_idx >= 2) { return ERR_WOULDBLOCK; } *b = s_tcp_rx[s_tcp_rx_idx++]; return ERR_OK; }
err_t netconn_join_leave_group(struct netconn *c, const ip_addr_t *m, const ip_addr_t *i, int jl) { (void)c; (void)m; (void)i; if (jl == NETCONN_LEAVE) { s_igmp_leave_cnt++; } return ERR_OK; }
err_t igmp_joingroup(const ip4_addr_t *i, const ip4_addr_t *g) { (void)i; (void)g; return ERR_OK; }
err_t igmp_leavegroup(const ip4_addr_t *i, const ip4_addr_t *g) { (void)i; (void)g; s_igmp_leave_cnt++; return ERR_OK; }
void netbuf_delete(struct netbuf *b) { s_netbuf_del_cnt++; (void)b; }
void netbuf_free(struct netbuf *b) { (void)b; }
void netbuf_chain(struct netbuf *h, struct netbuf *t) { (void)h; (void)t; }
err_t netbuf_ref(struct netbuf *b, const void *d, u16_t s) { (void)b; (void)d; (void)s; return ERR_OK; }
void pbuf_chain(struct pbuf *h, struct pbuf *t) { (void)h; (void)t; }
u16_t pbuf_copy_partial(const struct pbuf *b, void *d, u16_t l, u16_t o) { memcpy(d, (const u8_t *)b->payload + o, l); return l; }
struct pbuf * pbuf_free_header(struct pbuf *q, u16_t sz) { (void)q; (void)sz; return NULL; }
err_t dns_gethostbyname(const char *h, ip_addr_t *a, dns_found_callback f, void *arg) { (void)h; (void)a; (void)f; (void)arg; return ERR_VAL; }
int ip4addr_aton(const char *c, ip4_addr_t *a) { (void)c; (void)a; return 0; }
char * ip4addr_ntoa_r(const ip4_addr_t *a, char *b, int l) { (void)a; (void)b; (void)l; return NULL; }
struct netif * netif_find(const char *n) { (void)n; return NULL; }

#include "shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c"

static vsf_linux_socket_inet_priv_t s_inet_priv_pool[2];
static vsf_linux_socket_inet_priv_t s_res_priv_pool[2];
static vsf_linux_socket_group_t s_group_pool[2];

void * vsf_linux_malloc_res(size_t sz)
{
    (void)sz;
    return (s_res_idx < 2) ? &s_res_priv_pool[s_res_idx++] : NULL;
}

void * vsf_heap_malloc_aligned_imp(uint_fast32_t sz, uint_fast32_t align)
{
    (void)sz; (void)align;
    return (s_heap_idx < 2) ? &s_group_pool[s_heap_idx++] : NULL;
}

void * vsf_heap_malloc_imp(uint_fast32_t sz)
{
    return vsf_heap_malloc_aligned_imp(sz, 4);
}

int vsf_linux_fd_create(vsf_linux_fd_t **sfd_out, const vsf_linux_fd_op_t *op)
{
    if (s_fd_next >= 2) { return -1; }
    int i = s_fd_next++;
    s_fd_used[i] = true;
    s_fds[i].fd = i;
    s_fds[i].op = op;
    s_fds[i].priv = (vsf_linux_fd_priv_t *)&s_inet_priv_pool[i];
    if (sfd_out != NULL) { *sfd_out = &s_fds[i]; }
    return i;
}

int lwip_getaddrinfo(const char *n, const char *s, const struct addrinfo *h, struct addrinfo **r)
{
    (void)n; (void)s; (void)h;
    if (r) { *r = (struct addrinfo *)s_gai_out; }
    return s_gai_ret;
}
void lwip_freeaddrinfo(struct addrinfo *a) { (void)a; }
struct hostent * lwip_gethostbyname(const char *n) { (void)n; return NULL; }

static int __nondet_int(void)
{
    int v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void verify_mcast_and_close(void)
{
    vsf_linux_fd_t sfd = { 0 };
    vsf_linux_socket_inet_priv_t priv = { 0 };
    struct netconn conn = { .type = NETCONN_UDP, .socket = -1 };
    struct netbuf nb = { 0 };
    priv.conn = &conn;
    priv.domain = AF_INET;
    priv.type = SOCK_DGRAM;
    sfd.priv = (vsf_linux_fd_priv_t *)&priv;

    struct ip_mreq m = { .imr_multiaddr = { .s_addr = 0x010101efU }, .imr_interface = { .s_addr = 0x0a01a8c0U } };
    __CPROVER_assert(__vsf_linux_socket_inet_setsockopt(&priv.use_as__vsf_linux_socket_priv_t, IPPROTO_IP, IP_ADD_MEMBERSHIP, &m, sizeof(m)) == 0, "add mcast");
    __CPROVER_assert(__vsf_linux_socket_inet_setsockopt(&priv.use_as__vsf_linux_socket_priv_t, IPPROTO_IP, IP_DROP_MEMBERSHIP, &m, sizeof(m)) == 0, "drop mcast");
    __CPROVER_assert(s_igmp_leave_cnt == 1u, "igmp leave invoked");

    priv.last.netbuf = &nb;
    __CPROVER_assert(__vsf_linux_socket_inet_close(&sfd) == 0, "close succeeds");
    __CPROVER_assert(s_netbuf_del_cnt == 1u, "close frees netbuf");
    __CPROVER_assert(s_netconn_del_cnt == 1u, "close deletes netconn once");
}

static void verify_accept_recv_gai(void)
{
    vsf_linux_socket_inet_priv_t srv = { 0 };
    struct netconn srv_conn = { .type = NETCONN_TCP, .socket = -1, .callback = __cbmc_netconn_cb };
    struct netconn new_conn = { .type = NETCONN_TCP, .socket = -1, .callback = __cbmc_netconn_cb };
    srv.conn = &srv_conn;
    srv.domain = AF_INET;
    srv.type = SOCK_STREAM;
    s_accept_conn = &new_conn;
    s_peer_err = ERR_CONN;
    struct sockaddr_in peer;
    socklen_t plen = sizeof(peer);
    __CPROVER_assert(__vsf_linux_socket_inet_accept(&srv.use_as__vsf_linux_socket_priv_t, (struct sockaddr *)&peer, &plen) == SOCKET_ERROR, "accept fails");
    __CPROVER_assert(s_netconn_del_cnt == 1u, "failed accept deletes newconn");

    uint8_t c1[2] = { 'A', 'B' }, c2[2] = { 'C', 'D' };
    struct pbuf p1 = { .payload = c1, .tot_len = 2, .len = 2 };
    struct pbuf p2 = { .payload = c2, .tot_len = 2, .len = 2 };
    s_tcp_rx[0] = &p1;
    s_tcp_rx[1] = &p2;
    s_tcp_rx_idx = 0;
    char rx[4] = { 0 };
    __CPROVER_assert(__vsf_linux_socket_inet_recv(&srv, rx, 4, MSG_WAITALL, NULL, NULL) == 4, "recv 4 bytes");
    __CPROVER_assert(rx[0] == 'A' && rx[1] == 'B' && rx[2] == 'C' && rx[3] == 'D', "recv advances buffer");

    s_gai_ret = -2;
    s_gai_out = (void *)0xDEADBEEF;
    struct addrinfo *res = NULL;
    __CPROVER_assert(getaddrinfo("bad", NULL, NULL, &res) == -2, "getaddrinfo error does not deref *pai");
    __CPROVER_assert(getaddrinfo("bad", NULL, NULL, NULL) == -2, "getaddrinfo NULL pai safe");
}

int main(void)
{
    if (__nondet_int()) {
        verify_mcast_and_close();
    } else {
        verify_accept_recv_gai();
    }
    return 0;
}
