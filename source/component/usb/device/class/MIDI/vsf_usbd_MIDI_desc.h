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

#ifndef __VSF_USBD_MIDI_DESC_H__
#define __VSF_USBD_MIDI_DESC_H__

#ifdef __cplusplus
extern "C" {
#endif

/*============================ INCLUDES ======================================*/
/*============================ MACROS ========================================*/

#define USB_MIDI_CS_AC_HEADER_LEN               9u
#define USB_MIDI_CS_MS_HEADER_LEN               7u
#define USB_MIDI_IN_JACK_LEN                    6u
#define USB_MIDI_OUT_JACK_LEN                   9u
#define USB_MIDI_CS_EP_LEN                      5u

#define USB_MIDI_CS_MS_TOTAL_LEN                                                \
            (   USB_MIDI_CS_MS_HEADER_LEN                                       \
            +   2u * USB_MIDI_IN_JACK_LEN                                       \
            +   2u * USB_MIDI_OUT_JACK_LEN)

#define USB_DESC_MIDI_EP(__EP_ADDR, __EP_SIZE)                                  \
            USB_DT_ENDPOINT_AUDIO_SIZE,                                         \
            USB_DT_ENDPOINT,                                                    \
            (__EP_ADDR),                        /* bEndpointAddress */          \
            USB_ENDPOINT_XFER_BULK,             /* bmAttributes: Bulk */        \
            USB_DESC_WORD(__EP_SIZE),           /* wMaxPacketSize */            \
            0x00u,                              /* bInterval */                 \
            0x00u,                              /* bRefresh */                  \
            0x00u,                              /* bSynchAddress */

// Standard USB-IF MIDI 1.0 AudioControl + MIDIStreaming 1x1 descriptor block:
//   __IFS_START + 0: AudioControl interface (0 endpoints)
//   __IFS_START + 1: MIDIStreaming interface (Bulk OUT + Bulk IN)
#define USB_DESC_MIDI(__IFS_START, __I_FUNC, __IN_EP, __OUT_EP, __EP_SIZE)      \
            USB_DESC_IFS((__IFS_START), 0u, 0u, USB_CLASS_AUDIO,                \
                         USB_AUDIO_SUBCLASS_AUDIOCONTROL, 0x00u, (__I_FUNC))    \
            USB_MIDI_CS_AC_HEADER_LEN,          /* bLength */                   \
            USB_DT_CS_INTERFACE,                /* bDescriptorType */           \
            USB_AUDIO_CS_AC_HEADER,             /* bDescriptorSubtype */        \
            USB_DESC_WORD(0x0100u),             /* bcdADC 1.00 */               \
            USB_DESC_WORD(USB_MIDI_CS_AC_HEADER_LEN), /* wTotalLength */        \
            0x01u,                              /* bInCollection */             \
            (uint8_t)((__IFS_START) + 1u),      /* baInterfaceNr[0] */          \
            USB_DESC_IFS((uint8_t)((__IFS_START) + 1u), 0u, 2u, USB_CLASS_AUDIO,\
                         USB_AUDIO_SUBCLASS_MIDISTREAMING, 0x00u, (__I_FUNC))   \
            USB_MIDI_CS_MS_HEADER_LEN,          /* bLength */                   \
            USB_DT_CS_INTERFACE,                /* bDescriptorType */           \
            USB_MIDI_CS_MS_HEADER,              /* bDescriptorSubtype */        \
            USB_DESC_WORD(0x0100u),             /* bcdMSC 1.00 */               \
            USB_DESC_WORD(USB_MIDI_CS_MS_TOTAL_LEN), /* wTotalLength */         \
            /* MIDI IN Jack 1: Embedded */                                      \
            USB_MIDI_IN_JACK_LEN,               /* bLength */                   \
            USB_DT_CS_INTERFACE,                /* bDescriptorType */           \
            USB_MIDI_CS_IN_JACK,                /* bDescriptorSubtype */        \
            USB_MIDI_JACK_EMBEDDED,             /* bJackType */                 \
            0x01u,                              /* bJackID */                   \
            0x00u,                              /* iJack */                     \
            /* MIDI IN Jack 2: External */                                      \
            USB_MIDI_IN_JACK_LEN,               /* bLength */                   \
            USB_DT_CS_INTERFACE,                /* bDescriptorType */           \
            USB_MIDI_CS_IN_JACK,                /* bDescriptorSubtype */        \
            USB_MIDI_JACK_EXTERNAL,             /* bJackType */                 \
            0x02u,                              /* bJackID */                   \
            0x00u,                              /* iJack */                     \
            /* MIDI OUT Jack 3: Embedded (source = Jack 2) */                   \
            USB_MIDI_OUT_JACK_LEN,              /* bLength */                   \
            USB_DT_CS_INTERFACE,                /* bDescriptorType */           \
            USB_MIDI_CS_OUT_JACK,               /* bDescriptorSubtype */        \
            USB_MIDI_JACK_EMBEDDED,             /* bJackType */                 \
            0x03u,                              /* bJackID */                   \
            0x01u,                              /* bNrInputPins */              \
            0x02u,                              /* baSourceID[0] */             \
            0x01u,                              /* baSourcePin[0] */            \
            0x00u,                              /* iJack */                     \
            /* MIDI OUT Jack 4: External (source = Jack 1) */                   \
            USB_MIDI_OUT_JACK_LEN,              /* bLength */                   \
            USB_DT_CS_INTERFACE,                /* bDescriptorType */           \
            USB_MIDI_CS_OUT_JACK,               /* bDescriptorSubtype */        \
            USB_MIDI_JACK_EXTERNAL,             /* bJackType */                 \
            0x04u,                              /* bJackID */                   \
            0x01u,                              /* bNrInputPins */              \
            0x01u,                              /* baSourceID[0] */             \
            0x01u,                              /* baSourcePin[0] */            \
            0x00u,                              /* iJack */                     \
            /* Bulk OUT Endpoint + CS Endpoint */                               \
            USB_DESC_MIDI_EP(USB_DIR_OUT | (__OUT_EP), (__EP_SIZE))             \
            USB_MIDI_CS_EP_LEN,                 /* bLength */                   \
            USB_DT_CS_ENDPOINT,                 /* bDescriptorType */           \
            USB_MIDI_CS_EP_MS_GENERAL,          /* bDescriptorSubtype */        \
            0x01u,                              /* bNumEmbMIDIJack */           \
            0x01u,                              /* baAssocJackID[0] */          \
            /* Bulk IN Endpoint + CS Endpoint */                                \
            USB_DESC_MIDI_EP(USB_DIR_IN | (__IN_EP), (__EP_SIZE))               \
            USB_MIDI_CS_EP_LEN,                 /* bLength */                   \
            USB_DT_CS_ENDPOINT,                 /* bDescriptorType */           \
            USB_MIDI_CS_EP_MS_GENERAL,          /* bDescriptorSubtype */        \
            0x01u,                              /* bNumEmbMIDIJack */           \
            0x03u,                              /* baAssocJackID[0] */

#define USB_DESC_MIDI_LEN                                                       \
            (   USB_DT_INTERFACE_SIZE + USB_MIDI_CS_AC_HEADER_LEN               \
            +   USB_DT_INTERFACE_SIZE + USB_MIDI_CS_MS_TOTAL_LEN                \
            +   2u * (USB_DT_ENDPOINT_AUDIO_SIZE + USB_MIDI_CS_EP_LEN))

#define USB_DESC_MIDI_IAD(__IFS_START, __I_FUNC, __IN_EP, __OUT_EP, __EP_SIZE)  \
            USB_DESC_IAD((__IFS_START), 2u, USB_CLASS_AUDIO,                    \
                         USB_AUDIO_SUBCLASS_MIDISTREAMING, 0x00u, (__I_FUNC))   \
            USB_DESC_MIDI((__IFS_START), (__I_FUNC), (__IN_EP), (__OUT_EP), (__EP_SIZE))

#define USB_DESC_MIDI_IAD_LEN                                                   \
            (USB_DESC_IAD_LEN + USB_DESC_MIDI_LEN)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif      // __VSF_USBD_MIDI_DESC_H__
