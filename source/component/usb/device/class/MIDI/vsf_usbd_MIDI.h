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

#ifndef __VSF_USBD_MIDI_H__
#define __VSF_USBD_MIDI_H__

/*============================ INCLUDES ======================================*/

#include "component/usb/vsf_usb_cfg.h"

#if VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_MIDI == ENABLED

#include "../../../common/class/MIDI/vsf_usb_MIDI.h"
#include "./vsf_usbd_MIDI_desc.h"

#if     defined(__VSF_USBD_MIDI_CLASS_IMPLEMENT)
#   undef __VSF_USBD_MIDI_CLASS_IMPLEMENT
#   define __VSF_CLASS_IMPLEMENT__
#elif   defined(__VSF_USBD_MIDI_CLASS_INHERIT__)
#   undef __VSF_USBD_MIDI_CLASS_INHERIT__
#   define __VSF_CLASS_INHERIT__
#endif
#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_USBD_MIDI_CFG_MAX_PKT_SIZE
#   define VSF_USBD_MIDI_CFG_MAX_PKT_SIZE       64u
#endif

#ifndef VSF_USBD_MIDI_CFG_DEFAULT_RX_SIZE
#   define VSF_USBD_MIDI_CFG_DEFAULT_RX_SIZE    64u
#endif

#ifndef VSF_USBD_MIDI_CFG_DEFAULT_TX_SIZE
#   define VSF_USBD_MIDI_CFG_DEFAULT_TX_SIZE    64u
#endif

#define USB_MIDI_IFS_NUM                        2u

#define USB_MIDI_PARAM(__IN_EP, __OUT_EP, __RX_BUFF, __RX_BUFF_SIZE,            \
                       __TX_BUFF, __TX_BUFF_SIZE, __ON_PACKET)                  \
            .ep_out             = (__OUT_EP),                                   \
            .ep_in              = (__IN_EP),                                    \
            .rx_buffer.buffer   = (__RX_BUFF),                                  \
            .rx_buffer.size     = (__RX_BUFF_SIZE),                             \
            .tx_buffer.buffer   = (__TX_BUFF),                                  \
            .tx_buffer.size     = (__TX_BUFF_SIZE),                             \
            .on_packet          = (__ON_PACKET),

#define USB_MIDI_IFS_CONTROL(__MIDI_PARAM)                                      \
            USB_IFS(&vk_usbd_midi_control, &(__MIDI_PARAM))
#define USB_MIDI_IFS_STREAM(__MIDI_PARAM)                                       \
            USB_IFS(&vk_usbd_midi_stream, &(__MIDI_PARAM))
#define USB_MIDI_IFS(__MIDI_PARAM)                                              \
            USB_MIDI_IFS_CONTROL(__MIDI_PARAM)                                  \
            USB_MIDI_IFS_STREAM(__MIDI_PARAM)

#define __usbd_midi_desc(__name, __ifs_start, __i_func,                         \
                         __in_ep, __out_ep, __ep_size)                          \
            USB_DESC_MIDI((__ifs_start), 4u + (__i_func), (__in_ep),            \
                          (__out_ep), (__ep_size))

#define __usbd_midi_desc_iad(__name, __ifs_start, __i_func,                     \
                             __in_ep, __out_ep, __ep_size)                      \
            USB_DESC_MIDI_IAD((__ifs_start), 4u + (__i_func), (__in_ep),        \
                              (__out_ep), (__ep_size))

#define __usbd_midi_func(__name, __func_id, __in_ep, __out_ep,                  \
                         __ep_size, __on_packet)                                \
            uint8_t __##__name##_MIDI##__func_id##_rx_buf[__ep_size];           \
            uint8_t __##__name##_MIDI##__func_id##_tx_buf[__ep_size];           \
            vk_usbd_midi_t __##__name##_MIDI##__func_id = {                     \
                USB_MIDI_PARAM((__in_ep), (__out_ep),                           \
                    __##__name##_MIDI##__func_id##_rx_buf, (__ep_size),         \
                    __##__name##_MIDI##__func_id##_tx_buf, (__ep_size),         \
                    (__on_packet))                                              \
            };

#define __usbd_midi_ifs(__name, __func_id)                                      \
            USB_MIDI_IFS(__##__name##_MIDI##__func_id)

#define usbd_midi_desc(__name, __ifs_start, __i_func,                           \
                       __in_ep, __out_ep, __ep_size)                            \
            __usbd_midi_desc(__name, (__ifs_start), (__i_func),                 \
                             (__in_ep), (__out_ep), (__ep_size))
#define usbd_midi_desc_iad(__name, __ifs_start, __i_func,                       \
                           __in_ep, __out_ep, __ep_size)                        \
            __usbd_midi_desc_iad(__name, (__ifs_start), (__i_func),             \
                                 (__in_ep), (__out_ep), (__ep_size))
#define usbd_midi_func(__name, __func_id, __in_ep, __out_ep,                    \
                       __ep_size, __on_packet)                                  \
            __usbd_midi_func(__name, __func_id, (__in_ep), (__out_ep),          \
                             (__ep_size), (__on_packet))
#define usbd_midi_ifs(__name, __func_id)                                        \
            __usbd_midi_ifs(__name, __func_id)

#define vk_usbd_midi                            vk_usbd_midi_stream

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

vsf_class(vk_usbd_midi_t) {

    public_member(
        uint8_t ep_out;
        uint8_t ep_in;
        vsf_mem_t rx_buffer;
        vsf_mem_t tx_buffer;
        void (*on_packet)(vk_usbd_midi_t *midi, const usb_midi_event_packet_t *pkt);
        void (*on_tx_done)(vk_usbd_midi_t *midi, vsf_err_t status);
        void *user_data;
    )

    private_member(
        uint8_t *rx_buf_ptr;
        uint16_t rx_buf_size;
        uint8_t *tx_ring_ptr;
        uint16_t tx_cap;
        uint16_t tx_head;
        uint16_t tx_tail;
        uint16_t tx_count;

        bool active;
        bool in_busy;
        bool out_armed;

        uint8_t tx_stage[VSF_USBD_MIDI_CFG_MAX_PKT_SIZE];
        uint8_t default_rx_buf[VSF_USBD_MIDI_CFG_DEFAULT_RX_SIZE];
        uint8_t default_tx_buf[VSF_USBD_MIDI_CFG_DEFAULT_TX_SIZE];

        vk_usbd_trans_t transact_in;
        vk_usbd_trans_t transact_out;
        vk_usbd_dev_t *dev;
        vk_usbd_ifs_t *ifs;
    )
};

/*============================ GLOBAL VARIABLES ==============================*/

extern const vk_usbd_class_op_t vk_usbd_midi_control;
extern const vk_usbd_class_op_t vk_usbd_midi_stream;

/*============================ PROTOTYPES ====================================*/

extern uint8_t vk_usbd_midi_cin_payload_len(uint8_t cin);
extern vsf_err_t vk_usbd_midi_encode_packet(
        usb_midi_event_packet_t *pkt, uint8_t cable, uint8_t cin,
        const uint8_t *midi, uint8_t len);
extern vsf_err_t vk_usbd_midi_decode_packet(
        const usb_midi_event_packet_t *pkt, uint8_t *cable_out,
        uint8_t *cin_out, uint8_t midi_out[3], uint8_t *len_out);
extern uint16_t vk_usbd_midi_parse_packets(
        vk_usbd_midi_t *midi, const uint8_t *buf, uint16_t size);
extern vsf_err_t vk_usbd_midi_send_packet(
        vk_usbd_midi_t *midi, const usb_midi_event_packet_t *pkt);
extern vsf_err_t vk_usbd_midi_send(
        vk_usbd_midi_t *midi, uint8_t cable, uint8_t cin,
        const uint8_t *data, uint8_t len);

#ifdef __cplusplus
}
#endif

#endif      // VSF_USE_USB_DEVICE && VSF_USBD_USE_MIDI
#endif      // __VSF_USBD_MIDI_H__
