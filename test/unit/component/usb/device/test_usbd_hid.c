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
#define __VSF_USBD_HID_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define HID_EP_IN       (USB_DIR_IN | 1)
#define HID_EP_OUT      (USB_DIR_OUT | 1)
#define HID_CFG_LEN     (USB_DT_CONFIG_SIZE + USB_DESC_HID_LEN)

static const uint8_t __hid_report_desc[] = {
    0x06, 0x00, 0xFF, 0x09, 0x01, 0xA1, 0x01,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04,
    0x09, 0x01, 0x81, 0x02,
    0x09, 0x02, 0x91, 0x02,
    0xC0,
};

static const uint8_t __hid_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64,
    0x34, 0x12, 0x02, 0x01,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

static const uint8_t __hid_cfg_desc[HID_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(HID_CFG_LEN),
    1, 1, 0, USB_CONFIG_ATT_ONE, 50,
    USB_DESC_HID(0, 0, 0, 0, 0x0111, 0, sizeof(__hid_report_desc),
                 HID_EP_IN, 8, 10, HID_EP_OUT, 8, 10)
};

static vk_usbd_desc_t __hid_descs[] = {
    VSF_USBD_DESC_DEVICE(__hid_dev_desc, sizeof(__hid_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __hid_cfg_desc, sizeof(__hid_cfg_desc)),
};

typedef struct hid_fixture_t {
    uint8_t                 in_buf[4];
    uint8_t                 out_buf[4];
    uint8_t                 rx_buf[4];
    vk_usbd_hid_report_t    reports[2];
    vk_usbd_desc_t          hid_desc[1];
    vk_usbd_hid_t           hid;
    vk_usbd_ifs_t           ifs[1];
    vk_usbd_cfg_t           cfg[1];
    vk_usbd_dev_t           dev;
} hid_fixture_t;

static uint32_t __g_in_done_cnt = 0;
static uint32_t __g_out_done_cnt = 0;
static uint8_t  __g_last_out_data[4];

static vsf_err_t __test_hid_on_report(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report)
{
    if (report->type == USB_HID_REPORT_INPUT) {
        __g_in_done_cnt++;
    } else if (report->type == USB_HID_REPORT_OUTPUT) {
        __g_out_done_cnt++;
        memcpy(__g_last_out_data, report->mem.buffer, sizeof(__g_last_out_data));
        vk_usbd_hid_out_report_processed(hid, report);
    }
    return VSF_ERR_NONE;
}

static void __setup_hid_device(hid_fixture_t *f, bool configure_now)
{
    usbd_unit_mock_reset();
    __g_in_done_cnt = 0;
    __g_out_done_cnt = 0;
    memset(__g_last_out_data, 0, sizeof(__g_last_out_data));
    memset(f, 0, sizeof(*f));

    f->reports[0] = (vk_usbd_hid_report_t)VSF_USBD_HID_REPORT(
        USB_HID_REPORT_INPUT, 0, f->in_buf, sizeof(f->in_buf), 0);
    f->reports[1] = (vk_usbd_hid_report_t)VSF_USBD_HID_REPORT(
        USB_HID_REPORT_OUTPUT, 0, f->out_buf, sizeof(f->out_buf), 0);
    f->hid_desc[0] = (vk_usbd_desc_t)VSF_USBD_DESC_HID_REPORT(
        __hid_report_desc, sizeof(__hid_report_desc));

    vk_usbd_hid_t hid_init = {
        USB_HID_PARAM(HID_EP_IN, HID_EP_OUT, 2, f->reports, 0,
                      dimof(f->hid_desc), f->hid_desc,
                      f->rx_buf, sizeof(f->rx_buf),
                      0, __test_hid_on_report)
    };
    memcpy(&f->hid, &hid_init, sizeof(f->hid));

    f->ifs[0].class_op = &vk_usbd_hid;
    f->ifs[0].class_param = &f->hid;

    f->cfg[0].configuration_value = 1;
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

    if (configure_now) {
        struct usb_ctrlrequest_t set_cfg = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
            .bRequest = USB_REQ_SET_CONFIGURATION,
            .wValue = 1,
            .wIndex = 0,
            .wLength = 0,
        };
        (void)usbd_unit_ctrl_out(&set_cfg, NULL, 0);
    }
}

static void __vsf_test_usbd_hid_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* SET_IDLE and SET_PROTOCOL uint8_t casts and validation */
        hid_fixture_t f;
        __setup_hid_device(&f, true);
        VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

        struct usb_ctrlrequest_t set_idle = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_HID_REQ_SET_IDLE,
            .wValue = (uint16_t)(0xA5u << 8),
            .wIndex = 0,
            .wLength = 0,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_idle, NULL, 0));
        VSF_TEST_ASSERT_EQ_CTX(runner, f.reports[0].idle, 0xA5u);

        uint8_t idle_val = 0;
        uint32_t got = 0;
        struct usb_ctrlrequest_t get_idle = {
            .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_HID_REQ_GET_IDLE,
            .wValue = (uint16_t)(USB_HID_REPORT_INPUT << 8),
            .wIndex = 0,
            .wLength = 1,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_idle, &idle_val, 1, &got));
        VSF_TEST_ASSERT_EQ_CTX(runner, got, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, idle_val, 0xA5u);

        uint8_t proto_dummy = 0;
        struct usb_ctrlrequest_t set_boot = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_HID_REQ_SET_PROTOCOL,
            .wValue = USB_HID_PROTOCOL_BOOT,
            .wIndex = 0,
            .wLength = 1,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_boot, &proto_dummy, 1));
        VSF_TEST_ASSERT_EQ_CTX(runner, f.hid.protocol, USB_HID_PROTOCOL_BOOT);

        struct usb_ctrlrequest_t set_report_proto = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_HID_REQ_SET_PROTOCOL,
            .wValue = USB_HID_PROTOCOL_REPORT,
            .wIndex = 0,
            .wLength = 1,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_report_proto, &proto_dummy, 1));
        VSF_TEST_ASSERT_EQ_CTX(runner, f.hid.protocol, USB_HID_PROTOCOL_REPORT);

        uint8_t proto_val = 0xFF;
        struct usb_ctrlrequest_t get_proto = {
            .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_HID_REQ_GET_PROTOCOL,
            .wValue = 0,
            .wIndex = 0,
            .wLength = 1,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_proto, &proto_val, 1, &got));
        VSF_TEST_ASSERT_EQ_CTX(runner, got, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, proto_val, USB_HID_PROTOCOL_REPORT);

        struct usb_ctrlrequest_t bad_proto = set_report_proto;
        bad_proto.wValue = 0x0102u;
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&bad_proto, &proto_dummy, 1), VSF_ERR_FAIL);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else if (case_idx == 1u) {
        /* Preserve report->changed, busy, and cur_report on vk_usbd_ep_send failure, then retry on timer */
        hid_fixture_t f;
        __setup_hid_device(&f, true);
        VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

        f.in_buf[0] = 0x11;
        f.in_buf[1] = 0x22;
        f.in_buf[2] = 0x33;
        f.in_buf[3] = 0x44;

        g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_FAIL;
        g_usbd_dcd.ep_transfer_send_fail_ep = HID_EP_IN;

        vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);
        usbd_unit_host_pump();

        VSF_TEST_ASSERT_CTX(runner, f.reports[0].changed);
        VSF_TEST_ASSERT_CTX(runner, !vk_usbd_hid_in_report_can_update(&f.reports[0]));
        VSF_TEST_ASSERT_CTX(runner, !f.hid.busy);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.hid.cur_report, 0u);
        VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[1].armed);

        /* Recover endpoint send and advance 4ms timer -> pending changed report must be sent */
        g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_NONE;
        usbd_unit_host_advance_ms(4);

        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[1].armed);
        VSF_TEST_ASSERT_CTX(runner, !f.reports[0].changed);
        VSF_TEST_ASSERT_CTX(runner, f.hid.busy);
        VSF_TEST_ASSERT_MEM_EQ_CTX(runner, g_usbd_dcd.in_ep[1].last_copy, f.in_buf, sizeof(f.in_buf));

        usbd_unit_send_ep_in_done(HID_EP_IN);
        VSF_TEST_ASSERT_CTX(runner, !f.hid.busy);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_in_done_cnt, 1u);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else if (case_idx == 2u) {
        /* Preserve out_rearm_pending on INIT and vk_usbd_hid_out_report_processed ep_recv failures, then retry on timer */
        hid_fixture_t f;
        __setup_hid_device(&f, false);

        g_usbd_dcd.ep_transfer_recv_ret = VSF_ERR_FAIL;
        g_usbd_dcd.ep_transfer_recv_fail_ep = HID_EP_OUT;

        struct usb_ctrlrequest_t set_cfg = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
            .bRequest = USB_REQ_SET_CONFIGURATION,
            .wValue = 1,
            .wIndex = 0,
            .wLength = 0,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_cfg, NULL, 0));
        VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.out_ep[1].armed);
        VSF_TEST_ASSERT_CTX(runner, f.hid.out_rearm_pending);

        /* Timer retries initial OUT rearm */
        g_usbd_dcd.ep_transfer_recv_ret = VSF_ERR_NONE;
        usbd_unit_host_advance_ms(4);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[1].armed);
        VSF_TEST_ASSERT_CTX(runner, !f.hid.out_rearm_pending);

        /* Now fail rearm inside vk_usbd_hid_out_report_processed when OUT report arrives */
        g_usbd_dcd.ep_transfer_recv_ret = VSF_ERR_FAIL;
        const uint8_t out_pkt[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
        usbd_unit_send_ep_out(HID_EP_OUT, out_pkt, sizeof(out_pkt));

        VSF_TEST_ASSERT_EQ_CTX(runner, __g_out_done_cnt, 1u);
        VSF_TEST_ASSERT_MEM_EQ_CTX(runner, __g_last_out_data, out_pkt, sizeof(out_pkt));
        VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.out_ep[1].armed);
        VSF_TEST_ASSERT_CTX(runner, f.hid.out_rearm_pending);

        /* Timer retries OUT rearm after transient failure clears */
        g_usbd_dcd.ep_transfer_recv_ret = VSF_ERR_NONE;
        usbd_unit_host_advance_ms(4);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[1].armed);
        VSF_TEST_ASSERT_CTX(runner, !f.hid.out_rearm_pending);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_hid_unit = {
    .name       = "usbd_hid_unit",
    .tags       = "unit,usb,usbd,hid",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_usbd_hid_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_hid_unit);
