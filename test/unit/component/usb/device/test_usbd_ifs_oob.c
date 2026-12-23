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

typedef struct ifs_oob_tracker_t {
    uint32_t    prep_cnt;
    uint32_t    proc_cnt;
} ifs_oob_tracker_t;

static vsf_err_t __ifs_oob_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    ifs_oob_tracker_t *t = ifs->class_param;
    VSF_UNUSED_PARAM(dev);
    t->prep_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __ifs_oob_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    ifs_oob_tracker_t *t = ifs->class_param;
    VSF_UNUSED_PARAM(dev);
    t->proc_cnt++;
    return VSF_ERR_NONE;
}

static const vk_usbd_class_op_t __ifs_oob_class_op = {
    .request_prepare = __ifs_oob_request_prepare,
    .request_process = __ifs_oob_request_process,
};

static const uint8_t __ifs_oob_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64,
    0x34, 0x12, 0x10, 0x01,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

#define IFS_OOB_CFG_LEN (USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE)
static const uint8_t __ifs_oob_cfg_desc[IFS_OOB_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(IFS_OOB_CFG_LEN),
    1, 1, 0, USB_CONFIG_ATT_ONE, 50,

    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE,
    0, 0, 0, 0xFF, 0x00, 0x00, 0,
};

static vk_usbd_desc_t __ifs_oob_descs[] = {
    VSF_USBD_DESC_DEVICE(__ifs_oob_dev_desc, sizeof(__ifs_oob_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __ifs_oob_cfg_desc, sizeof(__ifs_oob_cfg_desc)),
};

/* Global 1-element array so out-of-bounds &config->ifs[ifs_idx] triggers ASan global-buffer-overflow */
static ifs_oob_tracker_t __ifs_oob_tracker;
static vk_usbd_ifs_t     __ifs_oob_ifs[1];
static vk_usbd_cfg_t     __ifs_oob_cfg[1];
static vk_usbd_dev_t     __ifs_oob_dev;

static void __setup_ifs_oob_device(bool configure)
{
    usbd_unit_mock_reset();
    memset(&__ifs_oob_tracker, 0, sizeof(__ifs_oob_tracker));
    memset(__ifs_oob_ifs, 0, sizeof(__ifs_oob_ifs));
    memset(__ifs_oob_cfg, 0, sizeof(__ifs_oob_cfg));
    memset(&__ifs_oob_dev, 0, sizeof(__ifs_oob_dev));

    __ifs_oob_ifs[0].class_op = &__ifs_oob_class_op;
    __ifs_oob_ifs[0].class_param = &__ifs_oob_tracker;

    __ifs_oob_cfg[0].configuration_value = 1;
    __ifs_oob_cfg[0].num_of_ifs = 1;
    __ifs_oob_cfg[0].ifs = __ifs_oob_ifs;

    __ifs_oob_dev.speed = USB_DC_SPEED_FULL;
    __ifs_oob_dev.num_of_config = 1;
    __ifs_oob_dev.num_of_desc = dimof(__ifs_oob_descs);
    __ifs_oob_dev.desc = __ifs_oob_descs;
    __ifs_oob_dev.config = __ifs_oob_cfg;
    __ifs_oob_dev.drv = &usbd_unit_mock_dcd;

    vk_usbd_init(&__ifs_oob_dev);
    vk_usbd_connect(&__ifs_oob_dev);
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

static void __assert_oob_ifs_stalled(vsf_test_ctx_t *runner, uint16_t wIndex)
{
    uint8_t buf[2] = { 0xAAu, 0xAAu };
    uint32_t got = 0u;

    struct usb_ctrlrequest_t get_ifs = {
        .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest     = USB_REQ_GET_INTERFACE,
        .wValue       = 0,
        .wIndex       = wIndex,
        .wLength      = 1,
    };
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&get_ifs, buf, 1, &got), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);

    struct usb_ctrlrequest_t get_status = {
        .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest     = USB_REQ_GET_STATUS,
        .wValue       = 0,
        .wIndex       = wIndex,
        .wLength      = 2,
    };
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&get_status, buf, 2, &got), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);

    struct usb_ctrlrequest_t set_ifs = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest     = USB_REQ_SET_INTERFACE,
        .wValue       = 0,
        .wIndex       = wIndex,
        .wLength      = 0,
    };
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&set_ifs, NULL, 0), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
}

static void __vsf_test_usbd_ifs_oob_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __setup_ifs_oob_device(true);

        /* OOB wIndex (1, 5, and 0x0100 which wraps uint8_t to 0) must STALL without OOB read */
        __assert_oob_ifs_stalled(runner, 1u);
        __assert_oob_ifs_stalled(runner, 5u);
        __assert_oob_ifs_stalled(runner, 0x0100u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __ifs_oob_tracker.prep_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __ifs_oob_tracker.proc_cnt, 0u);

        /* In-bounds wIndex = 0 continues to work normally */
        struct usb_ctrlrequest_t set_ifs0 = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
            .bRequest     = USB_REQ_SET_INTERFACE,
            .wValue       = 1,
            .wIndex       = 0,
            .wLength      = 0,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_ifs0, NULL, 0));
        VSF_TEST_ASSERT_EQ_CTX(runner, __ifs_oob_tracker.prep_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __ifs_oob_tracker.proc_cnt, 1u);

        uint8_t alt = 0xFFu;
        uint32_t got = 0u;
        struct usb_ctrlrequest_t get_ifs0 = {
            .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
            .bRequest     = USB_REQ_GET_INTERFACE,
            .wValue       = 0,
            .wIndex       = 0,
            .wLength      = 1,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_ifs0, &alt, 1, &got));
        VSF_TEST_ASSERT_EQ_CTX(runner, got, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, alt, 1u);

        uint8_t status[2] = { 0xFFu, 0xFFu };
        struct usb_ctrlrequest_t get_status0 = {
            .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
            .bRequest     = USB_REQ_GET_STATUS,
            .wValue       = 0,
            .wIndex       = 0,
            .wLength      = 2,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_status0, status, 2, &got));
        VSF_TEST_ASSERT_EQ_CTX(runner, got, 2u);
        VSF_TEST_ASSERT_EQ_CTX(runner, status[0], 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, status[1], 0u);

        vk_usbd_fini(&__ifs_oob_dev);
        usbd_unit_host_pump();
    } else if (case_idx == 1u) {
        /* Unconfigured state with OOB wIndex must also STALL cleanly without OOB read */
        __setup_ifs_oob_device(false);
        __assert_oob_ifs_stalled(runner, 1u);
        __assert_oob_ifs_stalled(runner, 0x0105u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __ifs_oob_tracker.prep_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __ifs_oob_tracker.proc_cnt, 0u);

        vk_usbd_fini(&__ifs_oob_dev);
        usbd_unit_host_pump();
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_ifs_oob_unit = {
    .name       = "usbd_ifs_oob_unit",
    .tags       = "unit,usb,usbd",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_usbd_ifs_oob_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_ifs_oob_unit);
