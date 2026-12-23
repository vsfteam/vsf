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
#define __VSF_SCSI_CLASS_INHERIT__
#include "./usbh_msc_host.h"

#include <string.h>

typedef struct msc_caller_ctx_t {
    vk_scsi_t *scsi;
    uint8_t   *cdb;
    vsf_mem_t  mem;
    bool       is_init;
    bool       done;
    int32_t    ret;
} msc_caller_ctx_t;

static msc_caller_ctx_t __g_msc_caller;

static void __msc_caller_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __g_msc_caller.done = false;
        vsf_err_t err = __g_msc_caller.is_init
            ? vk_scsi_init(__g_msc_caller.scsi)
            : vk_scsi_execute(__g_msc_caller.scsi, __g_msc_caller.cdb, &__g_msc_caller.mem);
        if (err == VSF_ERR_NONE) {
            __g_msc_caller.done = true;
            __g_msc_caller.ret = 0;
        }
    } else if (evt == VSF_EVT_RETURN) {
        __g_msc_caller.done = true;
        __g_msc_caller.ret = (int32_t)(intptr_t)vsf_eda_get_return_value();
    }
}

static void __msc_run_inquiry(vk_scsi_t *scsi, uint32_t csw_sig, uint32_t csw_len, int32_t expected_ret)
{
    uint8_t cdb[16] = { 0x12u, 0u, 0u, 0u, 4u, 0u };
    uint8_t data_buf[4] = { 0 };
    static vsf_eda_t caller_eda;
    memset(&caller_eda, 0, sizeof(caller_eda));
    caller_eda.fn.evthandler = __msc_caller_evthandler;
    __g_msc_caller.scsi = scsi;
    __g_msc_caller.is_init = false;
    __g_msc_caller.cdb = cdb;
    __g_msc_caller.mem.buffer = data_buf;
    __g_msc_caller.mem.size = sizeof(data_buf);
    VSF_TEST_ASSERT_ERR_NONE(vsf_eda_init(&caller_eda, vsf_prio_0));
    usbh_msc_host_pump();

    vk_usbh_hcd_urb_t *cbw_u = usbh_msc_pop_submitted();
    VSF_TEST_ASSERT(cbw_u != NULL);
    usbh_msc_complete_urb(cbw_u, URB_OK, sizeof(usb_msc_cbw_t));

    vk_usbh_hcd_urb_t *data_u = usbh_msc_pop_submitted();
    VSF_TEST_ASSERT(data_u != NULL);
    usbh_msc_complete_urb(data_u, URB_OK, 4u);

    vk_usbh_hcd_urb_t *csw_u = usbh_msc_pop_submitted();
    VSF_TEST_ASSERT(csw_u != NULL);
    usb_msc_csw_t *csw = (usb_msc_csw_t *)csw_u->buffer;
    csw->dCSWSignature = cpu_to_le32(csw_sig);
    csw->dCSWTag = cpu_to_le32(0x5A5A5A5Au);
    csw->dCSWStatus = 0u;
    usbh_msc_complete_urb(csw_u, URB_OK, csw_len);

    VSF_TEST_ASSERT(__g_msc_caller.done);
    VSF_TEST_ASSERT_EQ(__g_msc_caller.ret, expected_ret);
    vsf_eda_fini(&caller_eda);
    usbh_msc_host_pump();
}

static void __test_msc_csw_validation_and_lun_cleanup(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs[1];
    usbh_msc_host_reset(&usbh, &dev, ifs);

    struct usb_interface_desc_t desc_ifs = {
        .bLength = USB_DT_INTERFACE_SIZE,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 0u,
        .bNumEndpoints = 2u,
        .bInterfaceClass = USB_CLASS_MASS_STORAGE,
        .bInterfaceSubClass = 6u,
        .bInterfaceProtocol = 0x50u,
    };
    const uint8_t ep_descs[2u * USB_DT_ENDPOINT_SIZE] = {
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_BULK, 64u, 0u, 0u,
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x01u, USB_ENDPOINT_XFER_BULK, 64u, 0u, 0u,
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

    /* Fail GET_MAX_LUN submission -> single-LUN fallback must unlock ep0.crit & set scsi_dev_num = 1 */
    g_usbh_mock.fail_next_submit = true;
    ifs[0].drv = &vk_usbh_msc_drv;
    void *msc = vk_usbh_msc_drv.probe(&usbh, &dev, &parser_ifs);
    VSF_TEST_ASSERT(msc != NULL);
    usbh_msc_host_pump();

    VSF_TEST_ASSERT_EQ(g_usbh_mock.scsi_new_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__vsf_eda_crit_npb_enter(&dev.ep0.crit, 0), VSF_ERR_NONE);
    __vsf_eda_crit_npb_leave(&dev.ep0.crit);

    vk_scsi_t *scsi = g_usbh_mock.last_scsi_new;
    VSF_TEST_ASSERT(scsi != NULL);

    static vsf_eda_t caller_eda;
    memset(&caller_eda, 0, sizeof(caller_eda));
    caller_eda.fn.evthandler = __msc_caller_evthandler;
    __g_msc_caller.scsi = scsi;
    __g_msc_caller.is_init = true;
    VSF_TEST_ASSERT_ERR_NONE(vsf_eda_init(&caller_eda, vsf_prio_0));
    usbh_msc_host_pump();
    VSF_TEST_ASSERT(__g_msc_caller.done);
    vsf_eda_fini(&caller_eda);
    usbh_msc_host_pump();

    /* Truncated CSW (< 13 bytes) -> must fail */
    __msc_run_inquiry(scsi, USB_MSC_CSW_SIGNATURE, 4u, VSF_ERR_FAIL);
    /* Bad dCSWSignature -> must reject */
    __msc_run_inquiry(scsi, 0xDEADBEEFu, sizeof(usb_msc_csw_t), VSF_ERR_FAIL);
    /* Valid CSW -> passes with actual 4 bytes */
    __msc_run_inquiry(scsi, USB_MSC_CSW_SIGNATURE, sizeof(usb_msc_csw_t), 4);

    /* Disconnect must delete exactly scsi_dev_num (1) SCSI instances */
    vk_usbh_msc_drv.disconnect(&usbh, &dev, msc);
    usbh_msc_host_pump();
    VSF_TEST_ASSERT_EQ(g_usbh_mock.scsi_del_cnt, 1u);
    vk_usbh_free_urb(&usbh, &dev.ep0.urb);
}

static void __usbh_msc_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    __test_msc_csw_validation_and_lun_cleanup();
}

static const vsf_test_suite_t s_usbh_msc_suite = {
    .name       = "usbh_msc",
    .tags       = "unit,usb,usbh,msc",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __usbh_msc_suite_run,
};

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_ASSERT(vsf_test_register_suite(&engine, &s_usbh_msc_suite));
    return vsf_test_cli_run(&engine, argc, argv);
}
