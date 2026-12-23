#ifndef __DISTBUS_INTEG_LOOPBACK_H__
#define __DISTBUS_INTEG_LOOPBACK_H__

#define __VSF_DISTBUS_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"
#include "service/distbus/vsf_distbus.h"

#include <stdbool.h>
#include <stdint.h>

enum {
    DISTBUS_INTEG_SLOTS       = 24,
    DISTBUS_INTEG_MAX_PAYLOAD = 64,
    DISTBUS_INTEG_WIRE_CAP    = 2048,
    DISTBUS_INTEG_TAP_CAP     = 512,
    DISTBUS_INTEG_RX_LOG_CAP  = 32,
    DISTBUS_INTEG_SVC0_MTU    = 8,
    DISTBUS_INTEG_SVC0_RANGE  = 4,
    DISTBUS_INTEG_SVC1_MTU    = 32,
    DISTBUS_INTEG_SVC1_RANGE  = 8,
};

typedef struct distbus_msg_slot_t {
    vsf_distbus_msg_t msg;
    uint8_t           payload[DISTBUS_INTEG_MAX_PAYLOAD];
    bool              in_use;
} distbus_msg_slot_t;

typedef struct distbus_rx_rec_t {
    uint8_t  svc_idx;
    uint16_t addr;
    uint32_t datalen;
    uint16_t flag;
    uint8_t  payload[DISTBUS_INTEG_MAX_PAYLOAD];
} distbus_rx_rec_t;

typedef struct distbus_wire_chan_t {
    vsf_eda_t       pump_eda;
    uint8_t         ring[DISTBUS_INTEG_WIRE_CAP];
    uint32_t        head;
    uint32_t        tail;
    uint32_t        count;
    uint8_t         tap[DISTBUS_INTEG_TAP_CAP];
    uint32_t        tap_len;
    const uint8_t  *tx_buf;
    uint32_t        tx_size;
    uint32_t        tx_pos;
    void           *tx_p;
    void          (*on_sent)(void *p);
    bool            tx_active;
    uint8_t        *rx_buf;
    uint32_t        rx_size;
    uint32_t        rx_pos;
    void           *rx_p;
    void          (*on_recv)(void *p);
    bool            rx_active;
    uint32_t        tx_chunk_max;
    uint32_t        rx_chunk_max;
    bool            async_tx;
    bool            async_rx;
    bool            pump_inited;
    bool            pump_stopped;
    bool            pump_scheduled;
} distbus_wire_chan_t;

typedef struct distbus_node_ctx_t {
    vsf_distbus_t              bus;
    vsf_distbus_service_t      svc0;
    vsf_distbus_service_t      svc1;
    distbus_msg_slot_t         slots[DISTBUS_INTEG_SLOTS];
    uint32_t                   live_msgs;
    uint32_t                   alloc_cnt;
    uint32_t                   free_cnt;
    bool                       double_free;
    uint32_t                   connected_cnt;
    uint32_t                   error_cnt;
    bool                       auto_recover_on_error;
    uint32_t                   hold_budget;
    vsf_distbus_msg_t         *held_msgs[4];
    uint32_t                   held_cnt;
    uint32_t                   rx_cnt;
    uint32_t                   svc0_rx_cnt;
    uint32_t                   svc1_rx_cnt;
    distbus_rx_rec_t           rx_log[DISTBUS_INTEG_RX_LOG_CAP];
    distbus_wire_chan_t       *tx_chan;
    distbus_wire_chan_t       *rx_chan;
} distbus_node_ctx_t;

typedef struct distbus_loopback_pair_t {
    distbus_node_ctx_t  a;
    distbus_node_ctx_t  b;
    distbus_wire_chan_t a_to_b;
    distbus_wire_chan_t b_to_a;
} distbus_loopback_pair_t;

void distbus_loopback_init(distbus_loopback_pair_t *pair, bool async_tx, bool async_rx,
                           uint32_t tx_chunk, uint32_t rx_chunk);
void distbus_loopback_start(distbus_loopback_pair_t *pair);
void distbus_loopback_teardown(distbus_loopback_pair_t *pair);
void distbus_wire_inject_raw(distbus_wire_chan_t *ch, const uint8_t *bytes, uint32_t len);
void distbus_wire_flush(distbus_wire_chan_t *ch);
void distbus_node_release_held(distbus_node_ctx_t *node);
uint16_t distbus_integ_calc_hash(const uint8_t *buf, uint32_t len);

#endif /* __DISTBUS_INTEG_LOOPBACK_H__ */
