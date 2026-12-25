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

#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_DFU_CLASS_IMPLEMENT

#include "usbip_e2e_harness.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define E2E_DFU_VID             0x1209u
#define E2E_DFU_PID             0xDF01u
#define E2E_DFU_XFER_SIZE       64u
#define E2E_DFU_FLASH_CAP       256u
#define E2E_DFU_CFG_LEN         (USB_DT_CONFIG_SIZE + USB_DESC_DFU_LEN)

#define DFU_E2E_CMD_DISABLE_UPLOAD          (USBIP_E2E_CMD_USER_BASE + 0u)
#define DFU_E2E_CMD_ENABLE_UPLOAD           (USBIP_E2E_CMD_USER_BASE + 1u)
#define DFU_E2E_CMD_DEFER_MANIFEST          (USBIP_E2E_CMD_USER_BASE + 2u)
#define DFU_E2E_CMD_FINISH_MANIFEST         (USBIP_E2E_CMD_USER_BASE + 3u)
#define DFU_E2E_CMD_DEFER_DNLOAD            (USBIP_E2E_CMD_USER_BASE + 4u)
#define DFU_E2E_CMD_FINISH_DNLOAD           (USBIP_E2E_CMD_USER_BASE + 5u)
#define DFU_E2E_CMD_DISABLE_MANIFEST_TOL    (USBIP_E2E_CMD_USER_BASE + 6u)
#define DFU_E2E_CMD_ENABLE_MANIFEST_TOL     (USBIP_E2E_CMD_USER_BASE + 7u)

/*============================ TYPES =========================================*/

typedef struct dfu_e2e_state_t {
    usbip_e2e_t     e2e;
    vk_usbd_cfg_t   cfg;
    vk_usbd_ifs_t   ifs[1];
    vk_usbd_dfu_t   dfu;
    uint8_t         xfer_buf[E2E_DFU_XFER_SIZE];
    uint8_t         flash[E2E_DFU_FLASH_CAP];
    uint32_t        flash_len;
    uint32_t        download_cnt;
    uint32_t        manifest_cnt;
    uint32_t        upload_cnt;
    bool            defer_dnload;
    bool            defer_manifest;
} dfu_e2e_state_t;

/*============================ PROTOTYPES ====================================*/

static void __dfu_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static void __dfu_on_cmd(usbip_e2e_t *e2e, uint32_t cmd, void *user_ctx);
static bool __dfu_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __dfu_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __dfu_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __dfu_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(E2E_DFU_VID), USB_DESC_WORD(E2E_DFU_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __dfu_cfg_desc[E2E_DFU_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(E2E_DFU_CFG_LEN),
    1u, 1u, 0u, 0x80u, 50u,
    USB_DESC_DFU(0u, 0u, USB_DFU_PROTOCOL_DFU, 0x07u, 100u, E2E_DFU_XFER_SIZE)
};

static const vk_usbd_desc_t __dfu_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__dfu_dev_desc, sizeof(__dfu_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __dfu_cfg_desc, sizeof(__dfu_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static dfu_e2e_state_t __s_dfu;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbd_dfu_usbip = {
    .name       = "usb.integ.usbd_dfu_usbip",
    .tags       = "integration,usb,dfu",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __dfu_setup,
    .run_fn     = __dfu_run,
    .teardown   = __dfu_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_dfu_usbip);

/*============================ IMPLEMENTATION ================================*/

vsf_err_t vsf_usbd_dfu_download(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t size)
{
    __s_dfu.download_cnt++;
    if (0u == size) {
        __s_dfu.manifest_cnt++;
        if (!__s_dfu.defer_manifest) {
            vk_usbd_dfu_downloaded(dfu, VSF_ERR_NONE);
        }
        return VSF_ERR_NONE;
    }
    if ((NULL == buffer) || ((addr + size) > sizeof(__s_dfu.flash))) {
        vk_usbd_dfu_downloaded(dfu, VSF_ERR_FAIL);
        return VSF_ERR_FAIL;
    }
    if (0u == addr) {
        memset(__s_dfu.flash, 0, sizeof(__s_dfu.flash));
        __s_dfu.flash_len = 0u;
    }
    memcpy(&__s_dfu.flash[addr], buffer, size);
    __s_dfu.flash_len = addr + size;
    if (!__s_dfu.defer_dnload) {
        vk_usbd_dfu_downloaded(dfu, VSF_ERR_NONE);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_usbd_dfu_upload(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t *size)
{
    VSF_UNUSED_PARAM(dfu);
    __s_dfu.upload_cnt++;
    if ((NULL == buffer) || (NULL == size)) {
        return VSF_ERR_FAIL;
    }
    if (addr >= __s_dfu.flash_len) {
        *size = 0u;
        return VSF_ERR_NONE;
    }
    uint32_t rem = __s_dfu.flash_len - addr;
    uint16_t n = (rem < *size) ? (uint16_t)rem : *size;
    memcpy(buffer, &__s_dfu.flash[addr], n);
    *size = n;
    return VSF_ERR_NONE;
}

static void __dfu_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    dfu_e2e_state_t *st = user_ctx;

    vk_usbd_dfu_t dfu_init = {
        USB_DFU_PARAM(USB_DFU_PROTOCOL_DFU, 0x07u, E2E_DFU_XFER_SIZE, st->xfer_buf)
    };
    memcpy(&st->dfu, &dfu_init, sizeof(st->dfu));

    st->cfg.num_of_ifs = 1u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_dfu;
    st->ifs[0].class_param = &st->dfu;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__dfu_std_desc);
    dev->desc = (vk_usbd_desc_t *)__dfu_std_desc;
    dev->config = &st->cfg;
}

static void __dfu_on_cmd(usbip_e2e_t *e2e, uint32_t cmd, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    dfu_e2e_state_t *st = user_ctx;
    if (cmd == DFU_E2E_CMD_DISABLE_UPLOAD) {
        st->dfu.attribute &= (uint8_t)~0x02u;
    } else if (cmd == DFU_E2E_CMD_ENABLE_UPLOAD) {
        st->dfu.attribute |= 0x02u;
    } else if (cmd == DFU_E2E_CMD_DEFER_MANIFEST) {
        st->defer_manifest = true;
    } else if (cmd == DFU_E2E_CMD_FINISH_MANIFEST) {
        st->defer_manifest = false;
        vk_usbd_dfu_downloaded(&st->dfu, VSF_ERR_NONE);
    } else if (cmd == DFU_E2E_CMD_DEFER_DNLOAD) {
        st->defer_dnload = true;
    } else if (cmd == DFU_E2E_CMD_FINISH_DNLOAD) {
        st->defer_dnload = false;
        vk_usbd_dfu_downloaded(&st->dfu, VSF_ERR_NONE);
    } else if (cmd == DFU_E2E_CMD_DISABLE_MANIFEST_TOL) {
        st->dfu.attribute &= (uint8_t)~0x04u;
    } else if (cmd == DFU_E2E_CMD_ENABLE_MANIFEST_TOL) {
        st->dfu.attribute |= 0x04u;
    }
}

static bool __dfu_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_dfu, 0, sizeof(__s_dfu));
    usbip_e2e_cfg_t cfg = {
        .vid               = E2E_DFU_VID,
        .pid               = E2E_DFU_PID,
        .expected_if_count = 1u,
        .expected_if_class = 0xFEu,
        .user_ctx          = &__s_dfu,
        .on_init           = __dfu_on_init,
        .on_cmd            = __dfu_on_cmd,
    };
    return usbip_e2e_start(&__s_dfu.e2e, &cfg);
}

static void __dfu_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_dfu.e2e);
}

bool dfu_e2e_server_start(usbip_e2e_t **out_e2e)
{
    if (!__dfu_setup(NULL, NULL)) {
        return false;
    }
    if (out_e2e != NULL) {
        *out_e2e = &__s_dfu.e2e;
    }
    return true;
}

void dfu_e2e_server_stop(void)
{
    __dfu_teardown(NULL, NULL);
}

static void __dfu_assert_state(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e, uint8_t expected_state)
{
    usbip_e2e_urb_rep_t rep = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATE, 0u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], expected_state);
}

static void __dfu_assert_status(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e, uint8_t expected_status,
                                uint8_t expected_state)
{
    usbip_e2e_urb_rep_t rep = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATUS, 0u, 0u, 6u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 6u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], expected_status);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[4], expected_state);
}

static void __dfu_recover_from_stall(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    usbip_e2e_urb_rep_t rep = {0};
    __dfu_assert_state(ctx, e2e, DFU_dfuERROR);
    __dfu_assert_status(ctx, e2e, DFU_errSTALLEDPKT, DFU_dfuERROR);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_CLRSTATUS, 0u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    __dfu_assert_state(ctx, e2e, DFU_dfuIDLE);
}

static void __dfu_verify_invalid_requests(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    usbip_e2e_urb_rep_t rep = {0};
    uint8_t dummy[E2E_DFU_XFER_SIZE + 8u] = {0};
    uint32_t dl_before = __s_dfu.download_cnt;
    uint32_t ul_before = __s_dfu.upload_cnt;

    /* DFU_GETSTATE invalid wValue / wLength -> EP0 STALL -> dfuERROR -> CLRSTATUS -> dfuIDLE */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATE, 1u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATE, 0u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATE, 0u, 0u, 2u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);

    /* DFU_GETSTATUS invalid wValue / wLength -> EP0 STALL */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATUS, 1u, 0u, 6u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATUS, 0u, 0u, 5u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATUS, 0u, 0u, 7u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);

    /* DFU_CLRSTATUS, DFU_ABORT, DFU_DETACH invalid -> EP0 STALL */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_CLRSTATUS, 1u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_CLRSTATUS, 0u, 0u, 1u, dummy, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_ABORT, 1u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_ABORT, 0u, 0u, 1u, dummy, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DETACH, 100u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DETACH, 0u, 0u, 1u, dummy, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);

    /* Invalid DNLOAD / UPLOAD lengths & block_idx -> EP0 STALL */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, 0u, 0u, E2E_DFU_XFER_SIZE + 1u,
                                            dummy, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, 1u, 0u, 4u, dummy, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_UPLOAD, 0u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_UPLOAD, 0u, 0u, E2E_DFU_XFER_SIZE + 1u,
                                            NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_UPLOAD, 1u, 0u, 16u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);

    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_dfu.download_cnt, dl_before);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_dfu.upload_cnt, ul_before);
}

static void __dfu_download_image(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e, const uint8_t *img, uint32_t len,
                                 bool async_manifest)
{
    usbip_e2e_urb_rep_t rep = {0};
    uint32_t offset = 0u;
    uint16_t blk = 0u;

    if (async_manifest) {
        usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_DEFER_MANIFEST);
    }

    while (offset < len) {
        uint16_t chunk = (uint16_t)(((len - offset) > E2E_DFU_XFER_SIZE) ? E2E_DFU_XFER_SIZE : (len - offset));
        VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, blk, 0u, chunk, &img[offset], &rep));
        VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
        __dfu_assert_state(ctx, e2e, DFU_dfuDNLOAD_IDLE);
        __dfu_assert_status(ctx, e2e, DFU_OK, DFU_dfuDNLOAD_IDLE);
        offset += chunk;
        blk++;
    }

    /* Zero-length DFU_DNLOAD terminates transfer phase -> dfuMANIFEST_SYNC */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, blk, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    __dfu_assert_state(ctx, e2e, DFU_dfuMANIFEST_SYNC);

    if (async_manifest) {
        /* Poll GETSTATUS while manifest in progress: dfuMANIFEST_SYNC -> dfuMANIFEST */
        __dfu_assert_status(ctx, e2e, DFU_OK, DFU_dfuMANIFEST);

        /* Complete manifest asynchronously -> dfuMANIFEST_SYNC (manifest_done = 1) */
        usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_FINISH_MANIFEST);
        __dfu_assert_state(ctx, e2e, DFU_dfuMANIFEST_SYNC);
    }

    /* bitManifestationTolerant = 1: GETSTATUS returns cleanly to dfuIDLE (NO ABORT, NO reconnect) */
    __dfu_assert_status(ctx, e2e, DFU_OK, DFU_dfuIDLE);
    __dfu_assert_state(ctx, e2e, DFU_dfuIDLE);
}

static void __dfu_upload_and_verify(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e, const uint8_t *expected,
                                    uint32_t expected_len)
{
    uint8_t rx[E2E_DFU_FLASH_CAP] = {0};
    uint32_t total = 0u;
    uint16_t blk = 0u;
    usbip_e2e_urb_rep_t rep = {0};

    for (;;) {
        VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_UPLOAD, blk, 0u, E2E_DFU_XFER_SIZE,
                                                NULL, &rep));
        VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
        VSF_TEST_ASSERT_CTX(ctx, rep.actual_length <= E2E_DFU_XFER_SIZE);
        if (rep.actual_length > 0u) {
            VSF_TEST_ASSERT_CTX(ctx, (total + rep.actual_length) <= sizeof(rx));
            memcpy(&rx[total], rep.data, rep.actual_length);
            total += rep.actual_length;
        }
        blk++;
        if (rep.actual_length < E2E_DFU_XFER_SIZE) {
            __dfu_assert_state(ctx, e2e, DFU_dfuIDLE);
            break;
        }
        __dfu_assert_state(ctx, e2e, DFU_dfuUPLOAD_IDLE);
        VSF_TEST_ASSERT_CTX(ctx, blk <= 16u);
    }

    VSF_TEST_ASSERT_EQ_CTX(ctx, total, expected_len);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rx, expected, expected_len);
}

static void __dfu_verify_bit_can_upload_zero(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    usbip_e2e_urb_rep_t rep = {0};
    uint32_t ul_before = __s_dfu.upload_cnt;

    usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_DISABLE_UPLOAD);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_UPLOAD, 0u, 0u, E2E_DFU_XFER_SIZE,
                                            NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_dfu.upload_cnt, ul_before);
    __dfu_recover_from_stall(ctx, e2e);

    usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_ENABLE_UPLOAD);
}

static void __dfu_verify_getstate_illegal_states(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    static const uint8_t blk[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
    usbip_e2e_urb_rep_t rep = {0};

    /* 1. dfuDNLOAD_SYNC (GETSTATE succeeds) -> dfuDNBUSY (GETSTATE stalls into dfuERROR) */
    usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_DEFER_DNLOAD);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, 0u, 0u, sizeof(blk), blk, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    __dfu_assert_state(ctx, e2e, DFU_dfuDNLOAD_SYNC);
    __dfu_assert_status(ctx, e2e, DFU_OK, DFU_dfuDNBUSY);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATE, 0u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_FINISH_DNLOAD);

    /* 2. dfuMANIFEST (GETSTATE stalls into dfuERROR) */
    usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_DEFER_MANIFEST);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, 0u, 0u, sizeof(blk), blk, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    __dfu_assert_state(ctx, e2e, DFU_dfuDNLOAD_IDLE);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, 1u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    __dfu_assert_state(ctx, e2e, DFU_dfuMANIFEST_SYNC);
    __dfu_assert_status(ctx, e2e, DFU_OK, DFU_dfuMANIFEST);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATE, 0u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_FINISH_MANIFEST);

    /* 3. dfuMANIFEST_WAIT_RESET (GETSTATE stalls into dfuERROR) */
    usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_DISABLE_MANIFEST_TOL);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, 0u, 0u, sizeof(blk), blk, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, 1u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    __dfu_assert_status(ctx, e2e, DFU_OK, DFU_dfuMANIFEST_WAIT_RESET);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATE, 0u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    __dfu_recover_from_stall(ctx, e2e);
    usbip_e2e_send_cmd_sync(e2e, DFU_E2E_CMD_ENABLE_MANIFEST_TOL);
}

static void __dfu_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_dfu.e2e;
    usbip_e2e_desc_summary_t sum = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum.num_ifs, 1u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, sum.first_if_class, 0xFEu);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, sum.first_if_subclass, 0x01u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, sum.first_if_proto, USB_DFU_PROTOCOL_DFU);

    __dfu_assert_state(ctx, e2e, DFU_dfuIDLE);
    __dfu_assert_status(ctx, e2e, DFU_OK, DFU_dfuIDLE);
    __dfu_verify_invalid_requests(ctx, e2e);
    __dfu_verify_getstate_illegal_states(ctx, e2e);

    /* Consecutive Double DFU_DNLOAD (NO ABORT, NO reconnect!):
     * Payload A (160B, async manifest: dfuMANIFEST_SYNC -> dfuMANIFEST -> dfuMANIFEST_SYNC -> dfuIDLE)
     * immediately followed by Payload B (128B, wValue=0) -> verify Payload B byte-for-byte. */
    uint8_t fw_a[160];
    for (uint32_t i = 0u; i < sizeof(fw_a); i++) {
        fw_a[i] = (uint8_t)(0xA0u ^ (i * 7u));
    }
    uint8_t fw_b[128];
    for (uint32_t i = 0u; i < sizeof(fw_b); i++) {
        fw_b[i] = (uint8_t)(0x55u + (i * 3u));
    }
    __dfu_download_image(ctx, e2e, fw_a, sizeof(fw_a), true);
    __dfu_download_image(ctx, e2e, fw_b, sizeof(fw_b), false);
    __dfu_upload_and_verify(ctx, e2e, fw_b, sizeof(fw_b));

    /* Consecutive Double DFU_UPLOAD (NO ABORT, NO reconnect!):
     * Both ZLP-terminated (128B) AND short-packet-terminated (160B) repeat passes. */
    __dfu_upload_and_verify(ctx, e2e, fw_b, sizeof(fw_b));

    __dfu_download_image(ctx, e2e, fw_a, sizeof(fw_a), false);
    __dfu_upload_and_verify(ctx, e2e, fw_a, sizeof(fw_a));
    __dfu_upload_and_verify(ctx, e2e, fw_a, sizeof(fw_a));

    __dfu_verify_bit_can_upload_zero(ctx, e2e);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_hotplug(e2e, &sum));
}
