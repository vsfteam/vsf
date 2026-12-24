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

/*============================ INCLUDES ======================================*/

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_VIRTUAL_SCSI_CLASS_INHERIT__

#include "usbip_e2e_harness.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define E2E_MSC_VID         0x1209u
#define E2E_MSC_PID         0x0003u
#define E2E_MSC_BLOCK_SIZE  512u
#define E2E_MSC_BLOCK_COUNT 16u
#define E2E_MSC_BUF_SIZE    1024u
#define E2E_MSC_CBW_SIG     0x43425355u
#define E2E_MSC_CSW_SIG     0x53425355u

#define E2E_MSC_CMD_QUERY_STALL (USBIP_E2E_CMD_USER_BASE + 0u)

/*============================ TYPES =========================================*/

typedef struct msc_e2e_csw_t {
    uint32_t sig;
    uint32_t tag;
    uint32_t residue;
    uint8_t status;
} msc_e2e_csw_t;

typedef struct msc_e2e_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[1];
    vsf_fifo_stream_t stream;
    uint8_t stream_buf[E2E_MSC_BUF_SIZE];
    uint8_t disk[E2E_MSC_BLOCK_COUNT * E2E_MSC_BLOCK_SIZE];
    uint32_t xfer_done;
    uint32_t scsi_init_cnt;
    bool direct_buf_rw;
    bool ep_out_stalled;
} msc_e2e_state_t;

/*============================ PROTOTYPES ====================================*/

static void __msc_stream_evt(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt);
static bool __msc_scsi_buffer(vk_scsi_t *scsi, bool is_read, uint_fast64_t addr, uint_fast32_t size, vsf_mem_t *mem);
// clang-format off
dcl_vsf_peda_methods(static, __msc_scsi_init)
dcl_vsf_peda_methods(static, __msc_scsi_read)
dcl_vsf_peda_methods(static, __msc_scsi_write)
// clang-format on
static void __msc_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static void __msc_on_cmd(usbip_e2e_t *e2e, uint32_t cmd, void *user_ctx);
static bool __msc_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __msc_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __msc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __msc_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(E2E_MSC_VID), USB_DESC_WORD(E2E_MSC_PID), USB_DESC_WORD(0x0100u),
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
        .block_size = E2E_MSC_BLOCK_SIZE,
        .block_num  = E2E_MSC_BLOCK_COUNT,
        .vendor     = "VSF     ",
        .product    = "USBIP E2E Disk  ",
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

static msc_e2e_state_t __s_msc;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_e2e_msc = {
    .name       = "usb.integ.usbip_msc",
    .tags       = "integration,usb,msc",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __msc_setup,
    .run_fn     = __msc_run,
    .teardown   = __msc_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_e2e_msc);

/*============================ IMPLEMENTATION ================================*/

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
    uint64_t byte_off = (uint64_t)addr * E2E_MSC_BLOCK_SIZE;
    uint64_t byte_len = (uint64_t)size * E2E_MSC_BLOCK_SIZE;
    if (__s_msc.direct_buf_rw && !is_read && ((byte_off + byte_len) <= sizeof(__s_msc.disk))) {
        mem->buffer = &__s_msc.disk[byte_off];
        mem->size = (uint_fast32_t)byte_len;
        return true;
    }
    mem->buffer = NULL;
    mem->size = 0;
    return false;
}

__vsf_component_peda_ifs_entry(__msc_scsi_init, vk_virtual_scsi_init)
{
    vsf_peda_begin();
    __s_msc.scsi_init_cnt++;
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__msc_scsi_read, vk_virtual_scsi_read)
{
    vsf_peda_begin();
    uint64_t byte_off = (uint64_t)vsf_local.addr * E2E_MSC_BLOCK_SIZE;
    uint64_t byte_len = (uint64_t)vsf_local.size * E2E_MSC_BLOCK_SIZE;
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
    uint64_t byte_off = (uint64_t)vsf_local.addr * E2E_MSC_BLOCK_SIZE;
    uint64_t byte_len = (uint64_t)vsf_local.size * E2E_MSC_BLOCK_SIZE;
    if (__s_msc.direct_buf_rw) {
        if ((byte_off + byte_len) > sizeof(__s_msc.disk)) {
            vsf_eda_return(-1);
        } else {
            vsf_eda_return((int_fast32_t)byte_len);
        }
        return;
    }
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
    msc_e2e_state_t *st = user_ctx;

    st->stream.op = &vsf_fifo_stream_op;
    st->stream.buffer = st->stream_buf;
    st->stream.size = sizeof(st->stream_buf);
    (void)vsf_stream_init(&st->stream.use_as__vsf_stream_t);
    __msc_class.stream = &st->stream.use_as__vsf_stream_t;
    vk_usbd_mscbot_scsi_config(&__msc_class, 0u, false);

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
    msc_e2e_state_t *st = user_ctx;
    if (cmd == E2E_MSC_CMD_QUERY_STALL) {
        st->ep_out_stalled = vk_usbip_usbd_ep_is_stalled(e2e->dcd, 0x01u);
    }
}

static bool __msc_read_csw(usbip_e2e_t *e2e, msc_e2e_csw_t *csw)
{
    usbip_e2e_urb_rep_t rep = {0};
    if (!usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, 13u, NULL, NULL, &rep) || (rep.status != 0) ||
        (rep.actual_length != 13u)) {
        return false;
    }
    csw->sig = usbip_e2e_get_le32(&rep.data[0]);
    csw->tag = usbip_e2e_get_le32(&rep.data[4]);
    csw->residue = usbip_e2e_get_le32(&rep.data[8]);
    csw->status = rep.data[12];
    return true;
}

static bool __msc_ep_get_halted(usbip_e2e_t *e2e, uint16_t ep, bool *halted)
{
    VSF_UNUSED_PARAM(ep);
    usbip_e2e_send_cmd_sync(e2e, E2E_MSC_CMD_QUERY_STALL);
    *halted = __s_msc.ep_out_stalled;
    return true;
}

static bool __msc_ep_clear_halt(usbip_e2e_t *e2e, uint16_t ep)
{
    usbip_e2e_urb_rep_t rep = {0};
    return usbip_e2e_ctrl(e2e, 0x02u, USB_REQ_CLEAR_FEATURE, 0u, ep, 0u, NULL, &rep) && (rep.status == 0);
}

static void __msc_build_cbw(uint8_t cbw[31], uint32_t sig, uint32_t tag, uint32_t xfer_len, uint8_t flags,
                            uint8_t lun, uint8_t cdb_len, const uint8_t *cdb)
{
    memset(cbw, 0, 31u);
    usbip_e2e_put_le32(&cbw[0], sig);
    usbip_e2e_put_le32(&cbw[4], tag);
    usbip_e2e_put_le32(&cbw[8], xfer_len);
    cbw[12] = flags;
    cbw[13] = lun;
    cbw[14] = cdb_len;
    if ((cdb != NULL) && (cdb_len > 0u)) {
        uint8_t copy_len = (cdb_len <= 16u) ? cdb_len : 16u;
        memcpy(&cbw[15], cdb, copy_len);
    }
}

static bool __msc_bot_cmd_csw(usbip_e2e_t *e2e, uint32_t tag, uint32_t xfer_len, uint32_t host_data_len,
                              uint8_t flags, const uint8_t *cdb, uint8_t cdb_len, const uint8_t *out_data,
                              uint8_t *in_data, uint32_t *in_got, msc_e2e_csw_t *csw)
{
    uint8_t cbw[31];
    __msc_build_cbw(cbw, E2E_MSC_CBW_SIG, tag, xfer_len, flags, 0u, cdb_len, cdb);

    usbip_e2e_urb_rep_t rep = {0};
    if (!usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(cbw), cbw, NULL, &rep) || (rep.status != 0)) {
        return false;
    }
    if (host_data_len > 0u) {
        if ((flags & 0x80u) != 0u) {
            if (!usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, host_data_len, NULL, NULL, &rep) || (rep.status != 0)) {
                return false;
            }
            if (in_data != NULL) {
                memcpy(in_data, rep.data, rep.actual_length);
            }
            if (in_got != NULL) {
                *in_got = rep.actual_length;
            }
        } else {
            if (!usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, host_data_len, out_data, NULL, &rep) ||
                (rep.status != 0)) {
                return false;
            }
        }
    }
    return __msc_read_csw(e2e, csw);
}

static bool __msc_bot_cmd(usbip_e2e_t *e2e, uint32_t tag, uint32_t xfer_len, uint8_t flags, const uint8_t *cdb,
                          uint8_t cdb_len, const uint8_t *out_data, uint8_t *in_data, uint32_t *in_got)
{
    msc_e2e_csw_t csw = {0};
    if (!__msc_bot_cmd_csw(e2e, tag, xfer_len, xfer_len, flags, cdb, cdb_len, out_data, in_data, in_got, &csw)) {
        return false;
    }
    return (csw.sig == E2E_MSC_CSW_SIG) && (csw.tag == tag) && (csw.status == USB_MSC_CSW_OK) && (csw.residue == 0u);
}

static void __msc_verify_invalid_cbw_before_init(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    uint8_t cbw[31];
    usbip_e2e_urb_rep_t rep = {0};
    msc_e2e_csw_t csw = {0};
    bool halted = false;

    /* 1. Short CBW (< 31 bytes) with OOB LUN=200 must return PHASE_ERROR without SCSI init. */
    __msc_build_cbw(cbw, E2E_MSC_CBW_SIG, 0x1001u, 0u, 0u, 200u, 6u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, 16u, cbw, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, __msc_read_csw(e2e, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.sig, E2E_MSC_CSW_SIG);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.tag, 0x1001u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_PHASE_ERROR);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_msc.scsi_init_cnt, 0u);

    /* 2. Bad signature with Bulk-OUT length > 0 must stall ep_out AND still return PHASE_ERROR CSW. */
    __msc_build_cbw(cbw, 0x12345678u, 0x1002u, 16u, 0x00u, 200u, 6u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(cbw), cbw, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, __msc_read_csw(e2e, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.sig, E2E_MSC_CSW_SIG);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.tag, 0x1002u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_PHASE_ERROR);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 16u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_msc.scsi_init_cnt, 0u);
    VSF_TEST_ASSERT_CTX(ctx, __msc_ep_get_halted(e2e, 0x01u, &halted));
    VSF_TEST_ASSERT_CTX(ctx, halted);
    VSF_TEST_ASSERT_CTX(ctx, __msc_ep_clear_halt(e2e, 0x01u));
    VSF_TEST_ASSERT_CTX(ctx, __msc_ep_get_halted(e2e, 0x01u, &halted));
    VSF_TEST_ASSERT_CTX(ctx, !halted);

    /* 3. Invalid bCBWCBLength (0 and 17) must return PHASE_ERROR without SCSI init. */
    __msc_build_cbw(cbw, E2E_MSC_CBW_SIG, 0x1003u, 0u, 0x00u, 0u, 0u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(cbw), cbw, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, __msc_read_csw(e2e, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.tag, 0x1003u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_PHASE_ERROR);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_msc.scsi_init_cnt, 0u);

    __msc_build_cbw(cbw, E2E_MSC_CBW_SIG, 0x1004u, 0u, 0x00u, 0u, 17u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(cbw), cbw, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, __msc_read_csw(e2e, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.tag, 0x1004u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_PHASE_ERROR);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_msc.scsi_init_cnt, 0u);

    /* 4. Out-of-range bCBWLUN (> max_lun and > 7) on Bulk-IN sends ZLP + CSW_FAIL without SCSI init. */
    __msc_build_cbw(cbw, E2E_MSC_CBW_SIG, 0x1005u, 16u, 0x80u, 9u, 6u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(cbw), cbw, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, 16u, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 0u);
    VSF_TEST_ASSERT_CTX(ctx, __msc_read_csw(e2e, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.sig, E2E_MSC_CSW_SIG);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.tag, 0x1005u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 16u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_msc.scsi_init_cnt, 0u);
}

static void __msc_verify_csw_status_and_residue(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    static const uint8_t cdb_tur[6] = { 0x00u, 0u, 0u, 0u, 0u, 0u };
    static const uint8_t cdb_inq[6] = { 0x12u, 0u, 0u, 0u, 36u, 0u };
    static const uint8_t cdb_wr2[10] = { 0x2Au, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 1u, 0u };
    static const uint8_t cdb_rd2[10] = { 0x28u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 1u, 0u };
    msc_e2e_csw_t csw = {0};
    uint8_t buf[64] = {0};
    uint32_t got = 0u;

    /* 1. 0-len TUR with bmCBWFlags=0x80 (DIR_IN) and reserved bits 0x85/0x05 must yield CSW_OK (not aliased flags). */
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd_csw(e2e, 0x2001u, 0u, 0u, 0x80u, cdb_tur, 6u, NULL, NULL, NULL, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.sig, E2E_MSC_CSW_SIG);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.tag, 0x2001u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_msc.scsi_init_cnt, 1u);

    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd_csw(e2e, 0x2002u, 0u, 0u, 0x85u, cdb_tur, 6u, NULL, NULL, NULL, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 0u);

    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd_csw(e2e, 0x2003u, 0u, 0u, 0x05u, cdb_tur, 6u, NULL, NULL, NULL, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 0u);

    /* 2. Partial residue: CBW requests 64 bytes, INQUIRY returns 36 -> dCSWDataResidue == 28. */
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd_csw(e2e, 0x2004u, 64u, 64u, 0x80u, cdb_inq, 6u, NULL, buf, &got, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, 36u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 28u);

    /* 3. Over-delivery residue clamp: CBW requests 16 bytes, INQUIRY returns 36 -> residue clamped to 0 (no underflow). */
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd_csw(e2e, 0x2005u, 16u, 64u, 0x80u, cdb_inq, 6u, NULL, buf, &got, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, 36u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 0u);

    /* 4. Direct-buffer WRITE(10) with reserved bmCBWFlags=0x05u must complete with CSW_OK and persist data. */
    uint8_t dir_tx[E2E_MSC_BLOCK_SIZE];
    uint8_t dir_rx[E2E_MSC_BLOCK_SIZE] = {0};
    for (uint32_t i = 0u; i < E2E_MSC_BLOCK_SIZE; i++) {
        dir_tx[i] = (uint8_t)((i * 7u + 0xA5u) & 0xFFu);
    }
    __s_msc.direct_buf_rw = true;
    VSF_TEST_ASSERT_CTX(
        ctx, __msc_bot_cmd_csw(e2e, 0x2006u, E2E_MSC_BLOCK_SIZE, E2E_MSC_BLOCK_SIZE, 0x05u, cdb_wr2, 10u, dir_tx,
                               NULL, NULL, &csw));
    __s_msc.direct_buf_rw = false;
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.sig, E2E_MSC_CSW_SIG);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.tag, 0x2006u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 0u);

    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd(e2e, 0x2007u, E2E_MSC_BLOCK_SIZE, 0x80u, cdb_rd2, 10u, NULL, dir_rx, &got));
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, E2E_MSC_BLOCK_SIZE);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, dir_tx, dir_rx, E2E_MSC_BLOCK_SIZE);

    /* 5. Post-transfer invalid CBW after 512B READ must preserve full residue=32 (no stale reply_len subtraction). */
    uint8_t bad_cbw[31];
    usbip_e2e_urb_rep_t rep = {0};
    bool halted = false;
    __msc_build_cbw(bad_cbw, 0xBAD0C0DEu, 0x2008u, 32u, 0x00u, 0u, 6u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(bad_cbw), bad_cbw, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, __msc_read_csw(e2e, &csw));
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.tag, 0x2008u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.status, USB_MSC_CSW_PHASE_ERROR);
    VSF_TEST_ASSERT_EQ_CTX(ctx, csw.residue, 32u);
    VSF_TEST_ASSERT_CTX(ctx, __msc_ep_get_halted(e2e, 0x01u, &halted));
    VSF_TEST_ASSERT_CTX(ctx, halted);
    VSF_TEST_ASSERT_CTX(ctx, __msc_ep_clear_halt(e2e, 0x01u));
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd(e2e, 0x2009u, 0u, 0x00u, cdb_tur, 6u, NULL, NULL, NULL));
}

static bool __msc_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_msc, 0, sizeof(__s_msc));
    usbip_e2e_cfg_t cfg = {
        .vid               = E2E_MSC_VID,
        .pid               = E2E_MSC_PID,
        .expected_if_count = 1u,
        .expected_if_class = USB_CLASS_MASS_STORAGE,
        .user_ctx          = &__s_msc,
        .on_init           = __msc_on_init,
        .on_cmd            = __msc_on_cmd,
    };
    return usbip_e2e_start(&__s_msc.e2e, &cfg);
}

static void __msc_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_msc.e2e);
}

static void __msc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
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
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], 0u);

    __msc_verify_invalid_cbw_before_init(ctx, e2e);
    __msc_verify_csw_status_and_residue(ctx, e2e);

    uint8_t buf[64] = {0};
    uint32_t got = 0u;
    static const uint8_t cdb_inq[6] = { 0x12u, 0u, 0u, 0u, 36u, 0u };
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd(e2e, 1u, 36u, 0x80u, cdb_inq, 6u, NULL, buf, &got));
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, 36u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, &buf[8], "VSF     ", 8u);

    static const uint8_t cdb_tur[6] = { 0x00u, 0u, 0u, 0u, 0u, 0u };
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd(e2e, 2u, 0u, 0x00u, cdb_tur, 6u, NULL, NULL, NULL));

    static const uint8_t cdb_cap[10] = { 0x25u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u };
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd(e2e, 3u, 8u, 0x80u, cdb_cap, 10u, NULL, buf, &got));
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, 8u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_be32(&buf[0]), E2E_MSC_BLOCK_COUNT - 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_be32(&buf[4]), E2E_MSC_BLOCK_SIZE);

    uint8_t sector_tx[E2E_MSC_BLOCK_SIZE];
    uint8_t sector_rx[E2E_MSC_BLOCK_SIZE] = {0};
    for (uint32_t i = 0u; i < E2E_MSC_BLOCK_SIZE; i++) {
        sector_tx[i] = (uint8_t)((i * 3u + 0x5Au) & 0xFFu);
    }
    static const uint8_t cdb_wr[10] = { 0x2Au, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 1u, 0u };
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd(e2e, 4u, E2E_MSC_BLOCK_SIZE, 0x00u, cdb_wr, 10u, sector_tx, NULL, NULL));

    static const uint8_t cdb_rd[10] = { 0x28u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 1u, 0u };
    VSF_TEST_ASSERT_CTX(ctx, __msc_bot_cmd(e2e, 5u, E2E_MSC_BLOCK_SIZE, 0x80u, cdb_rd, 10u, NULL, sector_rx, &got));
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, E2E_MSC_BLOCK_SIZE);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, sector_tx, sector_rx, E2E_MSC_BLOCK_SIZE);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_suspend_resume(e2e));
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_hotplug(e2e, &sum));
}
