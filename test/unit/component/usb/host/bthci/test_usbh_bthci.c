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
#include "./usbh_bthci_host.h"

#include <string.h>

static void __test_bthci_ep0_acl_and_disconnect(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs[1];
    usbh_bthci_host_reset(&usbh, &dev, ifs);

    struct usb_device_desc_t desc_dev = {
        .bLength = USB_DT_DEVICE_SIZE,
        .bDescriptorType = USB_DT_DEVICE,
        .idVendor = 0x0A5Cu,
        .idProduct = 0x21E8u,
    };
    vk_usbh_dev_parser_t parser = { .desc_device = &desc_dev };
    usbh.parser = &parser;

    struct usb_interface_desc_t desc_ifs = {
        .bLength = USB_DT_INTERFACE_SIZE,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 0u,
        .bAlternateSetting = 0u,
        .bNumEndpoints = 3u,
        .bInterfaceClass = USB_CLASS_WIRELESS_CONTROLLER,
        .bInterfaceSubClass = 0x01u,
        .bInterfaceProtocol = 0x01u,
    };
    const uint8_t ep_descs[3u * USB_DT_ENDPOINT_SIZE] = {
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_INT, 16u, 0u, 1u,
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x82u, USB_ENDPOINT_XFER_BULK | 0x10u, 64u, 0u, 0u,
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x02u, USB_ENDPOINT_XFER_BULK | 0x20u, 64u, 0u, 0u,
    };
    uint8_t desc_buf[USB_DT_INTERFACE_SIZE + sizeof(ep_descs)];
    memcpy(desc_buf, &desc_ifs, USB_DT_INTERFACE_SIZE);
    memcpy(desc_buf + USB_DT_INTERFACE_SIZE, ep_descs, sizeof(ep_descs));

    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = (struct usb_interface_desc_t *)desc_buf,
        .desc_ep = (struct usb_endpoint_desc_t *)(desc_buf + USB_DT_INTERFACE_SIZE),
        .desc_size = sizeof(desc_buf),
        .num_of_ep = 3u,
    };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = &ifs[0] };

    /* Malformed BTHCI interface missing INT IN EP must fail probe cleanly without NULL usbh assert */
    const uint8_t bad_ep_descs[USB_DT_ENDPOINT_SIZE] = {
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x82u, USB_ENDPOINT_XFER_BULK, 64u, 0u, 0u,
    };
    uint8_t bad_desc_buf[USB_DT_INTERFACE_SIZE + sizeof(bad_ep_descs)];
    struct usb_interface_desc_t bad_ifs_desc = desc_ifs;
    bad_ifs_desc.bNumEndpoints = 1u;
    memcpy(bad_desc_buf, &bad_ifs_desc, USB_DT_INTERFACE_SIZE);
    memcpy(bad_desc_buf + USB_DT_INTERFACE_SIZE, bad_ep_descs, sizeof(bad_ep_descs));
    vk_usbh_ifs_alt_parser_t bad_bthci_alt = {
        .desc_ifs = (struct usb_interface_desc_t *)bad_desc_buf,
        .desc_ep = (struct usb_endpoint_desc_t *)(bad_desc_buf + USB_DT_INTERFACE_SIZE),
        .desc_size = sizeof(bad_desc_buf),
        .num_of_ep = 1u,
    };
    vk_usbh_ifs_parser_t bad_bthci_parser = { .parser_alt = &bad_bthci_alt, .ifs = &ifs[0] };
    VSF_TEST_ASSERT(vk_usbh_bthci_drv.probe(&usbh, &dev, &bad_bthci_parser) == NULL);

    ifs[0].drv = &vk_usbh_bthci_drv;
    void *bthci = vk_usbh_bthci_drv.probe(&usbh, &dev, &parser_ifs);
    VSF_TEST_ASSERT(bthci != NULL);
    ifs[0].param = bthci;
    usbh_bthci_host_pump();

    /* Complete SET_INTERFACE(1, 0) from init */
    vk_usbh_hcd_urb_t *u = usbh_bthci_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    VSF_TEST_ASSERT_EQ(u->setup_packet.bRequest, USB_REQ_SET_INTERFACE);
    usbh_bthci_complete_urb(u, URB_OK, 0u);
    VSF_TEST_ASSERT_EQ(g_usbh_mock.bthci_new_cnt, 1u);

    /* ACL IN count is 4 (> SCO_IN_NUM=2) and ACL OUT count is 3 (> SCO_OUT_NUM=2); verify 3rd ACL OUT works */
    uint8_t acl_pkt[8] = { 1u, 2u, 3u, 4u };
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_bthci_send(bthci, 0x02u, acl_pkt, 4u));
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_bthci_send(bthci, 0x02u, acl_pkt, 4u));
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_bthci_send(bthci, 0x02u, acl_pkt, 4u));
    VSF_TEST_ASSERT_EQ(vk_usbh_bthci_send(bthci, 0x02u, acl_pkt, 4u), VSF_ERR_NOT_AVAILABLE);

    /* Complete one ACL OUT URB, then fail next submit to verify ocb->is_busy is cleared on error */
    vk_usbh_hcd_urb_t *acl_u1 = NULL;
    while (g_usbh_mock.submitted_count > 0u) {
        vk_usbh_hcd_urb_t *cand = usbh_bthci_pop_submitted();
        if ((cand->pipe.endpoint != 0u) && (cand->pipe.dir_in1out0 == 0u)) {
            acl_u1 = cand;
            break;
        }
    }
    VSF_TEST_ASSERT(acl_u1 != NULL);
    usbh_bthci_complete_urb(acl_u1, URB_OK, 4u);

    g_usbh_mock.fail_next_submit = true;
    VSF_TEST_ASSERT(vk_usbh_bthci_send(bthci, 0x02u, acl_pkt, 4u) == VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_bthci_send(bthci, 0x02u, acl_pkt, 4u));

    /* CMD send failure must release ep0.crit */
    g_usbh_mock.fail_next_submit = true;
    VSF_TEST_ASSERT(vk_usbh_bthci_send(bthci, 0x01u, acl_pkt, 4u) == VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ(__vsf_eda_crit_npb_enter(&dev.ep0.crit, 0), VSF_ERR_NONE);
    __vsf_eda_crit_npb_leave(&dev.ep0.crit);

    /* CMD send succeeded & still pending when disconnect happens -> must unlink & release ep0.crit */
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_bthci_send(bthci, 0x01u, acl_pkt, 4u));
    vk_usbh_bthci_drv.disconnect(&usbh, &dev, bthci);
    usbh_bthci_host_pump();
    VSF_TEST_ASSERT_EQ(g_usbh_mock.bthci_del_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__vsf_eda_crit_npb_enter(&dev.ep0.crit, 0), VSF_ERR_NONE);
    __vsf_eda_crit_npb_leave(&dev.ep0.crit);
    vk_usbh_free_urb(&usbh, &dev.ep0.urb);
}

static void __usbh_bthci_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    __test_bthci_ep0_acl_and_disconnect();
}

static const vsf_test_suite_t s_usbh_bthci_suite = {
    .name       = "usbh_bthci",
    .tags       = "unit,usb,usbh,bthci",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __usbh_bthci_suite_run,
};

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_ASSERT(vsf_test_register_suite(&engine, &s_usbh_bthci_suite));
    return vsf_test_cli_run(&engine, argc, argv);
}
