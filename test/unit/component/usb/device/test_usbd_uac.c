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

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#include "./usbd_unit_host.h"

#include <string.h>

#define UAC_EP_OUT      (USB_DIR_OUT | 1)
#define UAC_EP_IN       (USB_DIR_IN | 2)
#define UAC_PKT_SIZE    16u
#define UAC_CFG_LEN     (USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE * 3 + USB_DT_ENDPOINT_AUDIO_SIZE)

typedef struct uac_hook_log_t {
    uint32_t start_cnt;
    uint32_t stop_cnt;
    uint8_t  last_stop_ifs;
    uint32_t rx_on_connect_cnt;
    uint32_t rx_on_disconnect_cnt;
} uac_hook_log_t;

static uac_hook_log_t __g_uac_log;

void vsf_usbd_uac_start_stream(vk_usbd_uac_as_t *uac_as, uint_fast8_t ifs)
{
    (void)uac_as;
    (void)ifs;
    __g_uac_log.start_cnt++;
}

void vsf_usbd_uac_stop_stream(vk_usbd_uac_as_t *uac_as, uint_fast8_t ifs)
{
    (void)uac_as;
    __g_uac_log.stop_cnt++;
    __g_uac_log.last_stop_ifs = (uint8_t)ifs;
}

static void __uac_consumer_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    (void)stream;
    (void)param;
    if (evt == VSF_STREAM_ON_CONNECT) {
        __g_uac_log.rx_on_connect_cnt++;
    } else if (evt == VSF_STREAM_ON_DISCONNECT) {
        __g_uac_log.rx_on_disconnect_cnt++;
    }
}

static const uint8_t __uac_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0200, 0x00, 0x00, 0x00, 64, 0x1234, 0x567C, 0x0100, 0, 0, 0, 1)
};

static const uint8_t __uac_cfg_out_desc[UAC_CFG_LEN] = {
    USB_DESC_CFG(UAC_CFG_LEN, 2, 1, 0, USB_CONFIG_ATT_ONE, 50)
    USB_DESC_IFS(0, 0, 0, USB_CLASS_AUDIO, 0x01, 0x00, 0)
    USB_DESC_IFS(1, 0, 0, USB_CLASS_AUDIO, 0x02, 0x00, 0)
    USB_DESC_IFS(1, 1, 1, USB_CLASS_AUDIO, 0x02, 0x00, 0)
    USB_DT_ENDPOINT_AUDIO_SIZE, USB_DT_ENDPOINT, UAC_EP_OUT,
    USB_EP_TYPE_ISO, USB_DESC_WORD(UAC_PKT_SIZE), 1, 0, 0,
};

static const uint8_t __uac_cfg_in_desc[UAC_CFG_LEN] = {
    USB_DESC_CFG(UAC_CFG_LEN, 2, 1, 0, USB_CONFIG_ATT_ONE, 50)
    USB_DESC_IFS(0, 0, 0, USB_CLASS_AUDIO, 0x01, 0x00, 0)
    USB_DESC_IFS(1, 0, 0, USB_CLASS_AUDIO, 0x02, 0x00, 0)
    USB_DESC_IFS(1, 1, 1, USB_CLASS_AUDIO, 0x02, 0x00, 0)
    USB_DT_ENDPOINT_AUDIO_SIZE, USB_DT_ENDPOINT, UAC_EP_IN,
    USB_EP_TYPE_ISO, USB_DESC_WORD(UAC_PKT_SIZE), 1, 0, 0,
};

typedef struct uac_fixture_t {
    vk_usbd_desc_t   descs[2];
    uint8_t          stream_buf[UAC_PKT_SIZE * 2];
    vsf_mem_stream_t stream;
    vk_usbd_uac_ac_t ac;
    vk_usbd_uac_as_t as;
    vk_usbd_ifs_t    ifs[2];
    vk_usbd_cfg_t    cfg[1];
    vk_usbd_dev_t    dev;
} uac_fixture_t;

static void __setup_uac_device(uac_fixture_t *f, uint8_t ep, const uint8_t *cfg_desc)
{
    usbd_unit_mock_reset();
    memset(&__g_uac_log, 0, sizeof(__g_uac_log));
    memset(f, 0, sizeof(*f));
    vk_usbd_uac_stat_iso_out_discarded = 0u;
    vk_usbd_uac_stat_iso_in_underrun = 0u;

    f->descs[0] = (vk_usbd_desc_t)VSF_USBD_DESC_DEVICE(__uac_dev_desc, sizeof(__uac_dev_desc));
    f->descs[1] = (vk_usbd_desc_t)VSF_USBD_DESC_CONFIG(0, cfg_desc, UAC_CFG_LEN);

    f->stream.op = &vsf_mem_stream_op;
    f->stream.buffer = f->stream_buf;
    f->stream.size = sizeof(f->stream_buf);
    vsf_stream_init(&f->stream.use_as__vsf_stream_t);

    f->as.ep = ep;
    f->as.packet_size = UAC_PKT_SIZE;
    f->as.stream = &f->stream.use_as__vsf_stream_t;
    f->as.uac_ac = &f->ac;

    f->ifs[0].class_op = &vk_usbd_uac_control_class;
    f->ifs[0].class_param = &f->ac;
    f->ifs[1].class_op = &vk_usbd_uac_stream_class;
    f->ifs[1].class_param = &f->as;

    f->cfg[0].num_of_ifs = 2;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(f->descs);
    f->dev.desc = f->descs;
    f->dev.config = f->cfg;
    f->dev.drv = &usbd_unit_mock_dcd;

    vk_usbd_init(&f->dev);
    vk_usbd_connect(&f->dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();
}

static void __configure_uac(uac_fixture_t *f)
{
    struct usb_ctrlrequest_t set_cfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_cfg, NULL, 0) == VSF_ERR_NONE);
    CHECK(vk_usbd_is_configured(&f->dev));
}

static void __set_uac_alt(uint8_t alt)
{
    struct usb_ctrlrequest_t set_ifs = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest = USB_REQ_SET_INTERFACE,
        .wValue = alt,
        .wIndex = 1,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_ifs, NULL, 0) == VSF_ERR_NONE);
}

static void __test_uac_iso_out_discard_buffer_and_fini(void)
{
    uac_fixture_t f;
    __setup_uac_device(&f, UAC_EP_OUT, __uac_cfg_out_desc);

    /* Connect consumer RX side of the stream before USBD configuration */
    f.stream.use_as__vsf_stream_t.rx.evthandler = __uac_consumer_evthandler;
    vsf_stream_connect_rx(&f.stream.use_as__vsf_stream_t);

    __configure_uac(&f);
    CHECK(vsf_stream_is_tx_connected(&f.stream.use_as__vsf_stream_t));
    CHECK(g_usbd_dcd.out_ep[1].armed);
    CHECK(g_usbd_dcd.out_ep[1].submit_cnt == 1u);

    __set_uac_alt(1);
    CHECK(__g_uac_log.start_cnt == 1u);

    /* Packet 1 & Packet 2 fill the 32-byte stream */
    uint8_t pkt1[UAC_PKT_SIZE];
    uint8_t pkt2[UAC_PKT_SIZE];
    uint8_t pkt3[UAC_PKT_SIZE];
    memset(pkt1, 0x11, sizeof(pkt1));
    memset(pkt2, 0x22, sizeof(pkt2));
    memset(pkt3, 0x33, sizeof(pkt3));

    usbd_unit_send_ep_out(UAC_EP_OUT, pkt1, UAC_PKT_SIZE);
    CHECK(vsf_stream_get_data_size(&f.stream.use_as__vsf_stream_t) == UAC_PKT_SIZE);
    CHECK(g_usbd_dcd.out_ep[1].armed);

    usbd_unit_send_ep_out(UAC_EP_OUT, pkt2, UAC_PKT_SIZE);
    CHECK(vsf_stream_get_data_size(&f.stream.use_as__vsf_stream_t) == UAC_PKT_SIZE * 2u);
    CHECK(vk_usbd_uac_stat_iso_out_discarded == 0u);

    /* Disconnect consumer RX (stream stays full); ISO OUT MUST stay armed onto discard buffer */
    vsf_stream_disconnect_rx(&f.stream.use_as__vsf_stream_t);
    CHECK(g_usbd_dcd.out_ep[1].armed);
    CHECK(g_usbd_dcd.out_ep[1].submit_cnt == 3u);

    /* Packet 3 arrives into discard buffer -> discarded counter increments, stream stays armed & uncorrupted */
    usbd_unit_send_ep_out(UAC_EP_OUT, pkt3, UAC_PKT_SIZE);
    CHECK(vk_usbd_uac_stat_iso_out_discarded == 1u);
    CHECK(vsf_stream_get_data_size(&f.stream.use_as__vsf_stream_t) == UAC_PKT_SIZE * 2u);
    CHECK(g_usbd_dcd.out_ep[1].armed);
    CHECK(g_usbd_dcd.out_ep[1].submit_cnt == 4u);

    /* Verify original stream payload remained intact and draining space resumes stream writes */
    uint8_t read_back[UAC_PKT_SIZE];
    CHECK(vsf_stream_read(&f.stream.use_as__vsf_stream_t, read_back, UAC_PKT_SIZE) == UAC_PKT_SIZE);
    CHECK(memcmp(read_back, pkt1, UAC_PKT_SIZE) == 0);

    /* In-flight discard packet finishes, then next transfer arms directly into stream buffer */
    usbd_unit_send_ep_out(UAC_EP_OUT, pkt3, UAC_PKT_SIZE);
    CHECK(vk_usbd_uac_stat_iso_out_discarded == 2u);
    CHECK(g_usbd_dcd.out_ep[1].armed);

    uint8_t pkt4[UAC_PKT_SIZE];
    memset(pkt4, 0x44, sizeof(pkt4));
    usbd_unit_send_ep_out(UAC_EP_OUT, pkt4, UAC_PKT_SIZE);
    CHECK(vk_usbd_uac_stat_iso_out_discarded == 2u);
    CHECK(vsf_stream_get_data_size(&f.stream.use_as__vsf_stream_t) == UAC_PKT_SIZE * 2u);

    vk_usbd_uac_stat_iso_out_discarded = 0u;
    CHECK(vk_usbd_uac_stat_iso_out_discarded == 0u);

    /* Reset -> __vk_usbd_uac_as_class_fini stops active stream and disconnects TX terminal */
    vsf_stream_connect_rx(&f.stream.use_as__vsf_stream_t);
    usbd_unit_send_reset();
    CHECK(__g_uac_log.stop_cnt == 1u);
    CHECK(__g_uac_log.last_stop_ifs == 1u);
    CHECK(!vsf_stream_is_tx_connected(&f.stream.use_as__vsf_stream_t));

    /* Re-configuration must trigger a real connect + ON_CONNECT to re-arm the ISO OUT endpoint */
    __configure_uac(&f);
    CHECK(vsf_stream_is_tx_connected(&f.stream.use_as__vsf_stream_t));
    CHECK(g_usbd_dcd.out_ep[1].armed);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    CHECK(!vsf_stream_is_tx_connected(&f.stream.use_as__vsf_stream_t));
    printf("[PASS] uac_iso_out_discard_buffer_and_fini\n");
}

static void __test_uac_iso_in_underrun_and_fini_disconnect_rx(void)
{
    uac_fixture_t f;
    __setup_uac_device(&f, UAC_EP_IN, __uac_cfg_in_desc);

    /* Connect producer TX side to an empty stream */
    vsf_stream_connect_tx(&f.stream.use_as__vsf_stream_t);
    __configure_uac(&f);

    /* Empty stream on ON_CONNECT -> increments ISO IN underrun stat */
    CHECK(vsf_stream_is_rx_connected(&f.stream.use_as__vsf_stream_t));
    CHECK(!g_usbd_dcd.in_ep[2].armed);
    CHECK(vk_usbd_uac_stat_iso_in_underrun == 1u);

    /* Writing one packet arms ISO IN, completing it while empty counts another underrun */
    uint8_t in_pkt[UAC_PKT_SIZE];
    memset(in_pkt, 0x7E, sizeof(in_pkt));
    CHECK(vsf_stream_write(&f.stream.use_as__vsf_stream_t, in_pkt, UAC_PKT_SIZE) == UAC_PKT_SIZE);
    CHECK(g_usbd_dcd.in_ep[2].armed);
    usbd_unit_send_ep_in_done(UAC_EP_IN);
    CHECK(vk_usbd_uac_stat_iso_in_underrun == 2u);

    /* SET_CONFIGURATION(0) -> fini disconnects RX terminal of stream */
    struct usb_ctrlrequest_t uncfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&uncfg, NULL, 0) == VSF_ERR_NONE);
    CHECK(!vsf_stream_is_rx_connected(&f.stream.use_as__vsf_stream_t));

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] uac_iso_in_underrun_and_fini_disconnect_rx\n");
}

int main(void)
{
    __test_uac_iso_out_discard_buffer_and_fini();
    __test_uac_iso_in_underrun_and_fini_disconnect_rx();
    printf("ALL VSF USBD UAC UNIT TESTS PASSED\n");
    return 0;
}
