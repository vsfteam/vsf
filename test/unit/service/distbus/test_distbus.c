#define __VSF_DISTBUS_CLASS_INHERIT__

#include "service/distbus/vsf_distbus.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

enum {
    TEST_DISTBUS_SLOTS = 4,
    TEST_DISTBUS_MAX_PAYLOAD = 64,
};

typedef struct test_distbus_slot_t {
    vsf_distbus_msg_t msg;
    uint8_t payload[TEST_DISTBUS_MAX_PAYLOAD];
    bool in_use;
} test_distbus_slot_t;

static test_distbus_slot_t s_slots[TEST_DISTBUS_SLOTS];
static uint8_t s_live_msgs = 0u;
static uint8_t s_wire_buf[sizeof(vsf_distbus_msgheader_t) + TEST_DISTBUS_MAX_PAYLOAD];
static uint32_t s_wire_len = 0u;

static void (*s_pending_on_recv)(void *p) = NULL;
static void *s_pending_rx_p = NULL;
static uint8_t *s_pending_rx_buf = NULL;
static uint32_t s_pending_rx_size = 0u;

static bool s_auto_recover = false;
static uint32_t s_connected_cnt = 0u;
static uint32_t s_error_cnt = 0u;
static uint32_t s_svc0_rx_cnt = 0u;
static uint32_t s_svc1_rx_cnt = 0u;
static uint16_t s_last_addr = 0xFFFFu;
static uint32_t s_last_datalen = 0u;
static uint8_t s_last_payload[TEST_DISTBUS_MAX_PAYLOAD];

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

static void *__test_alloc_msg(uint_fast32_t size)
{
    if (size > TEST_DISTBUS_MAX_PAYLOAD) {
        return NULL;
    }
    for (int i = 0; i < TEST_DISTBUS_SLOTS; i++) {
        if (!s_slots[i].in_use) {
            s_slots[i].in_use = true;
            s_live_msgs++;
            return &s_slots[i].msg;
        }
    }
    return NULL;
}

static void __test_free_msg(void *msg)
{
    for (int i = 0; i < TEST_DISTBUS_SLOTS; i++) {
        if (msg == &s_slots[i].msg) {
            s_slots[i].in_use = false;
            s_live_msgs--;
            return;
        }
    }
}

static bool __test_bus_send(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_sent)(void *p))
{
    (void)transport;
    (void)p;
    (void)on_sent;
    if (size <= sizeof(s_wire_buf)) {
        memcpy(s_wire_buf, buffer, size);
        s_wire_len = (uint32_t)size;
    }
    return true;
}

static bool __test_bus_recv(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_recv)(void *p))
{
    (void)transport;
    s_pending_rx_buf = buffer;
    s_pending_rx_size = (uint32_t)size;
    s_pending_rx_p = p;
    s_pending_on_recv = on_recv;
    return false;
}

static bool __test_bus_is_sending(void *target)
{
    (void)target;
    return false;
}

static void __test_on_connected(vsf_distbus_t *bus)
{
    (void)bus;
    s_connected_cnt++;
}

static void __test_on_error(vsf_distbus_t *bus)
{
    s_error_cnt++;
    if (s_auto_recover) {
        vsf_distbus_start(bus);
    }
}

static bool __test_svc0_handler(vsf_distbus_t *bus, vsf_distbus_service_t *svc, vsf_distbus_msg_t *msg)
{
    (void)bus;
    (void)svc;
    s_svc0_rx_cnt++;
    s_last_addr = msg->header.addr;
    s_last_datalen = msg->header.datalen;
    return false;
}

static bool __test_svc1_handler(vsf_distbus_t *bus, vsf_distbus_service_t *svc, vsf_distbus_msg_t *msg)
{
    (void)bus;
    (void)svc;
    s_svc1_rx_cnt++;
    s_last_addr = msg->header.addr;
    s_last_datalen = msg->header.datalen;
    if ((msg->header.datalen > 0u) && (msg->header.datalen <= TEST_DISTBUS_MAX_PAYLOAD)) {
        memcpy(s_last_payload, (uint8_t *)&msg->header + sizeof(msg->header), msg->header.datalen);
    }
    return false;
}

static const vsf_distbus_service_info_t s_svc0_info = {
    .mtu = 4u,
    .addr_range = 4u,
    .handler = __test_svc0_handler,
};

static const vsf_distbus_service_info_t s_svc1_info = {
    .mtu = 8u,
    .addr_range = 4u,
    .handler = __test_svc1_handler,
};

static void __reset_state(vsf_distbus_t *bus, vsf_distbus_service_t *svc0, vsf_distbus_service_t *svc1)
{
    memset(s_slots, 0, sizeof(s_slots));
    s_live_msgs = 0u;
    memset(s_wire_buf, 0, sizeof(s_wire_buf));
    s_wire_len = 0u;
    s_pending_on_recv = NULL;
    s_pending_rx_p = NULL;
    s_pending_rx_buf = NULL;
    s_pending_rx_size = 0u;
    s_auto_recover = false;
    s_connected_cnt = 0u;
    s_error_cnt = 0u;
    s_svc0_rx_cnt = 0u;
    s_svc1_rx_cnt = 0u;
    s_last_addr = 0xFFFFu;
    s_last_datalen = 0u;
    memset(s_last_payload, 0, sizeof(s_last_payload));

    memset(bus, 0, sizeof(*bus));
    vsf_distbus_op_t op = {
        .bus = {
            .send = __test_bus_send,
            .recv = __test_bus_recv,
            .is_sending = __test_bus_is_sending,
        },
        .mem = {
            .alloc_msg = __test_alloc_msg,
            .free_msg = __test_free_msg,
        },
        .on_error = __test_on_error,
    };
    memcpy((void *)&bus->op, &op, sizeof(op));
    bus->on_connected = __test_on_connected;

    memset(svc0, 0, sizeof(*svc0));
    memset(svc1, 0, sizeof(*svc1));
    svc0->info = &s_svc0_info;
    svc1->info = &s_svc1_info;
}

static void __case_roundtrip(vsf_test_ctx_t *ctx, vsf_distbus_t *bus, vsf_distbus_service_t *svc1)
{
    uint8_t *p = NULL;
    vsf_distbus_msg_t *msg = vsf_distbus_alloc_msg(bus, 3u, &p);
    VSF_TEST_ASSERT_CTX(ctx, msg != NULL && p != NULL);
    msg->header.addr = 2u;
    p[0] = 0x11u;
    p[1] = 0x22u;
    p[2] = 0x33u;
    vsf_distbus_send_msg(bus, svc1, msg);

    VSF_TEST_ASSERT_EQ_CTX(ctx, s_wire_len, sizeof(vsf_distbus_msgheader_t) + 3u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_wire_buf[0], 3u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_wire_buf[12], 6u);

    memcpy(s_pending_rx_buf, s_wire_buf, sizeof(vsf_distbus_msgheader_t));
    s_pending_on_recv(s_pending_rx_p);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_pending_rx_size, 3u);
    memcpy(s_pending_rx_buf, &s_wire_buf[sizeof(vsf_distbus_msgheader_t)], 3u);
    s_pending_on_recv(s_pending_rx_p);

    VSF_TEST_ASSERT_EQ_CTX(ctx, s_error_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_svc1_rx_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_last_addr, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_last_datalen, 3u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, s_last_payload, ((const uint8_t[]){ 0x11u, 0x22u, 0x33u }), 3u);
}

static void __case_oversize_mtu_reject(vsf_test_ctx_t *ctx)
{
    /* Header with valid hash_header but datalen > bus.mtu (8 + header offset) must be rejected before payload recv. */
    vsf_distbus_msgheader_t bad_hdr = {
        .datalen = 64u,
        .hash_header = 0u,
        .hash_data = 0u,
        .addr = 0u,
        .flag = 0u,
    };
    uint16_t hdr_hash = 0u;
    const uint8_t *raw = (const uint8_t *)&bad_hdr;
    for (size_t i = 0; i < sizeof(bad_hdr); i++) {
        hdr_hash = (uint16_t)(hdr_hash + raw[i]);
    }
    uint8_t wire[sizeof(bad_hdr)] = { 0 };
    wire[0] = 64u;
    wire[4] = (uint8_t)(hdr_hash & 0xFFu);
    wire[5] = (uint8_t)((hdr_hash >> 8) & 0xFFu);

    s_pending_rx_size = 0u;
    memcpy(s_pending_rx_buf, wire, sizeof(wire));
    s_pending_on_recv(s_pending_rx_p);

    VSF_TEST_ASSERT_EQ_CTX(ctx, s_error_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_svc0_rx_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_svc1_rx_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_pending_rx_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_msgs, 0u);
}

static void __case_on_error_recovery(vsf_test_ctx_t *ctx, vsf_distbus_t *bus, vsf_distbus_service_t *svc0)
{
    s_auto_recover = true;
    uint8_t bad_hdr[sizeof(vsf_distbus_msgheader_t)] = { 0 };
    bad_hdr[4] = 0x5Au;
    memcpy(s_pending_rx_buf, bad_hdr, sizeof(bad_hdr));
    s_pending_on_recv(s_pending_rx_p);

    VSF_TEST_ASSERT_EQ_CTX(ctx, s_error_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_connected_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_msgs, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_pending_rx_size, sizeof(vsf_distbus_msgheader_t));

    vsf_distbus_msg_t *msg = vsf_distbus_alloc_msg(bus, 0u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, msg != NULL);
    msg->header.addr = 1u;
    vsf_distbus_send_msg(bus, svc0, msg);
    memcpy(s_pending_rx_buf, s_wire_buf, sizeof(vsf_distbus_msgheader_t));
    s_pending_on_recv(s_pending_rx_p);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_svc0_rx_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_last_addr, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_msgs, 1u);
}

static void __test_distbus_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    vsf_distbus_t bus;
    vsf_distbus_service_t svc0;
    vsf_distbus_service_t svc1;
    __reset_state(&bus, &svc0, &svc1);

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_distbus_init(&bus));
    vsf_distbus_register_service(&bus, &svc0);
    vsf_distbus_register_service(&bus, &svc1);
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_distbus_start(&bus));
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_msgs, 1u);
    VSF_TEST_ASSERT_CTX(ctx, s_pending_on_recv != NULL);

    switch (case_idx) {
    case 0:
        __case_roundtrip(ctx, &bus, &svc1);
        break;
    case 1:
        __case_oversize_mtu_reject(ctx);
        break;
    case 2:
        __case_on_error_recovery(ctx, &bus, &svc0);
        break;
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_distbus = {
    .name          = "service.unit.distbus",
    .tags          = "unit,service,distbus",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_distbus_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_distbus);
