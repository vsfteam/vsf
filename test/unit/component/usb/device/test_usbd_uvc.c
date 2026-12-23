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
#define __VSF_USBD_UVC_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define UVC_EP_IN       (USB_DIR_IN | 1)
#define UVC_CFG_LEN     (USB_DT_CONFIG_SIZE + 2u * USB_DT_INTERFACE_SIZE + USB_DT_ENDPOINT_SIZE)

static const uint8_t __uvc_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0xEF, 0x02, 0x01, 64,
    0x34, 0x12, 0x03, 0x01,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

static const uint8_t __uvc_cfg_desc[UVC_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(UVC_CFG_LEN),
    2, 1, 0, USB_CONFIG_ATT_ONE, 50,

    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE,
    0, 0, 0, USB_CLASS_VIDEO, 0x01, 0x00, 0,

    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE,
    1, 0, 1, USB_CLASS_VIDEO, 0x02, 0x00, 0,

    USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT,
    UVC_EP_IN, USB_ENDPOINT_XFER_BULK, USB_DESC_WORD(64), 0,
};

static vk_usbd_desc_t __uvc_descs[] = {
    VSF_USBD_DESC_DEVICE(__uvc_dev_desc, sizeof(__uvc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __uvc_cfg_desc, sizeof(__uvc_cfg_desc)),
};

typedef struct uvc_fixture_t {
    uint32_t                    on_set_cnt;
    vk_usbd_uvc_control_info_t  ctrl_info;
    vk_usbd_uvc_control_t       ctrl;
    vk_usbd_uvc_entity_t        entity;
    vk_usbd_uvc_t               uvc;
    vk_usbd_ifs_t               ifs[2];
    vk_usbd_cfg_t               cfg[1];
    vk_usbd_dev_t               dev;
} uvc_fixture_t;

static uvc_fixture_t *__g_active_uvc_fix = NULL;

static uint32_t __read_le32(const uint8_t *p)
{
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

static void __uvc_on_set(vk_usbd_uvc_control_t *control)
{
    VSF_UNUSED_PARAM(control);
    if (__g_active_uvc_fix != NULL) {
        __g_active_uvc_fix->on_set_cnt++;
    }
}

static void __setup_uvc_device(uvc_fixture_t *f)
{
    usbd_unit_mock_reset();
    memset(f, 0, sizeof(*f));
    __g_active_uvc_fix = f;

    f->ctrl_info = (vk_usbd_uvc_control_info_t){
        .selector = 0x02,
        .size = 4,
        .min = { .uval32 = 0x11223344u },
        .max = { .uval32 = 0x55667788u },
        .def = { .uval32 = 0xAABBCCDDu },
        .on_set = __uvc_on_set,
    };
    f->ctrl.info = &f->ctrl_info;
    f->ctrl.cur.uval32 = 0x01020304u;

    f->entity = (vk_usbd_uvc_entity_t){
        .id = 1,
        .control_num = 1,
        .control = &f->ctrl,
    };

    f->uvc = (vk_usbd_uvc_t){
        .ep_in = UVC_EP_IN,
        .entity_num = 1,
        .entity = &f->entity,
    };

    f->ifs[0].class_op = &vk_usbd_uvc_control_class;
    f->ifs[0].class_param = &f->uvc;
    f->ifs[1].class_op = &vk_usbd_uvc_stream_class;
    f->ifs[1].class_param = &f->uvc;

    f->cfg[0].configuration_value = 1;
    f->cfg[0].num_of_ifs = 2;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__uvc_descs);
    f->dev.desc = __uvc_descs;
    f->dev.config = f->cfg;
    f->dev.drv = &usbd_unit_mock_dcd;

    vk_usbd_init(&f->dev);
    vk_usbd_connect(&f->dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();
}

static vsf_err_t __configure_uvc(uvc_fixture_t *f)
{
    struct usb_ctrlrequest_t set_cfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    return usbd_unit_ctrl_out(&set_cfg, NULL, 0);
}

typedef struct uvc_send_helper_t {
    vsf_eda_t       eda;
    vk_usbd_uvc_t  *uvc;
    uint8_t        *buf;
    uint32_t        size;
    vsf_err_t       err;
    uint32_t        calls;
} uvc_send_helper_t;

static void __uvc_send_helper_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    uvc_send_helper_t *h = vsf_container_of(eda, uvc_send_helper_t, eda);
    if (evt == VSF_EVT_USER) {
        h->err = vk_usbd_uvc_send_packet(h->uvc, h->buf, h->size);
        h->calls++;
    }
}

static vsf_err_t __invoke_uvc_send_in_eda(uvc_send_helper_t *h, vk_usbd_uvc_t *uvc, uint8_t *buf, uint32_t size)
{
    if (h->calls == 0u) {
        memset(h, 0, sizeof(*h));
        h->eda.fn.evthandler = __uvc_send_helper_evthandler;
        vsf_eda_init(&h->eda, vsf_prio_0);
        usbd_unit_host_pump();
    }
    h->uvc = uvc;
    h->buf = buf;
    h->size = size;
    vsf_eda_post_evt(&h->eda, VSF_EVT_USER);
    usbd_unit_host_pump();
    return h->err;
}

static void __vsf_test_usbd_uvc_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* vs_class_init sets dev/ifs, and __vk_usbd_uvc_class_fini clears dev/ifs/trans_in.size */
        uvc_fixture_t f;
        __setup_uvc_device(&f);

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner,
            vk_usbd_uvc_stream_class.init(&f.dev, &f.ifs[1]));
        VSF_TEST_ASSERT_CTX(runner, f.uvc.dev == &f.dev);
        VSF_TEST_ASSERT_CTX(runner, f.uvc.ifs == &f.ifs[1]);
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner,
            vk_usbd_uvc_stream_class.fini(&f.dev, &f.ifs[1]));
        VSF_TEST_ASSERT_CTX(runner, f.uvc.dev == NULL);
        VSF_TEST_ASSERT_CTX(runner, f.uvc.ifs == NULL);

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, __configure_uvc(&f));
        VSF_TEST_ASSERT_CTX(runner, f.dev.configured);
        VSF_TEST_ASSERT_CTX(runner, f.uvc.dev == &f.dev);
        VSF_TEST_ASSERT_CTX(runner, f.uvc.ifs == &f.ifs[1]);

        f.uvc.trans_in.size = 42u;
        usbd_unit_send_reset();
        VSF_TEST_ASSERT_CTX(runner, !f.dev.configured);
        VSF_TEST_ASSERT_CTX(runner, f.uvc.dev == NULL);
        VSF_TEST_ASSERT_CTX(runner, f.uvc.ifs == NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.uvc.trans_in.size, 0u);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else if (case_idx == 1u) {
        /* vk_usbd_uvc_send_packet guards: NOT_READY when dev==NULL, BUSY when size!=0, and resets size on ep_send fail */
        uvc_fixture_t f;
        __setup_uvc_device(&f);

        uint8_t pkt[100];
        memset(pkt, 0x7E, sizeof(pkt));
        uvc_send_helper_t helper;
        memset(&helper, 0, sizeof(helper));

        /* Unconfigured: uvc.dev == NULL -> VSF_ERR_NOT_READY */
        VSF_TEST_ASSERT_ERR_CTX(runner,
            __invoke_uvc_send_in_eda(&helper, &f.uvc, pkt, sizeof(pkt)), VSF_ERR_NOT_READY);

        /* Transaction mode on EP1 IN so first 64B leaves 36B remaining in trans_in.size */
        g_usbd_dcd.ep_tx_mode[1] = true;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, __configure_uvc(&f));

        /* Send failure must return error AND reset trans_in.size to 0 so retry is not stuck in BUSY */
        g_usbd_dcd.ep_tx_write_buffer_ret = VSF_ERR_FAIL;
        VSF_TEST_ASSERT_ERR_CTX(runner,
            __invoke_uvc_send_in_eda(&helper, &f.uvc, pkt, sizeof(pkt)), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.uvc.trans_in.size, 0u);

        /* Clear failure -> first packet starts and leaves 36B pending; second packet must return VSF_ERR_BUSY */
        g_usbd_dcd.ep_tx_write_buffer_ret = VSF_ERR_NONE;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner,
            __invoke_uvc_send_in_eda(&helper, &f.uvc, pkt, sizeof(pkt)));
        VSF_TEST_ASSERT_EQ_CTX(runner, f.uvc.trans_in.size, 36u);
        VSF_TEST_ASSERT_ERR_CTX(runner,
            __invoke_uvc_send_in_eda(&helper, &f.uvc, pkt, sizeof(pkt)), VSF_ERR_BUSY);

        vsf_eda_fini(&helper.eda);
        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else if (case_idx == 2u) {
        /* 4-byte UVC control GET/SET buffer handling (size <= 4) and unsupported request rejection */
        uvc_fixture_t f;
        __setup_uvc_device(&f);
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, __configure_uvc(&f));

        uint8_t buf[4] = { 0 };
        uint32_t got = 0;

        struct usb_ctrlrequest_t get_cur = {
            .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_UVC_REQ_GET | USB_UVC_REQ_CUR,
            .wValue = (0x02u << 8),
            .wIndex = (1u << 8) | 0u,
            .wLength = 4,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_cur, buf, sizeof(buf), &got));
        VSF_TEST_ASSERT_EQ_CTX(runner, got, 4u);
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, __read_le32(buf), 0x01020304u);

        struct usb_ctrlrequest_t get_min = get_cur;
        get_min.bRequest = USB_UVC_REQ_GET | USB_UVC_REQ_MIN;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_min, buf, sizeof(buf), &got));
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, __read_le32(buf), 0x11223344u);

        struct usb_ctrlrequest_t get_max = get_cur;
        get_max.bRequest = USB_UVC_REQ_GET | USB_UVC_REQ_MAX;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_max, buf, sizeof(buf), &got));
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, __read_le32(buf), 0x55667788u);

        struct usb_ctrlrequest_t get_def = get_cur;
        get_def.bRequest = USB_UVC_REQ_GET | USB_UVC_REQ_DEF;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_def, buf, sizeof(buf), &got));
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, __read_le32(buf), 0xAABBCCDDu);

        const uint8_t new_val[4] = { 0x78, 0x56, 0x34, 0x12 };
        struct usb_ctrlrequest_t set_cur = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_UVC_REQ_SET | USB_UVC_REQ_CUR,
            .wValue = (0x02u << 8),
            .wIndex = (1u << 8) | 0u,
            .wLength = 4,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_cur, new_val, sizeof(new_val)));
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, f.ctrl.cur.uval32, 0x12345678u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.on_set_cnt, 1u);

        struct usb_ctrlrequest_t get_info = get_cur;
        get_info.bRequest = USB_UVC_REQ_GET | USB_UVC_REQ_INFO;
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&get_info, buf, sizeof(buf), &got), VSF_ERR_FAIL);

        struct usb_ctrlrequest_t get_unknown = get_cur;
        get_unknown.bRequest = USB_UVC_REQ_GET | 0x0Fu;
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&get_unknown, buf, sizeof(buf), &got), VSF_ERR_FAIL);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_uvc_unit = {
    .name       = "usbd_uvc_unit",
    .tags       = "unit,usb,usbd,uvc",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_usbd_uvc_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_uvc_unit);
