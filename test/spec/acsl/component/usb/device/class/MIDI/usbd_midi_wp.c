/* @acsl-json {"unit": "component_usbd_midi", "description": "USB MIDI 1.0 CIN payload table, 4B packet codec, Bulk OUT framing, and TX ring drain WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_USBD_MIDI=1"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/class/MIDI/usbd_midi_contracts.acsl,test/spec/acsl/component/usb/device/class/MIDI/usbd_midi_calls.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["vk_usbd_midi_cin_payload_len", "vk_usbd_midi_encode_packet", "vk_usbd_midi_decode_packet", "vk_usbd_midi_parse_packets", "__vk_usbd_midi_drain_tx_ring"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "midi_cin_program_change_wrong_len", "file": "source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c", "old": "    case USB_MIDI_CIN_PROGRAM_CHANGE:\n    case USB_MIDI_CIN_CHANNEL_PRESSURE:\n        return 2u;", "new": "    case USB_MIDI_CIN_PROGRAM_CHANGE:\n    case USB_MIDI_CIN_CHANNEL_PRESSURE:\n        return 3u;"}, {"name": "midi_parse_oob_step", "file": "source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c", "old": "    while (((uint32_t)off + USB_MIDI_EVENT_PACKET_SIZE) <= (uint32_t)size) {", "new": "    while ((uint32_t)off < (uint32_t)size) {"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/MIDI/vsf_usbd_MIDI.h"

/*@ assigns \nothing;
    ensures \result == 0;
*/
vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

/*@ assigns \nothing;
    ensures \result == state;
*/
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

/*@ requires dev == \null || \valid(dev);
    requires trans == \null || \valid(trans);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    return VSF_ERR_NONE;
}

/*@ requires dev == \null || \valid(dev);
    requires trans == \null || \valid(trans);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    return VSF_ERR_NONE;
}

/*@ requires midi == \null || \valid_read(midi);
    requires pkt == \null || \valid_read(pkt);
    assigns \nothing;
*/
void usbd_midi_wp_on_packet(vk_usbd_midi_t *midi, const usb_midi_event_packet_t *pkt)
{
    (void)midi;
    (void)pkt;
}

#include "component/usb/device/class/MIDI/vsf_usbd_MIDI.c"
