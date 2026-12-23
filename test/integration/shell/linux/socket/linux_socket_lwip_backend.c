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

#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"
#include <netdb.h>
#include <string.h>

#include "lwip/api.h"
#include "lwip/igmp.h"
#include "lwip/dns.h"

/*============================ LOCAL VARIABLES ===============================*/

static struct netconn *s_accept_next_conn = NULL;
static err_t s_accept_err = ERR_OK;
static err_t s_peer_err = ERR_OK;
static struct pbuf *s_tcp_rx_queue[8];
static uint8_t s_tcp_rx_head = 0;
static uint8_t s_tcp_rx_tail = 0;
static struct netbuf *s_udp_rx_next = NULL;

static uint32_t s_netconn_new_cnt = 0;
static uint32_t s_netconn_delete_cnt = 0;
static uint32_t s_netbuf_delete_cnt = 0;
static uint32_t s_pbuf_free_full_cnt = 0;
static uint32_t s_igmp_join_cnt = 0;
static uint32_t s_igmp_leave_cnt = 0;
static u32_t s_last_igmp_leave_if = 0;
static u32_t s_last_igmp_leave_multi = 0;

static int s_lwip_getaddrinfo_ret = 0;
static struct addrinfo *s_lwip_getaddrinfo_out = NULL;
static bool s_lwip_getaddrinfo_touch_pai = false;

struct netif *netif_list = NULL;

/*============================ BACKEND CONTROLS ==============================*/

void linux_socket_integ_lwip_reset(void)
{
    s_accept_next_conn = NULL;
    s_accept_err = ERR_OK;
    s_peer_err = ERR_OK;
    s_tcp_rx_head = 0;
    s_tcp_rx_tail = 0;
    s_udp_rx_next = NULL;
    s_netconn_new_cnt = 0;
    s_netconn_delete_cnt = 0;
    s_netbuf_delete_cnt = 0;
    s_pbuf_free_full_cnt = 0;
    s_igmp_join_cnt = 0;
    s_igmp_leave_cnt = 0;
    s_last_igmp_leave_if = 0;
    s_last_igmp_leave_multi = 0;
    s_lwip_getaddrinfo_ret = 0;
    s_lwip_getaddrinfo_out = NULL;
    s_lwip_getaddrinfo_touch_pai = false;
}

struct netconn * linux_socket_integ_lwip_alloc_tcp_conn(void)
{
    struct netconn *conn = vsf_heap_malloc(sizeof(*conn));
    struct tcp_pcb *pcb = vsf_heap_malloc(sizeof(*pcb));
    memset(conn, 0, sizeof(*conn));
    memset(pcb, 0, sizeof(*pcb));
    conn->type = NETCONN_TCP;
    conn->pcb.tcp = pcb;
    conn->socket = -1;
    return conn;
}

void linux_socket_integ_lwip_set_accept(struct netconn *newconn, err_t accept_err, err_t peer_err)
{
    s_accept_next_conn = newconn;
    s_accept_err = accept_err;
    s_peer_err = peer_err;
}

void linux_socket_integ_lwip_push_tcp_pbuf(struct pbuf *p)
{
    s_tcp_rx_queue[s_tcp_rx_tail++ % 8] = p;
}

void linux_socket_integ_lwip_set_udp_netbuf(struct netbuf *nb)
{
    s_udp_rx_next = nb;
}

void linux_socket_integ_lwip_set_getaddrinfo(int ret, struct addrinfo *res, bool touch_pai)
{
    s_lwip_getaddrinfo_ret = ret;
    s_lwip_getaddrinfo_out = res;
    s_lwip_getaddrinfo_touch_pai = touch_pai;
}

uint32_t linux_socket_integ_lwip_netconn_new_cnt(void) { return s_netconn_new_cnt; }
uint32_t linux_socket_integ_lwip_netconn_delete_cnt(void) { return s_netconn_delete_cnt; }
uint32_t linux_socket_integ_lwip_netbuf_delete_cnt(void) { return s_netbuf_delete_cnt; }
uint32_t linux_socket_integ_lwip_pbuf_free_full_cnt(void) { return s_pbuf_free_full_cnt; }
uint32_t linux_socket_integ_lwip_igmp_join_cnt(void) { return s_igmp_join_cnt; }
uint32_t linux_socket_integ_lwip_igmp_leave_cnt(u32_t *if_out, u32_t *multi_out)
{
    if (if_out != NULL) { *if_out = s_last_igmp_leave_if; }
    if (multi_out != NULL) { *multi_out = s_last_igmp_leave_multi; }
    return s_igmp_leave_cnt;
}

/*============================ LWIP EXTERNAL BACKEND =========================*/

struct netconn * netconn_new_with_callback(enum netconn_type t, netconn_callback callback)
{
    struct netconn *conn = vsf_heap_malloc(sizeof(*conn));
    if (conn == NULL) {
        return NULL;
    }
    memset(conn, 0, sizeof(*conn));
    conn->type = t;
    conn->callback = callback;
    conn->socket = -1;
    if (NETCONNTYPE_GROUP(t) == NETCONN_TCP) {
        conn->pcb.tcp = vsf_heap_malloc(sizeof(struct tcp_pcb));
        memset(conn->pcb.tcp, 0, sizeof(struct tcp_pcb));
    } else if (NETCONNTYPE_GROUP(t) == NETCONN_UDP) {
        conn->pcb.udp = vsf_heap_malloc(sizeof(struct udp_pcb));
        memset(conn->pcb.udp, 0, sizeof(struct udp_pcb));
    }
    s_netconn_new_cnt++;
    return conn;
}

struct netconn * netconn_new_with_proto_and_callback(enum netconn_type t, u8_t proto, netconn_callback callback)
{
    (void)proto;
    return netconn_new_with_callback(t, callback);
}

err_t netconn_delete(struct netconn *conn)
{
    s_netconn_delete_cnt++;
    if (conn != NULL) {
        if (conn->pcb.ip != NULL) {
            vsf_heap_free(conn->pcb.ip);
            conn->pcb.ip = NULL;
        }
        vsf_heap_free(conn);
    }
    return ERR_OK;
}

err_t netconn_bind(struct netconn *conn, const ip_addr_t *addr, u16_t port) { (void)conn; (void)addr; (void)port; return ERR_OK; }
err_t netconn_connect(struct netconn *conn, const ip_addr_t *addr, u16_t port) { (void)conn; (void)addr; (void)port; return ERR_OK; }
err_t netconn_listen_with_backlog(struct netconn *conn, u8_t backlog) { (void)conn; (void)backlog; return ERR_OK; }
err_t netconn_shutdown(struct netconn *conn, u8_t shut_rx, u8_t shut_tx) { (void)conn; (void)shut_rx; (void)shut_tx; return ERR_OK; }
err_t netconn_send(struct netconn *conn, struct netbuf *buf) { (void)conn; (void)buf; return ERR_OK; }
err_t netconn_write_partly(struct netconn *conn, const void *dataptr, size_t size, u8_t apiflags, size_t *bytes_written)
{
    (void)conn; (void)dataptr; (void)apiflags;
    if (bytes_written != NULL) { *bytes_written = size; }
    return ERR_OK;
}

err_t netconn_accept(struct netconn *conn, struct netconn **new_conn)
{
    (void)conn;
    if (s_accept_err != ERR_OK) {
        return s_accept_err;
    }
    *new_conn = s_accept_next_conn;
    s_accept_next_conn = NULL;
    return (*new_conn != NULL) ? ERR_OK : ERR_WOULDBLOCK;
}

err_t netconn_peer(struct netconn *conn, ip_addr_t *addr, u16_t *port)
{
    (void)conn;
    if (s_peer_err != ERR_OK) {
        return s_peer_err;
    }
    if (addr != NULL) { addr->addr = 0x0100007fU; }
    if (port != NULL) { *port = 12345; }
    return ERR_OK;
}

err_t netconn_addr(struct netconn *conn, ip_addr_t *addr, u16_t *port)
{
    (void)conn;
    if (addr != NULL) { addr->addr = 0x0100007fU; }
    if (port != NULL) { *port = 8080; }
    return ERR_OK;
}

err_t netconn_recv(struct netconn *conn, struct netbuf **new_buf)
{
    (void)conn;
    if (s_udp_rx_next == NULL) {
        return ERR_WOULDBLOCK;
    }
    *new_buf = s_udp_rx_next;
    s_udp_rx_next = NULL;
    return ERR_OK;
}

err_t netconn_recv_tcp_pbuf(struct netconn *conn, struct pbuf **new_buf)
{
    (void)conn;
    if (s_tcp_rx_head == s_tcp_rx_tail) {
        return ERR_WOULDBLOCK;
    }
    *new_buf = s_tcp_rx_queue[s_tcp_rx_head++ % 8];
    return ERR_OK;
}

err_t netconn_join_leave_group(struct netconn *conn, const ip_addr_t *multiaddr, const ip_addr_t *netif_addr, int join_or_leave)
{
    (void)conn;
    if (join_or_leave == NETCONN_LEAVE) {
        s_igmp_leave_cnt++;
        if (netif_addr != NULL) { s_last_igmp_leave_if = netif_addr->addr; }
        if (multiaddr != NULL) { s_last_igmp_leave_multi = multiaddr->addr; }
    } else {
        s_igmp_join_cnt++;
    }
    return ERR_OK;
}

err_t igmp_joingroup(const ip4_addr_t *ifaddr, const ip4_addr_t *groupaddr)
{
    (void)ifaddr; (void)groupaddr;
    s_igmp_join_cnt++;
    return ERR_OK;
}

err_t igmp_leavegroup(const ip4_addr_t *ifaddr, const ip4_addr_t *groupaddr)
{
    s_igmp_leave_cnt++;
    if (ifaddr != NULL) { s_last_igmp_leave_if = ifaddr->addr; }
    if (groupaddr != NULL) { s_last_igmp_leave_multi = groupaddr->addr; }
    return ERR_OK;
}

void netbuf_delete(struct netbuf *buf) { s_netbuf_delete_cnt++; (void)buf; }
void netbuf_free(struct netbuf *buf) { (void)buf; }
void netbuf_chain(struct netbuf *head, struct netbuf *tail) { (void)head; (void)tail; }
err_t netbuf_ref(struct netbuf *buf, const void *dataptr, u16_t size) { (void)buf; (void)dataptr; (void)size; return ERR_OK; }

void pbuf_chain(struct pbuf *head, struct pbuf *tail)
{
    struct pbuf *cur = head;
    while (cur->next != NULL) {
        cur->tot_len += tail->tot_len;
        cur = cur->next;
    }
    cur->tot_len += tail->tot_len;
    cur->next = tail;
}

u16_t pbuf_copy_partial(const struct pbuf *buf, void *dataptr, u16_t len, u16_t offset)
{
    u16_t copied = 0;
    u8_t *dst = (u8_t *)dataptr;
    while ((buf != NULL) && (len > 0)) {
        if (offset >= buf->len) {
            offset -= buf->len;
        } else {
            u16_t chunk = (u16_t)(buf->len - offset);
            if (chunk > len) { chunk = len; }
            memcpy(dst + copied, (const u8_t *)buf->payload + offset, chunk);
            copied += chunk;
            len -= chunk;
            offset = 0;
        }
        buf = buf->next;
    }
    return copied;
}

struct pbuf * pbuf_free_header(struct pbuf *q, u16_t size)
{
    if ((q != NULL) && (size >= q->tot_len)) {
        s_pbuf_free_full_cnt++;
        return NULL;
    }
    while ((q != NULL) && (size > 0)) {
        if (size >= q->len) {
            size -= q->len;
            q = q->next;
        } else {
            q->payload = (u8_t *)q->payload + size;
            q->len -= size;
            q->tot_len -= size;
            size = 0;
        }
    }
    return q;
}

err_t dns_gethostbyname(const char *hostname, ip_addr_t *addr, dns_found_callback found, void *callback_arg)
{
    (void)hostname; (void)addr; (void)found; (void)callback_arg;
    return ERR_VAL;
}

int lwip_getaddrinfo(const char *nodename, const char *servname, const void *hints, struct addrinfo **res)
{
    (void)nodename; (void)servname; (void)hints;
    if ((res != NULL) && (s_lwip_getaddrinfo_touch_pai || (s_lwip_getaddrinfo_ret == 0))) {
        *res = s_lwip_getaddrinfo_out;
    }
    return s_lwip_getaddrinfo_ret;
}

void lwip_freeaddrinfo(struct addrinfo *ai) { (void)ai; }
struct hostent * lwip_gethostbyname(const char *name) { (void)name; return NULL; }
int ip4addr_aton(const char *cp, ip4_addr_t *addr) { (void)cp; (void)addr; return 0; }
char * ip4addr_ntoa_r(const ip4_addr_t *addr, char *buf, int buflen) { (void)addr; (void)buf; (void)buflen; return NULL; }
struct netif * netif_find(const char *name) { (void)name; return NULL; }
