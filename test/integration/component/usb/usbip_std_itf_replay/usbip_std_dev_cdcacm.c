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
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__

#include "usbip_std_main.h"

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define STD_CDC_VID      0x1209u
#define STD_CDC_PID      0x0102u
#define STD_CDC_BUF_SIZE 512u

/*============================ TYPES =========================================*/

typedef struct cdc_std_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[2];
    vk_usbd_cdcacm_t cdc;
    vsf_fifo_stream_t rx_stream;
    vsf_fifo_stream_t tx_stream;
    uint8_t rx_buf[STD_CDC_BUF_SIZE];
    uint8_t tx_buf[STD_CDC_BUF_SIZE];
    uint32_t line_coding_sets;
    uint32_t ctrl_line_sets;
    uint32_t break_calls;
} cdc_std_state_t;

/*============================ PROTOTYPES ====================================*/

static vsf_err_t __cdc_set_line_coding(usb_cdcacm_line_coding_t *lc);
static vsf_err_t __cdc_set_ctrl_line(uint8_t ctrl_line);
static vsf_err_t __cdc_send_break(void);
static void __cdc_on_rx_evt(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt);
static void __cdc_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static bool __cdc_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __cdc_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __cdc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __cdc_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x02u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(STD_CDC_VID), USB_DESC_WORD(STD_CDC_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __cdc_cfg_desc[] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(USB_DT_CONFIG_SIZE + USB_DESC_CDC_ACM_LEN),
    2u, 1u, 0u, 0x80u, 50u,
    USB_DESC_CDC_ACM(0u, 0u, 1u, 2u, 2u, 64u, 0xFFu)
};

static const vk_usbd_desc_t __cdc_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__cdc_dev_desc, sizeof(__cdc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __cdc_cfg_desc, sizeof(__cdc_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static cdc_std_state_t __s_cdc;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_std_cdc_acm = {
    .name       = "usb.integ.usbip_std_cdc_acm",
    .tags       = "integration,usb,cdc",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __cdc_setup,
    .run_fn     = __cdc_run,
    .teardown   = __cdc_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_std_cdc_acm);

/*============================ IMPLEMENTATION ================================*/

static vsf_err_t __cdc_set_line_coding(usb_cdcacm_line_coding_t *lc)
{
    VSF_UNUSED_PARAM(lc);
    __s_cdc.line_coding_sets++;
    return VSF_ERR_NONE;
}

static vsf_err_t __cdc_set_ctrl_line(uint8_t ctrl_line)
{
    __s_cdc.ctrl_line_sets++;
    if ((ctrl_line & 0x01u) != 0u) {
        vk_usbd_cdc_data_connect(&__s_cdc.cdc.use_as__vk_usbd_cdc_t);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __cdc_send_break(void)
{
    __s_cdc.break_calls++;
    return VSF_ERR_NONE;
}

static void __cdc_on_rx_evt(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    VSF_UNUSED_PARAM(param);
    if (evt != VSF_STREAM_ON_RX) {
        return;
    }
    uint8_t tmp[64];
    uint32_t avail = vsf_stream_get_data_size(stream);
    while (avail > 0u) {
        uint32_t chunk = (avail > sizeof(tmp)) ? (uint32_t)sizeof(tmp) : avail;
        uint32_t got = vsf_stream_read(stream, tmp, chunk);
        if (got == 0u) {
            break;
        }
        (void)vsf_stream_write(&__s_cdc.tx_stream.use_as__vsf_stream_t, tmp, got);
        avail = vsf_stream_get_data_size(stream);
    }
}

static void __cdc_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    cdc_std_state_t *st = user_ctx;

    st->rx_stream.op = &vsf_fifo_stream_op;
    st->rx_stream.buffer = st->rx_buf;
    st->rx_stream.size = sizeof(st->rx_buf);
    st->tx_stream.op = &vsf_fifo_stream_op;
    st->tx_stream.buffer = st->tx_buf;
    st->tx_stream.size = sizeof(st->tx_buf);
    (void)vsf_stream_init(&st->rx_stream.use_as__vsf_stream_t);
    (void)vsf_stream_init(&st->tx_stream.use_as__vsf_stream_t);
    st->rx_stream.rx.evthandler = __cdc_on_rx_evt;
    vsf_stream_connect_rx(&st->rx_stream.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&st->tx_stream.use_as__vsf_stream_t);

    st->cdc.ep.notify = 1u;
    st->cdc.ep.in = 2u;
    st->cdc.ep.out = 2u;
    st->cdc.line_coding.bitrate = 115200u;
    st->cdc.line_coding.stop = USB_CDC_ACM_STOPBIT_1;
    st->cdc.line_coding.parity = USB_CDC_ACM_PARITY_NONE;
    st->cdc.line_coding.datalen = 8u;
    st->cdc.stream.rx.stream = &st->rx_stream.use_as__vsf_stream_t;
    st->cdc.stream.tx.stream = &st->tx_stream.use_as__vsf_stream_t;
    st->cdc.callback.set_line_coding = __cdc_set_line_coding;
    st->cdc.callback.set_control_line = __cdc_set_ctrl_line;
    st->cdc.callback.send_break = __cdc_send_break;

    st->cfg.num_of_ifs = 2u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_cdcacm_control;
    st->ifs[0].class_param = &st->cdc;
    st->ifs[1].class_op = &vk_usbd_cdcacm_data;
    st->ifs[1].class_param = &st->cdc;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__cdc_std_desc);
    dev->desc = (vk_usbd_desc_t *)__cdc_std_desc;
    dev->config = &st->cfg;
}

bool usbip_std_dev_start(usbip_e2e_t **out_e2e)
{
    memset(&__s_cdc, 0, sizeof(__s_cdc));
    usbip_e2e_cfg_t cfg = {
        .vid               = STD_CDC_VID,
        .pid               = STD_CDC_PID,
        .expected_if_count = 2u,
        .expected_if_class = USB_CLASS_COMM,
        .user_ctx          = &__s_cdc,
        .on_init           = __cdc_on_init,
    };
    if (!usbip_e2e_start(&__s_cdc.e2e, &cfg)) {
        return false;
    }
    *out_e2e = &__s_cdc.e2e;
    return true;
}

void usbip_std_dev_stop(void)
{
    usbip_e2e_stop(&__s_cdc.e2e);
}

void usbip_std_dev_handle_cmd(const char *line)
{
    if (strcmp(line, "STATE") == 0) {
        printf("STATE lc_sets=%u ctrl_sets=%u ctrl_line=%u break_calls=%u baud=%u stop=%u par=%u bits=%u\n",
               __s_cdc.line_coding_sets, __s_cdc.ctrl_line_sets, (unsigned)__s_cdc.cdc.control_line,
               __s_cdc.break_calls, (unsigned)__s_cdc.cdc.line_coding.bitrate,
               (unsigned)__s_cdc.cdc.line_coding.stop, (unsigned)__s_cdc.cdc.line_coding.parity,
               (unsigned)__s_cdc.cdc.line_coding.datalen);
    } else {
        printf("ERR unknown_cmd\n");
    }
}

static bool __cdc_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_t *e2e = NULL;
    return usbip_std_dev_start(&e2e);
}

static void __cdc_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_std_dev_stop();
}

static void __cdc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_cdc.e2e;
    usbip_e2e_desc_summary_t sum;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));

    usbip_e2e_urb_rep_t rep;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x21u, 0u, 0u, 7u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[0]), 115200u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, 0x22u, 0x0003u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x21u, 0x23u, 100u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_cdc.break_calls, 1u);

    static const uint8_t payload[] = "USBIF-CDC-LOOP";
    uint32_t plen = (uint32_t)(sizeof(payload) - 1u);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_OUT, plen, payload, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 2u, USBIP_E2E_DIR_IN, plen, NULL, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, plen);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rep.data, payload, plen);
}
