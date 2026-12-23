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

#define __VSF_USBD_CLASS_INHERIT__

#include "usbip_e2e_harness.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define E2E_MIDI_VID        0x1209u
#define E2E_MIDI_PID        0x0005u
#define E2E_MIDI_EP_SIZE    64u
#define E2E_MIDI_MAX_LOG    16u

/*============================ TYPES =========================================*/

typedef struct midi_e2e_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[2];
    vk_usbd_midi_t midi;
    uint8_t rx_buf[E2E_MIDI_EP_SIZE];
    uint8_t tx_buf[E2E_MIDI_EP_SIZE];
    usb_midi_event_packet_t rx_log[E2E_MIDI_MAX_LOG];
    uint32_t rx_packet_count;
    uint32_t tx_done_count;
} midi_e2e_state_t;

/*============================ PROTOTYPES ====================================*/

static void __midi_on_packet(vk_usbd_midi_t *midi, const usb_midi_event_packet_t *pkt);
static void __midi_on_tx_done(vk_usbd_midi_t *midi, vsf_err_t status);
static void __midi_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static bool __midi_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __midi_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __midi_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __midi_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(E2E_MIDI_VID), USB_DESC_WORD(E2E_MIDI_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __midi_cfg_desc[] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(USB_DT_CONFIG_SIZE + USB_DESC_MIDI_LEN),
    USB_MIDI_IFS_NUM, 1u, 0u, 0x80u, 50u,
    USB_DESC_MIDI(0u, 0u, 1u, 1u, E2E_MIDI_EP_SIZE)
};

static const vk_usbd_desc_t __midi_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__midi_dev_desc, sizeof(__midi_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __midi_cfg_desc, sizeof(__midi_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static midi_e2e_state_t __s_midi;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_e2e_midi = {
    .name       = "usb.integ.usbip_midi",
    .tags       = "integration,usb,midi",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __midi_setup,
    .run_fn     = __midi_run,
    .teardown   = __midi_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_e2e_midi);

/*============================ IMPLEMENTATION ================================*/

static void __midi_on_packet(vk_usbd_midi_t *midi, const usb_midi_event_packet_t *pkt)
{
    midi_e2e_state_t *st = (midi_e2e_state_t *)midi->user_data;
    if ((NULL == st) || (NULL == pkt)) {
        return;
    }

    uint8_t cable = 0u;
    uint8_t cin = 0u;
    uint8_t len = 0u;
    uint8_t payload[3] = { 0u, 0u, 0u };
    if (VSF_ERR_NONE != vk_usbd_midi_decode_packet(pkt, &cable, &cin, payload, &len)) {
        return;
    }

    if (st->rx_packet_count < E2E_MIDI_MAX_LOG) {
        st->rx_log[st->rx_packet_count] = *pkt;
    }
    st->rx_packet_count++;

    usb_midi_event_packet_t echo_pkt;
    if (VSF_ERR_NONE == vk_usbd_midi_encode_packet(&echo_pkt, cable, cin, payload, len)) {
        (void)vk_usbd_midi_send_packet(midi, &echo_pkt);
    }
}

static void __midi_on_tx_done(vk_usbd_midi_t *midi, vsf_err_t status)
{
    midi_e2e_state_t *st = (midi_e2e_state_t *)midi->user_data;
    if ((st != NULL) && (VSF_ERR_NONE == status)) {
        st->tx_done_count++;
    }
}

static void __midi_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    midi_e2e_state_t *st = user_ctx;

    st->midi.ep_in = 1u;
    st->midi.ep_out = 1u;
    st->midi.rx_buffer.buffer = st->rx_buf;
    st->midi.rx_buffer.size = sizeof(st->rx_buf);
    st->midi.tx_buffer.buffer = st->tx_buf;
    st->midi.tx_buffer.size = sizeof(st->tx_buf);
    st->midi.on_packet = __midi_on_packet;
    st->midi.on_tx_done = __midi_on_tx_done;
    st->midi.user_data = st;

    st->cfg.num_of_ifs = USB_MIDI_IFS_NUM;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_midi_control;
    st->ifs[0].class_param = &st->midi;
    st->ifs[1].class_op = &vk_usbd_midi_stream;
    st->ifs[1].class_param = &st->midi;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__midi_std_desc);
    dev->desc = (vk_usbd_desc_t *)__midi_std_desc;
    dev->config = &st->cfg;
}

static bool __midi_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_midi, 0, sizeof(__s_midi));
    usbip_e2e_cfg_t cfg = {
        .vid               = E2E_MIDI_VID,
        .pid               = E2E_MIDI_PID,
        .expected_if_count = USB_MIDI_IFS_NUM,
        .expected_if_class = USB_CLASS_AUDIO,
        .user_ctx          = &__s_midi,
        .on_init           = __midi_on_init,
    };
    return usbip_e2e_start(&__s_midi.e2e, &cfg);
}

static void __midi_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_midi.e2e);
}

static bool __midi_verify_cin_table(vsf_test_ctx_t *ctx)
{
    static const uint8_t expected[16] = {
        0u, 0u, 2u, 3u, 3u, 1u, 2u, 3u,
        3u, 3u, 3u, 3u, 2u, 2u, 3u, 1u,
    };
    for (uint8_t cin = 0u; cin < 16u; cin++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, vk_usbd_midi_cin_payload_len(cin), expected[cin]);
    }
    return true;
}

static bool __midi_verify_descriptors(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e, const usbip_e2e_desc_summary_t *sum)
{
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum->num_ifs, USB_MIDI_IFS_NUM);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum->num_eps, 2u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, sum->first_if_class, USB_CLASS_AUDIO);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, sum->first_if_subclass, USB_AUDIO_SUBCLASS_AUDIOCONTROL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum->total_len, sizeof(__midi_cfg_desc));

    usbip_e2e_urb_rep_t rep;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x80u, USB_REQ_GET_DESCRIPTOR, (uint16_t)(USB_DT_CONFIG << 8),
                                            0u, sum->total_len, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, sizeof(__midi_cfg_desc));
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rep.data, __midi_cfg_desc, sizeof(__midi_cfg_desc));

    // Verify standard SET_INTERFACE(0) succeeds and unsupported class request stalls
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x01u, USB_REQ_SET_INTERFACE, 0u, 1u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x81u, 0u, 1u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_CTX(ctx, rep.status != 0);
    return true;
}

static bool __midi_recv_exact(usbip_e2e_t *e2e, uint8_t *dst, uint32_t total_len)
{
    uint32_t got = 0u;
    usbip_e2e_urb_rep_t rep;
    while (got < total_len) {
        if (!usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, total_len - got, NULL, NULL, &rep) ||
            (rep.status != 0) || (rep.actual_length == 0u) || ((got + rep.actual_length) > total_len)) {
            return false;
        }
        memcpy(&dst[got], rep.data, rep.actual_length);
        got += rep.actual_length;
    }
    return true;
}

static void __midi_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    (void)__midi_verify_cin_table(ctx);

    usbip_e2e_t *e2e = &__s_midi.e2e;
    usbip_e2e_desc_summary_t sum;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));
    (void)__midi_verify_descriptors(ctx, e2e, &sum);

    // 1. Single 4-byte Note-On packet Bulk OUT -> Bulk IN loopback
    static const uint8_t note_on[4] = { 0x09u, 0x90u, 0x3Cu, 0x64u };
    usbip_e2e_urb_rep_t rep;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(note_on), note_on, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    uint8_t rx_pkt[4] = { 0u };
    VSF_TEST_ASSERT_CTX(ctx, __midi_recv_exact(e2e, rx_pkt, sizeof(rx_pkt)));
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rx_pkt, note_on, sizeof(note_on));

    // 2. Single 4-byte Note-Off packet Bulk OUT -> Bulk IN loopback
    static const uint8_t note_off[4] = { 0x08u, 0x80u, 0x3Cu, 0x00u };
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(note_off), note_off, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, __midi_recv_exact(e2e, rx_pkt, sizeof(rx_pkt)));
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rx_pkt, note_off, sizeof(note_off));

    // 3. Multi-packet batch (CC 3B, Program Change 2B padded, SysEx 3B, SysEx End 2B padded)
    static const uint8_t batch[16] = {
        0x0Bu, 0xB0u, 0x01u, 0x7Fu,
        0x0Cu, 0xC0u, 0x2Au, 0x00u,
        0x04u, 0xF0u, 0x7Eu, 0x7Fu,
        0x06u, 0x06u, 0xF7u, 0x00u,
    };
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(batch), batch, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    uint8_t batch_rx[16] = { 0u };
    VSF_TEST_ASSERT_CTX(ctx, __midi_recv_exact(e2e, batch_rx, sizeof(batch_rx)));
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, batch_rx, batch, sizeof(batch));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_midi.rx_packet_count, 6u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_suspend_resume(e2e));
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_hotplug(e2e, &sum));
}
