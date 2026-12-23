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

#ifndef __VSF_USB_MIDI_H__
#define __VSF_USB_MIDI_H__

/*============================ INCLUDES ======================================*/

#include "component/usb/vsf_usb_cfg.h"

#if     ((VSF_USE_USB_DEVICE == ENABLED) && (VSF_USBD_USE_MIDI == ENABLED))     \
    ||  ((VSF_USE_USB_HOST == ENABLED) && (VSF_USBH_USE_MIDI == ENABLED))

#include "utilities/vsf_utilities.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define USB_MIDI_EVENT_PACKET_SIZE          4u
#define USB_MIDI_MAX_CABLES                 16u
#define USB_MIDI_MAX_PAYLOAD_LEN            3u

#define USB_AUDIO_SUBCLASS_AUDIOCONTROL     0x01u
#define USB_AUDIO_SUBCLASS_MIDISTREAMING    0x03u

#define USB_AUDIO_CS_AC_HEADER              0x01u

#define USB_MIDI_CS_MS_HEADER               0x01u
#define USB_MIDI_CS_IN_JACK                 0x02u
#define USB_MIDI_CS_OUT_JACK                0x03u
#define USB_MIDI_CS_ELEMENT                 0x04u

#define USB_MIDI_JACK_EMBEDDED              0x01u
#define USB_MIDI_JACK_EXTERNAL              0x02u

#define USB_MIDI_CS_EP_MS_GENERAL           0x01u

/*============================ MACROFIED FUNCTIONS ===========================*/

#define usb_midi_make_header(__cable, __cin)                                    \
    ((uint8_t)(((((uint8_t)(__cable)) & 0x0Fu) << 4) | (((uint8_t)(__cin)) & 0x0Fu)))

#define usb_midi_packet_cable(__pkt)                                            \
    ((uint8_t)(((__pkt)->header >> 4) & 0x0Fu))

#define usb_midi_packet_cin(__pkt)                                              \
    ((uint8_t)((__pkt)->header & 0x0Fu))

/*============================ TYPES =========================================*/

typedef enum usb_midi_cin_t {
    USB_MIDI_CIN_MISC               = 0x0u,
    USB_MIDI_CIN_CABLE_EVENT        = 0x1u,
    USB_MIDI_CIN_2BYTE_SYS_COMMON   = 0x2u,
    USB_MIDI_CIN_3BYTE_SYS_COMMON   = 0x3u,
    USB_MIDI_CIN_SYSEX_START_CONT   = 0x4u,
    USB_MIDI_CIN_1BYTE_SYS_COMMON   = 0x5u,
    USB_MIDI_CIN_SYSEX_END_2BYTE    = 0x6u,
    USB_MIDI_CIN_SYSEX_END_3BYTE    = 0x7u,
    USB_MIDI_CIN_NOTE_OFF           = 0x8u,
    USB_MIDI_CIN_NOTE_ON            = 0x9u,
    USB_MIDI_CIN_POLY_KEYPRESS      = 0xAu,
    USB_MIDI_CIN_CONTROL_CHANGE     = 0xBu,
    USB_MIDI_CIN_PROGRAM_CHANGE     = 0xCu,
    USB_MIDI_CIN_CHANNEL_PRESSURE   = 0xDu,
    USB_MIDI_CIN_PITCH_BEND         = 0xEu,
    USB_MIDI_CIN_SINGLE_BYTE        = 0xFu,
} usb_midi_cin_t;

typedef struct usb_midi_event_packet_t {
    uint8_t header;
    uint8_t midi[3];
} VSF_CAL_PACKED usb_midi_event_packet_t;

typedef struct usb_midi_ms_header_desc_t {
    uint8_t  bLength;
    uint8_t  bDescriptorType;
    uint8_t  bDescriptorSubtype;
    uint16_t bcdMSC;
    uint16_t wTotalLength;
} VSF_CAL_PACKED usb_midi_ms_header_desc_t;

typedef struct usb_midi_in_jack_desc_t {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bDescriptorSubtype;
    uint8_t bJackType;
    uint8_t bJackID;
    uint8_t iJack;
} VSF_CAL_PACKED usb_midi_in_jack_desc_t;

typedef struct usb_midi_out_jack_desc_t {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bDescriptorSubtype;
    uint8_t bJackType;
    uint8_t bJackID;
    uint8_t bNrInputPins;
    uint8_t baSourceID[1];
    uint8_t baSourcePin[1];
    uint8_t iJack;
} VSF_CAL_PACKED usb_midi_out_jack_desc_t;

typedef struct usb_midi_cs_ep_desc_t {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bDescriptorSubtype;
    uint8_t bNumEmbMIDIJack;
    uint8_t baAssocJackID[1];
} VSF_CAL_PACKED usb_midi_cs_ep_desc_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif      // (VSF_USE_USB_DEVICE && VSF_USBD_USE_MIDI) || (VSF_USE_USB_HOST && VSF_USBH_USE_MIDI)
#endif      // __VSF_USB_MIDI_H__
