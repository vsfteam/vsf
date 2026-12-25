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

/*============================ INCLUDES ======================================*/

#include "component/usb/vsf_usb_cfg.h"

#if VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_MIDI == ENABLED && VSF_USBD_CFG_RAW_MODE != ENABLED

#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_MIDI_CLASS_IMPLEMENT

#include "../../vsf_usbd.h"
#include "./vsf_usbd_MIDI.h"

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static vsf_err_t __vk_usbd_midi_ctrl_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_midi_ctrl_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_midi_ctrl_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);

static vsf_err_t __vk_usbd_midi_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_midi_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_midi_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);

static void __vk_usbd_midi_on_out_finish(void *param);
static void __vk_usbd_midi_on_in_finish(void *param);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vk_usbd_class_op_t vk_usbd_midi_control = {
    .request_prepare = __vk_usbd_midi_ctrl_request_prepare,
    .init            = __vk_usbd_midi_ctrl_init,
    .fini            = __vk_usbd_midi_ctrl_fini,
};

const vk_usbd_class_op_t vk_usbd_midi_stream = {
    .request_prepare = __vk_usbd_midi_request_prepare,
    .init            = __vk_usbd_midi_init,
    .fini            = __vk_usbd_midi_fini,
};

/*============================ IMPLEMENTATION ================================*/

uint8_t vk_usbd_midi_cin_payload_len(uint8_t cin)
{
    switch (cin & 0x0Fu) {
    case USB_MIDI_CIN_MISC:
    case USB_MIDI_CIN_CABLE_EVENT:
        return 0u;
    case USB_MIDI_CIN_1BYTE_SYS_COMMON:
    case USB_MIDI_CIN_SINGLE_BYTE:
        return 1u;
    case USB_MIDI_CIN_2BYTE_SYS_COMMON:
    case USB_MIDI_CIN_SYSEX_END_2BYTE:
    case USB_MIDI_CIN_PROGRAM_CHANGE:
    case USB_MIDI_CIN_CHANNEL_PRESSURE:
        return 2u;
    default:
        return 3u;
    }
}

vsf_err_t vk_usbd_midi_encode_packet(
        usb_midi_event_packet_t *pkt, uint8_t cable, uint8_t cin,
        const uint8_t *midi, uint8_t len)
{
    uint8_t expected;

    if ((NULL == pkt) || (cable >= USB_MIDI_MAX_CABLES) || (cin > 0x0Fu)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    expected = vk_usbd_midi_cin_payload_len(cin);
    if (len < expected) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if ((expected > 0u) && (NULL == midi)) {
        return VSF_ERR_INVALID_PTR;
    }

    pkt->header = usb_midi_make_header(cable, cin);
    pkt->midi[0] = (expected > 0u) ? midi[0] : 0u;
    pkt->midi[1] = (expected > 1u) ? midi[1] : 0u;
    pkt->midi[2] = (expected > 2u) ? midi[2] : 0u;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_midi_decode_packet(
        const usb_midi_event_packet_t *pkt, uint8_t *cable_out,
        uint8_t *cin_out, uint8_t midi_out[3], uint8_t *len_out)
{
    uint8_t cin;
    uint8_t cable;
    uint8_t len;

    if (NULL == pkt) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    cable = usb_midi_packet_cable(pkt);
    cin = usb_midi_packet_cin(pkt);
    len = vk_usbd_midi_cin_payload_len(cin);

    if (cable_out != NULL) {
        *cable_out = cable;
    }
    if (cin_out != NULL) {
        *cin_out = cin;
    }
    if (len_out != NULL) {
        *len_out = len;
    }
    if (midi_out != NULL) {
        midi_out[0] = (len > 0u) ? pkt->midi[0] : 0u;
        midi_out[1] = (len > 1u) ? pkt->midi[1] : 0u;
        midi_out[2] = (len > 2u) ? pkt->midi[2] : 0u;
    }
    return VSF_ERR_NONE;
}

uint16_t vk_usbd_midi_parse_packets(
        vk_usbd_midi_t *midi, const uint8_t *buf, uint16_t size)
{
    uint16_t parsed = 0u;
    uint16_t off = 0u;

    if ((NULL == midi) || (NULL == buf) || (size < USB_MIDI_EVENT_PACKET_SIZE)) {
        return 0u;
    }

    while (((uint32_t)off + USB_MIDI_EVENT_PACKET_SIZE) <= (uint32_t)size) {
        usb_midi_event_packet_t pkt;
        pkt.header  = buf[off];
        pkt.midi[0] = buf[off + 1u];
        pkt.midi[1] = buf[off + 2u];
        pkt.midi[2] = buf[off + 3u];
        if (midi->on_packet != NULL) {
            midi->on_packet(midi, &pkt);
        }
        parsed++;
        off = (uint16_t)(off + USB_MIDI_EVENT_PACKET_SIZE);
    }
    return parsed;
}

static vsf_err_t __vk_usbd_midi_arm_out(vk_usbd_midi_t *midi)
{
    vk_usbd_trans_t *trans = &midi->transact_out;
    vsf_protect_t orig;
    vsf_err_t err;

    orig = vsf_protect_int();
    if (!midi->active || (NULL == midi->dev) || (0u == midi->ep_out) ||
        (NULL == midi->rx_buf_ptr) || (midi->rx_buf_size < USB_MIDI_EVENT_PACKET_SIZE)) {
        vsf_unprotect_int(orig);
        return VSF_ERR_NOT_READY;
    }
    if (midi->out_armed) {
        vsf_unprotect_int(orig);
        return VSF_ERR_NONE;
    }

    trans->ep = midi->ep_out;
    trans->buffer = midi->rx_buf_ptr;
    trans->size = midi->rx_buf_size;
    trans->zlp = false;
    trans->notify_eda = false;
    trans->on_finish = __vk_usbd_midi_on_out_finish;
    trans->param = midi;
    midi->out_armed = true;

    err = vk_usbd_ep_recv(midi->dev, trans);
    if (VSF_ERR_NONE != err) {
        if (midi->active && (midi->dev != NULL)) {
            midi->out_armed = false;
        }
        vsf_unprotect_int(orig);
        return VSF_ERR_FAIL;
    }
    vsf_unprotect_int(orig);
    return VSF_ERR_NONE;
}

static uint16_t __vk_usbd_midi_drain_tx_ring(vk_usbd_midi_t *midi)
{
    uint16_t batch = 0u;
    uint16_t max_batch = (uint16_t)(sizeof(midi->tx_stage) / USB_MIDI_EVENT_PACKET_SIZE);

    while ((midi->tx_count > 0u) && (batch < max_batch)) {
        uint16_t ring_off = (uint16_t)(midi->tx_tail * USB_MIDI_EVENT_PACKET_SIZE);
        uint16_t stage_off = (uint16_t)(batch * USB_MIDI_EVENT_PACKET_SIZE);
        midi->tx_stage[stage_off + 0u] = midi->tx_ring_ptr[ring_off + 0u];
        midi->tx_stage[stage_off + 1u] = midi->tx_ring_ptr[ring_off + 1u];
        midi->tx_stage[stage_off + 2u] = midi->tx_ring_ptr[ring_off + 2u];
        midi->tx_stage[stage_off + 3u] = midi->tx_ring_ptr[ring_off + 3u];
        if (++midi->tx_tail >= midi->tx_cap) {
            midi->tx_tail = 0u;
        }
        midi->tx_count--;
        batch++;
    }
    return batch;
}

static vsf_err_t __vk_usbd_midi_submit_stage(vk_usbd_midi_t *midi, uint16_t batch)
{
    vk_usbd_trans_t *trans = &midi->transact_in;

    if (!midi->active || (NULL == midi->dev) || (0u == midi->ep_in) || (0u == batch)) {
        return VSF_ERR_NOT_READY;
    }

    trans->ep = midi->ep_in;
    trans->buffer = midi->tx_stage;
    trans->size = (uint32_t)batch * USB_MIDI_EVENT_PACKET_SIZE;
    trans->zlp = false;
    trans->notify_eda = false;
    trans->on_finish = __vk_usbd_midi_on_in_finish;
    trans->param = midi;
    return vk_usbd_ep_send(midi->dev, trans);
}

vsf_err_t vk_usbd_midi_send_packet(
        vk_usbd_midi_t *midi, const usb_midi_event_packet_t *pkt)
{
    vsf_protect_t orig;
    uint16_t batch;
    uint16_t prev_head;
    uint16_t prev_tail;
    uint16_t prev_count;
    vsf_err_t err = VSF_ERR_NONE;

    if ((NULL == midi) || (NULL == pkt)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    orig = vsf_protect_int();
    if (!midi->active || (NULL == midi->dev) || (0u == midi->ep_in) ||
        (NULL == midi->tx_ring_ptr) || (0u == midi->tx_cap)) {
        vsf_unprotect_int(orig);
        return VSF_ERR_NOT_READY;
    }
    if (midi->tx_count >= midi->tx_cap) {
        vsf_unprotect_int(orig);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    prev_head = midi->tx_head;
    prev_tail = midi->tx_tail;
    prev_count = midi->tx_count;

    uint16_t ring_off = (uint16_t)(midi->tx_head * USB_MIDI_EVENT_PACKET_SIZE);
    midi->tx_ring_ptr[ring_off + 0u] = pkt->header;
    midi->tx_ring_ptr[ring_off + 1u] = pkt->midi[0];
    midi->tx_ring_ptr[ring_off + 2u] = pkt->midi[1];
    midi->tx_ring_ptr[ring_off + 3u] = pkt->midi[2];
    if (++midi->tx_head >= midi->tx_cap) {
        midi->tx_head = 0u;
    }
    midi->tx_count++;

    if (!midi->in_busy) {
        batch = __vk_usbd_midi_drain_tx_ring(midi);
        if (batch > 0u) {
            midi->in_busy = true;
            if (VSF_ERR_NONE != __vk_usbd_midi_submit_stage(midi, batch)) {
                if (!midi->active || (NULL == midi->dev)) {
                    err = VSF_ERR_NOT_READY;
                } else {
                    midi->in_busy = false;
                    midi->tx_head = prev_head;
                    midi->tx_tail = prev_tail;
                    midi->tx_count = prev_count;
                    err = VSF_ERR_FAIL;
                }
            }
        }
    }
    vsf_unprotect_int(orig);
    return err;
}

vsf_err_t vk_usbd_midi_send(
        vk_usbd_midi_t *midi, uint8_t cable, uint8_t cin,
        const uint8_t *data, uint8_t len)
{
    usb_midi_event_packet_t pkt;
    vsf_err_t err = vk_usbd_midi_encode_packet(&pkt, cable, cin, data, len);
    if (VSF_ERR_NONE != err) {
        return err;
    }
    return vk_usbd_midi_send_packet(midi, &pkt);
}

static void __vk_usbd_midi_on_out_finish(void *param)
{
    vk_usbd_midi_t *midi = (vk_usbd_midi_t *)param;
    uint16_t rx_len = 0u;
    const uint8_t *rx_buf = NULL;
    vsf_protect_t orig;

    if (NULL == midi) {
        return;
    }

    orig = vsf_protect_int();
    if (!midi->active || (NULL == midi->dev)) {
        midi->out_armed = false;
        vsf_unprotect_int(orig);
        return;
    }

    midi->out_armed = false;
    if (midi->transact_out.size <= midi->rx_buf_size) {
        rx_len = (uint16_t)(midi->rx_buf_size - midi->transact_out.size);
    }
    rx_buf = midi->rx_buf_ptr;
    vsf_unprotect_int(orig);

    if (rx_len >= USB_MIDI_EVENT_PACKET_SIZE) {
        (void)vk_usbd_midi_parse_packets(midi, rx_buf, rx_len);
    }

    (void)__vk_usbd_midi_arm_out(midi);
}

static void __vk_usbd_midi_on_in_finish(void *param)
{
    vk_usbd_midi_t *midi = (vk_usbd_midi_t *)param;
    vsf_protect_t orig;
    uint16_t batch;
    bool notify_done = false;
    vsf_err_t notify_status = VSF_ERR_NONE;

    if (NULL == midi) {
        return;
    }

    orig = vsf_protect_int();
    if (!midi->active || (NULL == midi->dev)) {
        midi->in_busy = false;
        vsf_unprotect_int(orig);
        return;
    }
    if (midi->tx_count > 0u) {
        uint16_t prev_tail = midi->tx_tail;
        uint16_t prev_count = midi->tx_count;

        batch = __vk_usbd_midi_drain_tx_ring(midi);
        if (batch > 0u) {
            if (VSF_ERR_NONE != __vk_usbd_midi_submit_stage(midi, batch)) {
                if (midi->active && (midi->dev != NULL)) {
                    midi->tx_tail = prev_tail;
                    midi->tx_count = prev_count;
                    midi->in_busy = false;
                    notify_done = true;
                    notify_status = VSF_ERR_FAIL;
                }
            }
        } else {
            midi->in_busy = false;
            notify_done = true;
        }
    } else {
        midi->in_busy = false;
        notify_done = true;
    }
    vsf_unprotect_int(orig);

    if (notify_done && (midi->on_tx_done != NULL)) {
        midi->on_tx_done(midi, notify_status);
    }
}

static vsf_err_t __vk_usbd_midi_ctrl_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    VSF_UNUSED_PARAM(dev);
    VSF_UNUSED_PARAM(ifs);
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_midi_ctrl_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    VSF_UNUSED_PARAM(dev);
    VSF_UNUSED_PARAM(ifs);
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_midi_ctrl_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    VSF_UNUSED_PARAM(ifs);
    struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;
    if ((USB_TYPE_STANDARD == (request->bRequestType & USB_TYPE_MASK)) &&
        (USB_REQ_SET_INTERFACE == request->bRequest) && (0u == request->wValue)) {
        return VSF_ERR_NONE;
    }
    return VSF_ERR_FAIL;
}

static vsf_err_t __vk_usbd_midi_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_midi_t *midi;
    vsf_protect_t orig;

    if ((NULL == dev) || (NULL == ifs) || (NULL == ifs->class_param)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    midi = (vk_usbd_midi_t *)ifs->class_param;
    orig = vsf_protect_int();
    midi->dev = dev;
    midi->ifs = ifs;
    midi->tx_head = 0u;
    midi->tx_tail = 0u;
    midi->tx_count = 0u;
    midi->in_busy = false;
    midi->out_armed = false;

    if ((midi->rx_buffer.buffer != NULL) && (midi->rx_buffer.size >= USB_MIDI_EVENT_PACKET_SIZE)) {
        midi->rx_buf_ptr = midi->rx_buffer.buffer;
        midi->rx_buf_size = (uint16_t)vsf_min(midi->rx_buffer.size, (uint32_t)0xFFFFu);
    } else {
        midi->rx_buf_ptr = midi->default_rx_buf;
        midi->rx_buf_size = (uint16_t)sizeof(midi->default_rx_buf);
    }

    if ((midi->tx_buffer.buffer != NULL) && (midi->tx_buffer.size >= USB_MIDI_EVENT_PACKET_SIZE)) {
        midi->tx_ring_ptr = midi->tx_buffer.buffer;
        midi->tx_cap = (uint16_t)(vsf_min(midi->tx_buffer.size, (uint32_t)0xFFFFu) / USB_MIDI_EVENT_PACKET_SIZE);
    } else {
        midi->tx_ring_ptr = midi->default_tx_buf;
        midi->tx_cap = (uint16_t)(sizeof(midi->default_tx_buf) / USB_MIDI_EVENT_PACKET_SIZE);
    }

    midi->active = true;
    vsf_unprotect_int(orig);
    if (midi->ep_out != 0u) {
        return __vk_usbd_midi_arm_out(midi);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_midi_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_midi_t *midi;
    vsf_protect_t orig;

    VSF_UNUSED_PARAM(dev);
    if ((NULL == ifs) || (NULL == ifs->class_param)) {
        return VSF_ERR_NONE;
    }

    midi = (vk_usbd_midi_t *)ifs->class_param;
    orig = vsf_protect_int();
    midi->active = false;
    midi->in_busy = false;
    midi->out_armed = false;
    midi->tx_head = 0u;
    midi->tx_tail = 0u;
    midi->tx_count = 0u;
    midi->dev = NULL;
    midi->ifs = NULL;
    vsf_unprotect_int(orig);
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_midi_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_midi_t *midi = (vk_usbd_midi_t *)ifs->class_param;
    struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;

    if (USB_TYPE_STANDARD == (request->bRequestType & USB_TYPE_MASK)) {
        if ((USB_REQ_SET_INTERFACE == request->bRequest) && (0u == request->wValue)) {
            if ((midi != NULL) && midi->active && (midi->ep_out != 0u) && !midi->out_armed) {
                (void)__vk_usbd_midi_arm_out(midi);
            }
            return VSF_ERR_NONE;
        }
        if ((USB_REQ_CLEAR_FEATURE == request->bRequest) &&
            (USB_RECIP_ENDPOINT == (request->bRequestType & USB_RECIP_MASK)) &&
            (USB_ENDPOINT_HALT == request->wValue) && (midi != NULL) && midi->active) {
            uint8_t ep = (uint8_t)(request->wIndex & 0xFFu);
            if ((midi->ep_out != 0u) && (ep == (uint8_t)(USB_DIR_OUT | midi->ep_out)) && !midi->out_armed) {
                (void)__vk_usbd_midi_arm_out(midi);
            }
            return VSF_ERR_NONE;
        }
    }
    return VSF_ERR_FAIL;
}

#endif      // VSF_USE_USB_DEVICE && VSF_USBD_USE_MIDI && !VSF_USBD_CFG_RAW_MODE
