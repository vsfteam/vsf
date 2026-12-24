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

#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_DFU_CLASS_IMPLEMENT

#include "usbd_usbip_itf_common.h"

#include <stdio.h>
#include <string.h>

#define ITF_DFU_VID             0x1209u
#define ITF_DFU_PID             0xDF01u
#define ITF_DFU_XFER_SIZE       64u
#define ITF_DFU_CMD_COMPLETE_OK (USBIP_E2E_CMD_USER_BASE + 0u)
#define ITF_DFU_CMD_COMPLETE_ER (USBIP_E2E_CMD_USER_BASE + 1u)
#define ITF_DFU_CMD_SNAPSHOT    (USBIP_E2E_CMD_USER_BASE + 2u)

typedef struct dfu_itf_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[1];
    vk_usbd_dfu_t dfu;
    uint8_t xfer_buf[ITF_DFU_XFER_SIZE];
    uint32_t dl_calls;
    uint16_t last_dl_size;
    uint8_t snap_state;
    uint8_t snap_status;
    uint16_t snap_block_idx;
    uint16_t snap_cur_size;
} dfu_itf_state_t;

static const uint8_t __dfu_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(ITF_DFU_VID), USB_DESC_WORD(ITF_DFU_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __dfu_cfg_desc[] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(USB_DT_CONFIG_SIZE + USB_DESC_DFU_LEN),
    1u, 1u, 0u, 0x80u, 50u,
    USB_DESC_DFU(0u, 0u, USB_DFU_PROTOCOL_DFU, 0x07u, 1000u, ITF_DFU_XFER_SIZE)
};

static const vk_usbd_desc_t __dfu_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__dfu_dev_desc, sizeof(__dfu_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __dfu_cfg_desc, sizeof(__dfu_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static dfu_itf_state_t __s_dfu;

vsf_err_t vsf_usbd_dfu_download(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t size)
{
    VSF_UNUSED_PARAM(dfu);
    VSF_UNUSED_PARAM(addr);
    VSF_UNUSED_PARAM(buffer);
    __s_dfu.dl_calls++;
    __s_dfu.last_dl_size = size;
    return VSF_ERR_NONE;
}

static void __dfu_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    dfu_itf_state_t *st = user_ctx;
    memset(&st->dfu, 0, sizeof(st->dfu));
    st->dfu.protocol = USB_DFU_PROTOCOL_DFU;
    st->dfu.attribute = 0x07u;
    st->dfu.transfer_size = ITF_DFU_XFER_SIZE;
    st->dfu.transfer_buffer = st->xfer_buf;
    st->dl_calls = 0u;
    st->last_dl_size = 0u;

    memset(&st->cfg, 0, sizeof(st->cfg));
    memset(st->ifs, 0, sizeof(st->ifs));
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
    dfu_itf_state_t *st = user_ctx;
    if (cmd == ITF_DFU_CMD_COMPLETE_OK) {
        vk_usbd_dfu_downloaded(&st->dfu, VSF_ERR_NONE);
    } else if (cmd == ITF_DFU_CMD_COMPLETE_ER) {
        vk_usbd_dfu_downloaded(&st->dfu, VSF_ERR_FAIL);
    } else if (cmd == ITF_DFU_CMD_SNAPSHOT) {
        st->snap_state = st->dfu.status.bState;
        st->snap_status = st->dfu.status.bStatus;
        st->snap_block_idx = st->dfu.block_idx;
        st->snap_cur_size = st->dfu.cur_size;
    }
}

static bool __dfu_ext_cmd(usbip_e2e_t *e2e, const char *line, void *ctx)
{
    dfu_itf_state_t *st = ctx;
    if (strcmp(line, "STATE") == 0) {
        usbip_e2e_send_cmd_sync(e2e, ITF_DFU_CMD_SNAPSHOT);
        printf("STATE bState=%u bStatus=%u block_idx=%u cur_size=%u dl_calls=%u last_dl_size=%u\n",
               (unsigned)st->snap_state, (unsigned)st->snap_status,
               (unsigned)st->snap_block_idx, (unsigned)st->snap_cur_size,
               (unsigned)st->dl_calls, (unsigned)st->last_dl_size);
        fflush(stdout);
        return true;
    }
    unsigned ok = 1u;
    if (sscanf(line, "DFU_COMPLETE %u", &ok) == 1) {
        usbip_e2e_send_cmd_sync(e2e, ok ? ITF_DFU_CMD_COMPLETE_OK : ITF_DFU_CMD_COMPLETE_ER);
        printf("OK DFU_COMPLETE\n");
        fflush(stdout);
        return true;
    }
    return false;
}

static usbip_e2e_cfg_t __dfu_e2e_cfg(void)
{
    usbip_e2e_cfg_t cfg = {
        .vid               = ITF_DFU_VID,
        .pid               = ITF_DFU_PID,
        .expected_if_count = 1u,
        .expected_if_class = 0xFEu,
        .sock_timeout_ms   = 1000u,
        .user_ctx          = &__s_dfu,
        .on_init           = __dfu_on_init,
        .on_cmd            = __dfu_on_cmd,
    };
    return cfg;
}

static bool __dfu_ctest_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_dfu, 0, sizeof(__s_dfu));
    usbip_e2e_cfg_t cfg = __dfu_e2e_cfg();
    return usbip_e2e_start(&__s_dfu.e2e, &cfg);
}

static void __dfu_ctest_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_dfu.e2e);
}

static void __dfu_ctest_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_dfu.e2e;
    usbip_e2e_desc_summary_t sum = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));

    usbip_e2e_urb_rep_t rep = {0};
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATUS, 0u, 0u, 6u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 6u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[4], DFU_dfuIDLE);

    uint8_t blk[32];
    memset(blk, 0x5Au, sizeof(blk));
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_DFUREQ_DNLOAD, 0u, 0u, sizeof(blk), blk, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    usbip_e2e_send_cmd_sync(e2e, ITF_DFU_CMD_COMPLETE_OK);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_DFUREQ_GETSTATE, 0u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], DFU_dfuDNLOAD_IDLE);
}

const vsf_test_suite_t vsf_test_usbd_dfu_usbip_itf = {
    .name       = "spec.diff.usbd_dfu_usbip_smoke",
    .tags       = "spec,usb,dfu",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __dfu_ctest_setup,
    .run_fn     = __dfu_ctest_run,
    .teardown   = __dfu_ctest_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_dfu_usbip_itf);

int main(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "--itf-replay") == 0)) {
        memset(&__s_dfu, 0, sizeof(__s_dfu));
        usbip_e2e_cfg_t cfg = __dfu_e2e_cfg();
        return usbd_usbip_itf_run_loop(&__s_dfu.e2e, &cfg, __dfu_ext_cmd, &__s_dfu);
    }
    static vsf_test_t engine;
    vsf_test_init(&engine, NULL);
    return vsf_test_cli_run(&engine, argc, argv);
}
