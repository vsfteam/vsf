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

#ifndef __MOCK_LWIP_API_H__
#define __MOCK_LWIP_API_H__

#include "lwip/ip.h"
#include "lwip/tcp.h"
#include "lwip/udp.h"

enum netconn_type {
    NETCONN_INVALID = 0,
    NETCONN_TCP     = 0x10,
    NETCONN_UDP     = 0x20,
    NETCONN_RAW     = 0x40,
};

#define NETCONNTYPE_GROUP(t)   ((t) & 0xF0)
#define NETCONNTYPE_ISIPV6(t)  (0)

#define NETCONN_DONTBLOCK      0x04U
#define NETCONN_COPY           0x01U

#define NETCONN_LEAVE          0
#define NETCONN_JOIN           1

enum netconn_evt {
    NETCONN_EVT_RCVPLUS,
    NETCONN_EVT_RCVMINUS,
    NETCONN_EVT_SENDPLUS,
    NETCONN_EVT_SENDMINUS,
    NETCONN_EVT_ERROR,
};

struct pbuf {
    struct pbuf *next;
    void        *payload;
    u16_t        tot_len;
    u16_t        len;
    u8_t         if_idx;
};

struct netbuf {
    struct pbuf *p;
    struct pbuf *ptr;
    ip_addr_t    addr;
    u16_t        port;
};

#define netbuf_fromaddr(buf) (&((buf)->addr))
#define netbuf_fromport(buf) ((buf)->port)

struct netconn;
typedef void (*netconn_callback)(struct netconn *conn, enum netconn_evt evt, u16_t len);

struct netconn {
    enum netconn_type type;
    union {
        struct ip_pcb  *ip;
        struct tcp_pcb *tcp;
        struct udp_pcb *udp;
    } pcb;
    err_t            last_err;
    int              socket;
    netconn_callback callback;
    int              recv_bufsize;
    u8_t             nonblocking;
    err_t            pending_err;
};

#define netconn_type(conn)                ((conn)->type)
#define netconn_err(conn)                 ((conn)->last_err)
#define netconn_set_nonblocking(conn, v)  ((conn)->nonblocking = (u8_t)(v))
#define netconn_set_recvbufsize(conn, v)  ((conn)->recv_bufsize = (v))
#define netconn_get_recvbufsize(conn)     ((conn)->recv_bufsize)

struct netconn *netconn_new_with_callback(enum netconn_type t, netconn_callback callback);
struct netconn *netconn_new_with_proto_and_callback(enum netconn_type t, u8_t proto, netconn_callback callback);
err_t           netconn_delete(struct netconn *conn);
err_t           netconn_bind(struct netconn *conn, const ip_addr_t *addr, u16_t port);
err_t           netconn_connect(struct netconn *conn, const ip_addr_t *addr, u16_t port);
err_t           netconn_listen_with_backlog(struct netconn *conn, u8_t backlog);
err_t           netconn_accept(struct netconn *conn, struct netconn **new_conn);
err_t           netconn_peer(struct netconn *conn, ip_addr_t *addr, u16_t *port);
err_t           netconn_addr(struct netconn *conn, ip_addr_t *addr, u16_t *port);
err_t           netconn_shutdown(struct netconn *conn, u8_t shut_rx, u8_t shut_tx);
err_t           netconn_send(struct netconn *conn, struct netbuf *buf);
err_t           netconn_recv(struct netconn *conn, struct netbuf **new_buf);
err_t           netconn_recv_tcp_pbuf(struct netconn *conn, struct pbuf **new_buf);
err_t           netconn_write_partly(struct netconn *conn, const void *dataptr, size_t size, u8_t apiflags, size_t *bytes_written);
err_t           netconn_join_leave_group(struct netconn *conn, const ip_addr_t *multiaddr, const ip_addr_t *netif_addr, int join_or_leave);

void            netbuf_delete(struct netbuf *buf);
void            netbuf_free(struct netbuf *buf);
void            netbuf_chain(struct netbuf *head, struct netbuf *tail);
err_t           netbuf_ref(struct netbuf *buf, const void *dataptr, u16_t size);

void            pbuf_chain(struct pbuf *head, struct pbuf *tail);
u16_t           pbuf_copy_partial(const struct pbuf *buf, void *dataptr, u16_t len, u16_t offset);
struct pbuf *   pbuf_free_header(struct pbuf *q, u16_t size);

#endif
