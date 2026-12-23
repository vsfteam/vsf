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
#define __VSF_USBD_HID_CLASS_IMPLEMENT

#include "usbip_e2e_harness.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define E2E_HID_VID         0x1209u
#define E2E_HID_PID         0x0001u
#define E2E_CMD_SET_NEUTRAL (USBIP_E2E_CMD_USER_BASE + 0u)
#define E2E_CMD_SET_ACTIVE  (USBIP_E2E_CMD_USER_BASE + 1u)

/*============================ TYPES =========================================*/

typedef struct hid_e2e_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[1];
    vk_usbd_hid_t hid;
    vk_usbd_hid_report_t reports[3];
    uint8_t in_buf[16];
    uint8_t out_buf[16];
    uint8_t feat_buf[16];
    uint8_t rx_buf[16];
    uint8_t last_out[16];
    uint32_t out_rx_count;
    uint32_t feat_set_count;
    bool active_mode;
    uint8_t seq;
} hid_e2e_state_t;

/*============================ PROTOTYPES ====================================*/

static vsf_err_t __hid_on_report(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report);
static void __hid_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static void __hid_on_poll(usbip_e2e_t *e2e, void *user_ctx);
static void __hid_on_cmd(usbip_e2e_t *e2e, uint32_t cmd, void *user_ctx);
static bool __hid_pred_active(const uint8_t *buf, uint32_t len, void *ctx);
static bool __hid_pred_neutral(const uint8_t *buf, uint32_t len, void *ctx);
static bool __hid_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __hid_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __hid_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __hid_report_desc[] = {
    0x06u, 0x00u, 0xFFu, 0x09u, 0x01u, 0xA1u, 0x01u, 0x85u, 0x01u, 0x09u, 0x02u, 0x15u, 0x00u, 0x26u, 0xFFu,
    0x00u, 0x75u, 0x08u, 0x95u, 0x0Fu, 0x81u, 0x02u, 0x85u, 0x02u, 0x09u, 0x03u, 0x75u, 0x08u, 0x95u, 0x0Fu,
    0x91u, 0x02u, 0x85u, 0x03u, 0x09u, 0x04u, 0x75u, 0x08u, 0x95u, 0x0Fu, 0xB1u, 0x02u, 0xC0u,
};

static const uint8_t __hid_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(E2E_HID_VID), USB_DESC_WORD(E2E_HID_PID), USB_DESC_WORD(0x0100u),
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

static hid_e2e_state_t __s_hid;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_e2e_hid = {
    .name       = "usb.integ.usbip_hid",
    .tags       = "integration,usb,hid",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __hid_setup,
    .run_fn     = __hid_run,
    .teardown   = __hid_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_e2e_hid);

/*============================ IMPLEMENTATION ================================*/

static vsf_err_t __hid_on_report(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report)
{
    const uint8_t *buf = (report->mem.buffer != NULL) ? report->mem.buffer : hid->rx_buffer.buffer;
    if (report->type == USB_HID_REPORT_OUTPUT) {
        __s_hid.out_rx_count++;
        if ((buf != NULL) && (report->mem.size > 0u)) {
            uint32_t copy_len = (report->mem.size > sizeof(__s_hid.last_out)) ? sizeof(__s_hid.last_out)
                                                                              : report->mem.size;
            memcpy(__s_hid.last_out, buf, copy_len);
        }
        vk_usbd_hid_out_report_processed(hid, report);
    } else if (report->type == USB_HID_REPORT_FEATURE) {
        __s_hid.feat_set_count++;
        if ((buf != NULL) && (report->mem.size > 0u)) {
            uint32_t copy_len = (report->mem.size > sizeof(__s_hid.feat_buf)) ? sizeof(__s_hid.feat_buf)
                                                                              : report->mem.size;
            memcpy(__s_hid.feat_buf, buf, copy_len);
        }
    }
    return VSF_ERR_NONE;
}

static void __hid_fill_input(hid_e2e_state_t *st)
{
    st->seq = (uint8_t)((st->seq + 1u) & 0xFFu);
    memset(st->in_buf, 0, sizeof(st->in_buf));
    st->in_buf[0] = 0x01u;
    st->in_buf[1] = st->active_mode ? 0xA5u : 0x00u;
    st->in_buf[2] = st->active_mode ? 0x5Au : 0x00u;
    st->in_buf[3] = st->seq;
}

static void __hid_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    hid_e2e_state_t *st = user_ctx;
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

    st->cfg.num_of_ifs = 1u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_hid;
    st->ifs[0].class_param = &st->hid;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__hid_std_desc);
    dev->desc = (vk_usbd_desc_t *)__hid_std_desc;
    dev->config = &st->cfg;
    __hid_fill_input(st);
}

static void __hid_on_poll(usbip_e2e_t *e2e, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    hid_e2e_state_t *st = user_ctx;
    if ((st->hid.dev != NULL) && vk_usbd_hid_in_report_can_update(&st->reports[0])) {
        __hid_fill_input(st);
        (void)vk_usbd_hid_in_report_changed(&st->hid, &st->reports[0]);
    }
}

static void __hid_on_cmd(usbip_e2e_t *e2e, uint32_t cmd, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    hid_e2e_state_t *st = user_ctx;
    if (cmd == E2E_CMD_SET_ACTIVE) {
        st->active_mode = true;
    } else if (cmd == E2E_CMD_SET_NEUTRAL) {
        st->active_mode = false;
    }
}

static bool __hid_pred_active(const uint8_t *buf, uint32_t len, void *ctx)
{
    VSF_UNUSED_PARAM(ctx);
    return (len >= 4u) && (buf[0] == 0x01u) && (buf[1] == 0xA5u) && (buf[2] == 0x5Au);
}

static bool __hid_pred_neutral(const uint8_t *buf, uint32_t len, void *ctx)
{
    VSF_UNUSED_PARAM(ctx);
    return (len >= 4u) && (buf[0] == 0x01u) && (buf[1] == 0x00u) && (buf[2] == 0x00u);
}

static bool __hid_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_hid, 0, sizeof(__s_hid));
    usbip_e2e_cfg_t cfg = {
        .vid               = E2E_HID_VID,
        .pid               = E2E_HID_PID,
        .expected_if_count = 1u,
        .expected_if_class = USB_CLASS_HID,
        .user_ctx          = &__s_hid,
        .on_init           = __hid_on_init,
        .on_poll           = __hid_on_poll,
        .on_cmd            = __hid_on_cmd,
    };
    return usbip_e2e_start(&__s_hid.e2e, &cfg);
}

static void __hid_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_hid.e2e);
}

static void __hid_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_hid.e2e;
    usbip_e2e_desc_summary_t sum;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum.hid_desc_count, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum.hid_report_desc_len, sizeof(__hid_report_desc));

    usbip_e2e_urb_rep_t rep;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x81u, USB_REQ_GET_DESCRIPTOR, (uint16_t)(USB_HID_DT_REPORT << 8),
                                            0u, sum.hid_report_desc_len, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, sum.hid_report_desc_len);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, 0x0Au, 0u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x01u, 0x0303u, 0u, 16u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[0], 0x03u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[1], 0xDEu);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[2], 0xADu);

    uint8_t buf[64];
    uint32_t got = 0u;
    usbip_e2e_send_cmd_sync(e2e, E2E_CMD_SET_ACTIVE);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_wait_in_match(e2e, 1u, 16u, __hid_pred_active, NULL, buf, &got));

    uint8_t out_pkt[16] = { 0x02u, 0x77u, 0x88u };
    uint32_t prev_out = __s_hid.out_rx_count;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(out_pkt), out_pkt, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    usbip_e2e_sleep_ms(10u);
    VSF_TEST_ASSERT_CTX(ctx, __s_hid.out_rx_count > prev_out);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, __s_hid.last_out[1], 0x77u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, __s_hid.last_out[2], 0x88u);

    usbip_e2e_send_cmd_sync(e2e, E2E_CMD_SET_NEUTRAL);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_wait_in_match(e2e, 1u, 16u, __hid_pred_neutral, NULL, buf, &got));

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_suspend_resume(e2e));
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_hotplug(e2e, &sum));
}
