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

#define __VSF_USBD_DFU_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"

#include <string.h>

#define DFU_XFER_SIZE   64u
#define DFU_CFG_LEN     (USB_DT_CONFIG_SIZE + USB_DESC_DFU_LEN)

typedef struct dfu_download_log_t {
    uint32_t call_cnt;
    uint32_t last_addr;
    uint16_t last_size;
    uint8_t  last_bytes[DFU_XFER_SIZE];
    vsf_err_t next_ret;
} dfu_download_log_t;

static dfu_download_log_t __g_dfu_dl;

vsf_err_t vsf_usbd_dfu_download(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t size)
{
    (void)dfu;
    __g_dfu_dl.call_cnt++;
    __g_dfu_dl.last_addr = addr;
    __g_dfu_dl.last_size = size;
    if ((buffer != NULL) && (size > 0u)) {
        uint16_t n = size < DFU_XFER_SIZE ? size : DFU_XFER_SIZE;
        memcpy(__g_dfu_dl.last_bytes, buffer, n);
    }
    return __g_dfu_dl.next_ret;
}

static const uint8_t __dfu_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0200, 0x00, 0x00, 0x00, 64, 0x1234, 0x5678, 0x0100, 0, 0, 0, 1)
};

static const uint8_t __dfu_cfg_desc[DFU_CFG_LEN] = {
    USB_DESC_CFG(DFU_CFG_LEN, 1, 1, 0, USB_CONFIG_ATT_ONE, 50)
    USB_DESC_DFU(0, 0, USB_DFU_PROTOCOL_DFU, 0x0B, 1000, DFU_XFER_SIZE)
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

static void __setup_dfu_device(dfu_fixture_t *f, uint8_t prefill_byte)
{
    usbd_unit_mock_reset();
    memset(&__g_dfu_dl, 0, sizeof(__g_dfu_dl));
    memset(f, prefill_byte, sizeof(*f));

    memset(&f->dfu, 0, sizeof(f->dfu));
    /* Poison internal status bytes before init to verify __vk_usbd_dfu_init clears them */
    memset(&f->dfu.status, prefill_byte, sizeof(f->dfu.status));
    f->dfu.protocol = USB_DFU_PROTOCOL_DFU;
    f->dfu.attribute = 0x0B;
    f->dfu.transfer_size = DFU_XFER_SIZE;
    f->dfu.transfer_buffer = f->xfer_buf;

    memset(f->ifs, 0, sizeof(f->ifs));
    f->ifs[0].class_op = &vk_usbd_dfu;
    f->ifs[0].class_param = &f->dfu;

    memset(f->cfg, 0, sizeof(f->cfg));
    f->cfg[0].num_of_ifs = 1;
    f->cfg[0].ifs = f->ifs;

    memset(&f->dev, 0, sizeof(f->dev));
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
    CHECK(usbd_unit_ctrl_out(&set_cfg, NULL, 0) == VSF_ERR_NONE);
    CHECK(vk_usbd_is_configured(&f->dev));
}

static vsf_err_t __dfu_get_status(usb_dfu_status_t *out_status)
{
    struct usb_ctrlrequest_t req = {
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_DFUREQ_GETSTATUS,
        .wValue = 0,
        .wIndex = 0,
        .wLength = sizeof(*out_status),
    };
    uint32_t got = 0;
    vsf_err_t err = usbd_unit_ctrl_in(&req, (uint8_t *)out_status, sizeof(*out_status), &got);
    if (err == VSF_ERR_NONE) {
        CHECK(got == sizeof(*out_status));
    }
    return err;
}

static vsf_err_t __dfu_get_state(uint8_t *out_state)
{
    struct usb_ctrlrequest_t req = {
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_DFUREQ_GETSTATE,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 1,
    };
    uint32_t got = 0;
    vsf_err_t err = usbd_unit_ctrl_in(&req, out_state, 1, &got);
    if (err == VSF_ERR_NONE) {
        CHECK(got == 1);
    }
    return err;
}

static void __test_dfu_getstatus_zero_init(void)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f, 0xA5);

    usb_dfu_status_t st;
    memset(&st, 0x5A, sizeof(st));
    CHECK(__dfu_get_status(&st) == VSF_ERR_NONE);
    CHECK(st.bStatus == DFU_OK);
    CHECK(st.bState == DFU_dfuIDLE);
    CHECK(st.bwPollTimeout[0] == 0);
    CHECK(st.bwPollTimeout[1] == 0);
    CHECK(st.bwPollTimeout[2] == 0);
    CHECK(st.iString == 0);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] dfu_getstatus_zero_init\n");
}

static void __test_dfu_manifestation_progression(void)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f, 0xCC);

    /* Block 0: non-zero DNLOAD -> dfuDNLOAD_SYNC -> downloaded -> dfuDNLOAD_IDLE */
    uint8_t block0[DFU_XFER_SIZE];
    for (uint32_t i = 0; i < DFU_XFER_SIZE; i++) {
        block0[i] = (uint8_t)(i ^ 0x3C);
    }
    struct usb_ctrlrequest_t dnload0 = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_DFUREQ_DNLOAD,
        .wValue = 0,
        .wIndex = 0,
        .wLength = DFU_XFER_SIZE,
    };
    CHECK(usbd_unit_ctrl_out(&dnload0, block0, DFU_XFER_SIZE) == VSF_ERR_NONE);
    CHECK(__g_dfu_dl.call_cnt == 1u);
    CHECK(__g_dfu_dl.last_addr == 0u);
    CHECK(__g_dfu_dl.last_size == DFU_XFER_SIZE);
    CHECK(memcmp(__g_dfu_dl.last_bytes, block0, DFU_XFER_SIZE) == 0);

    uint8_t state = 0xFF;
    CHECK(__dfu_get_state(&state) == VSF_ERR_NONE);
    CHECK(state == DFU_dfuDNLOAD_SYNC);

    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_NONE);
    usb_dfu_status_t st;
    CHECK(__dfu_get_status(&st) == VSF_ERR_NONE);
    CHECK(st.bStatus == DFU_OK);
    CHECK(st.bState == DFU_dfuDNLOAD_IDLE);

    /* Out-of-order block index must stall */
    struct usb_ctrlrequest_t bad_dnload = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_DFUREQ_DNLOAD,
        .wValue = 5,
        .wIndex = 0,
        .wLength = 8,
    };
    CHECK(usbd_unit_ctrl_out(&bad_dnload, block0, 8) == VSF_ERR_FAIL);

    /* Block 1: zero-length DNLOAD terminates transfer -> dfuMANIFEST_SYNC */
    struct usb_ctrlrequest_t dnload_zlp = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_DFUREQ_DNLOAD,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&dnload_zlp, NULL, 0) == VSF_ERR_NONE);
    CHECK(__g_dfu_dl.call_cnt == 2u);
    CHECK(__g_dfu_dl.last_addr == DFU_XFER_SIZE);
    CHECK(__g_dfu_dl.last_size == 0u);

    CHECK(__dfu_get_state(&state) == VSF_ERR_NONE);
    CHECK(state == DFU_dfuMANIFEST_SYNC);

    /* vk_usbd_dfu_downloaded for zero-length block MUST preserve dfuMANIFEST_SYNC */
    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_NONE);
    CHECK(__dfu_get_state(&state) == VSF_ERR_NONE);
    CHECK(state == DFU_dfuMANIFEST_SYNC);

    /* First GETSTATUS advances MANIFEST_SYNC -> MANIFEST in request_prepare before reply */
    CHECK(__dfu_get_status(&st) == VSF_ERR_NONE);
    CHECK(st.bStatus == DFU_OK);
    CHECK(st.bState == DFU_dfuMANIFEST);

    /* Second GETSTATUS advances MANIFEST -> MANIFEST_WAIT_RESET before reply */
    CHECK(__dfu_get_status(&st) == VSF_ERR_NONE);
    CHECK(st.bStatus == DFU_OK);
    CHECK(st.bState == DFU_dfuMANIFEST_WAIT_RESET);

    /* Subsequent GETSTATUS remains in MANIFEST_WAIT_RESET */
    CHECK(__dfu_get_status(&st) == VSF_ERR_NONE);
    CHECK(st.bState == DFU_dfuMANIFEST_WAIT_RESET);

    /* ABORT returns device to dfuIDLE */
    struct usb_ctrlrequest_t abort_req = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_DFUREQ_ABORT,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&abort_req, NULL, 0) == VSF_ERR_NONE);
    CHECK(__dfu_get_status(&st) == VSF_ERR_NONE);
    CHECK(st.bState == DFU_dfuIDLE);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] dfu_manifestation_progression\n");
}

static void __test_dfu_error_and_clrstatus(void)
{
    dfu_fixture_t f;
    __setup_dfu_device(&f, 0x00);

    uint8_t payload[16] = { 1, 2, 3, 4 };
    struct usb_ctrlrequest_t dnload = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_DFUREQ_DNLOAD,
        .wValue = 0,
        .wIndex = 0,
        .wLength = sizeof(payload),
    };
    CHECK(usbd_unit_ctrl_out(&dnload, payload, sizeof(payload)) == VSF_ERR_NONE);
    vk_usbd_dfu_downloaded(&f.dfu, VSF_ERR_FAIL);

    usb_dfu_status_t st;
    CHECK(__dfu_get_status(&st) == VSF_ERR_NONE);
    CHECK(st.bStatus == DFU_errPROG);
    CHECK(st.bState == DFU_dfuERROR);

    struct usb_ctrlrequest_t clr = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_DFUREQ_CLRSTATUS,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&clr, NULL, 0) == VSF_ERR_NONE);
    CHECK(__dfu_get_status(&st) == VSF_ERR_NONE);
    CHECK(st.bStatus == DFU_OK);
    CHECK(st.bState == DFU_dfuIDLE);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] dfu_error_and_clrstatus\n");
}

int main(void)
{
    __test_dfu_getstatus_zero_init();
    __test_dfu_manifestation_progression();
    __test_dfu_error_and_clrstatus();
    printf("ALL VSF USBD DFU UNIT TESTS PASSED\n");
    return 0;
}
