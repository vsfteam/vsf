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

#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_CLASS_INHERIT__

#include "usbip_e2e_harness.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define E2E_WINUSB_VID          0x1209u
#define E2E_WINUSB_PID          0x0005u
#define E2E_WINUSB_VENDOR_CODE  0x20u
#define E2E_WINUSB_EP_IN        0x81u
#define E2E_WINUSB_EP_OUT       0x01u
#define E2E_WINUSB_EP_MPS       64u
#define E2E_WINUSB_BUF_SIZE     256u

#define E2E_WINUSB_BOS_LEN      (USB_DT_BOS_SIZE + USB_BOS_CAP_WINUSB_LEN)
#define E2E_WINUSB_CFG_LEN      (USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE + 2u * USB_DT_ENDPOINT_SIZE)

/*============================ TYPES =========================================*/

typedef struct winusb_e2e_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[1];
    vk_usbd_dev_t *dev;
    vk_usbd_trans_t out_trans;
    vk_usbd_trans_t in_trans;
    uint8_t rx_buf[E2E_WINUSB_BUF_SIZE];
    uint8_t tx_buf[E2E_WINUSB_BUF_SIZE];
    uint32_t bulk_rx_count;
    uint32_t bulk_tx_count;
} winusb_e2e_state_t;

/*============================ PROTOTYPES ====================================*/

static vsf_err_t __winusb_class_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __winusb_class_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __winusb_vendor_prepare(vk_usbd_dev_t *dev);
static void __winusb_on_bulk_out(void *param);
static void __winusb_on_bulk_in(void *param);
static void __winusb_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static bool __winusb_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __winusb_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __winusb_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __winusb_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0210u, USB_CLASS_VENDOR_SPEC, 0x00u, 0x00u, 64u,
                 E2E_WINUSB_VID, E2E_WINUSB_PID, 0x0100u, 1u, 2u, 0u, 1u)
};

static const uint8_t __winusb_cfg_desc[E2E_WINUSB_CFG_LEN] = {
    USB_DESC_CFG(E2E_WINUSB_CFG_LEN, 1u, 1u, 0u, USB_CONFIG_ATT_ONE, 50u)
    USB_DESC_IFS(0u, 0u, 2u, USB_CLASS_VENDOR_SPEC, 0x00u, 0x00u, 0u)
    USB_DESC_EP(E2E_WINUSB_EP_IN, USB_ENDPOINT_XFER_BULK, E2E_WINUSB_EP_MPS, 0u)
    USB_DESC_EP(E2E_WINUSB_EP_OUT, USB_ENDPOINT_XFER_BULK, E2E_WINUSB_EP_MPS, 0u)
};

static const uint8_t __winusb_msos20_desc[USB_MSOS20_WINUSB_GUID_DESC_LEN] = {
    USB_DESC_MSOS20_WINUSB_GUID(
        '{',0,'F',0,'7',0,'0',0,'2',0,'4',0,'2',0,'C',0,'7',0,'-',0,
        'F',0,'B',0,'2',0,'5',0,'-',0,'4',0,'4',0,'3',0,'B',0,'-',0,
        '9',0,'E',0,'7',0,'E',0,'-',0,'A',0,'4',0,'2',0,'6',0,'0',0,
        'F',0,'3',0,'7',0,'3',0,'9',0,'8',0,'2',0,'}',0
    )
};

static const uint8_t __winusb_bos_desc[E2E_WINUSB_BOS_LEN] = {
    USB_DT_BOS_SIZE,
    USB_DT_BOS,
    USB_DESC_WORD(E2E_WINUSB_BOS_LEN),
    1u,
    bos_desc_winusb(E2E_WINUSB_VENDOR_CODE, 0u, sizeof(__winusb_msos20_desc))
};

static const vk_usbd_msos20_desc_t __winusb_msos20_cfg =
    VSF_USBD_MSOS20_DESC(E2E_WINUSB_VENDOR_CODE, __winusb_msos20_desc, sizeof(__winusb_msos20_desc));

static const vk_usbd_desc_t __winusb_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__winusb_dev_desc, sizeof(__winusb_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __winusb_cfg_desc, sizeof(__winusb_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
    VSF_USBD_DESC_BOS(__winusb_bos_desc, sizeof(__winusb_bos_desc)),
};

static const vk_usbd_class_op_t __winusb_class_op = {
    .init = __winusb_class_init,
    .fini = __winusb_class_fini,
};

static winusb_e2e_state_t __s_winusb;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_e2e_winusb = {
    .name       = "usb.integ.usbip_winusb",
    .tags       = "integration,usb,winusb",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __winusb_setup,
    .run_fn     = __winusb_run,
    .teardown   = __winusb_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_e2e_winusb);

/*============================ IMPLEMENTATION ================================*/

static void __winusb_arm_out(winusb_e2e_state_t *st)
{
    st->out_trans.ep = E2E_WINUSB_EP_OUT;
    st->out_trans.zlp = false;
    st->out_trans.notify_eda = false;
    st->out_trans.use_as__vsf_mem_t.buffer = st->rx_buf;
    st->out_trans.use_as__vsf_mem_t.size = sizeof(st->rx_buf);
    st->out_trans.on_finish = __winusb_on_bulk_out;
    st->out_trans.param = st;
    (void)vk_usbd_ep_recv(st->dev, &st->out_trans);
}

static void __winusb_on_bulk_in(void *param)
{
    winusb_e2e_state_t *st = (winusb_e2e_state_t *)param;
    st->bulk_tx_count++;
    __winusb_arm_out(st);
}

static void __winusb_on_bulk_out(void *param)
{
    winusb_e2e_state_t *st = (winusb_e2e_state_t *)param;
    uint32_t rx_len = (uint32_t)sizeof(st->rx_buf) - st->out_trans.use_as__vsf_mem_t.size;
    st->bulk_rx_count++;
    if ((rx_len > 0u) && (rx_len <= sizeof(st->tx_buf))) {
        memcpy(st->tx_buf, st->rx_buf, rx_len);
        st->in_trans.ep = E2E_WINUSB_EP_IN;
        st->in_trans.zlp = false;
        st->in_trans.notify_eda = false;
        st->in_trans.use_as__vsf_mem_t.buffer = st->tx_buf;
        st->in_trans.use_as__vsf_mem_t.size = rx_len;
        st->in_trans.on_finish = __winusb_on_bulk_in;
        st->in_trans.param = st;
        (void)vk_usbd_ep_send(st->dev, &st->in_trans);
    } else {
        __winusb_arm_out(st);
    }
}

static vsf_err_t __winusb_class_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    winusb_e2e_state_t *st = (winusb_e2e_state_t *)ifs->class_param;
    st->dev = dev;
    __winusb_arm_out(st);
    return VSF_ERR_NONE;
}

static vsf_err_t __winusb_class_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    VSF_UNUSED_PARAM(dev);
    winusb_e2e_state_t *st = (winusb_e2e_state_t *)ifs->class_param;
    st->dev = NULL;
    return VSF_ERR_NONE;
}

static vsf_err_t __winusb_vendor_prepare(vk_usbd_dev_t *dev)
{
    return vk_usbd_msos20_vendor_prepare(dev, &__winusb_msos20_cfg);
}

static void __winusb_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    winusb_e2e_state_t *st = (winusb_e2e_state_t *)user_ctx;

    st->cfg.num_of_ifs = 1u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &__winusb_class_op;
    st->ifs[0].class_param = st;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__winusb_std_desc);
    dev->desc = (vk_usbd_desc_t *)__winusb_std_desc;
    dev->config = &st->cfg;
    dev->vendor.prepare = __winusb_vendor_prepare;
}

static bool __winusb_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    memset(&__s_winusb, 0, sizeof(__s_winusb));
    usbip_e2e_cfg_t cfg = {
        .vid               = E2E_WINUSB_VID,
        .pid               = E2E_WINUSB_PID,
        .expected_if_count = 1u,
        .expected_if_class = USB_CLASS_VENDOR_SPEC,
        .user_ctx          = &__s_winusb,
        .on_init           = __winusb_on_init,
    };
    return usbip_e2e_start(&__s_winusb.e2e, &cfg);
}

static void __winusb_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_stop(&__s_winusb.e2e);
}

static void __winusb_verify_bos_and_msos20(vsf_test_ctx_t *ctx, usbip_e2e_t *e2e)
{
    static const uint8_t expected_uuid[16] = { USB_MSOS20_PLATFORM_UUID };
    usbip_e2e_urb_rep_t rep;

    /* 1. Read 5-byte BOS header first, then full BOS descriptor */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x80u, USB_REQ_GET_DESCRIPTOR,
                                            (uint16_t)(USB_DT_BOS << 8), 0u, USB_DT_BOS_SIZE, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, USB_DT_BOS_SIZE);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[1], USB_DT_BOS);
    uint16_t bos_total = usbip_e2e_get_le16(&rep.data[2]);
    VSF_TEST_ASSERT_EQ_CTX(ctx, bos_total, E2E_WINUSB_BOS_LEN);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x80u, USB_REQ_GET_DESCRIPTOR,
                                            (uint16_t)(USB_DT_BOS << 8), 0u, bos_total, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, bos_total);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[6], USB_DT_DEVICE_CAPABILITY);
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, rep.data[7], USB_BOS_CAP_PLATFORM);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, &rep.data[9], expected_uuid, sizeof(expected_uuid));

    uint16_t msos20_total = usbip_e2e_get_le16(&rep.data[29]);
    uint8_t vendor_code = rep.data[31];
    VSF_TEST_ASSERT_EQ_CTX(ctx, msos20_total, sizeof(__winusb_msos20_desc));
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, vendor_code, E2E_WINUSB_VENDOR_CODE);

    /* 2. Clamped MS OS 2.0 Vendor request (wLength = 10 header only) */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xC0u, vendor_code, 0u, MSOS20_REQ_DESCRIPTOR_INDEX,
                                            USB_DT_MSOS20_SET_HEADER_SIZE, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, USB_DT_MSOS20_SET_HEADER_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[8]), msos20_total);

    /* 3. Full MS OS 2.0 Descriptor Set fetch (wLength > msos20_total, verifies clamping) */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xC0u, vendor_code, 0u, MSOS20_REQ_DESCRIPTOR_INDEX,
                                            (uint16_t)(msos20_total + 32u), NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, msos20_total);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[10]), USB_DT_MSOS20_FEATURE_COMPATIBLE_ID_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[12]), USB_DT_MSOS20_FEATURE_COMPATIBLE_ID);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, &rep.data[14], "WINUSB\0\0", 8u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(&rep.data[32]), USB_DT_MSOS20_FEATURE_REG_PROPERTY);

    /* 4. Invalid wIndex (!= 0x0007), wrong wValue, and wrong direction must STALL EP0 */
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xC0u, vendor_code, 0u, MSOS20_REQ_SET_ALT_ENUMERATION,
                                            msos20_total, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xC0u, vendor_code, 0u, 0x0004u, msos20_total, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xC0u, vendor_code, 1u, MSOS20_REQ_DESCRIPTOR_INDEX,
                                            msos20_total, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x40u, vendor_code, 0u, MSOS20_REQ_DESCRIPTOR_INDEX,
                                            0u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
}

static void __winusb_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_winusb.e2e;
    usbip_e2e_desc_summary_t sum;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum.num_ifs, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sum.num_eps, 2u);

    __winusb_verify_bos_and_msos20(ctx, e2e);

    /* 5. Bulk OUT -> Bulk IN loopback */
    static const uint8_t payload[] = "VSF-WINUSB-MSOS20-BULK-LOOPBACK-0123456789";
    uint32_t plen = (uint32_t)(sizeof(payload) - 1u);
    usbip_e2e_urb_rep_t rep;

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, plen, payload, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_IN, plen, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, plen);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rep.data, payload, plen);
    VSF_TEST_ASSERT_CTX(ctx, __s_winusb.bulk_rx_count >= 1u);
    VSF_TEST_ASSERT_CTX(ctx, __s_winusb.bulk_tx_count >= 1u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_suspend_resume(e2e));
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_verify_hotplug(e2e, &sum));
}
