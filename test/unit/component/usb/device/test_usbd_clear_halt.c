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

#define CLEAR_HALT_EP_IN    (USB_DIR_IN | 1u)
#define CLEAR_HALT_EP_OUT   (USB_DIR_OUT | 1u)
#define CLEAR_HALT_CFG_LEN  (USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE + 2u * USB_DT_ENDPOINT_SIZE)

typedef struct clear_halt_tracker_t {
    uint32_t    prep_cnt;
} clear_halt_tracker_t;

static vsf_err_t __clear_halt_req_prep(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    clear_halt_tracker_t *t = ifs->class_param;
    VSF_UNUSED_PARAM(dev);
    t->prep_cnt++;
    return VSF_ERR_NONE;
}

static const vk_usbd_class_op_t __clear_halt_class_op = {
    .request_prepare = __clear_halt_req_prep,
};

static const uint8_t __clear_halt_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64,
    0x34, 0x12, 0x11, 0x01,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

static const uint8_t __clear_halt_cfg_desc[CLEAR_HALT_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(CLEAR_HALT_CFG_LEN),
    1, 1, 0, USB_CONFIG_ATT_ONE, 50,

    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE,
    0, 0, 2, 0xFF, 0x00, 0x00, 0,

    USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT,
    CLEAR_HALT_EP_IN, USB_EP_TYPE_BULK, USB_DESC_WORD(64), 0,

    USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT,
    CLEAR_HALT_EP_OUT, USB_EP_TYPE_BULK, USB_DESC_WORD(64), 0,
};

static vk_usbd_desc_t __clear_halt_descs[] = {
    VSF_USBD_DESC_DEVICE(__clear_halt_dev_desc, sizeof(__clear_halt_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __clear_halt_cfg_desc, sizeof(__clear_halt_cfg_desc)),
};

typedef struct clear_halt_fixture_t {
    clear_halt_tracker_t    tracker;
    vk_usbd_ifs_t           ifs[1];
    vk_usbd_cfg_t           cfg[1];
    vk_usbd_dev_t           dev;
} clear_halt_fixture_t;

static void __setup_clear_halt_device(clear_halt_fixture_t *f, bool configure)
{
    usbd_unit_mock_reset();
    memset(f, 0, sizeof(*f));

    f->ifs[0].class_op = &__clear_halt_class_op;
    f->ifs[0].class_param = &f->tracker;

    f->cfg[0].configuration_value = 1;
    f->cfg[0].num_of_ifs = 1;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__clear_halt_descs);
    f->dev.desc = __clear_halt_descs;
    f->dev.config = f->cfg;
    f->dev.drv = &usbd_unit_mock_dcd;

    vk_usbd_init(&f->dev);
    vk_usbd_connect(&f->dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();

    if (configure) {
        struct usb_ctrlrequest_t set_cfg = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
            .bRequest     = USB_REQ_SET_CONFIGURATION,
            .wValue       = 1,
            .wIndex       = 0,
            .wLength      = 0,
        };
        CHECK(usbd_unit_ctrl_out(&set_cfg, NULL, 0) == VSF_ERR_NONE);
    }
}

static void __assert_clear_halt_stalls(vsf_test_ctx_t *runner, uint16_t ep)
{
    struct usb_ctrlrequest_t clr = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT,
        .bRequest     = USB_REQ_CLEAR_FEATURE,
        .wValue       = USB_ENDPOINT_HALT,
        .wIndex       = ep,
        .wLength      = 0,
    };
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
}

static void __vsf_test_usbd_clear_halt_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* Before SET_CONFIGURATION: non-zero EPs must STALL EP0 instead of hitting VSF_USB_ASSERT */
        clear_halt_fixture_t f;
        __setup_clear_halt_device(&f, false);

        __assert_clear_halt_stalls(runner, 0x0081u);
        __assert_clear_halt_stalls(runner, 0x0001u);
        __assert_clear_halt_stalls(runner, 0x0089u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.tracker.prep_cnt, 0u);

        /* EP0 clear halt remains valid before SET_CONFIGURATION */
        struct usb_ctrlrequest_t clr_ep0 = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT,
            .bRequest     = USB_REQ_CLEAR_FEATURE,
            .wValue       = USB_ENDPOINT_HALT,
            .wIndex       = 0x0000u,
            .wLength      = 0,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ep0, NULL, 0));

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else if (case_idx == 1u) {
        /* Configured: unmapped EP (0x89, 0x80) STALLs EP0; mapped EP (0x81) clears halt */
        clear_halt_fixture_t f;
        __setup_clear_halt_device(&f, true);

        __assert_clear_halt_stalls(runner, 0x0089u);
        __assert_clear_halt_stalls(runner, 0x0080u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.tracker.prep_cnt, 0u);

        g_usbd_dcd.in_ep[1].stalled = true;
        struct usb_ctrlrequest_t clr_ep1 = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT,
            .bRequest     = USB_REQ_CLEAR_FEATURE,
            .wValue       = USB_ENDPOINT_HALT,
            .wIndex       = CLEAR_HALT_EP_IN,
            .wLength      = 0,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ep1, NULL, 0));
        VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[1].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[1].clear_stall_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.tracker.prep_cnt, 1u);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_clear_halt_unit = {
    .name       = "usbd_clear_halt_unit",
    .tags       = "unit,usb,usbd",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_usbd_clear_halt_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_clear_halt_unit);
