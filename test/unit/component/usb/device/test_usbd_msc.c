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
#define __VSF_USBD_MSC_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"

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
        /* READ(10) uses stream mode */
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
    USB_DESC_DEV(0x0200, 0x00, 0x00, 0x00, 64, 0x1234, 0x5679, 0x0100, 0, 0, 0, 1)
};

static const uint8_t __msc_cfg_desc[MSC_CFG_LEN] = {
    USB_DESC_CFG(MSC_CFG_LEN, 1, 1, 0, USB_CONFIG_ATT_ONE, 50)
    USB_DESC_MSCBOT(0, 0, MSC_EP_IN, MSC_EP_OUT, 64)
};

static vk_usbd_desc_t __msc_descs[] = {
    VSF_USBD_DESC_DEVICE(__msc_dev_desc, sizeof(__msc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __msc_cfg_desc, sizeof(__msc_cfg_desc)),
};

typedef struct msc_fixture_t {
    mock_scsi_ctx_t scsi_ctx;
    vk_scsi_t       scsi;
    vk_scsi_t      *scsi_devs[1];
    uint8_t         stream_buf[128];
    vsf_mem_stream_t stream;
    vk_usbd_msc_t   msc;
    vk_usbd_ifs_t   ifs[1];
    vk_usbd_cfg_t   cfg[1];
    vk_usbd_dev_t   dev;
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

static void __configure_msc(msc_fixture_t *f)
{
    struct usb_ctrlrequest_t set_cfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_cfg, NULL, 0) == VSF_ERR_NONE);
    CHECK(vk_usbd_is_configured(&f->dev));
    CHECK(f->msc.dev == &f->dev);
    CHECK(g_usbd_dcd.out_ep[1].armed);
    CHECK(g_usbd_dcd.out_ep[1].size == sizeof(usb_msc_cbw_t));
}

static void __test_msc_fini_disconnects_stream_and_stops_eda(void)
{
    msc_fixture_t f;
    __setup_msc_device(&f, true);
    __configure_msc(&f);

    /* Verify GET_MAX_LUN */
    uint8_t max_lun = 0xFF;
    uint32_t got = 0;
    struct usb_ctrlrequest_t get_lun = {
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_MSC_REQ_GET_MAX_LUN,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 1,
    };
    CHECK(usbd_unit_ctrl_in(&get_lun, &max_lun, 1, &got) == VSF_ERR_NONE);
    CHECK(got == 1);
    CHECK(max_lun == 0);

    /* Send READ(10) CBW with hold_stream_cmd=true so stream TX/RX stay connected and subcall stays active */
    f.scsi_ctx.hold_stream_cmd = true;
    usb_msc_cbw_t cbw = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = 0x11223344u,
        .dCBWDataTransferLength = 32u,
        .bmCBWFlags = USB_DIR_IN,
        .bCBWLUN = 0,
        .bCBWCBLength = 10,
    };
    cbw.CBWCB[0] = 0x28; /* READ(10) -> stream mode */

    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&cbw, sizeof(cbw));
    CHECK(f.scsi_ctx.init_cnt == 1u);
    CHECK(f.scsi_ctx.execute_stream_cnt == 1u);
    CHECK(f.msc.is_stream);
    CHECK(vsf_stream_is_rx_connected(&f.stream.use_as__vsf_stream_t));
    CHECK(vsf_stream_is_tx_connected(&f.stream.use_as__vsf_stream_t));

    /* Poison flags to verify __vk_usbd_msc_fini clears all of them */
    f.msc.is_scsi_done = true;
    f.msc.is_data_done = true;

    /* Trigger USB bus reset -> __vk_usbd_cfg_fini -> __vk_usbd_msc_fini */
    usbd_unit_send_reset();

    CHECK(!vsf_stream_is_tx_connected(&f.stream.use_as__vsf_stream_t));
    CHECK(!vsf_stream_is_rx_connected(&f.stream.use_as__vsf_stream_t));
    CHECK(f.msc.dev == NULL);
    CHECK(!f.msc.is_stream);
    CHECK(!f.msc.is_scsi_done);
    CHECK(!f.msc.is_data_done);
    CHECK(!f.msc.eda.is_ready);
    CHECK(f.msc.eda.evt_list.head.next == NULL);

    /* Re-enumeration must cleanly re-init MSC EDA and process a TEST_UNIT_READY CBW */
    f.scsi_ctx.hold_stream_cmd = false;
    __configure_msc(&f);

    usb_msc_cbw_t tur = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = 0x55667788u,
        .dCBWDataTransferLength = 0u,
        .bmCBWFlags = 0,
        .bCBWLUN = 0,
        .bCBWCBLength = 6,
    };
    usbd_unit_send_ep_out(MSC_EP_OUT, (const uint8_t *)&tur, sizeof(tur));
    CHECK(f.scsi_ctx.execute_cnt == 1u);
    CHECK(g_usbd_dcd.in_ep[1].armed);
    CHECK(g_usbd_dcd.in_ep[1].size == sizeof(usb_msc_csw_t));
    usbd_unit_send_ep_in_done(MSC_EP_IN);
    CHECK(g_usbd_dcd.out_ep[1].armed);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    CHECK(f.msc.dev == NULL);
    printf("[PASS] msc_fini_disconnects_stream_and_stops_eda\n");
}

static void __test_msc_fini_null_stream_and_set_cfg_zero(void)
{
    msc_fixture_t f;
    __setup_msc_device(&f, false);
    __configure_msc(&f);

    /* SET_CONFIGURATION(0) calls __vk_usbd_msc_fini even when msc->stream == NULL */
    struct usb_ctrlrequest_t uncfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&uncfg, NULL, 0) == VSF_ERR_NONE);
    CHECK(!vk_usbd_is_configured(&f.dev));
    CHECK(f.msc.dev == NULL);
    CHECK(!f.msc.is_stream);
    CHECK(!f.msc.is_scsi_done);
    CHECK(!f.msc.is_data_done);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] msc_fini_null_stream_and_set_cfg_zero\n");
}

int main(void)
{
    __test_msc_fini_disconnects_stream_and_stops_eda();
    __test_msc_fini_null_stream_and_set_cfg_zero();
    printf("ALL VSF USBD MSC UNIT TESTS PASSED\n");
    return 0;
}
