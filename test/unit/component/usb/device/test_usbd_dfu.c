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
#define __VSF_USBD_DFU_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define DFU_XFER_SIZE   32u
#define DFU_CFG_LEN     (USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE + USB_DT_DFU_FUNCTIONAL_SIZE)

static struct {
    uint32_t    download_cnt;
    uint32_t    last_addr;
    uint16_t    last_size;
    uint8_t     last_data[DFU_XFER_SIZE];
} __g_dfu_cb;

void vsf_usbd_dfu_download(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t size)
{
    VSF_UNUSED_PARAM(dfu);
    __g_dfu_cb.download_cnt++;
    __g_dfu_cb.last_addr = addr;
    __g_dfu_cb.last_size = size;
    if ((buffer != NULL) && (size > 0u) && (size <= sizeof(__g_dfu_cb.last_data))) {
        memcpy(__g_dfu_cb.last_data, buffer, size);
    }
}

static const uint8_t __dfu_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64,
    0x34, 0x12, 0x01, 0xDF,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

static const uint8_t __dfu_cfg_desc[DFU_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(DFU_CFG_LEN),
    1, 1, 0, USB_CONFIG_ATT_ONE, 50,
    USB_DESC_DFU(0, 0, USB_DFU_PROTOCOL_DFU, 0x07, 100, DFU_XFER_SIZE)
};

static vk_usbd_desc_t __dfu_descs[] = {
    VSF_USBD_DESC_DEVICE(__dfu_dev_desc, sizeof(__dfu_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __dfu_cfg_desc, sizeof(__dfu_cfg_desc)),
};

typedef struct dfu_fixture_t {
    uint8_t         xfer_buf[DFU_XFER_SIZE];
    vk_usbd_dfu_t   dfu;
    vk_usbd_ifs_t   ifs[1];
    vk_usbd_cfg_t   cfg[1];
    vk_usbd_dev_t   dev;
} dfu_fixture_t;

static void __setup_dfu_device(dfu_fixture_t *f)
{
    usbd_unit_mock_reset();
    memset(&__g_dfu_cb, 0, sizeof(__g_dfu_cb));
    memset(f, 0, sizeof(*f));

    vk_usbd_dfu_t dfu_init = {
        USB_DFU_PARAM(USB_DFU_PROTOCOL_DFU, 0x07, DFU_XFER_SIZE, f->xfer_buf)
    };
    memcpy(&f->dfu, &dfu_init, sizeof(f->dfu));

    f->ifs[0].class_op = &vk_usbd_dfu;
    f->ifs[0].class_param = &f->dfu;

    f->cfg[0].configuration_value = 1;
    f->cfg[0].num_of_ifs = 1;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__dfu_descs);
    f->dev.desc = __dfu_descs;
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

static void __vsf_test_usbd_dfu_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* Reject DNLOAD when wLength > transfer_size in both request_prepare and request_process */
        dfu_fixture_t f;
        __setup_dfu_device(&f);
        VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

        uint8_t oversized[DFU_XFER_SIZE + 8u];
        memset(oversized, 0xAA, sizeof(oversized));

        struct usb_ctrlrequest_t bad_dnload = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_DFUREQ_DNLOAD,
            .wValue = 0,
            .wIndex = 0,
            .wLength = DFU_XFER_SIZE + 1u,
        };
        VSF_TEST_ASSERT_EQ_CTX(runner,
            usbd_unit_ctrl_out(&bad_dnload, oversized, sizeof(oversized)), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);

        /* Also verify request_process rejects wLength > transfer_size directly */
        f.dev.ctrl_handler.request = bad_dnload;
        VSF_TEST_ASSERT_EQ_CTX(runner,
            vk_usbd_dfu.request_process(&f.dev, &f.ifs[0]), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else if (case_idx == 1u) {
        /* Valid DNLOAD with wLength == transfer_size and zero-length manifest */
        dfu_fixture_t f;
        __setup_dfu_device(&f);
        VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

        uint8_t payload[DFU_XFER_SIZE];
        for (uint32_t i = 0u; i < DFU_XFER_SIZE; i++) {
            payload[i] = (uint8_t)(0x30u + i);
        }

        struct usb_ctrlrequest_t good_dnload = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_DFUREQ_DNLOAD,
            .wValue = 0,
            .wIndex = 0,
            .wLength = DFU_XFER_SIZE,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner,
            usbd_unit_ctrl_out(&good_dnload, payload, sizeof(payload)));
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.last_size, DFU_XFER_SIZE);
        VSF_TEST_ASSERT_MEM_EQ_CTX(runner, __g_dfu_cb.last_data, payload, DFU_XFER_SIZE);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuDNLOAD_SYNC);

        struct usb_ctrlrequest_t zlp_dnload = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_DFUREQ_DNLOAD,
            .wValue = 0,
            .wIndex = 0,
            .wLength = 0,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&zlp_dnload, NULL, 0));
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 2u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuMANIFEST_SYNC);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_dfu_unit = {
    .name       = "usbd_dfu_unit",
    .tags       = "unit,usb,usbd,dfu",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_usbd_dfu_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_dfu_unit);
