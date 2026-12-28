#include "./distbus_integ_loopback.h"
#include "./distbus_integ_host_stub.h"

#include <string.h>

#define DISTBUS_EVT_WIRE_TICK (VSF_EVT_USER + 1)
#define DISTBUS_EVT_WIRE_STOP (VSF_EVT_USER + 2)

static distbus_node_ctx_t *__s_alloc_owner = NULL;

static void __schedule_pump(distbus_wire_chan_t *ch)
{
    if (ch->pump_inited && !ch->pump_stopped && !ch->pump_scheduled) {
        ch->pump_scheduled = true;
        vsf_eda_post_evt(&ch->pump_eda, DISTBUS_EVT_WIRE_TICK);
    }
}

static void __wire_push_byte(distbus_wire_chan_t *ch, uint8_t b)
{
    if (ch->count < DISTBUS_INTEG_WIRE_CAP) {
        ch->ring[ch->tail] = b;
        ch->tail = (ch->tail + 1u) % DISTBUS_INTEG_WIRE_CAP;
        ch->count++;
    }
    if (ch->tap_len < DISTBUS_INTEG_TAP_CAP) {
        ch->tap[ch->tap_len++] = b;
    }
}

static uint32_t __wire_step_tx(distbus_wire_chan_t *ch, uint32_t max_bytes)
{
    uint32_t moved = 0u;
    while (ch->tx_active && (ch->tx_pos < ch->tx_size) && (moved < max_bytes) &&
           (ch->count < DISTBUS_INTEG_WIRE_CAP)) {
        __wire_push_byte(ch, ch->tx_buf[ch->tx_pos++]);
        moved++;
    }
    return moved;
}

static uint32_t __wire_step_rx(distbus_wire_chan_t *ch, uint32_t max_bytes)
{
    uint32_t moved = 0u;
    while (ch->rx_active && (ch->rx_pos < ch->rx_size) && (ch->count > 0u) && (moved < max_bytes)) {
        ch->rx_buf[ch->rx_pos++] = ch->ring[ch->head];
        ch->head = (ch->head + 1u) % DISTBUS_INTEG_WIRE_CAP;
        ch->count--;
        moved++;
    }
    return moved;
}

static void __wire_pump_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    distbus_wire_chan_t *ch = vsf_container_of(eda, distbus_wire_chan_t, pump_eda);
    if (evt == VSF_EVT_INIT) {
        ch->pump_inited = true;
        return;
    }
    if (evt == DISTBUS_EVT_WIRE_STOP) {
        ch->pump_stopped = true;
        vsf_eda_return(0);
        return;
    }
    if (evt != DISTBUS_EVT_WIRE_TICK) {
        return;
    }

    ch->pump_scheduled = false;
    (void)__wire_step_tx(ch, ch->tx_chunk_max);
    if (ch->tx_active && (ch->tx_pos >= ch->tx_size)) {
        void (*cb)(void *) = ch->on_sent;
        void *p = ch->tx_p;
        ch->tx_active = false;
        ch->on_sent = NULL;
        if (cb != NULL) {
            cb(p);
        }
    }

    (void)__wire_step_rx(ch, ch->rx_chunk_max);
    if (ch->rx_active && (ch->rx_pos >= ch->rx_size)) {
        void (*cb)(void *) = ch->on_recv;
        void *p = ch->rx_p;
        ch->rx_active = false;
        ch->on_recv = NULL;
        if (cb != NULL) {
            cb(p);
        }
    }

    if (ch->tx_active || (ch->rx_active && (ch->count > 0u))) {
        __schedule_pump(ch);
    }
}

static void *__node_alloc_msg(distbus_node_ctx_t *node, uint_fast32_t size)
{
    if (size > DISTBUS_INTEG_MAX_PAYLOAD) {
        return NULL;
    }
    for (uint32_t i = 0u; i < DISTBUS_INTEG_SLOTS; i++) {
        if (!node->slots[i].in_use) {
            node->slots[i].in_use = true;
            node->live_msgs++;
            node->alloc_cnt++;
            return &node->slots[i].msg;
        }
    }
    return NULL;
}

static void __node_free_msg(distbus_node_ctx_t *node, void *msg)
{
    for (uint32_t i = 0u; i < DISTBUS_INTEG_SLOTS; i++) {
        if (msg == &node->slots[i].msg) {
            if (!node->slots[i].in_use) {
                node->double_free = true;
                return;
            }
            node->slots[i].in_use = false;
            node->live_msgs--;
            node->free_cnt++;
            return;
        }
    }
    node->double_free = true;
}

static void *__node_a_alloc(uint_fast32_t size)
{
    return __node_alloc_msg((distbus_node_ctx_t *)__s_alloc_owner, size);
}

static void __node_a_free(void *msg)
{
    __node_free_msg((distbus_node_ctx_t *)__s_alloc_owner, msg);
}

static void *__node_b_alloc(uint_fast32_t size)
{
    distbus_loopback_pair_t *pair = vsf_container_of(__s_alloc_owner, distbus_loopback_pair_t, a);
    return __node_alloc_msg(&pair->b, size);
}

static void __node_b_free(void *msg)
{
    distbus_loopback_pair_t *pair = vsf_container_of(__s_alloc_owner, distbus_loopback_pair_t, a);
    __node_free_msg(&pair->b, msg);
}

static bool __wire_init(void *transport, void *p, void (*on_inited)(void *p))
{
    (void)transport;
    (void)p;
    (void)on_inited;
    return true;
}

static bool __wire_send(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_sent)(void *p))
{
    distbus_node_ctx_t *node = (distbus_node_ctx_t *)transport;
    distbus_wire_chan_t *ch = node->tx_chan;

    ch->tx_buf = buffer;
    ch->tx_size = (uint32_t)size;
    ch->tx_pos = 0u;
    ch->tx_p = p;
    ch->on_sent = on_sent;
    ch->tx_active = true;

    if (!ch->async_tx) {
        (void)__wire_step_tx(ch, (uint32_t)size);
        ch->tx_active = false;
        ch->on_sent = NULL;
        __schedule_pump(ch);
        return true;
    }

    __schedule_pump(ch);
    return false;
}

static bool __wire_recv(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_recv)(void *p))
{
    distbus_node_ctx_t *node = (distbus_node_ctx_t *)transport;
    distbus_wire_chan_t *ch = node->rx_chan;

    ch->rx_buf = buffer;
    ch->rx_size = (uint32_t)size;
    ch->rx_pos = 0u;
    ch->rx_p = p;
    ch->on_recv = on_recv;
    ch->rx_active = true;

    if (!ch->async_rx && (ch->count >= size)) {
        (void)__wire_step_rx(ch, (uint32_t)size);
        ch->rx_active = false;
        ch->on_recv = NULL;
        return true;
    }

    if (ch->count > 0u) {
        __schedule_pump(ch);
    }
    return false;
}

static bool __wire_is_sending(void *transport)
{
    distbus_node_ctx_t *node = (distbus_node_ctx_t *)transport;
    return node->tx_chan->tx_active;
}

static void __node_on_connected(vsf_distbus_t *bus)
{
    distbus_node_ctx_t *node = vsf_container_of(bus, distbus_node_ctx_t, bus);
    node->connected_cnt++;
}

static void __node_on_error(vsf_distbus_t *bus)
{
    distbus_node_ctx_t *node = vsf_container_of(bus, distbus_node_ctx_t, bus);
    node->error_cnt++;
    if (node->auto_recover_on_error) {
        vsf_distbus_start(bus);
    }
}

static bool __node_record_msg(distbus_node_ctx_t *node, uint8_t svc_idx, vsf_distbus_msg_t *msg)
{
    if (node->rx_cnt < DISTBUS_INTEG_RX_LOG_CAP) {
        distbus_rx_rec_t *rec = &node->rx_log[node->rx_cnt];
        rec->svc_idx = svc_idx;
        rec->addr = msg->header.addr;
        rec->datalen = msg->header.datalen;
        rec->flag = msg->header.flag;
        if ((msg->header.datalen > 0u) && (msg->header.datalen <= DISTBUS_INTEG_MAX_PAYLOAD)) {
            memcpy(rec->payload, (uint8_t *)&msg->header + sizeof(msg->header), msg->header.datalen);
        }
    }
    node->rx_cnt++;
    if ((svc_idx == 1u) && (node->hold_budget > 0u) && (node->held_cnt < 4u)) {
        node->hold_budget--;
        node->held_msgs[node->held_cnt++] = msg;
        return true;
    }
    return false;
}

static bool __svc0_handler(vsf_distbus_t *bus, vsf_distbus_service_t *svc, vsf_distbus_msg_t *msg)
{
    (void)svc;
    distbus_node_ctx_t *node = vsf_container_of(bus, distbus_node_ctx_t, bus);
    node->svc0_rx_cnt++;
    return __node_record_msg(node, 0u, msg);
}

static bool __svc1_handler(vsf_distbus_t *bus, vsf_distbus_service_t *svc, vsf_distbus_msg_t *msg)
{
    (void)svc;
    distbus_node_ctx_t *node = vsf_container_of(bus, distbus_node_ctx_t, bus);
    node->svc1_rx_cnt++;
    return __node_record_msg(node, 1u, msg);
}

static const vsf_distbus_service_info_t __s_svc0_info = {
    .mtu        = DISTBUS_INTEG_SVC0_MTU,
    .addr_range = DISTBUS_INTEG_SVC0_RANGE,
    .handler    = __svc0_handler,
};

static const vsf_distbus_service_info_t __s_svc1_info = {
    .mtu        = DISTBUS_INTEG_SVC1_MTU,
    .addr_range = DISTBUS_INTEG_SVC1_RANGE,
    .handler    = __svc1_handler,
};

static void __init_node(distbus_node_ctx_t *node, distbus_wire_chan_t *tx_chan,
                        distbus_wire_chan_t *rx_chan, bool is_a)
{
    memset(node, 0, sizeof(*node));
    node->tx_chan = tx_chan;
    node->rx_chan = rx_chan;
    vsf_distbus_op_t op = {
        .bus = {
            .transport  = node,
            .init       = __wire_init,
            .send       = __wire_send,
            .recv       = __wire_recv,
            .is_sending = __wire_is_sending,
        },
        .mem = {
            .alloc_msg  = is_a ? __node_a_alloc : __node_b_alloc,
            .free_msg   = is_a ? __node_a_free  : __node_b_free,
        },
        .on_error       = __node_on_error,
    };
    memcpy((void *)&node->bus.op, &op, sizeof(op));
    node->bus.on_connected = __node_on_connected;
    node->svc0.info = &__s_svc0_info;
    node->svc1.info = &__s_svc1_info;
    vsf_distbus_init(&node->bus);
    vsf_distbus_register_service(&node->bus, &node->svc0);
    vsf_distbus_register_service(&node->bus, &node->svc1);
}

static void __init_chan(distbus_wire_chan_t *ch, bool async_tx, bool async_rx,
                        uint32_t tx_chunk, uint32_t rx_chunk)
{
    memset(ch, 0, sizeof(*ch));
    ch->async_tx = async_tx;
    ch->async_rx = async_rx;
    ch->tx_chunk_max = (tx_chunk > 0u) ? tx_chunk : 64u;
    ch->rx_chunk_max = (rx_chunk > 0u) ? rx_chunk : 64u;
    vsf_eda_cfg_t cfg = {
        .fn.evthandler = __wire_pump_evthandler,
        .priority      = vsf_prio_1,
    };
    vsf_eda_start(&ch->pump_eda, &cfg);
}

void distbus_loopback_init(distbus_loopback_pair_t *pair, bool async_tx, bool async_rx,
                           uint32_t tx_chunk, uint32_t rx_chunk)
{
    memset(pair, 0, sizeof(*pair));
    __s_alloc_owner = &pair->a;
    __init_chan(&pair->a_to_b, async_tx, async_rx, tx_chunk, rx_chunk);
    __init_chan(&pair->b_to_a, async_tx, async_rx, tx_chunk, rx_chunk);
    __init_node(&pair->a, &pair->a_to_b, &pair->b_to_a, true);
    __init_node(&pair->b, &pair->b_to_a, &pair->a_to_b, false);
    distbus_integ_host_pump();
}

void distbus_loopback_start(distbus_loopback_pair_t *pair)
{
    vsf_distbus_start(&pair->a.bus);
    vsf_distbus_start(&pair->b.bus);
}

void distbus_loopback_teardown(distbus_loopback_pair_t *pair)
{
    vsf_eda_post_evt(&pair->a_to_b.pump_eda, DISTBUS_EVT_WIRE_STOP);
    vsf_eda_post_evt(&pair->b_to_a.pump_eda, DISTBUS_EVT_WIRE_STOP);
    distbus_integ_host_pump();
}

void distbus_wire_inject_raw(distbus_wire_chan_t *ch, const uint8_t *bytes, uint32_t len)
{
    for (uint32_t i = 0u; i < len; i++) {
        __wire_push_byte(ch, bytes[i]);
    }
    __schedule_pump(ch);
}

void distbus_wire_flush(distbus_wire_chan_t *ch)
{
    ch->head = 0u;
    ch->tail = 0u;
    ch->count = 0u;
}

void distbus_node_release_held(distbus_node_ctx_t *node)
{
    for (uint32_t i = 0u; i < node->held_cnt; i++) {
        if (node->held_msgs[i] != NULL) {
            vsf_distbus_free_msg(&node->bus, node->held_msgs[i]);
            node->held_msgs[i] = NULL;
        }
    }
    node->held_cnt = 0u;
}

uint16_t distbus_integ_calc_hash(const uint8_t *buf, uint32_t len)
{
    uint16_t h = 0u;
    for (uint32_t i = 0u; i < len; i++) {
        h = (uint16_t)(h + buf[i]);
    }
    return h;
}
