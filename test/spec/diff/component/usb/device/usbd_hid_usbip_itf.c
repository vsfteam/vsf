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

#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_HID_CLASS_IMPLEMENT

#include "usbd_usbip_itf_common.h"

#include <stdio.h>
#include <string.h>

#define ITF_HID_VID             0x1209u
#define ITF_HID_PID             0x0001u
#define ITF_HID_REPORT_LEN      16u
#define ITF_HID_CMD_SNAPSHOT    (USBIP_E2E_CMD_USER_BASE + 0u)
#define ITF_HID_CMD_IN_BASE     (USBIP_E2E_CMD_USER_BASE + 0x100u)

typedef struct hid_itf_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[1];
    vk_usbd_hid_t hid;
    vk_usbd_hid_report_t reports[3];
    uint8_t in_buf[ITF_HID_REPORT_LEN];
    uint8_t out_buf[ITF_HID_REPORT_LEN];
    uint8_t feat_buf[ITF_HID_REPORT_LEN];
    uint8_t rx_buf[ITF_HID_REPORT_LEN];
    uint32_t out_rx_count;
    uint32_t feat_set_count;
    uint8_t snap_proto;
    uint8_t snap_idle1;
    uint32_t snap_out_rx;
} hid_itf_state_t;

static const uint8_t __hid_report_desc[] = {
    0x06u, 0x00u, 0xFFu, 0x09u, 0x01u, 0xA1u, 0x01u, 0x85u, 0x01u, 0x09u, 0x02u, 0x15u, 0x00u, 0x26u, 0xFFu,
    0x00u, 0x75u, 0x08u, 0x95u, 0x0Fu, 0x81u, 0x02u, 0x85u, 0x02u, 0x09u, 0x03u, 0x75u, 0x08u, 0x95u, 0x0Fu,
    0x91u, 0x02u, 0x85u, 0x03u, 0x09u, 0x04u, 0x75u, 0x08u, 0x95u, 0x0Fu, 0xB1u, 0x02u, 0xC0u,
};

static const uint8_t __hid_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(ITF_HID_VID), USB_DESC_WORD(ITF_HID_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __hid_cfg_desc[] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE + 9u + 2u * USB_DT_ENDPOINT_SIZE),
    1u, 1u, 0u, 0x80u, 50u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 2u, USB_CLASS_HID, 0u, 0u, 0u,
    9u, USB_HID_DT_HID, 0x11u, 0x01u, 0u, 1u, USB_HID_DT_REPORT, USB_DESC_WORD(sizeof(__hid_report_desc)),
    USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_INT, 16u, 0u, 1u,
    USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x01u, USB_ENDPOINT_XFER_INT, 16u, 0u, 1u,
};

static const vk_usbd_desc_t __hid_hid_desc[1] = {
    VSF_USBD_DESC_HID_REPORT(__hid_report_desc, sizeof(__hid_report_desc)),
};

static const vk_usbd_desc_t __hid_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__hid_dev_desc, sizeof(__hid_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __hid_cfg_desc, sizeof(__hid_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static hid_itf_state_t __s_hid;

static vsf_err_t __hid_on_report(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report)
{
    if (report->type == USB_HID_REPORT_OUTPUT) {
        __s_hid.out_rx_count++;
        vk_usbd_hid_out_report_processed(hid, report);
    } else if (report->type == USB_HID_REPORT_FEATURE) {
        __s_hid.feat_set_count++;
    }
    return VSF_ERR_NONE;
}

static void __hid_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    hid_itf_state_t *st = user_ctx;
    memset(&st->hid, 0, sizeof(st->hid));
    memset(st->reports, 0, sizeof(st->reports));
    memset(st->in_buf, 0, sizeof(st->in_buf));
    memset(st->out_buf, 0, sizeof(st->out_buf));
    memset(st->feat_buf, 0, sizeof(st->feat_buf));
    memset(st->rx_buf, 0, sizeof(st->rx_buf));

    st->reports[0] = (vk_usbd_hid_report_t){
        .type = USB_HID_REPORT_INPUT, .id = 0x01u,
        .mem = { .buffer = st->in_buf, .size = sizeof(st->in_buf) },
    };
    st->reports[1] = (vk_usbd_hid_report_t){
        .type = USB_HID_REPORT_OUTPUT, .id = 0x02u,
        .mem = { .buffer = st->out_buf, .size = sizeof(st->out_buf) },
    };
    st->reports[2] = (vk_usbd_hid_report_t){
        .type = USB_HID_REPORT_FEATURE, .id = 0x03u,
        .mem = { .buffer = st->feat_buf, .size = sizeof(st->feat_buf) },
    };
    st->in_buf[0] = 0x01u;
    st->out_buf[0] = 0x02u;
    st->feat_buf[0] = 0x03u;
    st->feat_buf[1] = 0xDEu;
    st->feat_buf[2] = 0xADu;

    st->hid.ep_in = 1u;
    st->hid.ep_out = 1u;
    st->hid.has_report_id = 1u;
    st->hid.num_of_report = dimof(st->reports);
    st->hid.reports = st->reports;
    st->hid.desc_num = 1u;
    st->hid.desc = (vk_usbd_desc_t *)__hid_hid_desc;
    st->hid.rx_buffer.buffer = st->rx_buf;
    st->hid.rx_buffer.size = sizeof(st->rx_buf);
    st->hid.on_report = __hid_on_report;

    memset(&st->cfg, 0, sizeof(st->cfg));
    memset(st->ifs, 0, sizeof(st->ifs));
    st->cfg.num_of_ifs = 1u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_hid;
    st->ifs[0].class_param = &st->hid;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__hid_std_desc);
    dev->desc = (vk_usbd_desc_t *)__hid_std_desc;
    dev->config = &st->cfg;
}

static void __hid_on_cmd(usbip_e2e_t *e2e, uint32_t cmd, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    hid_itf_state_t *st = user_ctx;
    if (cmd == ITF_HID_CMD_SNAPSHOT) {
        st->snap_proto = st->hid.protocol;
        st->snap_idle1 = st->reports[0].idle;
        st->snap_out_rx = st->out_rx_count;
    } else if (cmd >= ITF_HID_CMD_IN_BASE) {
        uint8_t seq = (uint8_t)(cmd - ITF_HID_CMD_IN_BASE);
        if (vk_usbd_hid_in_report_can_update(&st->reports[0])) {
            st->in_buf[0] = 0x01u;
            st->in_buf[1] = seq;
            vk_usbd_hid_in_report_changed(&st->hid, &st->reports[0]);
        }
    }
}

static bool __hid_ext_cmd(usbip_e2e_t *e2e, const char *line, void *ctx)
{
    hid_itf_state_t *st = ctx;
    if (strcmp(line, "STATE") == 0) {
        usbip_e2e_send_cmd_sync(e2e, ITF_HID_CMD_SNAPSHOT);
        printf("STATE protocol=%u idle1=%u out_rx=%u\n",
               (unsigned)st->snap_proto, (unsigned)st->snap_idle1, (unsigned)st->snap_out_rx);
        fflush(stdout);
        return true;
    }
    unsigned seq = 0u;
    if (sscanf(line, "HID_TRIGGER_IN %u", &seq) == 1) {
        usbip_e2e_send_cmd_sync(e2e, ITF_HID_CMD_IN_BASE + (seq & 0xFFu));
        printf("OK HID_TRIGGER_IN\n");
        fflush(stdout);
        return true;
    }
    return false;
}

static usbip_e2e_cfg_t __hid_e2e_cfg(void)
{
    usbip_e2e_cfg_t cfg = {
        .vid               = ITF_HID_VID,
        .pid               = ITF_HID_PID,
        .expected_if_count = 1u,
        .expected_if_class = USB_CLASS_HID,
        .sock_timeout_ms   = 1000u,
        .user_ctx          = &__s_hid,
        .on_init           = __hid_on_init,
        .on_cmd            = __hid_on_cmd,
    };
    return cfg;
}

static bool __hid_ctest_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_hid, 0, sizeof(__s_hid));
    usbip_e2e_cfg_t cfg = __hid_e2e_cfg();
    return usbip_e2e_start(&__s_hid.e2e, &cfg);
}

static void __hid_ctest_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_hid.e2e);
}

static void __hid_ctest_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_hid.e2e;
    usbip_e2e_desc_summary_t sum = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));

    usbip_e2e_urb_rep_t rep = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_HID_REQ_GET_REPORT, 0x0303u, 0u, 16u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 16u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[1], 0xDEu);

    usbip_e2e_send_cmd_sync(e2e, ITF_HID_CMD_IN_BASE + 1u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, 16u, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], 0x01u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[1], 0x01u);
}

const vsf_test_suite_t vsf_test_usbd_hid_usbip_itf = {
    .name       = "spec.diff.usbd_hid_usbip_smoke",
    .tags       = "spec,usb,hid",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __hid_ctest_setup,
    .run_fn     = __hid_ctest_run,
    .teardown   = __hid_ctest_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_hid_usbip_itf);

int main(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "--itf-replay") == 0)) {
        memset(&__s_hid, 0, sizeof(__s_hid));
        usbip_e2e_cfg_t cfg = __hid_e2e_cfg();
        return usbd_usbip_itf_run_loop(&__s_hid.e2e, &cfg, __hid_ext_cmd, &__s_hid);
    }
    static vsf_test_t engine;
    vsf_test_init(&engine, NULL);
    return vsf_test_cli_run(&engine, argc, argv);
}
