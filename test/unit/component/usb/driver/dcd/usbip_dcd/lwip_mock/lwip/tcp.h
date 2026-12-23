#ifndef __MOCK_LWIP_TCP_H__
#define __MOCK_LWIP_TCP_H__

#include <stdbool.h>
#include <stdint.h>

typedef int8_t err_t;
typedef uint8_t u8_t;
typedef uint16_t u16_t;

#define ERR_OK      0
#define ERR_MEM     (-1)
#define ERR_ARG     (-12)
#define ERR_ABRT    (-13)

#define IP_ADDR_ANY ((void *)0)

struct pbuf {
    struct pbuf *next;
    void *payload;
    u16_t tot_len;
    u16_t len;
};

struct tcp_pcb;

typedef err_t (*tcp_recv_fn)(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err);
typedef err_t (*tcp_sent_fn)(void *arg, struct tcp_pcb *tpcb, u16_t len);
typedef void (*tcp_err_fn)(void *arg, err_t err);
typedef err_t (*tcp_accept_fn)(void *arg, struct tcp_pcb *newpcb, err_t err);

struct tcp_pcb {
    void *callback_arg;
    tcp_recv_fn recv;
    tcp_sent_fn sent;
    tcp_err_fn err;
    tcp_accept_fn accept;
    bool accepted;
    bool closed;
    bool aborted;
    uint16_t port;
};

extern void pbuf_cat(struct pbuf *head, struct pbuf *tail);
extern u16_t pbuf_copy_partial(const struct pbuf *p, void *dataptr, u16_t len, u16_t offset);
extern struct pbuf *pbuf_free_header(struct pbuf *q, u16_t size);
extern u8_t pbuf_free(struct pbuf *p);

extern struct tcp_pcb *tcp_new(void);
extern err_t tcp_bind(struct tcp_pcb *pcb, const void *ipaddr, u16_t port);
extern struct tcp_pcb *tcp_listen_with_backlog(struct tcp_pcb *pcb, u8_t backlog);
extern void tcp_arg(struct tcp_pcb *pcb, void *arg);
extern void tcp_accept(struct tcp_pcb *pcb, tcp_accept_fn accept);
extern void tcp_accepted(struct tcp_pcb *pcb);
extern void tcp_recv(struct tcp_pcb *pcb, tcp_recv_fn recv);
extern void tcp_sent(struct tcp_pcb *pcb, tcp_sent_fn sent);
extern void tcp_err(struct tcp_pcb *pcb, tcp_err_fn err);
extern void tcp_recved(struct tcp_pcb *pcb, u16_t len);
extern err_t tcp_write(struct tcp_pcb *pcb, const void *dataptr, u16_t len, u8_t apiflags);
extern err_t tcp_output(struct tcp_pcb *pcb);
extern err_t tcp_close(struct tcp_pcb *pcb);
extern void tcp_abort(struct tcp_pcb *pcb);

#endif
