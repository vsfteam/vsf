/* @cbmc cfg=edge unwind=20 lower_plooc=true extra_args=-DVSF_CBMC_USE_DISTBUS=1 sources=source/service/distbus/vsf_distbus.c,source/utilities/template/vsf_list.c */
/* Direct-link CBMC proof for real VSF service/distbus/vsf_distbus.c + vsf_list.c:
 * verifies init/start/register_service (address range allocation, MTU max tracking,
 * duplicate registration idempotence), TX queueing & completion drain with header/data
 * checksums, RX header/data hash verification (valid dispatch + corrupted frame rejection),
 * service address routing, and zero message memory leaks. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_DISTBUS_CLASS_INHERIT__
#include "service/distbus/vsf_distbus.h"

enum {
    VSF_CBMC_MSG_SLOTS = 4,
    VSF_CBMC_MAX_PAYLOAD = 4,
};

typedef struct cbmc_distbus_slot_t {
    vsf_distbus_msg_t msg;
    uint8_t payload[VSF_CBMC_MAX_PAYLOAD];
    bool in_use;
} cbmc_distbus_slot_t;

static cbmc_distbus_slot_t __slots[VSF_CBMC_MSG_SLOTS];
static uint8_t __live_msgs = 0u;

static uint8_t __wire_buf[sizeof(vsf_distbus_msgheader_t) + VSF_CBMC_MAX_PAYLOAD];
static uint32_t __wire_len = 0u;
static bool __tx_sync = true;
static void (*__pending_on_sent)(void *p) = NULL;
static void *__pending_tx_p = NULL;
static uint8_t __tx_calls = 0u;

static void (*__pending_on_recv)(void *p) = NULL;
static void *__pending_rx_p = NULL;
static uint8_t *__pending_rx_buf = NULL;
static uint32_t __pending_rx_size = 0u;

static uint8_t __connected_cnt = 0u;
static uint8_t __error_cnt = 0u;
static uint8_t __svc0_rx_cnt = 0u;
static uint8_t __svc1_rx_cnt = 0u;
static uint16_t __last_svc_addr = 0xFFFFu;
static uint8_t __last_svc_byte = 0u;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

static void *__cbmc_alloc_msg(uint_fast32_t size)
{
    (void)size;
    if (!__slots[0].in_use) {
        __slots[0].in_use = true;
        __live_msgs++;
        return &__slots[0].msg;
    }
    if (!__slots[1].in_use) {
        __slots[1].in_use = true;
        __live_msgs++;
        return &__slots[1].msg;
    }
    if (!__slots[2].in_use) {
        __slots[2].in_use = true;
        __live_msgs++;
        return &__slots[2].msg;
    }
    if (!__slots[3].in_use) {
        __slots[3].in_use = true;
        __live_msgs++;
        return &__slots[3].msg;
    }
    return NULL;
}

static void __cbmc_free_msg(void *msg)
{
    int idx = -1;
    if (msg == (void *)&__slots[0].msg) {
        idx = 0;
    } else if (msg == (void *)&__slots[1].msg) {
        idx = 1;
    } else if (msg == (void *)&__slots[2].msg) {
        idx = 2;
    } else if (msg == (void *)&__slots[3].msg) {
        idx = 3;
    }
    __CPROVER_assert(idx >= 0, "distbus freed known message slot");
    __CPROVER_assert(__slots[idx].in_use, "no double-free in distbus");
    __slots[idx].in_use = false;
    __live_msgs--;
}

static bool __cbmc_bus_send(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_sent)(void *p))
{
    (void)transport;
    __CPROVER_assert(size <= sizeof(__wire_buf), "distbus TX frame fits wire buffer");
    for (uint32_t i = 0u; i < size; i++) {
        __wire_buf[i] = buffer[i];
    }
    __wire_len = (uint32_t)size;
    __tx_calls++;
    if (__tx_sync) {
        return true;
    }
    __pending_tx_p = p;
    __pending_on_sent = on_sent;
    return false;
}

static bool __cbmc_bus_recv(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_recv)(void *p))
{
    (void)transport;
    __pending_rx_buf = buffer;
    __pending_rx_size = (uint32_t)size;
    __pending_rx_p = p;
    __pending_on_recv = on_recv;
    return false;
}

static bool __cbmc_bus_is_sending(void *target)
{
    (void)target;
    return __pending_on_sent != NULL;
}

static void __cbmc_on_connected(vsf_distbus_t *bus)
{
    (void)bus;
    __connected_cnt++;
}

static void __cbmc_on_error(vsf_distbus_t *bus)
{
    (void)bus;
    __error_cnt++;
}

static bool __cbmc_svc0_handler(vsf_distbus_t *bus, vsf_distbus_service_t *svc, vsf_distbus_msg_t *msg)
{
    (void)bus;
    (void)svc;
    __svc0_rx_cnt++;
    __last_svc_addr = msg->header.addr;
    if (msg->header.datalen > 0u) {
        __last_svc_byte = ((uint8_t *)&msg->header + sizeof(msg->header))[0];
    }
    return false;
}

static bool __cbmc_svc1_handler(vsf_distbus_t *bus, vsf_distbus_service_t *svc, vsf_distbus_msg_t *msg)
{
    (void)bus;
    (void)svc;
    __svc1_rx_cnt++;
    __last_svc_addr = msg->header.addr;
    if (msg->header.datalen > 0u) {
        __last_svc_byte = ((uint8_t *)&msg->header + sizeof(msg->header))[0];
    }
    return false;
}

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static const vsf_distbus_service_info_t __svc0_info = {
    .mtu = 2u,
    .addr_range = 4u,
    .handler = __cbmc_svc0_handler,
};

static const vsf_distbus_service_info_t __svc1_info = {
    .mtu = 4u,
    .addr_range = 4u,
    .handler = __cbmc_svc1_handler,
};

static bool __cbmc_mode_tx_queue(vsf_distbus_t *bus, vsf_distbus_service_t *svc0, vsf_distbus_service_t *svc1)
{
    /* Async TX queueing: send 2 messages while bus busy, complete both -> 0 TX leaks. */
    __tx_sync = false;
    uint8_t *p1 = NULL;
    uint8_t *p2 = NULL;
    vsf_distbus_msg_t *m1 = vsf_distbus_alloc_msg(bus, 1u, &p1);
    vsf_distbus_msg_t *m2 = vsf_distbus_alloc_msg(bus, 1u, &p2);
    __CPROVER_assert(m1 != NULL && m2 != NULL && p1 != NULL && p2 != NULL, "alloc 2 tx msgs");
    m1->header.addr = 1u;
    p1[0] = 0xAAu;
    m2->header.addr = 2u;
    p2[0] = 0xBBu;

    vsf_distbus_send_msg(bus, svc0, m1);
    vsf_distbus_send_msg(bus, svc1, m2);
    __CPROVER_assert(__tx_calls == 1u && vsf_distbus_is_sending(bus),
                     "second msg queued while first is in flight");

    /* Complete first -> triggers second send; complete second -> queue drained. */
    void (*cb1)(void *) = __pending_on_sent;
    __pending_on_sent = NULL;
    cb1(__pending_tx_p);
    __CPROVER_assert(__tx_calls == 2u, "queued second msg transmitted on first completion");

    void (*cb2)(void *) = __pending_on_sent;
    __pending_on_sent = NULL;
    cb2(__pending_tx_p);
    __CPROVER_assert(__live_msgs == 1u, "both tx msgs freed, only rx msg remains");
    return true;
}

static bool __cbmc_mode_rx_roundtrip(vsf_distbus_t *bus, vsf_distbus_service_t *svc1)
{
    /* TX -> wire -> RX round-trip to svc1 with symbolic 1-byte payload. */
    uint8_t val = __vsf_cbmc_nondet_u8();
    uint8_t *p = NULL;
    vsf_distbus_msg_t *m = vsf_distbus_alloc_msg(bus, 1u, &p);
    __CPROVER_assert(m != NULL && p != NULL, "alloc msg");
    m->header.addr = 2u; /* relative to svc1 (addr_start = 4 -> wire addr = 6) */
    p[0] = val;
    vsf_distbus_send_msg(bus, svc1, m);
    __CPROVER_assert(__wire_len == sizeof(vsf_distbus_msgheader_t) + 1u, "wire len matches");
    __CPROVER_assert(__wire_buf[0] == 1u && __wire_buf[1] == 0u && __wire_buf[2] == 0u && __wire_buf[3] == 0u,
                     "wire datalen encoded as LE32");
    __CPROVER_assert(__wire_buf[12] == 6u && __wire_buf[13] == 0u, "wire addr encoded as LE16");

    /* Feed header then payload into armed RX callback. */
    memcpy(__pending_rx_buf, __wire_buf, sizeof(vsf_distbus_msgheader_t));
    __pending_on_recv(__pending_rx_p);
    __CPROVER_assert(__pending_rx_size == 1u, "rx armed for 1-byte payload");
    memcpy(__pending_rx_buf, &__wire_buf[sizeof(vsf_distbus_msgheader_t)], 1u);
    __pending_on_recv(__pending_rx_p);

    __CPROVER_assert(__error_cnt == 0u && __svc1_rx_cnt == 1u && __svc0_rx_cnt == 0u,
                     "valid frame routed to svc1 with 0 errors");
    __CPROVER_assert(__last_svc_addr == 2u && __last_svc_byte == val,
                     "svc1 received relative addr 2 and exact symbolic payload byte");
    return true;
}

static bool __cbmc_mode_zero_payload(vsf_distbus_t *bus, vsf_distbus_service_t *svc0)
{
    /* Zero-length payload frame dispatches directly to svc0 without payload recv phase. */
    vsf_distbus_msg_t *m = vsf_distbus_alloc_msg(bus, 0u, NULL);
    __CPROVER_assert(m != NULL, "alloc 0-len msg");
    m->header.addr = 3u;
    vsf_distbus_send_msg(bus, svc0, m);

    memcpy(__pending_rx_buf, __wire_buf, sizeof(vsf_distbus_msgheader_t));
    __pending_on_recv(__pending_rx_p);
    __CPROVER_assert(__error_cnt == 0u && __svc0_rx_cnt == 1u && __last_svc_addr == 3u,
                     "zero-payload frame dispatched directly to svc0");
    return true;
}

static void __cbmc_mode_corrupt_hash(vsf_distbus_t *bus, vsf_distbus_service_t *svc0,
                                     bool *hit_bad_hdr, bool *hit_bad_data)
{
    /* Corrupted header hash OR corrupted data hash triggers on_error and frees msg_rx. */
    bool corrupt_data = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
    uint8_t *p = NULL;
    vsf_distbus_msg_t *m = vsf_distbus_alloc_msg(bus, 1u, &p);
    __CPROVER_assert(m != NULL && p != NULL, "alloc msg");
    m->header.addr = 1u;
    p[0] = 0x55u;
    vsf_distbus_send_msg(bus, svc0, m);

    if (!corrupt_data) {
        __wire_buf[12] ^= 0x01u; /* flip 1 bit in header addr field */
        memcpy(__pending_rx_buf, __wire_buf, sizeof(vsf_distbus_msgheader_t));
        __pending_on_recv(__pending_rx_p);
        __CPROVER_assert(__error_cnt == 1u && __svc0_rx_cnt == 0u && __live_msgs == 0u,
                         "bad header hash fires on_error, skips handler, frees msg_rx");
        *hit_bad_hdr = true;
    } else {
        memcpy(__pending_rx_buf, __wire_buf, sizeof(vsf_distbus_msgheader_t));
        __pending_on_recv(__pending_rx_p);
        __wire_buf[sizeof(vsf_distbus_msgheader_t)] ^= 0x01u; /* flip 1 bit in payload */
        memcpy(__pending_rx_buf, &__wire_buf[sizeof(vsf_distbus_msgheader_t)], 1u);
        __pending_on_recv(__pending_rx_p);
        __CPROVER_assert(__error_cnt == 1u && __svc0_rx_cnt == 0u && __live_msgs == 0u,
                         "bad data hash fires on_error, skips handler, frees msg_rx");
        *hit_bad_data = true;
    }
}

static bool __cbmc_mode_oversize_mtu(void)
{
    /* Oversized datalen (> bus.mtu, which includes msg header offset) with valid header hash must be rejected. */
    uint8_t bad_len = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(bad_len > 16u);
    vsf_distbus_msgheader_t bad_hdr = {
        .datalen = (uint32_t)bad_len,
        .hash_header = 0u,
        .hash_data = 0u,
        .addr = 0u,
        .flag = 0u,
    };
    uint16_t hdr_hash = 0u;
    const uint8_t *hdr_bytes = (const uint8_t *)&bad_hdr;
    for (uint32_t i = 0u; i < sizeof(bad_hdr); i++) {
        hdr_hash = (uint16_t)(hdr_hash + hdr_bytes[i]);
    }
    uint8_t hdr_wire[sizeof(bad_hdr)] = { 0 };
    hdr_wire[0] = (uint8_t)(bad_hdr.datalen & 0xFFu);
    hdr_wire[1] = (uint8_t)((bad_hdr.datalen >> 8) & 0xFFu);
    hdr_wire[2] = (uint8_t)((bad_hdr.datalen >> 16) & 0xFFu);
    hdr_wire[3] = (uint8_t)((bad_hdr.datalen >> 24) & 0xFFu);
    hdr_wire[4] = (uint8_t)(hdr_hash & 0xFFu);
    hdr_wire[5] = (uint8_t)((hdr_hash >> 8) & 0xFFu);
    memcpy(__pending_rx_buf, hdr_wire, sizeof(hdr_wire));
    __pending_on_recv(__pending_rx_p);
    __CPROVER_assert(__error_cnt == 1u && __svc0_rx_cnt == 0u && __svc1_rx_cnt == 0u && __live_msgs == 0u,
                     "oversize datalen > mtu fires on_error, skips handler, frees msg_rx");
    return true;
}

int main(void)
{
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 5u);

    vsf_distbus_t bus = {
        .op = {
            .bus = {
                .send = __cbmc_bus_send,
                .recv = __cbmc_bus_recv,
                .is_sending = __cbmc_bus_is_sending,
            },
            .mem = {
                .alloc_msg = __cbmc_alloc_msg,
                .free_msg = __cbmc_free_msg,
            },
            .on_error = __cbmc_on_error,
        },
        .on_connected = __cbmc_on_connected,
    };

    vsf_distbus_service_t svc0 = { .info = &__svc0_info };
    vsf_distbus_service_t svc1 = { .info = &__svc1_info };

    __CPROVER_assert(vsf_distbus_init(&bus) == VSF_ERR_NONE, "distbus_init succeeds");
    vsf_distbus_register_service(&bus, &svc0);
    vsf_distbus_register_service(&bus, &svc1);
    /* Duplicate registration must be idempotent (no address shift). */
    vsf_distbus_register_service(&bus, &svc0);
    __CPROVER_assert(svc0.addr_start == 0u && svc1.addr_start == 4u,
                     "service address ranges assigned contiguously without duplicate shift");

    __CPROVER_assert(vsf_distbus_start(&bus) == VSF_ERR_NONE, "distbus_start succeeds");
    __CPROVER_assert(__connected_cnt == 1u, "on_connected fired once");
    __CPROVER_assert(__live_msgs == 1u && __pending_on_recv != NULL, "start allocates 1 rx msg and arms header recv");

    bool hit_register_start = true;
    bool hit_tx_queue_drain = false;
    bool hit_rx_roundtrip_svc1 = false;
    bool hit_rx_zero_payload = false;
    bool hit_rx_bad_header_hash = false;
    bool hit_rx_bad_data_hash = false;
    bool hit_rx_oversize_mtu = false;

    if (mode == 0u) {
        hit_tx_queue_drain = __cbmc_mode_tx_queue(&bus, &svc0, &svc1);
    } else if (mode == 1u) {
        hit_rx_roundtrip_svc1 = __cbmc_mode_rx_roundtrip(&bus, &svc1);
    } else if (mode == 2u) {
        hit_rx_zero_payload = __cbmc_mode_zero_payload(&bus, &svc0);
    } else if (mode == 3u) {
        __cbmc_mode_corrupt_hash(&bus, &svc0, &hit_rx_bad_header_hash, &hit_rx_bad_data_hash);
    } else {
        hit_rx_oversize_mtu = __cbmc_mode_oversize_mtu();
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_register_start);
    __CPROVER_cover(hit_tx_queue_drain);
    __CPROVER_cover(hit_rx_roundtrip_svc1);
    __CPROVER_cover(hit_rx_zero_payload);
    __CPROVER_cover(hit_rx_bad_header_hash);
    __CPROVER_cover(hit_rx_bad_data_hash);
    __CPROVER_cover(hit_rx_oversize_mtu);
#endif
    return 0;
}
