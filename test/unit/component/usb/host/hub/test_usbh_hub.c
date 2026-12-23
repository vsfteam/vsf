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
#include "./usbh_hub_host.h"

static void *__hub_probe_and_power_on(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    static struct usb_interface_desc_t desc_ifs = {
        .bLength = USB_DT_INTERFACE_SIZE,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 0u,
        .bAlternateSetting = 0u,
        .bNumEndpoints = 1u,
        .bInterfaceClass = USB_CLASS_HUB,
    };
    static struct usb_endpoint_desc_t desc_ep = {
        .bLength = USB_DT_ENDPOINT_SIZE,
        .bDescriptorType = USB_DT_ENDPOINT,
        .bEndpointAddress = 0x81u,
        .bmAttributes = USB_ENDPOINT_XFER_INT,
        .wMaxPacketSize = 8u,
        .bInterval = 12u,
    };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = &desc_ifs,
        .desc_ep = &desc_ep,
        .desc_size = sizeof(desc_ifs) + sizeof(desc_ep),
        .num_of_ep = 1u,
    };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = &ifs[0] };

    ifs[0].drv = &vk_usbh_hub_drv;
    void *hub = vk_usbh_hub_drv.probe(usbh, dev, &parser_ifs);
    VSF_TEST_ASSERT(hub != NULL);
    ifs[0].param = hub;
    usbh_hub_host_pump();

    vk_usbh_hcd_urb_t *u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    struct usb_hub_desc_t *hdesc = (struct usb_hub_desc_t *)u->buffer;
    hdesc->bDescLength = 9u;
    hdesc->bDescriptorType = USB_DT_HUB;
    hdesc->bNbrPorts = 1u;
    hdesc->bPwrOn2PwrGood = 1u;
    usbh_hub_complete_urb(u, URB_OK, 4u);

    u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    hdesc = (struct usb_hub_desc_t *)u->buffer;
    hdesc->bDescLength = 9u;
    hdesc->bDescriptorType = USB_DT_HUB;
    hdesc->bNbrPorts = 1u;
    hdesc->bPwrOn2PwrGood = 1u;
    usbh_hub_complete_urb(u, URB_OK, 9u);

    u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    VSF_TEST_ASSERT_EQ(u->setup_packet.wValue, USB_PORT_FEAT_POWER);
    usbh_hub_complete_urb(u, URB_OK, 0u);
    usbh_hub_host_advance_ms(3u);

    return hub;
}

static void __test_hub_overcurrent_and_empty_disconnect(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs[1];
    usbh_hub_host_reset(&usbh, &dev, ifs);

    void *hub = __hub_probe_and_power_on(&usbh, &dev, ifs);

    /* Deliver OVERCURRENT change bit (0x0008), verify C_OVER_CURRENT cleared locally & remotely */
    vk_usbh_hcd_urb_t *u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    VSF_TEST_ASSERT_EQ(u->setup_packet.bRequest, USB_REQ_GET_STATUS);
    struct usb_port_status_t *psts = (struct usb_port_status_t *)u->buffer;
    psts->wPortStatus = USB_PORT_STAT_POWER;
    psts->wPortChange = USB_PORT_STAT_C_OVERCURRENT;
    usbh_hub_complete_urb(u, URB_OK, sizeof(*psts));
    VSF_TEST_ASSERT_EQ(psts->wPortChange & USB_PORT_STAT_C_OVERCURRENT, 0u);

    u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    VSF_TEST_ASSERT_EQ(u->setup_packet.bRequest, USB_REQ_CLEAR_FEATURE);
    VSF_TEST_ASSERT_EQ(u->setup_packet.wValue, USB_PORT_FEAT_C_OVER_CURRENT);

    /* Child disconnect on EMPTY children_list with PORT_ENABLE set */
    psts->wPortStatus = USB_PORT_STAT_POWER | USB_PORT_STAT_ENABLE;
    psts->wPortChange = USB_PORT_STAT_C_CONNECTION;
    usbh_hub_complete_urb(u, URB_OK, 0u);
    u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    VSF_TEST_ASSERT_EQ(u->setup_packet.wValue, USB_PORT_FEAT_C_CONNECTION);

    psts->wPortChange = 0u;
    usbh_hub_complete_urb(u, URB_OK, 0u);
    u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    VSF_TEST_ASSERT_EQ(u->setup_packet.wValue, USB_PORT_FEAT_ENABLE);
    VSF_TEST_ASSERT(u->dev_hcd == &dev.use_as__vk_usbh_hcd_dev_t);

    vk_usbh_hub_drv.disconnect(&usbh, &dev, hub);
    usbh_hub_host_pump();
    VSF_TEST_ASSERT_EQ(__vsf_eda_crit_npb_enter(&dev.ep0.crit, 0), VSF_ERR_NONE);
    __vsf_eda_crit_npb_leave(&dev.ep0.crit);
    vk_usbh_free_urb(&usbh, &dev.ep0.urb);
}

static void __test_hub_reset_retry_and_ep0_disconnect(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs[1];
    usbh_hub_host_reset(&usbh, &dev, ifs);

    void *hub = __hub_probe_and_power_on(&usbh, &dev, ifs);

    vk_usbh_hcd_urb_t *u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);
    VSF_TEST_ASSERT_EQ(u->setup_packet.bRequest, USB_REQ_GET_STATUS);
    struct usb_port_status_t *psts = (struct usb_port_status_t *)u->buffer;
    psts->wPortStatus = USB_PORT_STAT_CONNECTION | USB_PORT_STAT_POWER;
    psts->wPortChange = USB_PORT_STAT_C_CONNECTION;
    usbh_hub_complete_urb(u, URB_OK, sizeof(*psts));

    u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT_EQ(u->setup_packet.wValue, USB_PORT_FEAT_C_CONNECTION);
    usbh_hub_complete_urb(u, URB_OK, 0u);
    usbh_hub_host_advance_ms(12u);

    for (uint32_t attempt = 0u; attempt < 4u; attempt++) {
        u = usbh_hub_pop_submitted();
        VSF_TEST_ASSERT(u != NULL);
        VSF_TEST_ASSERT_EQ(u->setup_packet.wValue, USB_PORT_FEAT_RESET);
        usbh_hub_complete_urb(u, URB_OK, 0u);
        usbh_hub_host_advance_ms(22u);

        u = usbh_hub_pop_submitted();
        VSF_TEST_ASSERT_EQ(u->setup_packet.wValue, USB_PORT_FEAT_C_RESET);
        usbh_hub_complete_urb(u, URB_OK, 0u);
        usbh_hub_host_advance_ms(22u);

        u = usbh_hub_pop_submitted();
        VSF_TEST_ASSERT_EQ(u->setup_packet.bRequest, USB_REQ_GET_STATUS);
        psts->wPortStatus = USB_PORT_STAT_CONNECTION | USB_PORT_STAT_POWER;
        psts->wPortChange = 0u;
        usbh_hub_complete_urb(u, URB_OK, sizeof(*psts));
        if (attempt < 3u) {
            usbh_hub_host_advance_ms(205u);
        }
    }

    /* After retry > 3 on 1-port hub, hub waits 200ms for next round instead of looping forever */
    VSF_TEST_ASSERT(usbh_hub_pop_submitted() == NULL);
    usbh_hub_host_advance_ms(205u);
    u = usbh_hub_pop_submitted();
    VSF_TEST_ASSERT(u != NULL);

    /* Disconnect while ep0.crit is locked must unlock dev->ep0.crit */
    vk_usbh_hub_drv.disconnect(&usbh, &dev, hub);
    usbh_hub_host_pump();
    VSF_TEST_ASSERT_EQ(__vsf_eda_crit_npb_enter(&dev.ep0.crit, 0), VSF_ERR_NONE);
    __vsf_eda_crit_npb_leave(&dev.ep0.crit);
    vk_usbh_free_urb(&usbh, &dev.ep0.urb);
}

static void __usbh_hub_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __test_hub_overcurrent_and_empty_disconnect();
    } else {
        __test_hub_reset_retry_and_ep0_disconnect();
    }
}

static const vsf_test_suite_t s_usbh_hub_suite = {
    .name       = "usbh_hub",
    .tags       = "unit,usb,usbh,hub",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __usbh_hub_suite_run,
};

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_ASSERT(vsf_test_register_suite(&engine, &s_usbh_hub_suite));
    return vsf_test_cli_run(&engine, argc, argv);
}
