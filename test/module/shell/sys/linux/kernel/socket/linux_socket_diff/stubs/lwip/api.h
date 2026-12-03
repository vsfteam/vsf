#ifndef __VSF_TEST_LWIP_API_H__
#define __VSF_TEST_LWIP_API_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>

#define LWIP_IPV4                       1
#define LWIP_IPV6                       0
#define LWIP_TCP                        1
#define LWIP_UDP                        1
#define LWIP_RAW                        0
#define LWIP_SO_RCVBUF                  1
#define LWIP_SO_RCVTIMEO                1
#define LWIP_SO_SNDTIMEO                0
#define LWIP_SO_LINGER                  0
#define LWIP_IGMP                       1
#define LWIP_NETBUF_RECVINFO            0
#define LWIP_NETIF_TX_SINGLE_PBUF       0
#define LWIP_MULTICAST_TX_OPTIONS       0
#define MEM_LIBC_MALLOC                 0
#define MEMP_NUM_NETCONN                32
#define TCP_SND_BUF                     4096
#define NETIF_MAX_HWADDR_LEN            6
#define TCPIP_ETH_ADDRLEN               6

typedef uint8_t  u8_t;
typedef uint16_t u16_t;
typedef int16_t  s16_t;
typedef uint32_t u32_t;
typedef int8_t   err_t;

#define ERR_OK                          0
#define ERR_MEM                         (-1)
#define ERR_BUF                         (-2)
#define ERR_TIMEOUT                     (-3)
#define ERR_RTE                         (-4)
#define ERR_INPROGRESS                  (-5)
#define ERR_VAL                         (-6)
#define ERR_WOULDBLOCK                  (-7)
#define ERR_USE                         (-8)
#define ERR_ALREADY                     (-9)
#define ERR_ISCONN                      (-10)
#define ERR_CONN                        (-11)
#define ERR_IF                          (-12)
#define ERR_ABRT                        (-13)
#define ERR_RST                         (-14)
#define ERR_CLSD                        (-15)
#define ERR_ARG                         (-16)

#define LWIP_MIN(x, y)                  (((x) < (y)) ? (x) : (y))
#define LWIP_ASSERT(msg, expr)          do { (void)(msg); (void)(expr); } while (0)
#define LWIP_ASSERT_CORE_LOCKED()       do { } while (0)
#define lwip_htons(x)                   vsf_test_htons(x)
#define lwip_ntohs(x)                   vsf_test_ntohs(x)

typedef struct ip4_addr {
    u32_t addr;
} ip4_addr_t;
typedef ip4_addr_t ip_addr_t;

#define ip_2_ip4(a)                     (a)
#define ip4_addr_get_u32(a)             ((a)->addr)
#define ip4_addr_set_u32(a, v)          ((a)->addr = (v))
#define ip4_addr_copy(dest, src)        ((dest).addr = (src).addr)
#define ip4_addr_cmp(a, b)              ((a)->addr == (b)->addr)
#define ip_addr_copy_from_ip4(d, s)     ((d).addr = (s).addr)
#define ip_addr_set(d, s)               ((d)->addr = (s)->addr)
#define ip_addr_set_any(isv6, a)        do { (void)(isv6); (a)->addr = 0; } while (0)

#define SOF_BROADCAST                   0x20
#define SOF_KEEPALIVE                   0x08
#define SOF_REUSEADDR                   0x04

#define NETIF_FLAG_UP                   0x01
#define NETIF_FLAG_BROADCAST            0x02

struct netif {
    struct netif *next;
    ip_addr_t ip_addr;
    ip_addr_t netmask;
    ip_addr_t gw;
    u16_t mtu;
    u8_t hwaddr[NETIF_MAX_HWADDR_LEN];
    u8_t flags;
    char name[2];
    u8_t num;
};

#define netif_is_up(n)                  (((n)->flags & NETIF_FLAG_UP) != 0)
#define netif_set_up(n)                 ((n)->flags |= NETIF_FLAG_UP)
#define netif_set_down(n)               ((n)->flags &= (u8_t)~NETIF_FLAG_UP)
#define ipaddr_ntoa_r                   ip4addr_ntoa_r
extern struct netif *netif_list;
extern struct netif *netif_find(const char *name);

typedef int vsf_eda_t;
typedef int vsf_evt_t;
#define VSF_EVT_USER                    0x100
extern void vsf_eda_post_evt(vsf_eda_t *eda, vsf_evt_t evt);
extern vsf_eda_t *vsf_eda_get_cur(void);
extern vsf_evt_t vsf_thread_wait(void);
typedef void (*dns_found_callback)(const char *name, const ip_addr_t *ipaddr, void *callback_arg);
extern err_t dns_gethostbyname(const char *hostname, ip_addr_t *addr, dns_found_callback found, void *callback_arg);

struct ip_pcb {
    ip_addr_t local_ip;
    ip_addr_t remote_ip;
    u8_t so_options;
    u8_t tos;
    u8_t ttl;
};

struct tcp_pcb {
    ip_addr_t local_ip;
    ip_addr_t remote_ip;
    u8_t so_options;
    u8_t tos;
    u8_t ttl;
    u16_t remote_port;
    u32_t keep_idle;
    u8_t nodelay;
};

struct udp_pcb {
    ip_addr_t local_ip;
    ip_addr_t remote_ip;
    u8_t so_options;
    u8_t tos;
    u8_t ttl;
    u16_t remote_port;
    u8_t flags;
};

#define UDP_FLAGS_NOCHKSUM              0x01
#define udp_flags(pcb)                  ((pcb)->flags)
#define udp_setflags(pcb, f)            ((pcb)->flags = (u8_t)(f))
#define ip_set_option(pcb, opt)         ((pcb)->so_options |= (u8_t)(opt))
#define ip_reset_option(pcb, opt)       ((pcb)->so_options &= (u8_t)~(opt))
#define ip_get_option(pcb, opt)         (((pcb)->so_options & (u8_t)(opt)) != 0)
#define tcp_nagle_disable(pcb)          ((pcb)->nodelay = 1)
#define tcp_nagle_enable(pcb)           ((pcb)->nodelay = 0)
#define tcp_nagle_disabled(pcb)         ((pcb)->nodelay)

struct pbuf {
    struct pbuf *next;
    void *payload;
    u16_t tot_len;
    u16_t len;
    u8_t if_idx;
    u8_t id;
};

struct netbuf {
    struct pbuf *p;
    struct pbuf *ptr;
    ip_addr_t addr;
    u16_t port;
};

#define netbuf_fromaddr(buf)            (&(buf)->addr)
#define netbuf_fromport(buf)            ((buf)->port)

enum netconn_type {
    NETCONN_INVALID = 0,
    NETCONN_TCP     = 0x10,
    NETCONN_UDP     = 0x20,
    NETCONN_RAW     = 0x40,
};

#define NETCONNTYPE_GROUP(t)            ((t) & 0xF0)
#define NETCONNTYPE_ISIPV6(t)           (0)

enum netconn_evt {
    NETCONN_EVT_RCVPLUS,
    NETCONN_EVT_RCVMINUS,
    NETCONN_EVT_SENDPLUS,
    NETCONN_EVT_SENDMINUS,
    NETCONN_EVT_ERROR,
};

enum netconn_igmp {
    NETCONN_JOIN,
    NETCONN_LEAVE,
};

#define NETCONN_COPY                    0x01

struct netconn;
typedef void (*netconn_callback)(struct netconn *, enum netconn_evt, u16_t len);

struct netconn {
    enum netconn_type type;
    union {
        struct ip_pcb *ip;
        struct tcp_pcb *tcp;
        struct udp_pcb *udp;
    } pcb;
    err_t last_err;
    int socket;
    netconn_callback callback;
    u32_t recv_timeout;
    int recv_bufsize;
    u8_t nonblocking;
    u8_t flags;
    int id;
    int delete_count;
};

#define netconn_type(c)                 ((c)->type)
#define netconn_err(c)                  ((c)->last_err)
#define netconn_set_nonblocking(c, v)   ((c)->nonblocking = (u8_t)((v) != 0))
#define netconn_set_recvbufsize(c, v)   ((c)->recv_bufsize = (v))
#define netconn_get_recvbufsize(c)      ((c)->recv_bufsize)
#define netconn_set_recvtimeout(c, v)   ((c)->recv_timeout = (v))
#define netconn_get_recvtimeout(c)      ((c)->recv_timeout)

extern void LOCK_TCPIP_CORE(void);
extern void UNLOCK_TCPIP_CORE(void);
extern int err_to_errno(err_t err);

extern struct netconn *netconn_new_with_callback(enum netconn_type t, netconn_callback cb);
extern struct netconn *netconn_new_with_proto_and_callback(enum netconn_type t, u8_t proto, netconn_callback cb);
extern err_t netconn_delete(struct netconn *conn);
extern err_t netconn_bind(struct netconn *conn, const ip_addr_t *addr, u16_t port);
extern err_t netconn_connect(struct netconn *conn, const ip_addr_t *addr, u16_t port);
extern err_t netconn_listen_with_backlog(struct netconn *conn, u8_t backlog);
extern err_t netconn_accept(struct netconn *conn, struct netconn **new_conn);
extern err_t netconn_shutdown(struct netconn *conn, u8_t shut_rx, u8_t shut_tx);
extern err_t netconn_write_partly(struct netconn *conn, const void *dataptr, size_t size, u8_t apiflags, size_t *bytes_written);
extern err_t netconn_send(struct netconn *conn, struct netbuf *buf);
extern err_t netconn_recv(struct netconn *conn, struct netbuf **new_buf);
extern err_t netconn_recv_tcp_pbuf(struct netconn *conn, struct pbuf **new_buf);
extern err_t netconn_peer(struct netconn *conn, ip_addr_t *addr, u16_t *port);
extern err_t netconn_addr(struct netconn *conn, ip_addr_t *addr, u16_t *port);
extern err_t netconn_join_leave_group(struct netconn *conn, const ip_addr_t *multiaddr, const ip_addr_t *netif_addr, enum netconn_igmp join_or_leave);

extern void netbuf_delete(struct netbuf *buf);
extern void netbuf_free(struct netbuf *buf);
extern err_t netbuf_ref(struct netbuf *buf, const void *dataptr, u16_t size);
extern void netbuf_chain(struct netbuf *head, struct netbuf *tail);

extern void pbuf_chain(struct pbuf *h, struct pbuf *t);
extern u16_t pbuf_copy_partial(const struct pbuf *buf, void *dataptr, u16_t len, u16_t offset);
extern struct pbuf *pbuf_free_header(struct pbuf *q, u16_t size);

extern err_t igmp_joingroup(const ip4_addr_t *ifaddr, const ip4_addr_t *groupaddr);
extern err_t igmp_leavegroup(const ip4_addr_t *ifaddr, const ip4_addr_t *groupaddr);
extern int ip4addr_aton(const char *cp, ip4_addr_t *addr);
extern char *ip4addr_ntoa_r(const ip4_addr_t *addr, char *buf, int buflen);

#endif
