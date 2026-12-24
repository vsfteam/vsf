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
#define __VSF_USBH_UAC_CLASS_IMPLEMENT
#include "./usbh_uac_host.h"

#include <string.h>

static uint32_t __g_uac_cb_cnt = 0u;
static void __uac_req_cb(void *uac_ptr, void *param)
{
    (void)uac_ptr;
    (void)param;
    __g_uac_cb_cnt++;
}

static void __test_uac_probe_bounds_and_ctrl_fail(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs[1];
    usbh_uac_host_reset(&usbh, &dev, ifs);

    /* Non-AUDIOCONTROL subclass must return NULL */
    struct usb_interface_desc_t non_ac_ifs = {
        .bLength = USB_DT_INTERFACE_SIZE,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceClass = USB_CLASS_AUDIO,
        .bInterfaceSubClass = 0x02u,
    };
    vk_usbh_ifs_alt_parser_t bad_alt = {
        .desc_ifs = &non_ac_ifs,
        .desc_size = sizeof(non_ac_ifs),
    };
    vk_usbh_ifs_parser_t bad_parser = { .parser_alt = &bad_alt, .ifs = &ifs[0] };
    VSF_TEST_ASSERT(vk_usbh_uac_drv.probe(&usbh, &dev, &bad_parser) == NULL);

    /* Truncated ac_header or oversized wTotalLength must return NULL */
    uint8_t bad_ac_buf[sizeof(struct usb_interface_desc_t) + sizeof(usb_uac_ac_interface_header_desc_t)];
    memset(bad_ac_buf, 0, sizeof(bad_ac_buf));
    struct usb_interface_desc_t *ifd = (struct usb_interface_desc_t *)bad_ac_buf;
    ifd->bLength = USB_DT_INTERFACE_SIZE;
    ifd->bDescriptorType = USB_DT_INTERFACE;
    ifd->bInterfaceClass = USB_CLASS_AUDIO;
    ifd->bInterfaceSubClass = 0x01u;
    usb_uac_ac_interface_header_desc_t *ach =
        (usb_uac_ac_interface_header_desc_t *)(bad_ac_buf + USB_DT_INTERFACE_SIZE);
    ach->bLength = sizeof(*ach);
    ach->bDescriptorType = USB_DT_CS_INTERFACE;
    ach->bDescriptorSubtype = 0x01u;
    ach->bcdADC = cpu_to_le16(0x0100u);
    ach->wTotalLength = cpu_to_le16(256u);

    bad_alt.desc_ifs = ifd;
    bad_alt.desc_size = sizeof(bad_ac_buf);
    VSF_TEST_ASSERT(vk_usbh_uac_drv.probe(&usbh, &dev, &bad_parser) == NULL);

    /* Valid minimal AUDIOCONTROL header */
    ach->wTotalLength = cpu_to_le16(sizeof(*ach));
    ach->bInCollection = 0u;
    void *uac = vk_usbh_uac_drv.probe(&usbh, &dev, &bad_parser);
    VSF_TEST_ASSERT(uac != NULL);
    usbh_uac_host_pump();

    /* Failed control request submission must notify callback & release ep0.crit */
    __g_uac_cb_cnt = 0u;
    struct usb_ctrlrequest_t req = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = 0x01u,
        .wLength = 0u,
    };
    g_usbh_mock.fail_next_submit = true;
    VSF_TEST_ASSERT_ERR_NONE(__vsf_usbh_uac_submit_req(uac, NULL, &req, __uac_req_cb, NULL));
    usbh_uac_host_pump();
    VSF_TEST_ASSERT_EQ(__g_uac_cb_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__vsf_eda_crit_npb_enter(&dev.ep0.crit, 0), VSF_ERR_NONE);
    __vsf_eda_crit_npb_leave(&dev.ep0.crit);

    vk_usbh_uac_drv.disconnect(&usbh, &dev, uac);
    usbh_uac_host_pump();
    vk_usbh_free_urb(&usbh, &dev.ep0.urb);
}

static void __uac_fill_as_alt1(uint8_t *buf)
{
    struct usb_interface_desc_t *ifd = (struct usb_interface_desc_t *)buf;
    ifd->bLength = USB_DT_INTERFACE_SIZE;
    ifd->bDescriptorType = USB_DT_INTERFACE;
    ifd->bInterfaceNumber = 1u;
    ifd->bAlternateSetting = 1u;
    ifd->bNumEndpoints = 1u;
    ifd->bInterfaceClass = USB_CLASS_AUDIO;
    ifd->bInterfaceSubClass = 0x02u;

    usb_uac_as_interface_desc_t *as_cs = (usb_uac_as_interface_desc_t *)(buf + USB_DT_INTERFACE_SIZE);
    as_cs->bLength = sizeof(*as_cs);
    as_cs->bDescriptorType = USB_DT_CS_INTERFACE;
    as_cs->bDescriptorSubtype = 0x01u;
    as_cs->wFormatTag = cpu_to_le16(USB_UAC_FORMAT_PCM);

    usb_uac_as_format_i_desc_t *fmt1 = (usb_uac_as_format_i_desc_t *)(buf + USB_DT_INTERFACE_SIZE + sizeof(*as_cs));
    fmt1->bLength = sizeof(*fmt1);
    fmt1->bDescriptorType = USB_DT_CS_INTERFACE;
    fmt1->bDescriptorSubtype = 0x02u;
    fmt1->bFormatType = 1u;
    fmt1->bNrChannels = 2u;
    fmt1->bSubframeSize = 2u;
    fmt1->bBitResolution = 16u;
    fmt1->bSamFreqType = 1u;
    fmt1->tSamFreq[0][0] = 0xE8u;
    fmt1->tSamFreq[0][1] = 0x03u;

    uint8_t *iso_ep = buf + USB_DT_INTERFACE_SIZE + sizeof(*as_cs) + sizeof(*fmt1);
    iso_ep[0] = USB_DT_ENDPOINT_SIZE;
    iso_ep[1] = USB_DT_ENDPOINT;
    iso_ep[2] = 0x01u;
    iso_ep[3] = USB_EP_TYPE_ISO;
    iso_ep[4] = 64u;
    iso_ep[6] = 1u;
}

static void __test_uac_multi_urb_stream_mask(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs2[2];
    usbh_uac_host_reset(&usbh, &dev, ifs2);
    memset(&ifs2[1], 0, sizeof(ifs2[1]));
    dev.num_of_ifs = 2u;

    uint8_t ac_with_stream[sizeof(struct usb_interface_desc_t) + sizeof(usb_uac_ac_interface_header_desc_t)];
    memset(ac_with_stream, 0, sizeof(ac_with_stream));
    struct usb_interface_desc_t *ac_ifd = (struct usb_interface_desc_t *)ac_with_stream;
    ac_ifd->bLength = USB_DT_INTERFACE_SIZE;
    ac_ifd->bDescriptorType = USB_DT_INTERFACE;
    ac_ifd->bInterfaceNumber = 0u;
    ac_ifd->bInterfaceClass = USB_CLASS_AUDIO;
    ac_ifd->bInterfaceSubClass = 0x01u;
    usb_uac_ac_interface_header_desc_t *ach2 =
        (usb_uac_ac_interface_header_desc_t *)(ac_with_stream + USB_DT_INTERFACE_SIZE);
    ach2->bLength = sizeof(*ach2);
    ach2->bDescriptorType = USB_DT_CS_INTERFACE;
    ach2->bDescriptorSubtype = 0x01u;
    ach2->bcdADC = cpu_to_le16(0x0100u);
    ach2->wTotalLength = cpu_to_le16(sizeof(*ach2));
    ach2->bInCollection = 1u;
    ach2->baInterfaceNr[0] = 1u;

    struct usb_interface_desc_t as_alt0 = {
        .bLength = USB_DT_INTERFACE_SIZE,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 1u,
        .bAlternateSetting = 0u,
        .bNumEndpoints = 0u,
        .bInterfaceClass = USB_CLASS_AUDIO,
        .bInterfaceSubClass = 0x02u,
    };
    uint8_t as_alt1_buf[USB_DT_INTERFACE_SIZE + sizeof(usb_uac_as_interface_desc_t) +
                        sizeof(usb_uac_as_format_i_desc_t) + USB_DT_ENDPOINT_SIZE];
    memset(as_alt1_buf, 0, sizeof(as_alt1_buf));
    __uac_fill_as_alt1(as_alt1_buf);
    uint8_t *iso_ep = as_alt1_buf + sizeof(as_alt1_buf) - USB_DT_ENDPOINT_SIZE;

    vk_usbh_ifs_alt_parser_t ac_alt = { .desc_ifs = ac_ifd, .desc_size = sizeof(ac_with_stream) };
    vk_usbh_ifs_alt_parser_t as_alts[2] = {
        { .desc_ifs = &as_alt0, .desc_size = sizeof(as_alt0) },
        { .desc_ifs = (struct usb_interface_desc_t *)as_alt1_buf,
          .desc_ep = (struct usb_endpoint_desc_t *)iso_ep,
          .desc_size = sizeof(as_alt1_buf),
          .num_of_ep = 1u },
    };
    ifs2[0].num_of_alt = 1u;
    ifs2[1].num_of_alt = 2u;
    vk_usbh_ifs_parser_t parser_ifs_arr[2] = {
        { .parser_alt = &ac_alt, .ifs = &ifs2[0] },
        { .parser_alt = as_alts, .ifs = &ifs2[1] },
    };
    vk_usbh_dev_parser_t uac_dev_parser = { .parser_ifs = parser_ifs_arr, .num_of_ifs = 2u };
    usbh.parser = &uac_dev_parser;

    void *uac2 = vk_usbh_uac_drv.probe(&usbh, &dev, &parser_ifs_arr[0]);
    VSF_TEST_ASSERT(uac2 != NULL);
    usbh_uac_host_pump();

    uint8_t audio_ring[32] = { 0 };
    vsf_mem_stream_t mem_stream = {
        .op = &vsf_mem_stream_op, .buffer = audio_ring, .size = sizeof(audio_ring),
    };
    VSF_TEST_ASSERT_ERR_NONE(vsf_stream_init(&mem_stream.use_as__vsf_stream_t));
    vsf_stream_connect_tx(&mem_stream.use_as__vsf_stream_t);
    uint8_t pcm_samples[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    VSF_TEST_ASSERT_EQ(vsf_stream_write(&mem_stream.use_as__vsf_stream_t, pcm_samples, 4u), 4u);

    VSF_TEST_ASSERT_ERR_NONE(vsf_usbh_uac_connect_stream(uac2, 0u, &mem_stream.use_as__vsf_stream_t));
    usbh_uac_host_pump();
    vk_usbh_hcd_urb_t *set_if_u = usbh_uac_pop_submitted();
    VSF_TEST_ASSERT(set_if_u != NULL);
    VSF_TEST_ASSERT_EQ(set_if_u->setup_packet.bRequest, USB_REQ_SET_INTERFACE);
    usbh_uac_complete_urb(set_if_u, URB_OK, 0u);

    VSF_TEST_ASSERT_EQ(vsf_stream_write(&mem_stream.use_as__vsf_stream_t, pcm_samples, 4u), 4u);
    usbh_uac_host_pump();

    vk_usbh_uac_stream_t *uac_s0 = vsf_usbh_uac_get_stream_info(uac2, 0u);
    VSF_TEST_ASSERT(uac_s0 != NULL);
    VSF_TEST_ASSERT_EQ(uac_s0->urb_mask, 0xFFu);

    vk_usbh_uac_drv.disconnect(&usbh, &dev, uac2);
    usbh_uac_host_pump();
    vk_usbh_free_urb(&usbh, &dev.ep0.urb);
}

static void __usbh_uac_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __test_uac_probe_bounds_and_ctrl_fail();
    } else {
        __test_uac_multi_urb_stream_mask();
    }
}

static const vsf_test_suite_t s_usbh_uac_suite = {
    .name       = "usbh_uac",
    .tags       = "unit,usb,usbh,uac",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __usbh_uac_suite_run,
};

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_ASSERT(vsf_test_register_suite(&engine, &s_usbh_uac_suite));
    return vsf_test_cli_run(&engine, argc, argv);
}
