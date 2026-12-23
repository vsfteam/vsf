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
#include "./usbd_unit_host.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

typedef struct core_class_tracker_t {
    uint32_t    init_cnt;
    uint32_t    fini_cnt;
    vsf_err_t   init_ret;
} core_class_tracker_t;

static vsf_err_t __tracker_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    core_class_tracker_t *t = ifs->class_param;
    VSF_UNUSED_PARAM(dev);
    t->init_cnt++;
    return t->init_ret;
}

static vsf_err_t __tracker_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    core_class_tracker_t *t = ifs->class_param;
    VSF_UNUSED_PARAM(dev);
    t->fini_cnt++;
    return VSF_ERR_NONE;
}

static const vk_usbd_class_op_t __tracker_class_op = {
    .init = __tracker_init,
    .fini = __tracker_fini,
};

static const uint8_t __core_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64,
    0x34, 0x12, 0x78, 0x56,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

#define CORE_CFG_LEN (USB_DT_CONFIG_SIZE + 2u * USB_DT_INTERFACE_SIZE)
static const uint8_t __core_cfg_desc[CORE_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(CORE_CFG_LEN),
    2, 1, 0, USB_CONFIG_ATT_ONE, 50,

    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE,
    0, 0, 0, 0xFF, 0x00, 0x00, 0,

    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE,
    1, 0, 0, 0xFF, 0x00, 0x00, 0,
};

static vk_usbd_desc_t __core_descs[] = {
    VSF_USBD_DESC_DEVICE(__core_dev_desc, sizeof(__core_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __core_cfg_desc, sizeof(__core_cfg_desc)),
};

typedef struct core_fixture_t {
    core_class_tracker_t    t0;
    core_class_tracker_t    t1;
    vk_usbd_ifs_t           ifs[2];
    vk_usbd_cfg_t           cfg[1];
    vk_usbd_dev_t           dev;
} core_fixture_t;

static void __setup_core_device(core_fixture_t *f)
{
    usbd_unit_mock_reset();
    memset(f, 0, sizeof(*f));

    f->t0.init_ret = VSF_ERR_NONE;
    f->t1.init_ret = VSF_ERR_NONE;

    f->ifs[0].class_op = &__tracker_class_op;
    f->ifs[0].class_param = &f->t0;
    f->ifs[1].class_op = &__tracker_class_op;
    f->ifs[1].class_param = &f->t1;

    f->cfg[0].configuration_value = 1;
    f->cfg[0].num_of_ifs = 2;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__core_descs);
    f->dev.desc = __core_descs;
    f->dev.config = f->cfg;
    f->dev.drv = &usbd_unit_mock_dcd;

    vk_usbd_init(&f->dev);
    vk_usbd_connect(&f->dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();
}

static void __vsf_test_usbd_core_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* EP0 transaction write_buffer failure must abort send without mutating trans or calling set_data_size, and stall EP0 */
        core_fixture_t f;
        __setup_core_device(&f);

        g_usbd_dcd.ep_tx_mode[0] = true;
        g_usbd_dcd.ep_tx_write_buffer_ret = VSF_ERR_FAIL;

        struct usb_ctrlrequest_t get_dev_desc = {
            .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
            .bRequest = USB_REQ_GET_DESCRIPTOR,
            .wValue = (USB_DT_DEVICE << 8) | 0u,
            .wIndex = 0,
            .wLength = USB_DT_DEVICE_SIZE,
        };
        usbd_unit_send_setup(&get_dev_desc);

        VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.ep_tx_write_buffer_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.ep_tx_set_data_size_cnt, 0u);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[0].armed);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dev.ctrl_handler.trans.size, USB_DT_DEVICE_SIZE);
        VSF_TEST_ASSERT_CTX(runner, f.dev.ctrl_handler.trans.cur == f.dev.ctrl_handler.trans.buffer);

        /* Clearing the failure allows transaction-mode EP0 GET_DESCRIPTOR to succeed */
        g_usbd_dcd.ep_tx_write_buffer_ret = VSF_ERR_NONE;
        uint8_t desc_buf[USB_DT_DEVICE_SIZE] = { 0 };
        uint32_t got = 0;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner,
            usbd_unit_ctrl_in(&get_dev_desc, desc_buf, sizeof(desc_buf), &got));
        VSF_TEST_ASSERT_EQ_CTX(runner, got, USB_DT_DEVICE_SIZE);
        VSF_TEST_ASSERT_MEM_EQ_CTX(runner, desc_buf, __core_dev_desc, USB_DT_DEVICE_SIZE);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else if (case_idx == 1u) {
        /* SET_CONFIGURATION must rollback already-inited interfaces when a later interface init fails */
        core_fixture_t f;
        __setup_core_device(&f);
        f.t1.init_ret = VSF_ERR_FAIL;

        struct usb_ctrlrequest_t set_cfg = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
            .bRequest = USB_REQ_SET_CONFIGURATION,
            .wValue = 1,
            .wIndex = 0,
            .wLength = 0,
        };
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&set_cfg, NULL, 0), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, !f.dev.configured);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.t0.init_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.t0.fini_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.t1.init_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.t1.fini_cnt, 0u);
        VSF_TEST_ASSERT_CTX(runner, !f.ifs[0].is_inited);
        VSF_TEST_ASSERT_CTX(runner, !f.ifs[1].is_inited);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);

        /* Retry with both interfaces succeeding */
        f.t1.init_ret = VSF_ERR_NONE;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_cfg, NULL, 0));
        VSF_TEST_ASSERT_CTX(runner, f.dev.configured);
        VSF_TEST_ASSERT_CTX(runner, f.ifs[0].is_inited);
        VSF_TEST_ASSERT_CTX(runner, f.ifs[1].is_inited);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, f.t0.fini_cnt, 2u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.t1.fini_cnt, 1u);
    } else if (case_idx == 2u) {
        /* EP0 must stall both IN and OUT when vk_usbd_ep_send or vk_usbd_ep_recv fails in data stage */
        core_fixture_t f;
        __setup_core_device(&f);

        g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_FAIL;
        g_usbd_dcd.ep_transfer_send_fail_ep = 0u | USB_DIR_IN;
        struct usb_ctrlrequest_t get_dev_desc = {
            .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
            .bRequest = USB_REQ_GET_DESCRIPTOR,
            .wValue = (USB_DT_DEVICE << 8) | 0u,
            .wIndex = 0,
            .wLength = USB_DT_DEVICE_SIZE,
        };
        usbd_unit_send_setup(&get_dev_desc);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);

        g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_NONE;
        g_usbd_dcd.ep_tx_mode[0] = true;
        g_usbd_dcd.ep_tx_enable_out_ret = VSF_ERR_FAIL;

        uint8_t out_payload[4] = { 1, 2, 3, 4 };
        f.dev.ctrl_handler.trans.buffer = out_payload;
        f.dev.ctrl_handler.trans.size = sizeof(out_payload);
        f.dev.ctrl_handler.request = (struct usb_ctrlrequest_t){
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = 0x01,
            .wValue = 0,
            .wIndex = 0,
            .wLength = sizeof(out_payload),
        };
        g_usbd_dcd.in_ep[0].stalled = false;
        g_usbd_dcd.out_ep[0].stalled = false;
        vk_usbd_stdreq_data_stage(&f.dev);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_core_unit = {
    .name       = "usbd_core_unit",
    .tags       = "unit,usb,usbd",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_usbd_core_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_core_unit);
