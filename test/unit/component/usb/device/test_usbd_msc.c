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
    uint32_t init_cnt;
    uint32_t execute_cnt;
    uint32_t execute_stream_cnt;
    bool     hold_stream_cmd;
    uint8_t  last_cbd[16];
    uint8_t  buf[64];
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
    mock_scsi_ctx_t *ctx = pthis->param;
    if (cbd[0] == 0x28) {
        mem->buffer = NULL;
        mem->size = 0;
        return false;
    }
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
    memcpy(ctx->last_cbd, vsf_local.cbd, 16);
    vsf_eda_return(0);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__mock_scsi_execute_stream, vk_scsi_execute_stream)
{
    vsf_peda_begin();
    (void)evt;
    vk_scsi_t *scsi = (vk_scsi_t *)&vsf_this;
    mock_scsi_ctx_t *ctx = scsi->param;
    ctx->execute_stream_cnt++;
    memcpy(ctx->last_cbd, vsf_local.cbd, 16);
    vsf_stream_connect_tx(vsf_local.stream);
    if (!ctx->hold_stream_cmd) {
        uint8_t data[32];
        memset(data, 0x5A, sizeof(data));
        vsf_stream_write(vsf_local.stream, data, sizeof(data));
        vsf_eda_return(32);
    }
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

static void __setup_msc_device(msc_fixture_t *f, bool with_stream)
{
    usbd_unit_mock_reset();
    memset(f, 0, sizeof(*f));

    f->scsi.drv = &__mock_scsi_drv;
    f->scsi.param = &f->scsi_ctx;
    f->scsi_devs[0] = &f->scsi;

    if (with_stream) {
        f->stream.op = &vsf_mem_stream_op;
        f->stream.buffer = f->stream_buf;
        f->stream.size = sizeof(f->stream_buf);
        vsf_stream_init(&f->stream.use_as__vsf_stream_t);
    }

    vk_usbd_msc_t msc_init = {
        USB_MSC_PARAM(MSC_EP_IN, MSC_EP_OUT,
                      with_stream ? &f->stream.use_as__vsf_stream_t : NULL,
                      0, f->scsi_devs)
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
}

static vsf_err_t __configure_msc(msc_fixture_t *f)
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

static void __vsf_test_usbd_msc_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* __vk_usbd_msc_fini disconnects stream TX/RX, stops EDA, resets state flags, and allows clean re-enum */
        msc_fixture_t f;
        __setup_msc_device(&f, true);
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, __configure_msc(&f));
        VSF_TEST_ASSERT_CTX(runner, f.dev.configured);
        VSF_TEST_ASSERT_CTX(runner, f.msc.dev == &f.dev);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[1].armed);
        VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.out_ep[1].size, sizeof(usb_msc_cbw_t));

        uint8_t max_lun = 0xFF;
        uint32_t got = 0;
        struct usb_ctrlrequest_t get_lun = {
            .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest = USB_MSC_REQ_GET_MAX_LUN,
            .wValue = 0,
            .wIndex = 0,
            .wLength = 1,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_in(&get_lun, &max_lun, 1, &got));
        VSF_TEST_ASSERT_EQ_CTX(runner, got, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, max_lun, 0u);

        f.scsi_ctx.hold_stream_cmd = true;
        usb_msc_cbw_t cbw = {
            .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
            .dCBWTag = 0x11223344u,
            .dCBWDataTransferLength = 32u,
            .bmCBWFlags = USB_DIR_IN,
            .bCBWLUN = 0,
            .bCBWCBLength = 10,
        };
        cbw.CBWCB[0] = 0x28;

        usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&cbw, sizeof(cbw));
        VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.init_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.execute_stream_cnt, 1u);
        VSF_TEST_ASSERT_CTX(runner, f.msc.is_stream);
        VSF_TEST_ASSERT_CTX(runner, vsf_stream_is_rx_connected(&f.stream.use_as__vsf_stream_t));
        VSF_TEST_ASSERT_CTX(runner, vsf_stream_is_tx_connected(&f.stream.use_as__vsf_stream_t));

        f.msc.is_scsi_done = true;
        f.msc.is_data_done = true;

        usbd_unit_send_reset();

        VSF_TEST_ASSERT_CTX(runner, !vsf_stream_is_tx_connected(&f.stream.use_as__vsf_stream_t));
        VSF_TEST_ASSERT_CTX(runner, !vsf_stream_is_rx_connected(&f.stream.use_as__vsf_stream_t));
        VSF_TEST_ASSERT_CTX(runner, f.msc.dev == NULL);
        VSF_TEST_ASSERT_CTX(runner, !f.msc.is_stream);
        VSF_TEST_ASSERT_CTX(runner, !f.msc.is_scsi_done);
        VSF_TEST_ASSERT_CTX(runner, !f.msc.is_data_done);
        VSF_TEST_ASSERT_CTX(runner, !f.msc.eda.is_ready);
        VSF_TEST_ASSERT_CTX(runner, f.msc.eda.evt_list.head.next == NULL);

        f.scsi_ctx.hold_stream_cmd = false;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, __configure_msc(&f));
        VSF_TEST_ASSERT_CTX(runner, f.dev.configured);

        usb_msc_cbw_t tur = {
            .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
            .dCBWTag = 0x55667788u,
            .dCBWDataTransferLength = 0u,
            .bmCBWFlags = 0,
            .bCBWLUN = 0,
            .bCBWCBLength = 6,
        };
        usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&tur, sizeof(tur));
        VSF_TEST_ASSERT_EQ_CTX(runner, f.scsi_ctx.execute_cnt, 1u);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[1].armed);
        VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[1].size, sizeof(usb_msc_csw_t));
        usbd_unit_send_ep_in_done(MSC_EP_IN);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[1].armed);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
        VSF_TEST_ASSERT_CTX(runner, f.msc.dev == NULL);
    } else if (case_idx == 1u) {
        /* __vk_usbd_msc_fini handles msc->stream == NULL safely */
        msc_fixture_t f;
        __setup_msc_device(&f, false);
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, __configure_msc(&f));

        usbd_unit_send_reset();
        VSF_TEST_ASSERT_CTX(runner, !f.dev.configured);
        VSF_TEST_ASSERT_CTX(runner, f.msc.dev == NULL);
        VSF_TEST_ASSERT_CTX(runner, !f.msc.is_stream);
        VSF_TEST_ASSERT_CTX(runner, !f.msc.is_scsi_done);
        VSF_TEST_ASSERT_CTX(runner, !f.msc.is_data_done);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_msc_unit = {
    .name       = "usbd_msc_unit",
    .tags       = "unit,usb,usbd,msc",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_usbd_msc_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_msc_unit);
