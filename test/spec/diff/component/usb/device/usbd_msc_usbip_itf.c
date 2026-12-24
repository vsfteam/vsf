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
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_MSC_CLASS_IMPLEMENT
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_VIRTUAL_SCSI_CLASS_INHERIT__

#include "usbd_usbip_itf_common.h"

#include <stdio.h>
#include <string.h>

#define ITF_MSC_VID          0x1209u
#define ITF_MSC_PID          0x0003u
#define ITF_MSC_BLOCK_SIZE   512u
#define ITF_MSC_BLOCK_COUNT  16u
#define ITF_MSC_BUF_SIZE     1024u
#define ITF_MSC_CMD_SNAPSHOT (USBIP_E2E_CMD_USER_BASE + 0u)

typedef struct msc_itf_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[1];
    vsf_fifo_stream_t stream;
    uint8_t stream_buf[ITF_MSC_BUF_SIZE];
    uint8_t disk[ITF_MSC_BLOCK_COUNT * ITF_MSC_BLOCK_SIZE];
    uint32_t xfer_done;
    uint8_t snap_scsi_mask;
    uint8_t snap_in_stall;
    uint8_t snap_out_stall;
} msc_itf_state_t;

static void __msc_stream_evt(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt);
static bool __msc_scsi_buffer(vk_scsi_t *scsi, bool is_read, uint_fast64_t addr, uint_fast32_t size, vsf_mem_t *mem);
// clang-format off
dcl_vsf_peda_methods(static, __msc_scsi_init)
dcl_vsf_peda_methods(static, __msc_scsi_read)
dcl_vsf_peda_methods(static, __msc_scsi_write)
// clang-format on

static const uint8_t __msc_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(ITF_MSC_VID), USB_DESC_WORD(ITF_MSC_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __msc_cfg_desc[] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(USB_DT_CONFIG_SIZE + USB_DESC_MSCBOT_LEN),
    1u, 1u, 0u, 0x80u, 50u,
    USB_DESC_MSCBOT(0u, 0u, 1u, 1u, 64u)
};

static const vk_usbd_desc_t __msc_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__msc_dev_desc, sizeof(__msc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __msc_cfg_desc, sizeof(__msc_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static const vk_virtual_scsi_drv_t __msc_scsi_drv = {
    .drv_type = VSF_VIRTUAL_SCSI_DRV_PARAM_SUBCALL,
    .param_subcall = {
        .buffer = __msc_scsi_buffer,
        .init   = (vsf_peda_evthandler_t)vsf_peda_func(__msc_scsi_init),
        .read   = (vsf_peda_evthandler_t)vsf_peda_func(__msc_scsi_read),
        .write  = (vsf_peda_evthandler_t)vsf_peda_func(__msc_scsi_write),
    },
};

static vk_virtual_scsi_t __msc_scsi = {
    .drv              = &vk_virtual_scsi_drv,
    .virtual_scsi_drv = &__msc_scsi_drv,
    .param = &(vk_virtual_scsi_param_t){
        .block_size = ITF_MSC_BLOCK_SIZE,
        .block_num  = ITF_MSC_BLOCK_COUNT,
        .vendor     = "VSF     ",
        .product    = "USBIP ITF Disk  ",
        .revision   = "1.00",
        .removable  = false,
        .type       = SCSI_PDT_DIRECT_ACCESS_BLOCK,
    },
};

static vk_scsi_t *__msc_scsi_list[1] = { &__msc_scsi.use_as__vk_scsi_t };

static vk_usbd_msc_t __msc_class = {
    .ep_out    = 1u,
    .ep_in     = 1u,
    .max_lun   = 0u,
    .scsi_devs = __msc_scsi_list,
};

static msc_itf_state_t __s_msc;

static void __msc_stream_evt(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    VSF_UNUSED_PARAM(stream);
    VSF_UNUSED_PARAM(evt);
    vsf_eda_t *eda = param;
    if (eda != NULL) {
        (void)vsf_eda_post_evt(eda, VSF_EVT_USER);
    }
}

static bool __msc_scsi_buffer(vk_scsi_t *scsi, bool is_read, uint_fast64_t addr, uint_fast32_t size, vsf_mem_t *mem)
{
    VSF_UNUSED_PARAM(scsi);
    VSF_UNUSED_PARAM(is_read);
    VSF_UNUSED_PARAM(addr);
    VSF_UNUSED_PARAM(size);
    mem->buffer = NULL;
    mem->size = 0;
    return false;
}

__vsf_component_peda_ifs_entry(__msc_scsi_init, vk_virtual_scsi_init)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__msc_scsi_read, vk_virtual_scsi_read)
{
    vsf_peda_begin();
    uint64_t byte_off = (uint64_t)vsf_local.addr * ITF_MSC_BLOCK_SIZE;
    uint64_t byte_len = (uint64_t)vsf_local.size * ITF_MSC_BLOCK_SIZE;
    vsf_stream_t *stream = vsf_local.mem_stream;
    switch (evt) {
    case VSF_EVT_INIT:
        if ((byte_off + byte_len) > sizeof(__s_msc.disk)) {
            vsf_eda_return(-1);
            return;
        }
        stream->tx.param = vsf_eda_get_cur();
        stream->tx.evthandler = __msc_stream_evt;
        vsf_stream_connect_tx(stream);
        /* fall through */
    case VSF_EVT_USER: {
        uint32_t remain = (uint32_t)byte_len - __s_msc.xfer_done;
        if (remain > 0u) {
            __s_msc.xfer_done += vsf_stream_write(stream, &__s_msc.disk[byte_off + __s_msc.xfer_done], remain);
        }
        if (__s_msc.xfer_done >= (uint32_t)byte_len) {
            uint32_t total = __s_msc.xfer_done;
            __s_msc.xfer_done = 0u;
            vsf_stream_disconnect_tx(stream);
            vsf_eda_return((int_fast32_t)total);
        }
        break;
    }
    default:
        break;
    }
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__msc_scsi_write, vk_virtual_scsi_write)
{
    vsf_peda_begin();
    uint64_t byte_off = (uint64_t)vsf_local.addr * ITF_MSC_BLOCK_SIZE;
    uint64_t byte_len = (uint64_t)vsf_local.size * ITF_MSC_BLOCK_SIZE;
    vsf_stream_t *stream = vsf_local.mem_stream;
    switch (evt) {
    case VSF_EVT_INIT:
        if ((byte_off + byte_len) > sizeof(__s_msc.disk)) {
            vsf_eda_return(-1);
            return;
        }
        stream->rx.param = vsf_eda_get_cur();
        stream->rx.evthandler = __msc_stream_evt;
        vsf_stream_connect_rx(stream);
        /* fall through */
    case VSF_EVT_USER: {
        uint32_t remain = (uint32_t)byte_len - __s_msc.xfer_done;
        if (remain > 0u) {
            __s_msc.xfer_done += vsf_stream_read(stream, &__s_msc.disk[byte_off + __s_msc.xfer_done], remain);
        }
        if (__s_msc.xfer_done >= (uint32_t)byte_len) {
            uint32_t total = __s_msc.xfer_done;
            __s_msc.xfer_done = 0u;
            vsf_stream_disconnect_rx(stream);
            vsf_eda_return((int_fast32_t)total);
        }
        break;
    }
    default:
        break;
    }
    vsf_peda_end();
}

static void __msc_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    msc_itf_state_t *st = user_ctx;

    memset(&st->stream, 0, sizeof(st->stream));
    st->stream.op = &vsf_fifo_stream_op;
    st->stream.buffer = st->stream_buf;
    st->stream.size = sizeof(st->stream_buf);
    (void)vsf_stream_init(&st->stream.use_as__vsf_stream_t);
    __msc_class.stream = &st->stream.use_as__vsf_stream_t;
    __msc_class.reply_len = 0;
    __msc_class.is_scsi_init = 0u;
    __msc_class.is_stream = 0u;
    __msc_class.is_scsi_done = 0u;
    __msc_class.is_data_done = 0u;
    vk_usbd_mscbot_scsi_config(&__msc_class, 0u, false);

    memset(&st->cfg, 0, sizeof(st->cfg));
    memset(st->ifs, 0, sizeof(st->ifs));
    st->cfg.num_of_ifs = 1u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_msc;
    st->ifs[0].class_param = &__msc_class;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__msc_std_desc);
    dev->desc = (vk_usbd_desc_t *)__msc_std_desc;
    dev->config = &st->cfg;
}

static void __msc_on_cmd(usbip_e2e_t *e2e, uint32_t cmd, void *user_ctx)
{
    msc_itf_state_t *st = user_ctx;
    if (cmd == ITF_MSC_CMD_SNAPSHOT) {
        st->snap_scsi_mask = __msc_class.scsi_inited_mask;
        st->snap_in_stall = (e2e->dcd != NULL && vk_usbip_usbd_ep_is_stalled(e2e->dcd, 0x81u)) ? 1u : 0u;
        st->snap_out_stall = (e2e->dcd != NULL && vk_usbip_usbd_ep_is_stalled(e2e->dcd, 0x01u)) ? 1u : 0u;
    }
}

static bool __msc_ext_cmd(usbip_e2e_t *e2e, const char *line, void *ctx)
{
    msc_itf_state_t *st = ctx;
    if (strcmp(line, "STATE") == 0) {
        usbip_e2e_send_cmd_sync(e2e, ITF_MSC_CMD_SNAPSHOT);
        printf("STATE scsi_mask=%u ep_in_stall=%u ep_out_stall=%u\n",
               (unsigned)st->snap_scsi_mask, (unsigned)st->snap_in_stall, (unsigned)st->snap_out_stall);
        fflush(stdout);
        return true;
    }
    return false;
}

static usbip_e2e_cfg_t __msc_e2e_cfg(void)
{
    usbip_e2e_cfg_t cfg = {
        .vid               = ITF_MSC_VID,
        .pid               = ITF_MSC_PID,
        .expected_if_count = 1u,
        .expected_if_class = USB_CLASS_MASS_STORAGE,
        .sock_timeout_ms   = 800u,
        .user_ctx          = &__s_msc,
        .on_init           = __msc_on_init,
        .on_cmd            = __msc_on_cmd,
    };
    return cfg;
}

static bool __msc_ctest_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_msc, 0, sizeof(__s_msc));
    usbip_e2e_cfg_t cfg = __msc_e2e_cfg();
    return usbip_e2e_start(&__s_msc.e2e, &cfg);
}

static void __msc_ctest_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_msc.e2e);
}

static void __msc_ctest_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_msc.e2e;
    usbip_e2e_desc_summary_t sum = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));

    usbip_e2e_urb_rep_t rep = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_MSC_REQ_GET_MAX_LUN, 0u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], 0u);

    uint8_t cbw[31] = {0};
    usbip_e2e_put_le32(&cbw[0], USB_MSC_CBW_SIGNATURE);
    usbip_e2e_put_le32(&cbw[4], 1u);
    usbip_e2e_put_le32(&cbw[8], 36u);
    cbw[12] = 0x80u;
    cbw[14] = 6u;
    cbw[15] = 0x12u;
    cbw[19] = 36u;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(cbw), cbw, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, 36u, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 36u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, 13u, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[12], 0u);
}

const vsf_test_suite_t vsf_test_usbd_msc_usbip_itf = {
    .name       = "spec.diff.usbd_msc_usbip_smoke",
    .tags       = "spec,usb,msc",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __msc_ctest_setup,
    .run_fn     = __msc_ctest_run,
    .teardown   = __msc_ctest_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_msc_usbip_itf);

int main(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "--itf-replay") == 0)) {
        memset(&__s_msc, 0, sizeof(__s_msc));
        usbip_e2e_cfg_t cfg = __msc_e2e_cfg();
        return usbd_usbip_itf_run_loop(&__s_msc.e2e, &cfg, __msc_ext_cmd, &__s_msc);
    }
    static vsf_test_t engine;
    vsf_test_init(&engine, NULL);
    return vsf_test_cli_run(&engine, argc, argv);
}
