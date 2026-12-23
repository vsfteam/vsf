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
#define __VSF_USBD_HID_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"

#include <string.h>

#define HID_EP_IN       (USB_DIR_IN | 1)
#define HID_EP_OUT      (USB_DIR_OUT | 1)
#define HID_RX_SIZE     16u
#define HID_CFG_LEN     (USB_DT_CONFIG_SIZE + USB_DESC_HID_LEN)

typedef struct hid_hook_log_t {
    uint32_t on_report_cnt;
    vk_usbd_hid_report_t *last_report;
    bool     last_from_control;
    uint8_t  last_report_copy[HID_RX_SIZE];

    uint32_t dropped_cnt;
    uint16_t dropped_size;
    uint8_t  dropped_copy[HID_RX_SIZE];

    uint32_t unsupported_cnt;
    bool     unsupported_is_set;
    uint8_t  unsupported_type;
    uint8_t  unsupported_id;
    uint16_t unsupported_wlen;
} hid_hook_log_t;

static hid_hook_log_t __g_hid_log;

void vk_usbd_hid_on_out_report_dropped(vk_usbd_hid_t *hid, uint8_t *buffer, uint_fast16_t size)
{
    (void)hid;
    __g_hid_log.dropped_cnt++;
    __g_hid_log.dropped_size = (uint16_t)size;
    if ((buffer != NULL) && (size > 0u)) {
        uint16_t n = (uint16_t)(size < HID_RX_SIZE ? size : HID_RX_SIZE);
        memcpy(__g_hid_log.dropped_copy, buffer, n);
    }
}

void vk_usbd_hid_on_feature_report_unsupported(vk_usbd_hid_t *hid, bool is_set,
        uint_fast8_t type, uint_fast8_t id, uint_fast16_t wlength)
{
    (void)hid;
    __g_hid_log.unsupported_cnt++;
    __g_hid_log.unsupported_is_set = is_set;
    __g_hid_log.unsupported_type = (uint8_t)type;
    __g_hid_log.unsupported_id = (uint8_t)id;
    __g_hid_log.unsupported_wlen = (uint16_t)wlength;
}

static vsf_err_t __hid_on_report(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report)
{
    __g_hid_log.on_report_cnt++;
    __g_hid_log.last_report = report;
    __g_hid_log.last_from_control = hid->report_from_control;
    if ((report != NULL) && (report->mem.buffer != NULL)) {
        uint32_t n = report->mem.size < HID_RX_SIZE ? report->mem.size : HID_RX_SIZE;
        memcpy(__g_hid_log.last_report_copy, report->mem.buffer, n);
    }
    return VSF_ERR_NONE;
}

static const uint8_t __hid_report_desc[] = {
    0x06, 0x00, 0xFF, 0x09, 0x01, 0xA1, 0x01, 0xC0
};

static const uint8_t __hid_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0200, 0x00, 0x00, 0x00, 64, 0x1234, 0x567A, 0x0100, 0, 0, 0, 1)
};

static const uint8_t __hid_cfg_desc[HID_CFG_LEN] = {
    USB_DESC_CFG(HID_CFG_LEN, 1, 1, 0, USB_CONFIG_ATT_ONE, 50)
    USB_DESC_HID(0, 0, 0, 0, 0x0111, 0, sizeof(__hid_report_desc),
                 HID_EP_IN, 16, 1, HID_EP_OUT, 16, 1)
};

static vk_usbd_desc_t __hid_descs[] = {
    VSF_USBD_DESC_DEVICE(__hid_dev_desc, sizeof(__hid_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __hid_cfg_desc, sizeof(__hid_cfg_desc)),
};

typedef struct hid_fixture_t {
    uint8_t              in1_buf[4];
    uint8_t              in2_buf[4];
    uint8_t              out2_buf[4];
    uint8_t              rx_buf[HID_RX_SIZE];
    uint8_t              ctrl_out_buf[HID_RX_SIZE];
    vk_usbd_hid_report_t reports[3];
    vk_usbd_desc_t       hid_desc[1];
    vk_usbd_hid_t        hid;
    vk_usbd_ifs_t        ifs[1];
    vk_usbd_cfg_t        cfg[1];
    vk_usbd_dev_t        dev;
} hid_fixture_t;

static void __setup_hid_device(hid_fixture_t *f, uint8_t initial_idle, bool use_ctrl_staging)
{
    usbd_unit_mock_reset();
    memset(&__g_hid_log, 0, sizeof(__g_hid_log));
    memset(f, 0, sizeof(*f));

    f->reports[0] = (vk_usbd_hid_report_t)VSF_USBD_HID_REPORT(
        USB_HID_REPORT_INPUT, 1, f->in1_buf, sizeof(f->in1_buf), initial_idle);
    f->reports[1] = (vk_usbd_hid_report_t)VSF_USBD_HID_REPORT(
        USB_HID_REPORT_INPUT, 2, f->in2_buf, sizeof(f->in2_buf), 0);
    f->reports[2] = (vk_usbd_hid_report_t)VSF_USBD_HID_REPORT(
        USB_HID_REPORT_OUTPUT, 2, f->out2_buf, sizeof(f->out2_buf), 0);

    f->hid_desc[0] = (vk_usbd_desc_t)VSF_USBD_DESC_HID_REPORT(
        __hid_report_desc, sizeof(__hid_report_desc));

    f->hid.ep_in = HID_EP_IN;
    f->hid.ep_out = HID_EP_OUT;
    f->hid.has_report_id = 1;
    f->hid.notify_eda = 0;
    f->hid.desc_num = 1;
    f->hid.desc = f->hid_desc;
    f->hid.num_of_report = dimof(f->reports);
    f->hid.reports = f->reports;
    f->hid.rx_buffer.buffer = f->rx_buf;
    f->hid.rx_buffer.size = sizeof(f->rx_buf);
    if (use_ctrl_staging) {
        f->hid.ctrl_out_buffer.buffer = f->ctrl_out_buf;
        f->hid.ctrl_out_buffer.size = sizeof(f->ctrl_out_buf);
    }
    f->hid.on_report = __hid_on_report;

    f->ifs[0].class_op = &vk_usbd_hid;
    f->ifs[0].class_param = &f->hid;
    f->cfg[0].num_of_ifs = 1;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__hid_descs);
    f->dev.desc = __hid_descs;
    f->dev.config = f->cfg;
    f->dev.drv = &usbd_unit_mock_dcd;

    vk_usbd_init(&f->dev);
    vk_usbd_connect(&f->dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();

    struct usb_ctrlrequest_t set_cfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_cfg, NULL, 0) == VSF_ERR_NONE);
    CHECK(vk_usbd_is_configured(&f->dev));
    CHECK(g_usbd_dcd.out_ep[1].armed);
}

static void __test_hid_idle_timer_lifecycle(void)
{
    hid_fixture_t f;
    __setup_hid_device(&f, 0, false);

    /* With all idle == 0, timer must NOT be armed after init */
    CHECK(!f.hid.timer_armed);
    CHECK(!f.hid.teda.use_as__vsf_eda_t.flag.state.is_timed);
    usbd_unit_host_advance_ms(40);
    CHECK(!g_usbd_dcd.in_ep[1].armed);
    CHECK(g_usbd_dcd.in_ep[1].submit_cnt == 0u);

    /* SET_IDLE(idle=2 -> 8ms) on report id 1 arms timer */
    struct usb_ctrlrequest_t set_idle = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_HID_REQ_SET_IDLE,
        .wValue = (2u << 8) | 1u,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_idle, NULL, 0) == VSF_ERR_NONE);
    CHECK(f.hid.timer_armed);
    CHECK(f.hid.teda.use_as__vsf_eda_t.flag.state.is_timed);

    /* 4ms: idle_cnt=1 (< 2), no IN report yet */
    usbd_unit_host_advance_ms(4);
    CHECK(f.reports[0].idle_cnt == 1u);
    CHECK(g_usbd_dcd.in_ep[1].submit_cnt == 0u);

    /* 8ms: idle_cnt=2 (>= 2), IN report sent */
    usbd_unit_host_advance_ms(4);
    CHECK(g_usbd_dcd.in_ep[1].submit_cnt == 1u);
    CHECK(g_usbd_dcd.in_ep[1].armed);
    usbd_unit_send_ep_in_done(HID_EP_IN);
    CHECK(!f.hid.busy);

    /* SET_IDLE(idle=3) while already non-zero keeps timer armed and resets idle_cnt */
    f.reports[0].idle_cnt = 1u;
    set_idle.wValue = (3u << 8) | 1u;
    CHECK(usbd_unit_ctrl_out(&set_idle, NULL, 0) == VSF_ERR_NONE);
    CHECK(f.hid.timer_armed);
    CHECK(f.reports[0].idle_cnt == 0u);

    /* SET_IDLE(idle=0) on all reports cancels timer */
    set_idle.wValue = 0u;
    CHECK(usbd_unit_ctrl_out(&set_idle, NULL, 0) == VSF_ERR_NONE);
    CHECK(!f.hid.timer_armed);
    CHECK(!f.hid.teda.use_as__vsf_eda_t.flag.state.is_timed);

    uint32_t prev_submits = g_usbd_dcd.in_ep[1].submit_cnt;
    usbd_unit_host_advance_ms(40);
    CHECK(g_usbd_dcd.in_ep[1].submit_cnt == prev_submits);

    /* Re-arm idle=1, then fini (via reset) must clear timer, reports, dev, and guard detached vk_usbd_hid_in_report_changed */
    set_idle.wValue = (1u << 8) | 1u;
    CHECK(usbd_unit_ctrl_out(&set_idle, NULL, 0) == VSF_ERR_NONE);
    CHECK(f.hid.timer_armed);
    usbd_unit_send_reset();
    CHECK(f.hid.dev == NULL);
    CHECK(!f.hid.timer_armed);
    CHECK(f.reports[0].idle == 0u);
    CHECK(!f.reports[0].changed);
    CHECK(f.reports[0].idle_cnt == 0u);

    /* Detached in_report_changed must NOT post event to terminated EDA */
    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);
    usbd_unit_host_pump();
    CHECK(f.reports[0].changed);
    CHECK(g_usbd_dcd.in_ep[1].submit_cnt == 0u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] hid_idle_timer_lifecycle\n");
}

static void __test_hid_set_get_idle_and_report_validation(void)
{
    hid_fixture_t f;
    __setup_hid_device(&f, 5, false);

    /* SET_IDLE invalid wLength != 0 -> stall */
    struct usb_ctrlrequest_t set_idle = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_HID_REQ_SET_IDLE,
        .wValue = (1u << 8) | 1u,
        .wIndex = 0,
        .wLength = 1,
    };
    CHECK(usbd_unit_ctrl_out(&set_idle, (const uint8_t *)"x", 1) == VSF_ERR_FAIL);

    /* SET_IDLE unknown INPUT report id (0x7F) -> stall */
    set_idle.wLength = 0;
    set_idle.wValue = (2u << 8) | 0x7Fu;
    CHECK(usbd_unit_ctrl_out(&set_idle, NULL, 0) == VSF_ERR_FAIL);

    /* SET_IDLE with id=0 applies to all INPUT reports */
    set_idle.wValue = (4u << 8) | 0u;
    CHECK(usbd_unit_ctrl_out(&set_idle, NULL, 0) == VSF_ERR_NONE);
    CHECK(f.reports[0].idle == 4u);
    CHECK(f.reports[1].idle == 4u);

    /* GET_IDLE with non-zero high byte (HID 1.11 7.2.3) -> stall */
    uint8_t idle_val = 0xFF;
    uint32_t got = 0;
    struct usb_ctrlrequest_t get_idle = {
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_HID_REQ_GET_IDLE,
        .wValue = (1u << 8) | 1u,
        .wIndex = 0,
        .wLength = 1,
    };
    CHECK(usbd_unit_ctrl_in(&get_idle, &idle_val, 1, &got) == VSF_ERR_FAIL);

    /* GET_IDLE with invalid wLength -> stall */
    get_idle.wValue = 1u;
    get_idle.wLength = 2;
    CHECK(usbd_unit_ctrl_in(&get_idle, &idle_val, 1, &got) == VSF_ERR_FAIL);

    /* GET_IDLE with valid (0 << 8) | 1 -> succeeds */
    get_idle.wLength = 1;
    CHECK(usbd_unit_ctrl_in(&get_idle, &idle_val, 1, &got) == VSF_ERR_NONE);
    CHECK(got == 1u);
    CHECK(idle_val == 4u);

    /* Unsupported GET_REPORT / SET_REPORT invokes hook and stalls */
    struct usb_ctrlrequest_t bad_get_rep = {
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_HID_REQ_GET_REPORT,
        .wValue = (USB_HID_REPORT_FEATURE << 8) | 0x33u,
        .wIndex = 0,
        .wLength = 8,
    };
    uint8_t scratch[8];
    CHECK(usbd_unit_ctrl_in(&bad_get_rep, scratch, sizeof(scratch), &got) == VSF_ERR_FAIL);
    CHECK(__g_hid_log.unsupported_cnt == 1u);
    CHECK(!__g_hid_log.unsupported_is_set);
    CHECK(__g_hid_log.unsupported_type == USB_HID_REPORT_FEATURE);
    CHECK(__g_hid_log.unsupported_id == 0x33u);
    CHECK(__g_hid_log.unsupported_wlen == 8u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] hid_set_get_idle_and_report_validation\n");
}

static void __test_hid_dropped_out_rearms_and_valid_out(void)
{
    hid_fixture_t f;
    __setup_hid_device(&f, 0, false);

    uint32_t initial_out_submits = g_usbd_dcd.out_ep[1].submit_cnt;
    CHECK(initial_out_submits == 1u);

    /* 1. ZLP on interrupt OUT -> dropped hook + immediate re-arm */
    usbd_unit_send_ep_out(HID_EP_OUT, NULL, 0);
    CHECK(__g_hid_log.dropped_cnt == 1u);
    CHECK(__g_hid_log.dropped_size == 0u);
    CHECK(__g_hid_log.on_report_cnt == 0u);
    CHECK(g_usbd_dcd.out_ep[1].armed);
    CHECK(g_usbd_dcd.out_ep[1].submit_cnt == 2u);

    /* 2. Unknown report ID -> dropped hook + immediate re-arm */
    uint8_t unknown_id[4] = { 0x77, 1, 2, 3 };
    usbd_unit_send_ep_out(HID_EP_OUT, unknown_id, sizeof(unknown_id));
    CHECK(__g_hid_log.dropped_cnt == 2u);
    CHECK(__g_hid_log.dropped_size == 4u);
    CHECK(__g_hid_log.dropped_copy[0] == 0x77u);
    CHECK(__g_hid_log.on_report_cnt == 0u);
    CHECK(g_usbd_dcd.out_ep[1].armed);
    CHECK(g_usbd_dcd.out_ep[1].submit_cnt == 3u);

    /* 3. Size mismatch on known OUTPUT report id 2 (expects 4 bytes, send 3) -> dropped + re-arm */
    uint8_t wrong_size[3] = { 2, 0xAA, 0xBB };
    usbd_unit_send_ep_out(HID_EP_OUT, wrong_size, sizeof(wrong_size));
    CHECK(__g_hid_log.dropped_cnt == 3u);
    CHECK(__g_hid_log.dropped_size == 3u);
    CHECK(__g_hid_log.on_report_cnt == 0u);
    CHECK(g_usbd_dcd.out_ep[1].armed);
    CHECK(g_usbd_dcd.out_ep[1].submit_cnt == 4u);

    /* 4. Valid OUTPUT report id 2 (4 bytes) -> delivered to on_report, waits for vk_usbd_hid_out_report_processed */
    uint8_t valid_out[4] = { 2, 0x10, 0x20, 0x30 };
    usbd_unit_send_ep_out(HID_EP_OUT, valid_out, sizeof(valid_out));
    CHECK(__g_hid_log.dropped_cnt == 3u);
    CHECK(__g_hid_log.on_report_cnt == 1u);
    CHECK(!__g_hid_log.last_from_control);
    CHECK(memcmp(f.out2_buf, valid_out, sizeof(valid_out)) == 0);
    CHECK(!g_usbd_dcd.out_ep[1].armed);

    vk_usbd_hid_out_report_processed(&f.hid, &f.reports[2]);
    CHECK(g_usbd_dcd.out_ep[1].armed);
    CHECK(g_usbd_dcd.out_ep[1].submit_cnt == 5u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] hid_dropped_out_rearms_and_valid_out\n");
}

static void __test_hid_ctrl_out_staging(void)
{
    hid_fixture_t f;
    __setup_hid_device(&f, 0, true);

    const uint8_t seed[4] = { 2, 0x11, 0x22, 0x33 };
    memcpy(f.out2_buf, seed, sizeof(seed));

    /* Case A: SET_REPORT(Output) stages in ctrl_out_buffer; report buffer untouched until status stage */
    struct usb_ctrlrequest_t set_rep = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_HID_REQ_SET_REPORT,
        .wValue = (USB_HID_REPORT_OUTPUT << 8) | 2u,
        .wIndex = 0,
        .wLength = 4,
    };
    usbd_unit_send_setup(&set_rep);
    CHECK(g_usbd_dcd.out_ep[0].armed);
    CHECK(g_usbd_dcd.out_ep[0].buf == f.ctrl_out_buf);
    CHECK(memcmp(f.out2_buf, seed, sizeof(seed)) == 0);

    /* Complete data stage -> still staged, status stage not processed yet */
    const uint8_t ctrl_payload[4] = { 2, 0xAA, 0xBB, 0xCC };
    usbd_unit_send_ep_out(0, ctrl_payload, sizeof(ctrl_payload));
    CHECK(memcmp(f.out2_buf, seed, sizeof(seed)) == 0);
    CHECK(__g_hid_log.on_report_cnt == 0u);

    /* Status stage commits staging buffer -> out2_buf and marks report_from_control */
    usbd_unit_send_status();
    CHECK(__g_hid_log.on_report_cnt == 1u);
    CHECK(__g_hid_log.last_from_control);
    CHECK(memcmp(f.out2_buf, ctrl_payload, sizeof(ctrl_payload)) == 0);

    /* Case B: Short data stage (2 bytes out of 4) must be dropped without overwriting out2_buf */
    const uint8_t short_payload[2] = { 2, 0xEE };
    CHECK(usbd_unit_ctrl_out(&set_rep, short_payload, sizeof(short_payload)) == VSF_ERR_NONE);
    CHECK(__g_hid_log.on_report_cnt == 1u);
    CHECK(memcmp(f.out2_buf, ctrl_payload, sizeof(ctrl_payload)) == 0);

    /* Case C: Aborted by a new SETUP mid-data-stage must also leave out2_buf untouched */
    usbd_unit_send_setup(&set_rep);
    CHECK(g_usbd_dcd.out_ep[0].armed);
    struct usb_ctrlrequest_t get_idle = {
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_HID_REQ_GET_IDLE,
        .wValue = 1u,
        .wIndex = 0,
        .wLength = 1,
    };
    uint8_t idle_val = 0xFF;
    uint32_t got = 0;
    CHECK(usbd_unit_ctrl_in(&get_idle, &idle_val, 1, &got) == VSF_ERR_NONE);
    CHECK(memcmp(f.out2_buf, ctrl_payload, sizeof(ctrl_payload)) == 0);
    CHECK(__g_hid_log.on_report_cnt == 1u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] hid_ctrl_out_staging\n");
}

int main(void)
{
    __test_hid_idle_timer_lifecycle();
    __test_hid_set_get_idle_and_report_validation();
    __test_hid_dropped_out_rearms_and_valid_out();
    __test_hid_ctrl_out_staging();
    printf("ALL VSF USBD HID UNIT TESTS PASSED\n");
    return 0;
}
