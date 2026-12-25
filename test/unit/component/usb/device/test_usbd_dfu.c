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
    bool        upload_supported;
    uint16_t    upload_image_len;
    uint8_t     upload_image[64];
    uint32_t    upload_cnt;
    uint16_t    force_oversize_reply;
} __g_dfu_cb;

vsf_err_t vsf_usbd_dfu_download(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t size)
{
    VSF_UNUSED_PARAM(dfu);
    __g_dfu_cb.download_cnt++;
    __g_dfu_cb.last_addr = addr;
    __g_dfu_cb.last_size = size;
    if ((buffer != NULL) && (size > 0u) && (size <= sizeof(__g_dfu_cb.last_data))) {
        memcpy(__g_dfu_cb.last_data, buffer, size);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_usbd_dfu_upload(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t *size)
{
    VSF_UNUSED_PARAM(dfu);
    __g_dfu_cb.upload_cnt++;
    if (!__g_dfu_cb.upload_supported) {
        return VSF_ERR_NOT_SUPPORT;
    }
    if (__g_dfu_cb.force_oversize_reply > 0u) {
        *size = __g_dfu_cb.force_oversize_reply;
        return VSF_ERR_NONE;
    }
    if (addr >= __g_dfu_cb.upload_image_len) {
        *size = 0u;
        return VSF_ERR_NONE;
    }
    uint32_t rem = (uint32_t)__g_dfu_cb.upload_image_len - addr;
    uint16_t n = (rem < *size) ? (uint16_t)rem : *size;
    memcpy(buffer, &__g_dfu_cb.upload_image[addr], n);
    *size = n;
    return VSF_ERR_NONE;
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

static void __teardown_dfu_device(dfu_fixture_t *f)
{
    vk_usbd_fini(&f->dev);
    usbd_unit_host_pump();
}

static struct usb_ctrlrequest_t __dfu_out_req(uint8_t bRequest, uint16_t wValue, uint16_t wLength)
{
    struct usb_ctrlrequest_t req = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = bRequest,
        .wValue = wValue,
        .wIndex = 0,
        .wLength = wLength,
    };
    return req;
}

static struct usb_ctrlrequest_t __dfu_in_req(uint8_t bRequest, uint16_t wValue, uint16_t wLength)
{
    struct usb_ctrlrequest_t req = {
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = bRequest,
        .wValue = wValue,
        .wIndex = 0,
        .wLength = wLength,
    };
    return req;
}

static void __case_oversize_dnload(vsf_test_ctx_t *runner)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f);
    VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

    uint8_t oversized[DFU_XFER_SIZE + 8u];
    memset(oversized, 0xAA, sizeof(oversized));

    struct usb_ctrlrequest_t bad_dnload = __dfu_out_req(USB_DFUREQ_DNLOAD, 0u, DFU_XFER_SIZE + 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner,
        usbd_unit_ctrl_out(&bad_dnload, oversized, sizeof(oversized)), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

    struct usb_ctrlrequest_t clr = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 0u, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_OK);

    /* Direct request_process also rejects wLength > transfer_size without mutating state */
    f.dev.ctrl_handler.request = bad_dnload;
    VSF_TEST_ASSERT_EQ_CTX(runner,
        vk_usbd_dfu.request_process(&f.dev, &f.ifs[0]), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);

    __teardown_dfu_device(&f);
}

static void __case_valid_dnload_manifest(vsf_test_ctx_t *runner)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f);
    VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

    uint8_t payload[DFU_XFER_SIZE];
    for (uint32_t i = 0u; i < DFU_XFER_SIZE; i++) {
        payload[i] = (uint8_t)(0x30u + i);
    }

    struct usb_ctrlrequest_t good_dnload = __dfu_out_req(USB_DFUREQ_DNLOAD, 0u, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner,
        usbd_unit_ctrl_out(&good_dnload, payload, sizeof(payload)));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.last_size, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_MEM_EQ_CTX(runner, __g_dfu_cb.last_data, payload, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuDNLOAD_SYNC);

    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuDNLOAD_IDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.addr, DFU_XFER_SIZE);

    struct usb_ctrlrequest_t zlp_dnload = __dfu_out_req(USB_DFUREQ_DNLOAD, 1u, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&zlp_dnload, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuMANIFEST_SYNC);

    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuMANIFEST_SYNC);

    uint8_t status_buf[6] = { 0 };
    uint32_t status_len = 0u;
    struct usb_ctrlrequest_t getstatus = __dfu_in_req(USB_DFUREQ_GETSTATUS, 0u, 6u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner,
        usbd_unit_ctrl_in(&getstatus, status_buf, sizeof(status_buf), &status_len));
    VSF_TEST_ASSERT_EQ_CTX(runner, status_len, 6u);
    VSF_TEST_ASSERT_EQ_CTX(runner, status_buf[0], DFU_OK);
    VSF_TEST_ASSERT_EQ_CTX(runner, status_buf[4], DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.addr, 0u);

    __teardown_dfu_device(&f);
}

static void __case_zero_dnload_in_dfuidle(vsf_test_ctx_t *runner)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f);

    struct usb_ctrlrequest_t zlp_idle = __dfu_out_req(USB_DFUREQ_DNLOAD, 0u, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&zlp_idle, NULL, 0), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

    struct usb_ctrlrequest_t clr = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 0u, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));
    f.dev.ctrl_handler.request = zlp_idle;
    VSF_TEST_ASSERT_EQ_CTX(runner,
        vk_usbd_dfu.request_process(&f.dev, &f.ifs[0]), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 0u);

    __teardown_dfu_device(&f);
}

static void __case_dnload_invalid_states(vsf_test_ctx_t *runner)
{
    static const uint8_t invalid_states[] = {
        DFU_dfuDNLOAD_SYNC,
        DFU_dfuDNBUSY,
        DFU_dfuMANIFEST_SYNC,
        DFU_dfuMANIFEST,
        DFU_dfuMANIFEST_WAIT_RESET,
        DFU_dfuUPLOAD_IDLE,
        DFU_dfuERROR,
    };

    dfu_fixture_t f;
    __setup_dfu_device(&f);
    uint8_t payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

    for (uint32_t i = 0u; i < dimof(invalid_states); i++) {
        f.dfu.status.bState = invalid_states[i];
        f.dfu.status.bStatus = (invalid_states[i] == DFU_dfuERROR) ? DFU_errPROG : DFU_OK;
        f.dfu.block_idx = 0u;
        struct usb_ctrlrequest_t dn = __dfu_out_req(USB_DFUREQ_DNLOAD, 0u, sizeof(payload));
        VSF_TEST_ASSERT_EQ_CTX(runner,
            usbd_unit_ctrl_out(&dn, payload, sizeof(payload)), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.download_cnt, 0u);
    }

    __teardown_dfu_device(&f);
}

static void __case_clrstatus_states(vsf_test_ctx_t *runner)
{
    static const uint8_t non_err_states[] = {
        DFU_dfuIDLE,
        DFU_dfuDNLOAD_SYNC,
        DFU_dfuDNBUSY,
        DFU_dfuDNLOAD_IDLE,
        DFU_dfuMANIFEST_SYNC,
        DFU_dfuMANIFEST,
        DFU_dfuMANIFEST_WAIT_RESET,
        DFU_dfuUPLOAD_IDLE,
    };

    dfu_fixture_t f;
    __setup_dfu_device(&f);

    for (uint32_t i = 0u; i < dimof(non_err_states); i++) {
        f.dfu.status.bState = non_err_states[i];
        f.dfu.status.bStatus = DFU_OK;
        struct usb_ctrlrequest_t clr = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 0u, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);
    }

    f.dfu.block_idx = 3u;
    f.dfu.addr = 96u;
    f.dfu.cur_size = 16u;
    struct usb_ctrlrequest_t clr_ok = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 0u, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_OK);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.addr, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.cur_size, 0u);

    __teardown_dfu_device(&f);
}

static void __case_req_wvalue_wlength_validation(vsf_test_ctx_t *runner)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f);
    uint8_t buf[16] = { 0 };
    uint32_t rlen = 0u;
    struct usb_ctrlrequest_t clr_ok = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 0u, 0u);

    /* GETSTATE: valid (wValue=0, wLength=1) vs invalid */
    struct usb_ctrlrequest_t gs_ok = __dfu_in_req(USB_DFUREQ_GETSTATE, 0u, 1u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&gs_ok, buf, sizeof(buf), &rlen));
    VSF_TEST_ASSERT_EQ_CTX(runner, rlen, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, buf[0], DFU_dfuIDLE);

    struct usb_ctrlrequest_t gs_bad_wv = __dfu_in_req(USB_DFUREQ_GETSTATE, 1u, 1u);
    struct usb_ctrlrequest_t gs_bad_wl0 = __dfu_in_req(USB_DFUREQ_GETSTATE, 0u, 0u);
    struct usb_ctrlrequest_t gs_bad_wl2 = __dfu_in_req(USB_DFUREQ_GETSTATE, 0u, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gs_bad_wv, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gs_bad_wl0, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gs_bad_wl2, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    f.dev.ctrl_handler.request = gs_bad_wl2;
    VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbd_dfu.request_process(&f.dev, &f.ifs[0]), VSF_ERR_FAIL);

    /* GETSTATUS: valid (wValue=0, wLength=6) vs invalid */
    struct usb_ctrlrequest_t st_ok = __dfu_in_req(USB_DFUREQ_GETSTATUS, 0u, 6u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&st_ok, buf, sizeof(buf), &rlen));
    VSF_TEST_ASSERT_EQ_CTX(runner, rlen, 6u);

    struct usb_ctrlrequest_t st_bad_wv = __dfu_in_req(USB_DFUREQ_GETSTATUS, 1u, 6u);
    struct usb_ctrlrequest_t st_bad_wl5 = __dfu_in_req(USB_DFUREQ_GETSTATUS, 0u, 5u);
    struct usb_ctrlrequest_t st_bad_wl7 = __dfu_in_req(USB_DFUREQ_GETSTATUS, 0u, 7u);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&st_bad_wv, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&st_bad_wl5, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&st_bad_wl7, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    f.dev.ctrl_handler.request = st_bad_wl5;
    VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbd_dfu.request_process(&f.dev, &f.ifs[0]), VSF_ERR_FAIL);

    /* CLRSTATUS: valid (wValue=0, wLength=0) vs invalid */
    f.dfu.status.bState = DFU_dfuERROR;
    f.dfu.status.bStatus = DFU_errPROG;
    struct usb_ctrlrequest_t clr_bad_wv = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 1u, 0u);
    struct usb_ctrlrequest_t clr_bad_wl = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 0u, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&clr_bad_wv, NULL, 0), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&clr_bad_wl, buf, 1), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    f.dev.ctrl_handler.request = clr_bad_wv;
    VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbd_dfu.request_process(&f.dev, &f.ifs[0]), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);

    /* ABORT: valid (wValue=0, wLength=0) vs invalid */
    f.dfu.status.bState = DFU_dfuDNLOAD_IDLE;
    struct usb_ctrlrequest_t abt_bad_wv = __dfu_out_req(USB_DFUREQ_ABORT, 1u, 0u);
    struct usb_ctrlrequest_t abt_bad_wl = __dfu_out_req(USB_DFUREQ_ABORT, 0u, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&abt_bad_wv, NULL, 0), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    f.dfu.status.bState = DFU_dfuDNLOAD_IDLE;
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&abt_bad_wl, buf, 1), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr_ok, NULL, 0));
    f.dfu.status.bState = DFU_dfuDNLOAD_IDLE;
    f.dev.ctrl_handler.request = abt_bad_wl;
    VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbd_dfu.request_process(&f.dev, &f.ifs[0]), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuDNLOAD_IDLE);

    struct usb_ctrlrequest_t abt_ok = __dfu_out_req(USB_DFUREQ_ABORT, 0u, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&abt_ok, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);

    __teardown_dfu_device(&f);
}

static void __case_abort_states(vsf_test_ctx_t *runner)
{
    static const uint8_t legal_states[] = {
        DFU_dfuIDLE,
        DFU_dfuDNLOAD_SYNC,
        DFU_dfuDNLOAD_IDLE,
        DFU_dfuMANIFEST_SYNC,
        DFU_dfuUPLOAD_IDLE,
    };
    static const uint8_t illegal_states[] = {
        DFU_dfuDNBUSY,
        DFU_dfuMANIFEST,
        DFU_dfuMANIFEST_WAIT_RESET,
        DFU_dfuERROR,
    };

    dfu_fixture_t f;
    __setup_dfu_device(&f);

    for (uint32_t i = 0u; i < dimof(legal_states); i++) {
        f.dfu.status.bState = legal_states[i];
        f.dfu.status.bStatus = DFU_OK;
        f.dfu.block_idx = 2u;
        f.dfu.addr = 64u;
        f.dfu.cur_size = 8u;
        struct usb_ctrlrequest_t abt = __dfu_out_req(USB_DFUREQ_ABORT, 0u, 0u);
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&abt, NULL, 0));
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_OK);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.addr, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.cur_size, 0u);
    }

    for (uint32_t i = 0u; i < dimof(illegal_states); i++) {
        f.dfu.status.bState = illegal_states[i];
        f.dfu.status.bStatus = (illegal_states[i] == DFU_dfuERROR) ? DFU_errPROG : DFU_OK;
        struct usb_ctrlrequest_t abt = __dfu_out_req(USB_DFUREQ_ABORT, 0u, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&abt, NULL, 0), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);
    }

    __teardown_dfu_device(&f);
}

static void __case_getstatus_fresh_and_illegal(vsf_test_ctx_t *runner)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f);
    uint8_t buf[6] = { 0 };
    uint32_t len = 0u;

    /* Pending download: GETSTATUS transitions dfuDNLOAD_SYNC -> dfuDNBUSY before sending */
    uint8_t payload[8] = { 0x11 };
    struct usb_ctrlrequest_t dn = __dfu_out_req(USB_DFUREQ_DNLOAD, 0u, sizeof(payload));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&dn, payload, sizeof(payload)));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuDNLOAD_SYNC);

    struct usb_ctrlrequest_t gs = __dfu_in_req(USB_DFUREQ_GETSTATUS, 0u, 6u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&gs, buf, sizeof(buf), &len));
    VSF_TEST_ASSERT_EQ_CTX(runner, len, 6u);
    VSF_TEST_ASSERT_EQ_CTX(runner, buf[4], DFU_dfuDNBUSY);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuDNBUSY);

    /* GETSTATUS / GETSTATE illegal in dfuDNBUSY */
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gs, buf, sizeof(buf), &len), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

    f.dfu.status.bState = DFU_dfuDNBUSY;
    f.dfu.status.bStatus = DFU_OK;
    struct usb_ctrlrequest_t gst = __dfu_in_req(USB_DFUREQ_GETSTATE, 0u, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gst, buf, 1u, &len), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

    /* Pending manifest: GETSTATUS transitions dfuMANIFEST_SYNC -> dfuMANIFEST before sending */
    f.dfu.status.bState = DFU_dfuMANIFEST_SYNC;
    f.dfu.status.bStatus = DFU_OK;
    f.dfu.manifest_done = 0u;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&gs, buf, sizeof(buf), &len));
    VSF_TEST_ASSERT_EQ_CTX(runner, buf[4], DFU_dfuMANIFEST);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuMANIFEST);

    /* GETSTATUS / GETSTATE illegal in dfuMANIFEST */
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gs, buf, sizeof(buf), &len), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

    f.dfu.status.bState = DFU_dfuMANIFEST;
    f.dfu.status.bStatus = DFU_OK;
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gst, buf, 1u, &len), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

    /* Non-manifest-tolerant completion enters dfuMANIFEST_WAIT_RESET; GETSTATE and GETSTATUS stall */
    f.dfu.attribute = 0x03u;
    f.dfu.status.bState = DFU_dfuMANIFEST;
    f.dfu.status.bStatus = DFU_OK;
    f.dfu.cur_size = 0u;
    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuMANIFEST_WAIT_RESET);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gst, buf, 1u, &len), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

    f.dfu.status.bState = DFU_dfuMANIFEST_WAIT_RESET;
    f.dfu.status.bStatus = DFU_OK;
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gs, buf, sizeof(buf), &len), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

    __teardown_dfu_device(&f);
}

static void __case_download_error_and_stale_complete(vsf_test_ctx_t *runner)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f);

    uint8_t payload[8] = { 0x22 };
    struct usb_ctrlrequest_t dn = __dfu_out_req(USB_DFUREQ_DNLOAD, 0u, sizeof(payload));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&dn, payload, sizeof(payload)));
    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errPROG);

    struct usb_ctrlrequest_t clr = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 0u, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&dn, payload, sizeof(payload)));
    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_NONE);
    struct usb_ctrlrequest_t zlp = __dfu_out_req(USB_DFUREQ_DNLOAD, 1u, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&zlp, NULL, 0));
    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errFIRMWARE);

    /* Stale vk_usbd_dfu_downloaded after CLRSTATUS/ABORT is ignored */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));
    f.dfu.cur_size = 8u;
    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 0u);

    __teardown_dfu_device(&f);
}

static void __case_upload_lifecycle(vsf_test_ctx_t *runner)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f);
    __g_dfu_cb.upload_supported = true;
    __g_dfu_cb.upload_image_len = 48u;
    for (uint32_t i = 0u; i < __g_dfu_cb.upload_image_len; i++) {
        __g_dfu_cb.upload_image[i] = (uint8_t)(0x80u + i);
    }

    uint8_t buf[DFU_XFER_SIZE] = { 0 };
    uint32_t rlen = 0u;

    /* Block 0: full packet (32B) enters dfuUPLOAD_IDLE */
    struct usb_ctrlrequest_t up0 = __dfu_in_req(USB_DFUREQ_UPLOAD, 0u, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&up0, buf, sizeof(buf), &rlen));
    VSF_TEST_ASSERT_EQ_CTX(runner, rlen, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_MEM_EQ_CTX(runner, buf, &__g_dfu_cb.upload_image[0], DFU_XFER_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuUPLOAD_IDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.addr, DFU_XFER_SIZE);

    /* Block 1: short packet (16B < 32B) returns to dfuIDLE */
    struct usb_ctrlrequest_t up1 = __dfu_in_req(USB_DFUREQ_UPLOAD, 1u, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&up1, buf, sizeof(buf), &rlen));
    VSF_TEST_ASSERT_EQ_CTX(runner, rlen, 16u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(runner, buf, &__g_dfu_cb.upload_image[DFU_XFER_SIZE], 16u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.addr, 0u);

    /* Exact multiple (32B): block 0 full, block 1 ZLP returns to dfuIDLE */
    __g_dfu_cb.upload_image_len = DFU_XFER_SIZE;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&up0, buf, sizeof(buf), &rlen));
    VSF_TEST_ASSERT_EQ_CTX(runner, rlen, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuUPLOAD_IDLE);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&up1, buf, sizeof(buf), &rlen));
    VSF_TEST_ASSERT_EQ_CTX(runner, rlen, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.addr, 0u);

    __teardown_dfu_device(&f);
}

static void __case_upload_validation_and_abort(vsf_test_ctx_t *runner)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f);
    uint8_t buf[DFU_XFER_SIZE] = { 0 };
    uint32_t rlen = 0u;
    struct usb_ctrlrequest_t clr = __dfu_out_req(USB_DFUREQ_CLRSTATUS, 0u, 0u);

    /* Unsupported upload callback returns VSF_ERR_NOT_SUPPORT -> STALL -> dfuERROR */
    __g_dfu_cb.upload_supported = false;
    struct usb_ctrlrequest_t up0 = __dfu_in_req(USB_DFUREQ_UPLOAD, 0u, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&up0, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.upload_cnt, 1u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));

    /* Enable upload and verify validation guards */
    __g_dfu_cb.upload_supported = true;
    __g_dfu_cb.upload_image_len = 64u;

    /* bitCanUpload == 0 rejects without calling vsf_usbd_dfu_upload */
    f.dfu.attribute = 0x05u;
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&up0, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.upload_cnt, 1u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));

    f.dfu.attribute = 0x07u;
    /* wLength == 0 and wLength > transfer_size and wValue != block_idx rejected */
    struct usb_ctrlrequest_t up_zlp = __dfu_in_req(USB_DFUREQ_UPLOAD, 0u, 0u);
    struct usb_ctrlrequest_t up_big = __dfu_in_req(USB_DFUREQ_UPLOAD, 0u, DFU_XFER_SIZE + 1u);
    struct usb_ctrlrequest_t up_blk = __dfu_in_req(USB_DFUREQ_UPLOAD, 1u, DFU_XFER_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&up_zlp, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&up_big, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&up_blk, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.upload_cnt, 1u);

    /* Invalid state rejects without calling callback */
    f.dfu.status.bState = DFU_dfuDNLOAD_IDLE;
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&up0, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_dfu_cb.upload_cnt, 1u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));

    /* Callback returning > wLength is rejected */
    __g_dfu_cb.force_oversize_reply = DFU_XFER_SIZE + 1u;
    VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&up0, buf, sizeof(buf), &rlen), VSF_ERR_FAIL);
    __g_dfu_cb.force_oversize_reply = 0u;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&clr, NULL, 0));

    /* ABORT mid-upload resets state, block_idx, and addr */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&up0, buf, sizeof(buf), &rlen));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuUPLOAD_IDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 1u);
    struct usb_ctrlrequest_t abt = __dfu_out_req(USB_DFUREQ_ABORT, 0u, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&abt, NULL, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuIDLE);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.block_idx, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.addr, 0u);

    __teardown_dfu_device(&f);
}

static void __case_getstate_state_legality(vsf_test_ctx_t *runner)
{
    static const uint8_t legal_states[] = {
        DFU_appIDLE,
        DFU_appDETACH,
        DFU_dfuIDLE,
        DFU_dfuDNLOAD_SYNC,
        DFU_dfuDNLOAD_IDLE,
        DFU_dfuMANIFEST_SYNC,
        DFU_dfuUPLOAD_IDLE,
        DFU_dfuERROR,
    };
    static const uint8_t illegal_states[] = {
        DFU_dfuDNBUSY,
        DFU_dfuMANIFEST,
        DFU_dfuMANIFEST_WAIT_RESET,
    };

    dfu_fixture_t f;
    __setup_dfu_device(&f);
    struct usb_ctrlrequest_t gst = __dfu_in_req(USB_DFUREQ_GETSTATE, 0u, 1u);

    for (uint32_t i = 0u; i < dimof(legal_states); i++) {
        uint8_t state = legal_states[i];
        uint8_t exp_status = (state == DFU_dfuERROR) ? DFU_errPROG : DFU_OK;
        uint8_t buf[1] = { 0xFFu };
        uint32_t len = 0u;

        f.dfu.status.bState = state;
        f.dfu.status.bStatus = exp_status;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&gst, buf, sizeof(buf), &len));
        VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, len, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, buf[0], state);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, state);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, exp_status);
    }

    for (uint32_t i = 0u; i < dimof(illegal_states); i++) {
        uint8_t state = illegal_states[i];
        uint8_t buf[1] = { 0xFFu };
        uint32_t len = 0u;

        f.dfu.status.bState = state;
        f.dfu.status.bStatus = DFU_OK;
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_in(&gst, buf, sizeof(buf), &len), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, DFU_dfuERROR);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bStatus, DFU_errSTALLEDPKT);

        f.dfu.status.bState = state;
        f.dfu.status.bStatus = DFU_OK;
        f.dev.ctrl_handler.request = gst;
        VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbd_dfu.request_process(&f.dev, &f.ifs[0]), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.dfu.status.bState, state);
    }

    __teardown_dfu_device(&f);
}

static void __vsf_test_usbd_dfu_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u: __case_oversize_dnload(runner); break;
    case 1u: __case_valid_dnload_manifest(runner); break;
    case 2u: __case_zero_dnload_in_dfuidle(runner); break;
    case 3u: __case_dnload_invalid_states(runner); break;
    case 4u: __case_clrstatus_states(runner); break;
    case 5u: __case_abort_states(runner); break;
    case 6u: __case_getstatus_fresh_and_illegal(runner); break;
    case 7u: __case_download_error_and_stale_complete(runner); break;
    case 8u: __case_req_wvalue_wlength_validation(runner); break;
    case 9u: __case_upload_lifecycle(runner); break;
    case 10u: __case_upload_validation_and_abort(runner); break;
    case 11u: __case_getstate_state_legality(runner); break;
    default: VSF_TEST_SKIP_CTX(runner, "invalid_case"); break;
    }
}

const vsf_test_suite_t vsf_test_usbd_dfu_unit = {
    .name       = "usbd_dfu_unit",
    .tags       = "unit,usb,usbd,dfu",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 12u,
    .run_fn     = __vsf_test_usbd_dfu_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_dfu_unit);
