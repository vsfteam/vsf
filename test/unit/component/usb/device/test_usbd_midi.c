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

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_MIDI_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define MIDI_UNIT_EP_IN         1u
#define MIDI_UNIT_EP_OUT        1u
#define MIDI_UNIT_EP_SIZE       64u
#define MIDI_UNIT_RING_PKTS     4u
#define MIDI_UNIT_CFG_LEN       (USB_DT_CONFIG_SIZE + USB_DESC_MIDI_LEN)

typedef enum midi_hook_mode_t {
    MIDI_HOOK_NONE = 0,
    MIDI_HOOK_FINI_ON_SEND,
} midi_hook_mode_t;

typedef struct midi_unit_fixture_t {
    vk_usbd_midi_t  midi;
    uint8_t         rx_buf[MIDI_UNIT_EP_SIZE];
    uint8_t         tx_buf[MIDI_UNIT_RING_PKTS * USB_MIDI_EVENT_PACKET_SIZE];
    vk_usbd_ifs_t   ifs[USB_MIDI_IFS_NUM];
    vk_usbd_cfg_t   cfg[1];
    vk_usbd_dev_t   dev;
    uint32_t        rx_cnt;
    uint32_t        tx_done_ok_cnt;
    uint32_t        tx_done_fail_cnt;
    bool            fini_on_rx;
    midi_hook_mode_t hook_mode;
    vsf_err_t       hook_ret;
    uint32_t        hook_fired_cnt;
} midi_unit_fixture_t;

static const uint8_t __midi_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u,
    0x00u, 0x00u, 0x00u, 64u,
    0x09u, 0x12u, 0x05u, 0x00u,
    0x00u, 0x01u, 0x00u, 0x00u, 0x00u, 1u,
};

static const uint8_t __midi_cfg_desc[MIDI_UNIT_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(MIDI_UNIT_CFG_LEN),
    USB_MIDI_IFS_NUM, 1u, 0u, USB_CONFIG_ATT_ONE, 50u,
    USB_DESC_MIDI(0u, 0u, MIDI_UNIT_EP_IN, MIDI_UNIT_EP_OUT, MIDI_UNIT_EP_SIZE)
};

static vk_usbd_desc_t __midi_descs[] = {
    VSF_USBD_DESC_DEVICE(__midi_dev_desc, sizeof(__midi_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __midi_cfg_desc, sizeof(__midi_cfg_desc)),
};

static midi_unit_fixture_t *__g_active_fixture = NULL;
static i_usb_dc_t __g_midi_hook_dcd;

static vsf_err_t __midi_hook_ep_transfer_send(
        uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size, bool zlp)
{
    midi_unit_fixture_t *f = __g_active_fixture;
    if ((f != NULL) && (MIDI_HOOK_FINI_ON_SEND == f->hook_mode)) {
        f->hook_mode = MIDI_HOOK_NONE;
        f->hook_fired_cnt++;
        (void)vk_usbd_midi_stream.fini(&f->dev, &f->ifs[1]);
        return f->hook_ret;
    }
    return usbd_unit_mock_dcd.Ep.Transfer.Send(ep, buffer, size, zlp);
}

static void __midi_unit_on_packet(vk_usbd_midi_t *midi, const usb_midi_event_packet_t *pkt)
{
    midi_unit_fixture_t *f = (midi_unit_fixture_t *)midi->user_data;
    VSF_UNUSED_PARAM(pkt);
    if (NULL == f) {
        return;
    }
    f->rx_cnt++;
    if (f->fini_on_rx) {
        f->fini_on_rx = false;
        (void)vk_usbd_midi_stream.fini(&f->dev, &f->ifs[1]);
    }
}

static void __midi_unit_on_tx_done(vk_usbd_midi_t *midi, vsf_err_t status)
{
    midi_unit_fixture_t *f = (midi_unit_fixture_t *)midi->user_data;
    if (NULL == f) {
        return;
    }
    if (VSF_ERR_NONE == status) {
        f->tx_done_ok_cnt++;
    } else {
        f->tx_done_fail_cnt++;
    }
}

static void __setup_midi_device(midi_unit_fixture_t *f)
{
    usbd_unit_mock_reset();
    memset(f, 0, sizeof(*f));
    __g_midi_hook_dcd = usbd_unit_mock_dcd;
    __g_midi_hook_dcd.Ep.Transfer.Send = __midi_hook_ep_transfer_send;
    __g_active_fixture = f;

    f->midi.ep_in = MIDI_UNIT_EP_IN;
    f->midi.ep_out = MIDI_UNIT_EP_OUT;
    f->midi.rx_buffer.buffer = f->rx_buf;
    f->midi.rx_buffer.size = sizeof(f->rx_buf);
    f->midi.tx_buffer.buffer = f->tx_buf;
    f->midi.tx_buffer.size = sizeof(f->tx_buf);
    f->midi.on_packet = __midi_unit_on_packet;
    f->midi.on_tx_done = __midi_unit_on_tx_done;
    f->midi.user_data = f;

    f->ifs[0].class_op = &vk_usbd_midi_control;
    f->ifs[0].class_param = &f->midi;
    f->ifs[1].class_op = &vk_usbd_midi_stream;
    f->ifs[1].class_param = &f->midi;

    f->cfg[0].configuration_value = 1u;
    f->cfg[0].num_of_ifs = USB_MIDI_IFS_NUM;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1u;
    f->dev.num_of_desc = dimof(__midi_descs);
    f->dev.desc = __midi_descs;
    f->dev.config = f->cfg;
    f->dev.drv = &__g_midi_hook_dcd;

    vk_usbd_init(&f->dev);
    vk_usbd_connect(&f->dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();

    struct usb_ctrlrequest_t set_cfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 1u,
        .wIndex = 0u,
        .wLength = 0u,
    };
    (void)usbd_unit_ctrl_out(&set_cfg, NULL, 0u);
}

static void __teardown_midi_device(midi_unit_fixture_t *f)
{
    vk_usbd_fini(&f->dev);
    usbd_unit_host_pump();
    __g_active_fixture = NULL;
}

static void __run_midi_fini_during_send_submit_case(vsf_test_ctx_t *runner, vsf_err_t hook_ret)
{
    midi_unit_fixture_t f;
    __setup_midi_device(&f);
    VSF_TEST_ASSERT_CTX(runner, f.dev.configured);
    VSF_TEST_ASSERT_CTX(runner, f.midi.active);

    const usb_midi_event_packet_t pkt = { .header = 0x09u, .midi = { 0x90u, 0x3Cu, 0x64u } };
    f.hook_mode = MIDI_HOOK_FINI_ON_SEND;
    f.hook_ret = hook_ret;
    vsf_err_t err = vk_usbd_midi_send_packet(&f.midi, &pkt);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.hook_fired_cnt, 1u);
    if (VSF_ERR_NONE == hook_ret) {
        VSF_TEST_ASSERT_EQ_CTX(runner, err, VSF_ERR_NONE);
    } else {
        VSF_TEST_ASSERT_EQ_CTX(runner, err, VSF_ERR_NOT_READY);
    }

    VSF_TEST_ASSERT_CTX(runner, !f.midi.active);
    VSF_TEST_ASSERT_CTX(runner, NULL == f.midi.dev);
    VSF_TEST_ASSERT_CTX(runner, !f.midi.in_busy);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.midi.tx_count, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt), VSF_ERR_NOT_READY);

    /* Re-init recovers cleanly */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_stream.init(&f.dev, &f.ifs[1]));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt));
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].submit_cnt, 1u);

    __teardown_midi_device(&f);
}

static void __run_midi_fini_during_in_finish_case(vsf_test_ctx_t *runner, vsf_err_t hook_ret)
{
    midi_unit_fixture_t f;
    __setup_midi_device(&f);
    VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

    const usb_midi_event_packet_t pkt1 = { .header = 0x09u, .midi = { 0x90u, 0x3Cu, 0x64u } };
    const usb_midi_event_packet_t pkt2 = { .header = 0x08u, .midi = { 0x80u, 0x3Cu, 0x00u } };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt1));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt2));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.midi.tx_count, 1u);
    VSF_TEST_ASSERT_CTX(runner, f.midi.in_busy);

    f.hook_mode = MIDI_HOOK_FINI_ON_SEND;
    f.hook_ret = hook_ret;
    usbd_unit_send_ep_in_done(MIDI_UNIT_EP_IN);

    VSF_TEST_ASSERT_EQ_CTX(runner, f.hook_fired_cnt, 1u);
    VSF_TEST_ASSERT_CTX(runner, !f.midi.active);
    VSF_TEST_ASSERT_CTX(runner, NULL == f.midi.dev);
    VSF_TEST_ASSERT_CTX(runner, !f.midi.in_busy);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.midi.tx_count, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.tx_done_ok_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.tx_done_fail_cnt, 0u);

    /* Re-init recovers cleanly */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_stream.init(&f.dev, &f.ifs[1]));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt2));
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].submit_cnt, 2u);

    __teardown_midi_device(&f);
}

static void __run_midi_submit_failure_recovery_case(vsf_test_ctx_t *runner)
{
    midi_unit_fixture_t f;
    __setup_midi_device(&f);
    VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

    const usb_midi_event_packet_t pkt1 = { .header = 0x09u, .midi = { 0x90u, 0x3Cu, 0x64u } };
    const usb_midi_event_packet_t pkt2 = { .header = 0x09u, .midi = { 0x90u, 0x3Eu, 0x64u } };
    const usb_midi_event_packet_t pkt3 = { .header = 0x09u, .midi = { 0x90u, 0x40u, 0x64u } };
    const usb_midi_event_packet_t pkt4 = { .header = 0x08u, .midi = { 0x80u, 0x3Cu, 0x00u } };

    /* 1. send_packet() submit failure cleanly rolls back ring and in_busy */
    g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_FAIL;
    VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt1), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, !f.midi.in_busy);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.midi.tx_count, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.midi.tx_head, f.midi.tx_tail);

    g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_NONE;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt1));
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].submit_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].size, 4u);

    /* 2. Queue pkt2, pkt3 while IN is busy; fail next submit inside on_in_finish */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt2));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt3));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.midi.tx_count, 2u);

    g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_FAIL;
    usbd_unit_send_ep_in_done(MIDI_UNIT_EP_IN);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.tx_done_fail_cnt, 1u);
    VSF_TEST_ASSERT_CTX(runner, !f.midi.in_busy);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.midi.tx_count, 2u);

    /* 3. Subsequent send_packet transmits pkt2, pkt3, pkt4 in FIFO order without drop */
    g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_NONE;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt4));
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].submit_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].size, 12u);

    uint8_t expected[12];
    memcpy(&expected[0], &pkt2, 4u);
    memcpy(&expected[4], &pkt3, 4u);
    memcpy(&expected[8], &pkt4, 4u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(runner, g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].last_copy, expected, sizeof(expected));

    usbd_unit_send_ep_in_done(MIDI_UNIT_EP_IN);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.tx_done_ok_cnt, 1u);
    VSF_TEST_ASSERT_CTX(runner, !f.midi.in_busy);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.midi.tx_count, 0u);

    __teardown_midi_device(&f);
}

static void __run_midi_fini_during_out_and_late_irq_case(vsf_test_ctx_t *runner)
{
    midi_unit_fixture_t f;
    __setup_midi_device(&f);
    VSF_TEST_ASSERT_CTX(runner, f.dev.configured);
    VSF_TEST_ASSERT_CTX(runner, f.midi.out_armed);

    const uint8_t rx_pkt[4] = { 0x09u, 0x90u, 0x3Cu, 0x64u };
    f.fini_on_rx = true;
    usbd_unit_send_ep_out(MIDI_UNIT_EP_OUT, rx_pkt, sizeof(rx_pkt));

    VSF_TEST_ASSERT_EQ_CTX(runner, f.rx_cnt, 1u);
    VSF_TEST_ASSERT_CTX(runner, !f.midi.active);
    VSF_TEST_ASSERT_CTX(runner, NULL == f.midi.dev);
    VSF_TEST_ASSERT_CTX(runner, !f.midi.out_armed);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.out_ep[MIDI_UNIT_EP_OUT].armed);

    /* Late EP events after fini() (with previously armed trans still pending) must be safely ignored */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_stream.init(&f.dev, &f.ifs[1]));
    const usb_midi_event_packet_t pkt = { .header = 0x09u, .midi = { 0x90u, 0x3Cu, 0x64u } };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_send_packet(&f.midi, &pkt));
    uint32_t prev_in_submits = g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].submit_cnt;
    uint32_t prev_out_submits = g_usbd_dcd.out_ep[MIDI_UNIT_EP_OUT].submit_cnt;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbd_midi_stream.fini(&f.dev, &f.ifs[1]));
    usbd_unit_send_ep_in_done(MIDI_UNIT_EP_IN);
    usbd_unit_send_ep_out(MIDI_UNIT_EP_OUT, rx_pkt, sizeof(rx_pkt));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.rx_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.tx_done_ok_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.tx_done_fail_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[MIDI_UNIT_EP_IN].submit_cnt, prev_in_submits);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.out_ep[MIDI_UNIT_EP_OUT].submit_cnt, prev_out_submits);

    __teardown_midi_device(&f);
}

static void __vsf_test_usbd_midi_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (0u == case_idx) {
        __run_midi_fini_during_send_submit_case(runner, VSF_ERR_FAIL);
        __run_midi_fini_during_send_submit_case(runner, VSF_ERR_NONE);
    } else if (1u == case_idx) {
        __run_midi_fini_during_in_finish_case(runner, VSF_ERR_FAIL);
        __run_midi_fini_during_in_finish_case(runner, VSF_ERR_NONE);
    } else if (2u == case_idx) {
        __run_midi_submit_failure_recovery_case(runner);
    } else if (3u == case_idx) {
        __run_midi_fini_during_out_and_late_irq_case(runner);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_midi_unit = {
    .name       = "usbd_midi_unit",
    .tags       = "unit,usb,usbd,midi",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 4u,
    .run_fn     = __vsf_test_usbd_midi_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_midi_unit);
