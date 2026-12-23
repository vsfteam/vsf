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
#define __VSF_USBD_UAC_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"
#include "component/usb/device/class/UAC/vsf_usbd_UAC.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define UAC_ENTITY_ID   1u
#define UAC_CTRL_SEL    1u
#define UAC_CTRL_CH     0u
#define UAC_CFG_LEN     (USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE)

static const uint8_t __uac1_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64,
    0x34, 0x12, 0x02, 0xAC,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

static const uint8_t __uac1_cfg_desc[UAC_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(UAC_CFG_LEN),
    1, 1, 0, USB_CONFIG_ATT_ONE, 50,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE,
    0, 0, 0, USB_CLASS_AUDIO, 1, 0, 0,
};

static vk_usbd_desc_t __uac1_descs[] = {
    VSF_USBD_DESC_DEVICE(__uac1_dev_desc, sizeof(__uac1_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __uac1_cfg_desc, sizeof(__uac1_cfg_desc)),
};

typedef struct uac_fixture_t {
    uint8_t                         large_buf[8];
    vk_usbd_uac_control_info_t      ctrl_info;
    vk_usbd_uac_control_t           ctrl;
    vk_usbd_uac_entity_t            entity;
    vk_usbd_uac_ac_t                uac_ac;
    vk_usbd_ifs_t                   ifs[1];
    vk_usbd_cfg_t                   cfg[1];
    vk_usbd_dev_t                   dev;
} uac_fixture_t;

static uint32_t __g_uac_onset_cnt = 0u;

static void __test_uac_on_set(vk_usbd_uac_control_t *control)
{
    VSF_UNUSED_PARAM(control);
    __g_uac_onset_cnt++;
}

static void __setup_uac1_device(uac_fixture_t *f, uint16_t ctrl_size)
{
    usbd_unit_mock_reset();
    __g_uac_onset_cnt = 0u;
    memset(f, 0, sizeof(*f));

    f->ctrl_info.selector = UAC_CTRL_SEL;
    f->ctrl_info.channel = UAC_CTRL_CH;
    f->ctrl_info.size = ctrl_size;
    f->ctrl_info.on_set = __test_uac_on_set;
    if (ctrl_size > sizeof(vk_av_control_value_t)) {
        f->ctrl.cur.buffer = f->large_buf;
    } else {
        f->ctrl.cur.uval16 = 0x1234u;
        f->ctrl_info.min.uval16 = 0x0010u;
        f->ctrl_info.max.uval16 = 0x7FFFu;
        f->ctrl_info.res.uval16 = 0x0001u;
    }
    f->ctrl.info = &f->ctrl_info;

    f->entity.id = UAC_ENTITY_ID;
    f->entity.control_num = 1u;
    f->entity.control = &f->ctrl;

    f->uac_ac.entity_num = 1u;
    f->uac_ac.entity = &f->entity;

    f->ifs[0].class_op = &vk_usbd_uac_control_class;
    f->ifs[0].class_param = &f->uac_ac;

    f->cfg[0].configuration_value = 1;
    f->cfg[0].num_of_ifs = 1;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__uac1_descs);
    f->dev.desc = __uac1_descs;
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
    (void)usbd_unit_ctrl_out(&set_cfg, NULL, 0);
}

static void __run_uac1_valid_case(vsf_test_ctx_t *runner)
{
    uac_fixture_t f;
    __setup_uac1_device(&f, 2u);
    VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

    uint8_t buf[4] = { 0 };
    uint32_t got = 0u;
    struct usb_ctrlrequest_t get_cur = {
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_UAC_REQ_GET | USB_UAC_REQ_CUR,
        .wValue = (uint16_t)(UAC_CTRL_SEL << 8) | UAC_CTRL_CH,
        .wIndex = (uint16_t)(UAC_ENTITY_ID << 8),
        .wLength = 2u,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_cur, buf, sizeof(buf), &got));
    VSF_TEST_ASSERT_EQ_CTX(runner, got, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, (uint16_t)buf[0] | ((uint16_t)buf[1] << 8), 0x1234u);

    uint8_t set_val[2] = { 0x56u, 0x78u };
    struct usb_ctrlrequest_t set_cur = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_UAC_REQ_SET | USB_UAC_REQ_CUR,
        .wValue = (uint16_t)(UAC_CTRL_SEL << 8) | UAC_CTRL_CH,
        .wIndex = (uint16_t)(UAC_ENTITY_ID << 8),
        .wLength = 2u,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_cur, set_val, sizeof(set_val)));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.ctrl.cur.uval16, 0x7856u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_uac_onset_cnt, 1u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
}

static void __run_uac1_unknown_get_case(vsf_test_ctx_t *runner, uint16_t ctrl_size)
{
    uac_fixture_t f;
    __setup_uac1_device(&f, ctrl_size);
    VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

    static const uint8_t bad_get_reqs[] = {
        USB_UAC_REQ_GET | USB_UAC_REQ_MEM,
        0x8Fu,
    };
    uint8_t buf[8] = { 0 };
    uint32_t got = 0u;
    for (size_t i = 0; i < dimof(bad_get_reqs); i++) {
        struct usb_ctrlrequest_t req = {
            .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = bad_get_reqs[i],
            .wValue = (uint16_t)(UAC_CTRL_SEL << 8) | UAC_CTRL_CH,
            .wIndex = (uint16_t)(UAC_ENTITY_ID << 8),
            .wLength = ctrl_size,
        };
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&req, buf, sizeof(buf), &got), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
    }

    struct usb_ctrlrequest_t bad_set_mem = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_UAC_REQ_SET | USB_UAC_REQ_MEM,
        .wValue = (uint16_t)(UAC_CTRL_SEL << 8) | UAC_CTRL_CH,
        .wIndex = (uint16_t)(UAC_ENTITY_ID << 8),
        .wLength = ctrl_size,
    };
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&bad_set_mem, buf, ctrl_size), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
}

static void __vsf_test_usbd_uac_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __run_uac1_valid_case(runner);
    } else if (case_idx == 1u) {
        __run_uac1_unknown_get_case(runner, 2u);
        __run_uac1_unknown_get_case(runner, 8u);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_uac_unit = {
    .name       = "usbd_uac_unit",
    .tags       = "unit,usb,usbd,uac",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_usbd_uac_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_uac_unit);
