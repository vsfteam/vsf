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
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_CDC_CLASS_INHERIT__
#define __VSF_USBD_CDCACM_CLASS_INHERIT__
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#include "./usbd_unit_host.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define CDC_INT_EP      (USB_DIR_IN | 1u)
#define CDC_BULK_IN_EP  (USB_DIR_IN | 2u)
#define CDC_BULK_OUT_EP (USB_DIR_OUT | 2u)
#define CDC_CFG_LEN     (USB_DT_CONFIG_SIZE + USB_DESC_CDC_ACM_LEN)

static const uint8_t __cdc_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x02, 0x00, 0x00, 64,
    0x09, 0x12, 0x02, 0x01,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

static const uint8_t __cdc_cfg_desc[CDC_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(CDC_CFG_LEN),
    2, 1, 0, USB_CONFIG_ATT_ONE, 50,
    USB_DESC_CDC_ACM(0u, 0u, 1u, 2u, 2u, 64u, 0xFFu)
};

static vk_usbd_desc_t __cdc_descs[] = {
    VSF_USBD_DESC_DEVICE(__cdc_dev_desc, sizeof(__cdc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __cdc_cfg_desc, sizeof(__cdc_cfg_desc)),
};

typedef struct cdcacm_unconfig_fixture_t {
    uint8_t             rx_buf[128];
    uint8_t             tx_buf[128];
    vsf_fifo_stream_t   rx_stream;
    vsf_fifo_stream_t   tx_stream;
    vk_usbd_cdcacm_t    cdc;
    vk_usbd_ifs_t       ifs[2];
    vk_usbd_cfg_t       cfg[1];
    vk_usbd_dev_t       dev;
    uint32_t            set_ctrl_line_calls;
} cdcacm_unconfig_fixture_t;

static cdcacm_unconfig_fixture_t *__active_fixture = NULL;

void cpu_to_le32s(uint32_t *p)
{
    *p = cpu_to_le32(*p);
}

void le32_to_cpus(uint32_t *p)
{
    *p = le32_to_cpu(*p);
}

static vsf_err_t __test_cdc_set_control_line(uint8_t control_line)
{
    CHECK(__active_fixture != NULL);
    __active_fixture->set_ctrl_line_calls++;
    if ((control_line & 0x01u) != 0u) {
        vk_usbd_cdc_data_connect(&__active_fixture->cdc.use_as__vk_usbd_cdc_t);
    }
    return VSF_ERR_NONE;
}

static void __setup_cdcacm_device(cdcacm_unconfig_fixture_t *f)
{
    usbd_unit_mock_reset();
    memset(f, 0, sizeof(*f));
    __active_fixture = f;

    f->rx_stream.op = &vsf_fifo_stream_op;
    f->rx_stream.buffer = f->rx_buf;
    f->rx_stream.size = sizeof(f->rx_buf);
    f->tx_stream.op = &vsf_fifo_stream_op;
    f->tx_stream.buffer = f->tx_buf;
    f->tx_stream.size = sizeof(f->tx_buf);
    (void)vsf_stream_init(&f->rx_stream.use_as__vsf_stream_t);
    (void)vsf_stream_init(&f->tx_stream.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&f->rx_stream.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&f->tx_stream.use_as__vsf_stream_t);

    f->cdc.ep.notify = 1u;
    f->cdc.ep.in = 2u;
    f->cdc.ep.out = 2u;
    f->cdc.line_coding.bitrate = 115200u;
    f->cdc.line_coding.datalen = 8u;
    f->cdc.stream.rx.stream = &f->rx_stream.use_as__vsf_stream_t;
    f->cdc.stream.tx.stream = &f->tx_stream.use_as__vsf_stream_t;
    f->cdc.callback.set_control_line = __test_cdc_set_control_line;

    f->ifs[0].class_op = &vk_usbd_cdcacm_control;
    f->ifs[0].class_param = &f->cdc;
    f->ifs[1].class_op = &vk_usbd_cdcacm_data;
    f->ifs[1].class_param = &f->cdc;

    f->cfg[0].configuration_value = 1;
    f->cfg[0].num_of_ifs = 2;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__cdc_descs);
    f->dev.desc = __cdc_descs;
    f->dev.config = f->cfg;
    f->dev.drv = &usbd_unit_mock_dcd;

    vk_usbd_init(&f->dev);
    vk_usbd_connect(&f->dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();
}

static void __vsf_test_usbd_cdcacm_unconfig_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* SET_CONTROL_LINE_STATE(DTR=1) before SET_CONFIGURATION must STALL EP0 without null-dev deref */
        cdcacm_unconfig_fixture_t f;
        __setup_cdcacm_device(&f);
        VSF_TEST_ASSERT_CTX(runner, f.cdc.stream.tx.dev == NULL);

        struct usb_ctrlrequest_t set_dtr = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest     = USB_CDCACM_REQ_SET_CONTROL_LINE_STATE,
            .wValue       = 0x0001u,
            .wIndex       = 0u,
            .wLength      = 0u,
        };
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&set_dtr, NULL, 0), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.set_ctrl_line_calls, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.cdc.control_line, 0u);

        set_dtr.wValue = 0x0003u;
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&set_dtr, NULL, 0), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.set_ctrl_line_calls, 0u);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
        __active_fixture = NULL;
    } else if (case_idx == 1u) {
        /* Configured device accepts SET_CONTROL_LINE_STATE(DTR|RTS), and rejects again after USB reset */
        cdcacm_unconfig_fixture_t f;
        __setup_cdcacm_device(&f);

        struct usb_ctrlrequest_t set_cfg = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
            .bRequest     = USB_REQ_SET_CONFIGURATION,
            .wValue       = 1u,
            .wIndex       = 0u,
            .wLength      = 0u,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_cfg, NULL, 0));
        VSF_TEST_ASSERT_CTX(runner, f.cdc.stream.tx.dev == &f.dev);

        struct usb_ctrlrequest_t set_dtr_rts = {
            .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
            .bRequest     = USB_CDCACM_REQ_SET_CONTROL_LINE_STATE,
            .wValue       = 0x0003u,
            .wIndex       = 0u,
            .wLength      = 0u,
        };
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, usbd_unit_ctrl_out(&set_dtr_rts, NULL, 0));
        VSF_TEST_ASSERT_EQ_CTX(runner, f.set_ctrl_line_calls, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.cdc.control_line, 3u);

        /* After USB reset, dev is unconfigured again even if tx.dev was previously assigned */
        usbd_unit_send_reset();
        VSF_TEST_ASSERT_EQ_CTX(runner, usbd_unit_ctrl_out(&set_dtr_rts, NULL, 0), VSF_ERR_FAIL);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[0].stalled);
        VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.out_ep[0].stalled);
        VSF_TEST_ASSERT_EQ_CTX(runner, f.set_ctrl_line_calls, 1u);

        vk_usbd_fini(&f.dev);
        usbd_unit_host_pump();
        __active_fixture = NULL;
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbd_cdcacm_unconfig_unit = {
    .name       = "usbd_cdcacm_unconfig_unit",
    .tags       = "unit,usb,usbd,cdc",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_usbd_cdcacm_unconfig_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_cdcacm_unconfig_unit);
