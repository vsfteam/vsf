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
#define __VSF_USBH_HID_CLASS_IMPLEMENT
#define __VSF_USBH_XB1_CLASS_IMPLEMENT
#include "./usbh_xb1_host.h"

#include <string.h>

static void __test_xb1_short_report_out_idle_and_disconnect(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs[1];
    usbh_xb1_host_reset(&usbh, &dev, ifs);

    struct usb_interface_desc_t desc_ifs = {
        .bLength = USB_DT_INTERFACE_SIZE,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 0u,
        .bNumEndpoints = 2u,
        .bInterfaceClass = USB_CLASS_VENDOR_SPEC,
    };
    const uint8_t ep_descs[2u * USB_DT_ENDPOINT_SIZE] = {
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_INT, 64u, 0u, 1u,
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x01u, USB_ENDPOINT_XFER_INT, 64u, 0u, 1u,
    };
    uint8_t desc_buf[USB_DT_INTERFACE_SIZE + sizeof(ep_descs)];
    memcpy(desc_buf, &desc_ifs, USB_DT_INTERFACE_SIZE);
    memcpy(desc_buf + USB_DT_INTERFACE_SIZE, ep_descs, sizeof(ep_descs));

    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = (struct usb_interface_desc_t *)desc_buf,
        .desc_ep = (struct usb_endpoint_desc_t *)(desc_buf + USB_DT_INTERFACE_SIZE),
        .desc_size = sizeof(desc_buf),
        .num_of_ep = 2u,
    };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = &ifs[0] };

    void *xb1_ptr = vk_usbh_xb1_drv.probe(&usbh, &dev, &parser_ifs);
    VSF_TEST_ASSERT(xb1_ptr != NULL);
    vk_usbh_xb1_t *xb1 = (vk_usbh_xb1_t *)xb1_ptr;
    usbh_xb1_host_pump();
    VSF_TEST_ASSERT_EQ(g_usbh_mock.xb1_new_cnt, 1u);

    /* Initial IN URB submitted */
    vk_usbh_hcd_urb_t *in_u = usbh_xb1_pop_submitted();
    VSF_TEST_ASSERT(in_u != NULL);
    VSF_TEST_ASSERT(in_u->pipe.dir_in1out0 == 1u);

    /* 1-byte short report must not touch data[1] and must re-arm IN */
    ((uint8_t *)in_u->buffer)[0] = 0x20u;
    usbh_xb1_complete_urb(in_u, URB_OK, 1u);
    in_u = usbh_xb1_pop_submitted();
    VSF_TEST_ASSERT(in_u != NULL);
    VSF_TEST_ASSERT_EQ(g_usbh_mock.xb1_in_cnt, 0u);

    /* Pairing request (32B 0x02, 0x20) triggers __vk_usbh_xb1_start -> OUT URB active (out_idle=0) */
    uint8_t *in_buf = (uint8_t *)in_u->buffer;
    memset(in_buf, 0, 32u);
    in_buf[0] = 0x02u;
    in_buf[1] = 0x20u;
    uint32_t submits_before = g_usbh_mock.submit_urb_cnt;
    usbh_xb1_complete_urb(in_u, URB_OK, 32u);
    VSF_TEST_ASSERT(!xb1->out_idle);
    VSF_TEST_ASSERT_EQ(g_usbh_mock.submit_urb_cnt, submits_before + 2u);

    vk_usbh_hcd_urb_t *out_u = usbh_xb1_pop_submitted();
    in_u = usbh_xb1_pop_submitted();
    if (out_u->pipe.dir_in1out0) {
        vk_usbh_hcd_urb_t *tmp = out_u;
        out_u = in_u;
        in_u = tmp;
    }

    /* Home button report while !out_idle must defer via home_got=1 without clobbering active OUT */
    in_buf = (uint8_t *)in_u->buffer;
    in_buf[0] = 0x07u;
    in_buf[1] = 0x30u;
    in_buf[2] = 0x5Au;
    usbh_xb1_complete_urb(in_u, URB_OK, 6u);
    VSF_TEST_ASSERT(xb1->home_got);
    VSF_TEST_ASSERT_EQ(xb1->home_seq, 0x5Au);

    in_u = usbh_xb1_pop_submitted();
    VSF_TEST_ASSERT(in_u != NULL);

    /* Completing OUT URB clears home_got and sends the deferred ack OUT URB */
    usbh_xb1_complete_urb(out_u, URB_OK, 5u);
    VSF_TEST_ASSERT(!xb1->home_got);
    out_u = usbh_xb1_pop_submitted();
    VSF_TEST_ASSERT(out_u != NULL);
    VSF_TEST_ASSERT(out_u->pipe.dir_in1out0 == 0u);

    /* Disconnect sets is_disconnected=1; URB_CANCELED completion must NOT re-arm IN */
    uint32_t submits_at_disc = g_usbh_mock.submit_urb_cnt;
    vk_usbh_xb1_drv.disconnect(&usbh, &dev, xb1);
    usbh_xb1_host_pump();
    VSF_TEST_ASSERT_EQ(g_usbh_mock.xb1_free_cnt, 1u);
    VSF_TEST_ASSERT_EQ(g_usbh_mock.submit_urb_cnt, submits_at_disc);
    vk_usbh_free_urb(&usbh, &dev.ep0.urb);
}

static void __usbh_xb1_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    __test_xb1_short_report_out_idle_and_disconnect();
}

static const vsf_test_suite_t s_usbh_xb1_suite = {
    .name       = "usbh_xb1",
    .tags       = "unit,usb,usbh,xb1",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __usbh_xb1_suite_run,
};

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_ASSERT(vsf_test_register_suite(&engine, &s_usbh_xb1_suite));
    return vsf_test_cli_run(&engine, argc, argv);
}
