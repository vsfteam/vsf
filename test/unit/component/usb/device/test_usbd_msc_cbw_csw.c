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
#define __VSF_SCSI_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_MSC_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define MSC_EP_IN       (USB_DIR_IN | 1)
#define MSC_EP_OUT      (USB_DIR_OUT | 1)
#define MSC_CFG_LEN     (USB_DT_CONFIG_SIZE + USB_DESC_MSCBOT_LEN)

typedef struct mock_scsi_ctx_t {
    uint32_t    init_cnt;
    uint32_t    execute_cnt;
    int32_t     next_reply_len;
    uint8_t     buf[64];
} mock_scsi_ctx_t;

__vsf_component_peda_ifs_entry(__mock_scsi_init, vk_scsi_init)
{
    vsf_peda_begin();
    (void)evt;
    vk_scsi_t *scsi = (vk_scsi_t *)&vsf_this;
    mock_scsi_ctx_t *ctx = scsi->param;
    ctx->init_cnt++;
    vsf_eda_return(0);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__mock_scsi_fini, vk_scsi_fini)
{
    vsf_peda_begin();
    (void)evt;
    vsf_eda_return(0);
    vsf_peda_end();
}

static bool __mock_scsi_buffer(vk_scsi_t *pthis, uint8_t *cbd, vsf_mem_t *mem)
{
    (void)cbd;
    mock_scsi_ctx_t *ctx = pthis->param;
    mem->buffer = ctx->buf;
    mem->size = sizeof(ctx->buf);
    return true;
}

__vsf_component_peda_ifs_entry(__mock_scsi_execute, vk_scsi_execute)
{
    vsf_peda_begin();
    (void)evt;
    vk_scsi_t *scsi = (vk_scsi_t *)&vsf_this;
    mock_scsi_ctx_t *ctx = scsi->param;
    ctx->execute_cnt++;
    vsf_eda_return(ctx->next_reply_len);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__mock_scsi_execute_stream, vk_scsi_execute_stream)
{
    vsf_peda_begin();
    (void)evt;
    vsf_eda_return(0);
    vsf_peda_end();
}

static const vk_scsi_drv_t __mock_scsi_drv = {
    .init           = (vsf_peda_evthandler_t)vsf_peda_func(__mock_scsi_init),
    .fini           = (vsf_peda_evthandler_t)vsf_peda_func(__mock_scsi_fini),
    .buffer         = __mock_scsi_buffer,
    .execute        = (vsf_peda_evthandler_t)vsf_peda_func(__mock_scsi_execute),
    .execute_stream = (vsf_peda_evthandler_t)vsf_peda_func(__mock_scsi_execute_stream),
};

static const uint8_t __msc_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64,
    0x34, 0x12, 0x78, 0x56,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

static const uint8_t __msc_cfg_desc[MSC_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(MSC_CFG_LEN),
    1, 1, 0, USB_CONFIG_ATT_ONE, 50,
    USB_DESC_MSCBOT(0, 0, MSC_EP_IN, MSC_EP_OUT, 64)
};

static vk_usbd_desc_t __msc_descs[] = {
    VSF_USBD_DESC_DEVICE(__msc_dev_desc, sizeof(__msc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __msc_cfg_desc, sizeof(__msc_cfg_desc)),
};

typedef struct msc_fixture_t {
    mock_scsi_ctx_t     scsi_ctx;
    vk_scsi_t           scsi;
    vk_scsi_t          *scsi_devs[1];
    uint8_t             stream_buf[128];
    vsf_mem_stream_t    stream;
    vk_usbd_msc_t       msc;
    vk_usbd_ifs_t       ifs[1];
    vk_usbd_cfg_t       cfg[1];
    vk_usbd_dev_t       dev;
} msc_fixture_t;

static void __setup_msc_device(vsf_test_ctx_t *runner, msc_fixture_t *f)
{
    usbd_unit_mock_reset();
    memset(f, 0, sizeof(*f));

    f->scsi.drv = &__mock_scsi_drv;
    f->scsi.param = &f->scsi_ctx;
    f->scsi_devs[0] = &f->scsi;

    f->stream.op = &vsf_mem_stream_op;
    f->stream.buffer = f->stream_buf;
    f->stream.size = sizeof(f->stream_buf);
    vsf_stream_init(&f->stream.use_as__vsf_stream_t);

    vk_usbd_msc_t msc_init = {
        USB_MSC_PARAM(MSC_EP_IN, MSC_EP_OUT, &f->stream.use_as__vsf_stream_t, 0, f->scsi_devs)
    };
    memcpy(&f->msc, &msc_init, sizeof(f->msc));

    f->ifs[0].class_op = &vk_usbd_msc;
    f->ifs[0].class_param = &f->msc;

    f->cfg[0].configuration_value = 1;
    f->cfg[0].num_of_ifs = 1;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__msc_descs);
    f->dev.desc = __msc_descs;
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
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_cfg, NULL, 0));
    VSF_TEST_ASSERT_CTX(runner, f->dev.configured);
}

static void __assert_csw(vsf_test_ctx_t *runner, uint32_t tag, uint8_t status, uint32_t residue)
{
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[1].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[1].size, sizeof(usb_msc_csw_t));
    usb_msc_csw_t csw;
    memcpy(&csw, g_usbd_dcd.in_ep[1].buf, sizeof(csw));
    VSF_TEST_ASSERT_EQ_CTX(runner, csw.dCSWSignature, cpu_to_le32(USB_MSC_CSW_SIGNATURE));
    VSF_TEST_ASSERT_EQ_CTX(runner, csw.dCSWTag, tag);
    VSF_TEST_ASSERT_EQ_CTX(runner, csw.dCSWStatus, status);
    VSF_TEST_ASSERT_EQ_CTX(runner, csw.dCSWDataResidue, residue);
    usbd_unit_send_ep_in_done(MSC_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[1].armed);
}

static void __case_cbw_validation_before_init(vsf_test_ctx_t *runner)
{
    msc_fixture_t f;
    __setup_msc_device(runner, &f);

    /* 1. Short CBW (< 31 bytes) with uninitialized LUN=200 must return PHASE_ERROR without SCSI init */
    uint8_t short_cbw[16] = { 0 };
    usbd_unit_send_ep_out(MSC_EP_OUT, short_cbw, sizeof(short_cbw));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.init_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.msc.scsi_inited_mask, 0u);
    __assert_csw(runner, 0u, USB_MSC_CSW_PHASE_ERROR, 0u);

    /* 2. Bad signature with OUT data length > 0 must stall ep_out AND still send CSW */
    usb_msc_cbw_t bad_sig = {
        .dCBWSignature = 0x12345678u,
        .dCBWTag = 0x1001u,
        .dCBWDataTransferLength = 16u,
        .bmCBWFlags = USB_DIR_OUT,
        .bCBWLUN = 200u,
        .bCBWCBLength = 6u,
    };
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&bad_sig, sizeof(bad_sig));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.init_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.out_ep[1].stall_cnt, 1u);
    __assert_csw(runner, bad_sig.dCBWTag, USB_MSC_CSW_PHASE_ERROR, 16u);

    /* 3. Invalid bCBWCBLength (0 and 17) must fail with PHASE_ERROR before SCSI init */
    usb_msc_cbw_t bad_cblen = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = 0x1002u,
        .dCBWDataTransferLength = 0u,
        .bmCBWFlags = 0u,
        .bCBWLUN = 0u,
        .bCBWCBLength = 0u,
    };
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&bad_cblen, sizeof(bad_cblen));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.init_cnt, 0u);
    __assert_csw(runner, bad_cblen.dCBWTag, USB_MSC_CSW_PHASE_ERROR, 0u);

    bad_cblen.dCBWTag = 0x1003u;
    bad_cblen.bCBWCBLength = 17u;
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&bad_cblen, sizeof(bad_cblen));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.init_cnt, 0u);
    __assert_csw(runner, bad_cblen.dCBWTag, USB_MSC_CSW_PHASE_ERROR, 0u);

    /* 4. Out-of-range LUN (> max_lun and > 7) must fail with CSW_FAIL without SCSI init */
    usb_msc_cbw_t bad_lun = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = 0x1004u,
        .dCBWDataTransferLength = 0u,
        .bmCBWFlags = 0u,
        .bCBWLUN = 9u,
        .bCBWCBLength = 6u,
    };
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&bad_lun, sizeof(bad_lun));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.init_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.msc.scsi_inited_mask, 0u);
    __assert_csw(runner, bad_lun.dCBWTag, USB_MSC_CSW_FAIL, 0u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
}

static void __case_csw_status_and_residue_underflow(vsf_test_ctx_t *runner)
{
    msc_fixture_t f;
    __setup_msc_device(runner, &f);

    /* 1. 0-len CBW with bmCBWFlags=USB_DIR_IN (0x80) must yield dCSWStatus=USB_MSC_CSW_OK (not 0x80) */
    f.scsi_ctx.next_reply_len = 0;
    usb_msc_cbw_t zero_in = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = 0x2001u,
        .dCBWDataTransferLength = 0u,
        .bmCBWFlags = USB_DIR_IN,
        .bCBWLUN = 0u,
        .bCBWCBLength = 6u,
    };
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&zero_in, sizeof(zero_in));
    VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.init_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.execute_cnt, 1u);
    __assert_csw(runner, zero_in.dCBWTag, USB_MSC_CSW_OK, 0u);

    /* 2. reply_len > dCBWDataTransferLength must clamp dCSWDataResidue to 0 (no uint32 underflow) */
    f.scsi_ctx.next_reply_len = 16;
    usb_msc_cbw_t clamp_in = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = 0x2002u,
        .dCBWDataTransferLength = 4u,
        .bmCBWFlags = USB_DIR_IN,
        .bCBWLUN = 0u,
        .bCBWCBLength = 6u,
    };
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&clamp_in, sizeof(clamp_in));
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[1].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[1].size, 16u);
    usbd_unit_send_ep_in_done(MSC_EP_IN);
    __assert_csw(runner, clamp_in.dCBWTag, USB_MSC_CSW_OK, 0u);

    /* 3. Buffered OUT transfer with dirty reserved bmCBWFlags must complete and return CSW_OK */
    f.scsi_ctx.next_reply_len = 8;
    usb_msc_cbw_t buf_out = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = 0x2003u,
        .dCBWDataTransferLength = 8u,
        .bmCBWFlags = 0x05u,
        .bCBWLUN = 0u,
        .bCBWCBLength = 6u,
    };
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&buf_out, sizeof(buf_out));
    uint8_t out_payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    usbd_unit_send_ep_out(MSC_EP_OUT, out_payload, sizeof(out_payload));
    __assert_csw(runner, buf_out.dCBWTag, USB_MSC_CSW_OK, 0u);

    /* 4. Post-transfer invalid CBW must preserve full dCSWDataResidue (not subtract stale reply_len) */
    usb_msc_cbw_t post_bad = {
        .dCBWSignature = 0xBAD0C0DEu,
        .dCBWTag = 0x2004u,
        .dCBWDataTransferLength = 32u,
        .bmCBWFlags = USB_DIR_OUT,
        .bCBWLUN = 0u,
        .bCBWCBLength = 6u,
    };
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&post_bad, sizeof(post_bad));
    __assert_csw(runner, post_bad.dCBWTag, USB_MSC_CSW_PHASE_ERROR, 32u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
}

static void __vsf_test_usbd_msc_cbw_csw_run(vsf_test_ctx_t *runner, uint16_t case_idx,
                                            const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __case_cbw_validation_before_init(runner);
    } else if (case_idx == 1u) {
        __case_csw_status_and_residue_underflow(runner);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_msc_cbw_csw_unit = {
    .name       = "usbd_msc_cbw_csw_unit",
    .tags       = "unit,usb,usbd,msc",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_usbd_msc_cbw_csw_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_msc_cbw_csw_unit);
