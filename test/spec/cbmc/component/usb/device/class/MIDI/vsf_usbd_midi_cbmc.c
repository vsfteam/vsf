/* @cbmc-json {"name": "vsf_usbd_midi", "group": "component", "sources": ["source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_USBD_MIDI=1", "-DVSF_USBD_MIDI_CFG_MAX_PKT_SIZE=4u", "-DVSF_USBD_MIDI_CFG_DEFAULT_RX_SIZE=8u", "-DVSF_USBD_MIDI_CFG_DEFAULT_TX_SIZE=4u", "-std=gnu11"], "unwind": 4, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/device/class/MIDI/vsf_usbd_MIDI.c:
 * verifies 4-byte USB-MIDI Event Packet framing (CIN 0x0..0xF encode/decode),
 * untrusted Bulk OUT buffer parsing 0-OOB bounds, and TX ring / lifecycle invariants. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_USBD_CLASS_INHERIT__
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/MIDI/vsf_usbd_MIDI.h"

/* Minimal hardware/USBD stubs required by real vsf_usbd_MIDI.c. */
static uint32_t __cbmc_send_calls = 0u;
static uint32_t __cbmc_recv_calls = 0u;
static vk_usbd_trans_t *__cbmc_last_in_trans = NULL;
static vk_usbd_trans_t *__cbmc_last_out_trans = NULL;
static bool __cbmc_fail_next_send = false;
static bool __cbmc_fail_next_recv = false;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    __CPROVER_assert(dev != NULL, "ep_recv dev non-null");
    __CPROVER_assert(trans != NULL, "ep_recv trans non-null");
    __CPROVER_assert(trans->buffer != NULL, "ep_recv buffer non-null");
    __CPROVER_assert(trans->size >= USB_MIDI_EVENT_PACKET_SIZE, "ep_recv size >= 4");
    if (__cbmc_fail_next_recv) {
        __cbmc_fail_next_recv = false;
        return VSF_ERR_FAIL;
    }
    __cbmc_recv_calls++;
    __cbmc_last_out_trans = trans;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    __CPROVER_assert(dev != NULL, "ep_send dev non-null");
    __CPROVER_assert(trans != NULL, "ep_send trans non-null");
    __CPROVER_assert(trans->buffer != NULL, "ep_send buffer non-null");
    __CPROVER_assert(trans->size >= USB_MIDI_EVENT_PACKET_SIZE, "ep_send size >= 4");
    __CPROVER_assert((trans->size % USB_MIDI_EVENT_PACKET_SIZE) == 0u, "ep_send 4B aligned");
    if (__cbmc_fail_next_send) {
        __cbmc_fail_next_send = false;
        return VSF_ERR_FAIL;
    }
    __cbmc_send_calls++;
    __cbmc_last_in_trans = trans;
    return VSF_ERR_NONE;
}

static uint8_t __midi_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint16_t __midi_nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint8_t __midi_spec_cin_len(uint8_t cin)
{
    switch (cin & 0x0Fu) {
    case 0x0u:
    case 0x1u:
        return 0u;
    case 0x5u:
    case 0xFu:
        return 1u;
    case 0x2u:
    case 0x6u:
    case 0xCu:
    case 0xDu:
        return 2u;
    default:
        return 3u;
    }
}

static uint32_t __cbmc_parsed_seen = 0u;
static const uint8_t *__cbmc_parse_src = NULL;
static uint16_t __cbmc_parse_src_size = 0u;

static void __cbmc_on_packet(vk_usbd_midi_t *midi, const usb_midi_event_packet_t *pkt)
{
    (void)midi;
    __CPROVER_assert(pkt != NULL, "callback packet non-null");
    uint32_t off = __cbmc_parsed_seen * USB_MIDI_EVENT_PACKET_SIZE;
    __CPROVER_assert(off + USB_MIDI_EVENT_PACKET_SIZE <= (uint32_t)__cbmc_parse_src_size,
                     "callback packet strictly within rx buffer");
    __CPROVER_assert(pkt->header == __cbmc_parse_src[off], "packet header matches rx[off]");
    __cbmc_parsed_seen++;
}

enum {
    CBMC_RX_BUF_SIZE = 8,
    CBMC_TX_BUF_SIZE = 4,
};

static void __cbmc_verify_codec(void)
{
    uint8_t raw_cin = __midi_nondet_u8();
    uint8_t plen = vk_usbd_midi_cin_payload_len(raw_cin);
    __CPROVER_assert(plen == __midi_spec_cin_len(raw_cin), "CIN payload length matches MIDI 1.0 Table 4-1");
    __CPROVER_assert(plen <= 3u, "CIN payload length bounded <= 3");

    uint8_t cable = __midi_nondet_u8();
    uint8_t cin = __midi_nondet_u8();
    uint8_t len = __midi_nondet_u8();
    uint8_t payload[3];
    __CPROVER_havoc_object(&payload);

    usb_midi_event_packet_t pkt;
    memset(&pkt, 0xAA, sizeof(pkt));
    vsf_err_t err = vk_usbd_midi_encode_packet(&pkt, cable, cin, payload, len);
    uint8_t expected = __midi_spec_cin_len(cin);
    if ((cable >= USB_MIDI_MAX_CABLES) || (cin > 0x0Fu) || (len < expected)) {
        __CPROVER_assert(err == VSF_ERR_INVALID_PARAMETER, "invalid encode arguments rejected");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "valid encode succeeds");
        __CPROVER_assert(usb_midi_packet_cable(&pkt) == cable, "encoded cable preserved");
        __CPROVER_assert(usb_midi_packet_cin(&pkt) == cin, "encoded cin preserved");

        uint8_t dec_cable = 0u, dec_cin = 0u, dec_len = 0u;
        uint8_t dec_midi[3] = { 0u, 0u, 0u };
        vsf_err_t derr = vk_usbd_midi_decode_packet(&pkt, &dec_cable, &dec_cin, dec_midi, &dec_len);
        __CPROVER_assert(derr == VSF_ERR_NONE, "decode succeeds");
        __CPROVER_assert(dec_cable == cable, "round-trip cable matches");
        __CPROVER_assert(dec_cin == cin, "round-trip cin matches");
        __CPROVER_assert(dec_len == expected, "round-trip len matches");
        __CPROVER_assert(expected > 0u ? (dec_midi[0] == payload[0]) : (pkt.midi[0] == 0u), "midi[0] valid");
        __CPROVER_assert(expected > 1u ? (dec_midi[1] == payload[1]) : (pkt.midi[1] == 0u), "midi[1] valid");
        __CPROVER_assert(expected > 2u ? (dec_midi[2] == payload[2]) : (pkt.midi[2] == 0u), "midi[2] valid");
    }
    __CPROVER_assert(vk_usbd_midi_encode_packet(NULL, 0u, 0x9u, payload, 3u) == VSF_ERR_INVALID_PARAMETER,
                     "null pkt rejected");
    __CPROVER_assert(vk_usbd_midi_encode_packet(&pkt, 0u, 0x9u, NULL, 3u) == VSF_ERR_INVALID_PTR,
                     "null payload for non-zero CIN rejected");
    __CPROVER_assert(vk_usbd_midi_decode_packet(NULL, NULL, NULL, NULL, NULL) == VSF_ERR_INVALID_PARAMETER,
                     "null decode pkt rejected");
}

static void __cbmc_verify_parse(void)
{
    uint8_t buf[CBMC_RX_BUF_SIZE];
    __CPROVER_havoc_object(&buf);
    uint16_t size = __midi_nondet_u16();
    __CPROVER_assume(size <= CBMC_RX_BUF_SIZE);

    vk_usbd_midi_t midi;
    memset(&midi, 0, sizeof(midi));
    midi.on_packet = __cbmc_on_packet;

    __cbmc_parsed_seen = 0u;
    __cbmc_parse_src = buf;
    __cbmc_parse_src_size = size;
    uint16_t parsed = vk_usbd_midi_parse_packets(&midi, buf, size);
    __CPROVER_assert(parsed == (uint16_t)(size / USB_MIDI_EVENT_PACKET_SIZE),
                     "parsed count equals size / 4");
    __CPROVER_assert(__cbmc_parsed_seen == parsed, "callback invoked exact parsed times");
    __CPROVER_assert(vk_usbd_midi_parse_packets(&midi, NULL, 8u) == 0u, "null rx buffer returns 0");
}

static void __cbmc_verify_tx_ring(void)
{
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ifs;
    vk_usbd_midi_t midi;
    memset(&dev, 0, sizeof(dev));
    memset(&ifs, 0, sizeof(ifs));
    memset(&midi, 0, sizeof(midi));
    uint8_t rx_buf[CBMC_RX_BUF_SIZE] = {0};
    uint8_t tx_buf[CBMC_TX_BUF_SIZE] = {0};

    midi.ep_in = 1u;
    midi.rx_buffer.buffer = rx_buf;
    midi.rx_buffer.size = sizeof(rx_buf);
    midi.tx_buffer.buffer = tx_buf;
    midi.tx_buffer.size = sizeof(tx_buf);
    ifs.class_op = &vk_usbd_midi_stream;
    ifs.class_param = &midi;

    __CPROVER_assert(vk_usbd_midi_stream.init(&dev, &ifs) == VSF_ERR_NONE, "stream init ok");

    uint8_t msg[3] = { 0x90u, 0x3Cu, 0x64u };
    __CPROVER_assert(vk_usbd_midi_send(&midi, 0u, USB_MIDI_CIN_NOTE_ON, msg, 3u) == VSF_ERR_NONE, "send 1 ok");
    __CPROVER_assert(__cbmc_send_calls == 1u, "first send armed IN");
    __CPROVER_assert(vk_usbd_midi_send(&midi, 0u, USB_MIDI_CIN_NOTE_ON, msg, 3u) == VSF_ERR_NONE, "send 2 queued");
    __CPROVER_assert(vk_usbd_midi_send(&midi, 0u, USB_MIDI_CIN_NOTE_ON, msg, 3u) == VSF_ERR_NOT_ENOUGH_RESOURCES,
                     "tx ring full rejected cleanly");

    __cbmc_last_in_trans->on_finish(__cbmc_last_in_trans->param);
    __CPROVER_assert(__cbmc_send_calls == 2u, "IN completion drained queued packet");
}

static void __cbmc_verify_out_and_fini(void)
{
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ifs;
    vk_usbd_midi_t midi;
    memset(&dev, 0, sizeof(dev));
    memset(&ifs, 0, sizeof(ifs));
    memset(&midi, 0, sizeof(midi));
    uint8_t rx_buf[CBMC_RX_BUF_SIZE] = { 0x09u, 0x90u, 0x3Cu, 0x64u, 0x08u, 0x80u, 0x3Cu, 0x00u };

    midi.ep_in = 1u;
    midi.ep_out = 1u;
    midi.rx_buffer.buffer = rx_buf;
    midi.rx_buffer.size = sizeof(rx_buf);
    midi.on_packet = __cbmc_on_packet;
    ifs.class_op = &vk_usbd_midi_stream;
    ifs.class_param = &midi;

    __CPROVER_assert(vk_usbd_midi_control.init != NULL, "ctrl init non-null");
    __CPROVER_assert(vk_usbd_midi_control.fini != NULL, "ctrl fini non-null");
    __CPROVER_assert(vk_usbd_midi_control.request_prepare != NULL, "ctrl req non-null");
    __CPROVER_assert(vk_usbd_midi_stream.init(&dev, &ifs) == VSF_ERR_NONE, "stream init ok");
    __CPROVER_assert(__cbmc_recv_calls == 1u, "OUT endpoint armed on init");
    __CPROVER_assert(__cbmc_last_out_trans != NULL, "OUT trans recorded");

    uint16_t rx_rem = __midi_nondet_u16();
    __CPROVER_assume((rx_rem == 4u) || (rx_rem == CBMC_RX_BUF_SIZE));
    __cbmc_parsed_seen = 0u;
    __cbmc_parse_src = rx_buf;
    __cbmc_parse_src_size = (uint16_t)(CBMC_RX_BUF_SIZE - rx_rem);
    __cbmc_last_out_trans->size = rx_rem;
    __cbmc_last_out_trans->on_finish(__cbmc_last_out_trans->param);
    __CPROVER_assert(__cbmc_recv_calls == 2u, "OUT endpoint re-armed after completion");

    __CPROVER_assert(vk_usbd_midi_stream.fini(&dev, &ifs) == VSF_ERR_NONE, "stream fini ok");

    usb_midi_event_packet_t pkt = { .header = 0x09u, .midi = { 0x90u, 0x3Cu, 0x64u } };
    __CPROVER_assert(vk_usbd_midi_send_packet(&midi, &pkt) == VSF_ERR_NOT_READY,
                     "send rejected after fini");
}

int main(void)
{
    uint8_t scenario = __midi_nondet_u8();
    __CPROVER_assume(scenario <= 3u);

    if (scenario == 0u) {
        __cbmc_verify_codec();
    } else if (scenario == 1u) {
        __cbmc_verify_parse();
    } else if (scenario == 2u) {
        __cbmc_verify_tx_ring();
    } else {
        __cbmc_verify_out_and_fini();
    }
    return 0;
}
