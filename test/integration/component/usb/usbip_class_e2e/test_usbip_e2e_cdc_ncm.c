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

#include "usbip_e2e_harness.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define E2E_NCM_VID             0x1209u
#define E2E_NCM_PID             0x0005u
#define E2E_NCM_MAX_DATAGRAM    1514u
#define E2E_NCM_FRAME_LEN       64u

/*============================ TYPES =========================================*/

typedef struct ncm_e2e_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[2];
    vk_usbd_cdcncm_t ncm;
    volatile uint32_t rx_frame_count;
    volatile uint32_t rx_invalid_count;
    volatile uint32_t tx_done_count;
    volatile uint32_t connect_events;
    volatile uint32_t disconnect_events;
    volatile bool connected;
} ncm_e2e_state_t;

/*============================ PROTOTYPES ====================================*/

static void __ncm_on_rx_frame(void *param, const uint8_t *frame, uint16_t size);
static void __ncm_on_rx_invalid(void *param);
static void __ncm_on_tx_done(void *param, vsf_err_t err);
static void __ncm_on_connect(void *param, bool connected);
static void __ncm_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static bool __ncm_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __ncm_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __ncm_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __ncm_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x02u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(E2E_NCM_VID), USB_DESC_WORD(E2E_NCM_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __ncm_cfg_desc[] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(USB_DT_CONFIG_SIZE + USB_DESC_CDC_NCM_LEN),
    2u, 1u, 0u, 0x80u, 50u,
    USB_DESC_CDC_NCM(0u, 0u, 1u, 2u, 2u, 64u, 0xFFu, 4u, E2E_NCM_MAX_DATAGRAM)
};

static const struct {
    uint8_t bLength;
    uint8_t bDescriptorType;
    usb_unicode_t str[12];
} VSF_CAL_PACKED __ncm_mac_desc = {
    .bLength         = sizeof(__ncm_mac_desc),
    .bDescriptorType = USB_DT_STRING,
    .str             = u"021122334455",
};

static const vk_usbd_desc_t __ncm_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__ncm_dev_desc, sizeof(__ncm_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __ncm_cfg_desc, sizeof(__ncm_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
    VSF_USBD_DESC_STRING(0x0409, 4, &__ncm_mac_desc, sizeof(__ncm_mac_desc)),
};

static ncm_e2e_state_t __s_ncm;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_e2e_cdc_ncm = {
    .name       = "usb.integ.usbip_cdc_ncm",
    .tags       = "integration,usb,cdc,ncm",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __ncm_setup,
    .run_fn     = __ncm_run,
    .teardown   = __ncm_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_e2e_cdc_ncm);

/*============================ IMPLEMENTATION ================================*/

static void __ncm_on_rx_frame(void *param, const uint8_t *frame, uint16_t size)
{
    ncm_e2e_state_t *st = param;
    st->rx_frame_count++;
    (void)vk_usbd_cdcncm_send_frame(&st->ncm, frame, size);
}

static void __ncm_on_rx_invalid(void *param)
{
    ncm_e2e_state_t *st = param;
    st->rx_invalid_count++;
}

static void __ncm_on_tx_done(void *param, vsf_err_t err)
{
    VSF_UNUSED_PARAM(err);
    ncm_e2e_state_t *st = param;
    st->tx_done_count++;
}

static void __ncm_on_connect(void *param, bool connected)
{
    ncm_e2e_state_t *st = param;
    st->connected = connected;
    if (connected) {
        st->connect_events++;
    } else {
        st->disconnect_events++;
    }
}

static void __ncm_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    ncm_e2e_state_t *st = user_ctx;

    st->ncm.ep.notify = 1u;
    st->ncm.ep.in = 2u;
    st->ncm.ep.out = 2u;
    st->ncm.max_datagram_size = E2E_NCM_MAX_DATAGRAM;
    st->ncm.str_mac = __ncm_mac_desc.str;
    st->ncm.callback.on_rx_frame = __ncm_on_rx_frame;
    st->ncm.callback.on_rx_invalid = __ncm_on_rx_invalid;
    st->ncm.callback.on_tx_done = __ncm_on_tx_done;
    st->ncm.callback.on_connect = __ncm_on_connect;
    st->ncm.callback.param = st;

    st->cfg.num_of_ifs = 2u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_cdcncm_control;
    st->ifs[0].class_param = &st->ncm;
    st->ifs[1].class_op = &vk_usbd_cdcncm_data;
    st->ifs[1].class_param = &st->ncm;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__ncm_std_desc);
    dev->desc = (vk_usbd_desc_t *)__ncm_std_desc;
    dev->config = &st->cfg;
}

static bool __ncm_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_ncm, 0, sizeof(__s_ncm));
    usbip_e2e_cfg_t cfg = {
        .vid               = E2E_NCM_VID,
        .pid               = E2E_NCM_PID,
        .expected_if_count = 2u,
        .expected_if_class = USB_CLASS_COMM,
        .user_ctx          = &__s_ncm,
        .on_init           = __ncm_on_init,
    };
    return usbip_e2e_start(&__s_ncm.e2e, &cfg);
}

static void __ncm_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_ncm.e2e);
}

static void __ncm_fill_eth_frame(uint8_t *frame, uint16_t len, uint8_t seed)
{
    frame[0] = 0x02u; frame[1] = 0x11u; frame[2] = 0x22u;
    frame[3] = 0x33u; frame[4] = 0x44u; frame[5] = 0x55u;
    frame[6] = 0x02u; frame[7] = 0xAAu; frame[8] = 0xBBu;
    frame[9] = 0xCCu; frame[10] = 0xDDu; frame[11] = 0xEEu;
    frame[12] = 0x08u; frame[13] = 0x00u;
    for (uint16_t i = 14u; i < len; i++) {
        frame[i] = (uint8_t)(seed + i);
    }
}

static uint16_t __ncm_build_host_ntb16(uint8_t *ntb, uint16_t seq, const uint8_t *frame, uint16_t flen)
{
    uint16_t total = (uint16_t)(32u + flen);
    memset(ntb, 0, 32u);
    usbip_e2e_put_le32(&ntb[0], USB_CDCNCM_NTH16_SIG);
    usbip_e2e_put_le16(&ntb[4], 12u);
    usbip_e2e_put_le16(&ntb[6], seq);
    usbip_e2e_put_le16(&ntb[8], total);
    usbip_e2e_put_le16(&ntb[10], 12u);
    usbip_e2e_put_le32(&ntb[12], USB_CDCNCM_NDP16_SIG_NOCRC);
    usbip_e2e_put_le16(&ntb[16], 16u);
    usbip_e2e_put_le16(&ntb[18], 0u);
    usbip_e2e_put_le16(&ntb[20], 32u);
    usbip_e2e_put_le16(&ntb[22], flen);
    memcpy(&ntb[32], frame, flen);
    return total;
}

static void __ncm_verify_ctrl_requests(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    usbip_e2e_urb_rep_t rep;

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_CDCNCM_REQ_GET_NTB_PARAMETERS,
                                            0u, 0u, 28u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 28u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[0]), 28u);
    VSF_TEST_ASSERT_CTX(ctx, (usbip_e2e_get_le16(&rep.data[2]) & USB_CDCNCM_NTB_PARAM_NTB16) != 0u);
#if VSF_USBD_CDCNCM_SUPPORT_NTB32 == ENABLED
    VSF_TEST_ASSERT_CTX(ctx, (usbip_e2e_get_le16(&rep.data[2]) & USB_CDCNCM_NTB_PARAM_NTB32) != 0u);
#endif
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[4]), VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[16]), VSF_USBD_CDCNCM_CFG_MAX_NTB_OUT_SIZE);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_CDCNCM_REQ_GET_NTB_INPUT_SIZE,
                                            0u, 0u, 4u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 4u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[0]), VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE);

    uint8_t in_sz[4];
    usbip_e2e_put_le32(in_sz, 2048u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_CDCNCM_REQ_SET_NTB_INPUT_SIZE,
                                            0u, 0u, 4u, in_sz, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_CDCNCM_REQ_GET_NTB_INPUT_SIZE,
                                            0u, 0u, 4u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[0]), 2048u);

    /* Reject out-of-range NTB input size (< 2048) without corrupting active value */
    usbip_e2e_put_le32(in_sz, 512u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_CDCNCM_REQ_SET_NTB_INPUT_SIZE,
                                            0u, 0u, 4u, in_sz, &rep));
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_CDCNCM_REQ_GET_NTB_INPUT_SIZE,
                                            0u, 0u, 4u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[0]), 2048u);

    usbip_e2e_put_le32(in_sz, VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_CDCNCM_REQ_SET_NTB_INPUT_SIZE,
                                            0u, 0u, 4u, in_sz, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
}

static void __ncm_verify_alt_setting_and_notify(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    usbip_e2e_urb_rep_t rep;

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x01u, USB_REQ_SET_INTERFACE, 1u, 1u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, __s_ncm.connected);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, 16u, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 16u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[1], USB_CDCECM_NOTIFICATION_CONNECTION_SPEED_CHANGE);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, 16u, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 8u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[1], USB_CDCECM_NOTIFICATION_NETWORK_CONNECTION);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[2]), 1u);
}

static void __ncm_verify_loopback_frame(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e, uint16_t seq, uint8_t seed)
{
    uint8_t frame[E2E_NCM_FRAME_LEN];
    uint8_t ntb[32u + E2E_NCM_FRAME_LEN];
    usbip_e2e_urb_rep_t rep;

    __ncm_fill_eth_frame(frame, sizeof(frame), seed);
    uint16_t ntb_len = __ncm_build_host_ntb16(ntb, seq, frame, sizeof(frame));

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, ntb_len, ntb, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_IN, 256u, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, ntb_len);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[0]), USB_CDCNCM_NTH16_SIG);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[4]), 12u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[8]), ntb_len);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[10]), 12u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[12]), USB_CDCNCM_NDP16_SIG_NOCRC);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[16]), 16u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[20]), 32u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[22]), sizeof(frame));
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[24]), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[26]), 0u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, &rep.data[32], frame, sizeof(frame));
}

static void __ncm_verify_malformed_ntb16_rejection(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    /* Use 60 bytes (non-multiple of 64B wMaxPacketSize) so each URB terminates cleanly */
    uint8_t bad[60];
    usbip_e2e_urb_rep_t rep;

    /* 1. Bad NTH16 signature */
    memset(bad, 0, sizeof(bad));
    usbip_e2e_put_le32(&bad[0], 0xDEADBEEFu);
    usbip_e2e_put_le16(&bad[4], 12u);
    usbip_e2e_put_le16(&bad[8], sizeof(bad));
    usbip_e2e_put_le16(&bad[10], 12u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, sizeof(bad), bad, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    /* 2. wBlockLength exceeds actual rx_len */
    memset(bad, 0, sizeof(bad));
    usbip_e2e_put_le32(&bad[0], USB_CDCNCM_NTH16_SIG);
    usbip_e2e_put_le16(&bad[4], 12u);
    usbip_e2e_put_le16(&bad[8], 256u);
    usbip_e2e_put_le16(&bad[10], 12u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, sizeof(bad), bad, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    /* 3. Self-looping wNextNdpIndex */
    memset(bad, 0, sizeof(bad));
    usbip_e2e_put_le32(&bad[0], USB_CDCNCM_NTH16_SIG);
    usbip_e2e_put_le16(&bad[4], 12u);
    usbip_e2e_put_le16(&bad[8], sizeof(bad));
    usbip_e2e_put_le16(&bad[10], 12u);
    usbip_e2e_put_le32(&bad[12], USB_CDCNCM_NDP16_SIG_NOCRC);
    usbip_e2e_put_le16(&bad[16], 16u);
    usbip_e2e_put_le16(&bad[18], 12u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, sizeof(bad), bad, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    /* 4. OOB wDatagramIndex + wDatagramLength > wBlockLength */
    memset(bad, 0, sizeof(bad));
    usbip_e2e_put_le32(&bad[0], USB_CDCNCM_NTH16_SIG);
    usbip_e2e_put_le16(&bad[4], 12u);
    usbip_e2e_put_le16(&bad[8], sizeof(bad));
    usbip_e2e_put_le16(&bad[10], 12u);
    usbip_e2e_put_le32(&bad[12], USB_CDCNCM_NDP16_SIG_NOCRC);
    usbip_e2e_put_le16(&bad[16], 16u);
    usbip_e2e_put_le16(&bad[18], 0u);
    usbip_e2e_put_le16(&bad[20], 48u);
    usbip_e2e_put_le16(&bad[22], 32u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, sizeof(bad), bad, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    /* 5. Half-zero entry (wDatagramIndex != 0, wDatagramLength == 0) */
    memset(bad, 0, sizeof(bad));
    usbip_e2e_put_le32(&bad[0], USB_CDCNCM_NTH16_SIG);
    usbip_e2e_put_le16(&bad[4], 12u);
    usbip_e2e_put_le16(&bad[8], sizeof(bad));
    usbip_e2e_put_le16(&bad[10], 12u);
    usbip_e2e_put_le32(&bad[12], USB_CDCNCM_NDP16_SIG_NOCRC);
    usbip_e2e_put_le16(&bad[16], 16u);
    usbip_e2e_put_le16(&bad[20], 32u);
    usbip_e2e_put_le16(&bad[22], 0u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, sizeof(bad), bad, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    /* Subsequent valid NTB16 proves all 5 malformed NTBs were rejected cleanly without crash */
    __ncm_verify_loopback_frame(ctx, e2e, 1u, 0x5Au);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ncm.rx_invalid_count, 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ncm.rx_frame_count, 2u);
}

#if VSF_USBD_CDCNCM_SUPPORT_NTB32 == ENABLED
static uint16_t __ncm_build_host_ntb32(uint8_t *ntb, uint16_t seq, const uint8_t *frame, uint16_t flen)
{
    uint16_t total = (uint16_t)(48u + flen);
    memset(ntb, 0, 48u);
    usbip_e2e_put_le32(&ntb[0], USB_CDCNCM_NTH32_SIG);
    usbip_e2e_put_le16(&ntb[4], 16u);
    usbip_e2e_put_le16(&ntb[6], seq);
    usbip_e2e_put_le32(&ntb[8], total);
    usbip_e2e_put_le32(&ntb[12], 16u);
    usbip_e2e_put_le32(&ntb[16], USB_CDCNCM_NDP32_SIG_NOCRC);
    usbip_e2e_put_le16(&ntb[20], 32u);
    usbip_e2e_put_le32(&ntb[32], 48u);
    usbip_e2e_put_le32(&ntb[36], flen);
    memcpy(&ntb[48], frame, flen);
    return total;
}

static void __ncm_verify_ntb32_loopback(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e, uint16_t seq, uint8_t seed)
{
    uint8_t frame[E2E_NCM_FRAME_LEN];
    uint8_t ntb[48u + E2E_NCM_FRAME_LEN];
    usbip_e2e_urb_rep_t rep;

    __ncm_fill_eth_frame(frame, sizeof(frame), seed);
    uint16_t ntb_len = __ncm_build_host_ntb32(ntb, seq, frame, sizeof(frame));

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, ntb_len, ntb, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_IN, 256u, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, ntb_len);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[0]), USB_CDCNCM_NTH32_SIG);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[4]), 16u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[8]), ntb_len);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[12]), 16u);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[16]), USB_CDCNCM_NDP32_SIG_NOCRC);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[20]), 32u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[24]), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[32]), 48u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[36]), sizeof(frame));
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[40]), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[44]), 0u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, &rep.data[48], frame, sizeof(frame));
}

static void __ncm_verify_ntb32_mode(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    usbip_e2e_urb_rep_t rep;

    /* Switch Data interface back to Alt 0 before SET_NTB_FORMAT(1) per CDC-NCM 1.0 §6.2.5 */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x01u, USB_REQ_SET_INTERFACE, 0u, 1u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, !__s_ncm.connected);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, USB_CDCNCM_REQ_SET_NTB_FORMAT,
                                            VSF_USBD_CDCNCM_NTB_FORMAT_32, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, USB_CDCNCM_REQ_GET_NTB_FORMAT,
                                            0u, 0u, 2u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[0]), VSF_USBD_CDCNCM_NTB_FORMAT_32);

    __ncm_verify_alt_setting_and_notify(ctx, e2e);
    __ncm_verify_ntb32_loopback(ctx, e2e, 0u, 0xA1u);

    /* Malformed NTB32 (OOB dwDatagramLength) + wrong NTB16 format must be rejected cleanly */
    uint8_t bad[60];
    memset(bad, 0, sizeof(bad));
    usbip_e2e_put_le32(&bad[0], USB_CDCNCM_NTH32_SIG);
    usbip_e2e_put_le16(&bad[4], 16u);
    usbip_e2e_put_le32(&bad[8], sizeof(bad));
    usbip_e2e_put_le32(&bad[12], 16u);
    usbip_e2e_put_le32(&bad[16], USB_CDCNCM_NDP32_SIG_NOCRC);
    usbip_e2e_put_le16(&bad[20], 32u);
    usbip_e2e_put_le32(&bad[32], 48u);
    usbip_e2e_put_le32(&bad[36], 128u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, sizeof(bad), bad, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    __ncm_verify_ntb32_loopback(ctx, e2e, 1u, 0xB2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ncm.rx_invalid_count, 6u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ncm.rx_frame_count, 4u);
}
#endif

static void __ncm_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_ncm.e2e;
    usbip_e2e_desc_summary_t sum;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum.num_ifs, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum.num_alt_settings, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum.num_eps, 3u);

    __ncm_verify_ctrl_requests(ctx, e2e);
    __ncm_verify_alt_setting_and_notify(ctx, e2e);
    __ncm_verify_loopback_frame(ctx, e2e, 0u, 0x20u);
    __ncm_verify_malformed_ntb16_rejection(ctx, e2e);
#if VSF_USBD_CDCNCM_SUPPORT_NTB32 == ENABLED
    __ncm_verify_ntb32_mode(ctx, e2e);
#endif

    usbip_e2e_urb_rep_t rep;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x01u, USB_REQ_SET_INTERFACE, 0u, 1u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, !__s_ncm.connected);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_suspend_resume(e2e));
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_hotplug(e2e, &sum));
}
