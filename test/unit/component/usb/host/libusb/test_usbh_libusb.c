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
#include "./usbh_libusb_host.h"

static vk_usbh_libusb_dev_t *__g_libusb_arrived = NULL;

static void __libusb_cb(void *param, vk_usbh_libusb_dev_t *ldev, vk_usbh_libusb_evt_t evt)
{
    (void)param;
    if (evt == VSF_USBH_LIBUSB_EVT_ON_ARRIVED) {
        __g_libusb_arrived = ldev;
    }
}

static void __test_libusb_disconnect_clears_dev(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs[1];
    usbh_libusb_host_reset(&usbh, &dev, ifs);

    struct usb_device_desc_t desc_dev = {
        .bLength = USB_DT_DEVICE_SIZE,
        .bDescriptorType = USB_DT_DEVICE,
        .idVendor = 0x1234u,
        .idProduct = 0x5678u,
        .bDeviceClass = 0xFFu,
        .bMaxPacketSize0 = 64u,
    };
    vk_usbh_dev_parser_t parser = { .desc_device = &desc_dev };
    usbh.parser = &parser;

    vk_usbh_ifs_parser_t parser_ifs = { .ifs = &ifs[0] };
    __g_libusb_arrived = NULL;
    vk_usbh_libusb_set_evthandler(NULL, __libusb_cb);

    void *ldev_ptr = vk_usbh_libusb_drv.probe(&usbh, &dev, &parser_ifs);
    VSF_TEST_ASSERT(ldev_ptr != NULL);
    vk_usbh_libusb_dev_t *ldev = (vk_usbh_libusb_dev_t *)ldev_ptr;
    VSF_TEST_ASSERT(__g_libusb_arrived == ldev);
    VSF_TEST_ASSERT(ldev->dev == &dev);

    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_libusb_open(ldev));
    VSF_TEST_ASSERT(ldev->is_opened);

    vk_usbh_libusb_drv.disconnect(&usbh, &dev, ldev);
    VSF_TEST_ASSERT(ldev->dev == NULL);
    VSF_TEST_ASSERT(ldev->is_to_remove);

    vk_usbh_libusb_close(ldev);
    vk_usbh_free_urb(&usbh, &dev.ep0.urb);
}

static void __usbh_libusb_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    __test_libusb_disconnect_clears_dev();
}

static const vsf_test_suite_t s_usbh_libusb_suite = {
    .name       = "usbh_libusb",
    .tags       = "unit,usb,usbh,libusb",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __usbh_libusb_suite_run,
};

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_ASSERT(vsf_test_register_suite(&engine, &s_usbh_libusb_suite));
    return vsf_test_cli_run(&engine, argc, argv);
}
