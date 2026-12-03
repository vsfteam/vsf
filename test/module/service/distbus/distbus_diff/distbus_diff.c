#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_DISTBUS_CLASS_INHERIT__
#include "hal/arch/vsf_arch.h"
#include "service/distbus/vsf_distbus.h"

#define MAX_SLOTS       64
#define MAX_PAYLOAD     32
#define MAX_RECORDS     4096

typedef struct msg_slot_t {
    bool allocated;
    uint32_t seq_id;
    uint32_t free_count;
    uint32_t payload_len;
    uint16_t expected_addr;
    _Alignas(vsf_distbus_msg_t) uint8_t storage[sizeof(vsf_distbus_msg_t) + MAX_PAYLOAD];
} msg_slot_t;

typedef struct ref_fifo_t {
    uint32_t ids[MAX_RECORDS];
    size_t head;
    size_t tail;
} ref_fifo_t;

typedef struct transport_stub_t {
    bool script_mode;
    bool script_sync[64];
    size_t script_len;
    size_t script_idx;
    uint32_t rng_state;

    bool pending;
    uint8_t *pending_buf;
    uint_fast32_t pending_size;
    void *pending_param;
    void (*pending_on_sent)(void *p);
    uint32_t pending_seq_id;

    uint32_t sent_ids[MAX_RECORDS];
    size_t sent_count;
} transport_stub_t;

static msg_slot_t g_slots[MAX_SLOTS];
static ref_fifo_t g_ref_fifo;
static transport_stub_t g_transport;
static uint32_t g_next_seq_id;
static size_t g_live_allocs;
static vsf_gint_state_t g_irq_state;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    vsf_gint_state_t prev = g_irq_state;
    g_irq_state = 1;
    return prev;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    vsf_gint_state_t prev = g_irq_state;
    g_irq_state = level;
    return prev;
}

static uint32_t rng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static uint16_t calc_hash(const uint8_t *buf, uint_fast32_t size)
{
    uint16_t h = 0;
    for (uint_fast32_t i = 0; i < size; i++) {
        h = (uint16_t)(h + buf[i]);
    }
    return h;
}

static void ref_fifo_reset(void)
{
    g_ref_fifo.head = 0;
    g_ref_fifo.tail = 0;
}

static void ref_fifo_push(uint32_t id)
{
    assert(g_ref_fifo.tail < MAX_RECORDS);
    g_ref_fifo.ids[g_ref_fifo.tail++] = id;
}

static size_t ref_fifo_len(void)
{
    return g_ref_fifo.tail - g_ref_fifo.head;
}

static uint32_t ref_fifo_pop(void)
{
    assert(g_ref_fifo.head < g_ref_fifo.tail);
    return g_ref_fifo.ids[g_ref_fifo.head++];
}

static msg_slot_t *find_slot_by_msg(const void *msg_ptr)
{
    for (size_t i = 0; i < MAX_SLOTS; i++) {
        if ((const void *)g_slots[i].storage == msg_ptr) {
            return &g_slots[i];
        }
    }
    return NULL;
}

static msg_slot_t *find_slot_by_header(const uint8_t *hdr_ptr)
{
    for (size_t i = 0; i < MAX_SLOTS; i++) {
        vsf_distbus_msg_t *m = (vsf_distbus_msg_t *)g_slots[i].storage;
        if ((const uint8_t *)&m->header == hdr_ptr) {
            return &g_slots[i];
        }
    }
    return NULL;
}

static void *stub_alloc_msg(uint_fast32_t size)
{
    assert(size <= MAX_PAYLOAD);
    for (size_t i = 0; i < MAX_SLOTS; i++) {
        if (!g_slots[i].allocated) {
            memset(&g_slots[i], 0, sizeof(g_slots[i]));
            g_slots[i].allocated = true;
            g_slots[i].payload_len = (uint32_t)size;
            g_live_allocs++;
            return g_slots[i].storage;
        }
    }
    return NULL;
}

static void stub_free_msg(void *msg)
{
    msg_slot_t *slot = find_slot_by_msg(msg);
    assert(slot != NULL);
    assert(slot->allocated);
    assert(slot->free_count == 0);
    if (g_transport.pending) {
        assert(g_transport.pending_seq_id != slot->seq_id);
    }
    slot->free_count++;
    slot->allocated = false;
    assert(g_live_allocs > 0);
    g_live_allocs--;
}

static void verify_wire_frame(const uint8_t *buffer, uint_fast32_t size, msg_slot_t *slot)
{
    assert(slot != NULL);
    assert(slot->allocated);
    assert(slot->free_count == 0);
    assert(size == sizeof(vsf_distbus_msgheader_t) + slot->payload_len);

    vsf_distbus_msgheader_t hdr;
    memcpy(&hdr, buffer, sizeof(hdr));
    uint32_t datalen = le32_to_cpu(hdr.datalen);
    uint32_t hash_header = le32_to_cpu(hdr.hash_header);
    uint32_t hash_data = le32_to_cpu(hdr.hash_data);
    uint16_t addr = le16_to_cpu(hdr.addr);

    assert(datalen == slot->payload_len);
    assert(addr == slot->expected_addr);

    const uint8_t *payload = buffer + sizeof(vsf_distbus_msgheader_t);
    assert(hash_data == calc_hash(payload, datalen));

    vsf_distbus_msgheader_t hdr_copy = hdr;
    hdr_copy.hash_header = 0;
    assert(hash_header == calc_hash((const uint8_t *)&hdr_copy, sizeof(hdr_copy)));

    if (datalen >= sizeof(uint32_t)) {
        uint32_t wire_seq = 0;
        memcpy(&wire_seq, payload, sizeof(wire_seq));
        assert(wire_seq == slot->seq_id);
    }
}

static void record_delivery(const uint8_t *buffer, uint_fast32_t size)
{
    msg_slot_t *slot = find_slot_by_header(buffer);
    verify_wire_frame(buffer, size, slot);

    uint32_t expected_id = ref_fifo_pop();
    assert(slot->seq_id == expected_id);
    assert(g_transport.sent_count < MAX_RECORDS);
    g_transport.sent_ids[g_transport.sent_count++] = slot->seq_id;
}

static bool stub_next_is_sync(void)
{
    if (g_transport.script_mode) {
        if (g_transport.script_idx < g_transport.script_len) {
            return g_transport.script_sync[g_transport.script_idx++];
        }
        return true;
    }
    return (rng_next(&g_transport.rng_state) & 1u) != 0u;
}

static bool stub_bus_send(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_sent)(void *p))
{
    transport_stub_t *t = (transport_stub_t *)transport;
    assert(t == &g_transport);
    assert(!t->pending);
    assert(buffer != NULL);
    assert(on_sent != NULL);

    msg_slot_t *slot = find_slot_by_header(buffer);
    verify_wire_frame(buffer, size, slot);

    if (stub_next_is_sync()) {
        record_delivery(buffer, size);
        return true;
    }

    t->pending = true;
    t->pending_buf = buffer;
    t->pending_size = size;
    t->pending_param = p;
    t->pending_on_sent = on_sent;
    t->pending_seq_id = slot->seq_id;
    return false;
}

static bool stub_bus_recv(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_recv)(void *p))
{
    (void)transport;
    (void)buffer;
    (void)size;
    (void)p;
    (void)on_recv;
    return false;
}

static bool stub_bus_is_sending(void *transport)
{
    transport_stub_t *t = (transport_stub_t *)transport;
    return t->pending;
}

static void trigger_deferred_sent(void)
{
    assert(g_transport.pending);
    uint8_t *buf = g_transport.pending_buf;
    uint_fast32_t size = g_transport.pending_size;
    void *param = g_transport.pending_param;
    void (*cb)(void *p) = g_transport.pending_on_sent;

    record_delivery(buf, size);
    g_transport.pending = false;
    g_transport.pending_buf = NULL;
    g_transport.pending_size = 0;
    g_transport.pending_param = NULL;
    g_transport.pending_on_sent = NULL;
    g_transport.pending_seq_id = 0;

    cb(param);
}

static bool dummy_handler(vsf_distbus_t *bus, vsf_distbus_service_t *service, vsf_distbus_msg_t *msg)
{
    (void)bus;
    (void)service;
    (void)msg;
    return false;
}

static const vsf_distbus_service_info_t g_svc_info_0 = {
    .mtu = MAX_PAYLOAD,
    .type = 1,
    .addr_range = 8,
    .flag = 0,
    .handler = dummy_handler,
};

static const vsf_distbus_service_info_t g_svc_info_1 = {
    .mtu = MAX_PAYLOAD,
    .type = 2,
    .addr_range = 8,
    .flag = 0,
    .handler = dummy_handler,
};

static void setup_bus(vsf_distbus_t *bus, vsf_distbus_service_t *svc0, vsf_distbus_service_t *svc1)
{
    memset(g_slots, 0, sizeof(g_slots));
    memset(&g_transport, 0, sizeof(g_transport));
    ref_fifo_reset();
    g_next_seq_id = 1;
    g_live_allocs = 0;

    vsf_distbus_t init_bus = {
        .op = {
            .bus = {
                .transport = &g_transport,
                .init = NULL,
                .send = stub_bus_send,
                .recv = stub_bus_recv,
                .is_sending = stub_bus_is_sending,
            },
            .mem = {
                .alloc_msg = stub_alloc_msg,
                .free_msg = stub_free_msg,
            },
            .on_error = NULL,
        },
        .on_connected = NULL,
    };
    memcpy(bus, &init_bus, sizeof(*bus));
    assert(vsf_distbus_init(bus) == VSF_ERR_NONE);

    memset(svc0, 0, sizeof(*svc0));
    svc0->info = &g_svc_info_0;
    vsf_distbus_register_service(bus, svc0);

    memset(svc1, 0, sizeof(*svc1));
    svc1->info = &g_svc_info_1;
    vsf_distbus_register_service(bus, svc1);
}

static uint32_t submit_msg(vsf_distbus_t *bus, vsf_distbus_service_t *svc, uint16_t local_addr, uint32_t payload_len)
{
    uint8_t *buf = NULL;
    vsf_distbus_msg_t *msg = vsf_distbus_alloc_msg(bus, payload_len, &buf);
    assert(msg != NULL);

    msg_slot_t *slot = find_slot_by_msg(msg);
    assert(slot != NULL);
    uint32_t id = g_next_seq_id++;
    slot->seq_id = id;
    slot->expected_addr = (uint16_t)(svc->addr_start + local_addr);
    msg->header.addr = local_addr;

    if (payload_len >= sizeof(uint32_t)) {
        memcpy(buf, &id, sizeof(id));
        for (uint32_t i = sizeof(uint32_t); i < payload_len; i++) {
            buf[i] = (uint8_t)((id + i) & 0xFFu);
        }
    } else {
        for (uint32_t i = 0; i < payload_len; i++) {
            buf[i] = (uint8_t)((id + i) & 0xFFu);
        }
    }

    ref_fifo_push(id);
    vsf_distbus_send_msg(bus, svc, msg);
    return id;
}

static void check_state_invariants(vsf_distbus_t *bus)
{
    size_t pending_msgs = ref_fifo_len();
    assert(g_live_allocs == pending_msgs);
    if (pending_msgs > 0) {
        assert(vsf_distbus_is_sending(bus));
        assert(g_transport.pending);
    } else {
        assert(!vsf_distbus_is_sending(bus));
        assert(!g_transport.pending);
    }
}

static void test_single_deferred_drain(void)
{
    vsf_distbus_t bus;
    vsf_distbus_service_t svc0, svc1;
    setup_bus(&bus, &svc0, &svc1);

    g_transport.script_mode = true;
    g_transport.script_sync[0] = false;
    g_transport.script_len = 1;

    uint32_t id = submit_msg(&bus, &svc0, 1, 8);
    assert(id == 1);
    check_state_invariants(&bus);
    assert(g_live_allocs == 1);
    assert(g_transport.sent_count == 0);

    trigger_deferred_sent();
    check_state_invariants(&bus);
    assert(g_live_allocs == 0);
    assert(g_transport.sent_count == 1);
    assert(g_transport.sent_ids[0] == 1);
}

static void test_defer_first_then_sync_rest(void)
{
    vsf_distbus_t bus;
    vsf_distbus_service_t svc0, svc1;
    setup_bus(&bus, &svc0, &svc1);

    g_transport.script_mode = true;
    g_transport.script_sync[0] = false;
    g_transport.script_sync[1] = true;
    g_transport.script_sync[2] = true;
    g_transport.script_sync[3] = true;
    g_transport.script_len = 4;

    submit_msg(&bus, &svc0, 0, 4);
    submit_msg(&bus, &svc1, 2, 8);
    submit_msg(&bus, &svc0, 3, 12);
    submit_msg(&bus, &svc1, 5, 16);

    check_state_invariants(&bus);
    assert(g_live_allocs == 4);
    assert(g_transport.sent_count == 0);

    trigger_deferred_sent();

    check_state_invariants(&bus);
    assert(g_live_allocs == 0);
    assert(g_transport.sent_count == 4);
    for (uint32_t i = 0; i < 4; i++) {
        assert(g_transport.sent_ids[i] == i + 1);
    }
}

static void test_mixed_multi_wave(void)
{
    vsf_distbus_t bus;
    vsf_distbus_service_t svc0, svc1;
    setup_bus(&bus, &svc0, &svc1);

    g_transport.script_mode = true;
    g_transport.script_sync[0] = false;
    g_transport.script_sync[1] = true;
    g_transport.script_sync[2] = false;
    g_transport.script_sync[3] = true;
    g_transport.script_sync[4] = true;
    g_transport.script_len = 5;

    submit_msg(&bus, &svc0, 1, 4);
    submit_msg(&bus, &svc0, 2, 6);
    submit_msg(&bus, &svc1, 3, 8);
    assert(g_live_allocs == 3);

    trigger_deferred_sent();
    check_state_invariants(&bus);
    assert(g_transport.sent_count == 2);
    assert(g_live_allocs == 1);

    submit_msg(&bus, &svc1, 4, 0);
    submit_msg(&bus, &svc0, 5, 20);
    assert(g_live_allocs == 3);

    trigger_deferred_sent();
    check_state_invariants(&bus);
    assert(g_live_allocs == 0);
    assert(g_transport.sent_count == 5);
    for (uint32_t i = 0; i < 5; i++) {
        assert(g_transport.sent_ids[i] == i + 1);
    }
}

static void test_random_diff(uint32_t seed, size_t total_msgs)
{
    vsf_distbus_t bus;
    vsf_distbus_service_t svc0, svc1;
    setup_bus(&bus, &svc0, &svc1);

    g_transport.script_mode = false;
    g_transport.rng_state = seed;

    size_t issued = 0;
    while (issued < total_msgs || g_transport.pending) {
        uint32_t r = rng_next(&g_transport.rng_state);
        bool can_send = (issued < total_msgs) && (g_live_allocs < MAX_SLOTS);
        bool can_complete = g_transport.pending;

        if (can_send && (!can_complete || ((r & 3u) != 0u))) {
            vsf_distbus_service_t *svc = ((r >> 2) & 1u) ? &svc1 : &svc0;
            uint16_t addr = (uint16_t)((r >> 3) % svc->info->addr_range);
            uint32_t len = (r >> 8) % (MAX_PAYLOAD + 1);
            submit_msg(&bus, svc, addr, len);
            issued++;
        } else if (can_complete) {
            trigger_deferred_sent();
        }
        check_state_invariants(&bus);
    }

    assert(g_live_allocs == 0);
    assert(ref_fifo_len() == 0);
    assert(g_transport.sent_count == total_msgs);
    for (size_t i = 0; i < total_msgs; i++) {
        assert(g_transport.sent_ids[i] == (uint32_t)(i + 1));
    }
}

int main(void)
{
    test_single_deferred_drain();
    test_defer_first_then_sync_rest();
    test_mixed_multi_wave();
    test_random_diff(0x17610074u, 512);
    test_random_diff(0xA5A55A5Au, 1024);
    test_random_diff(0xDEADBEEFu, 1024);
    printf("vsf_distbus_diff: PASS\n");
    return 0;
}
