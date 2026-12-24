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
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/host/vsf_usbh.h"
#include "component/test/vsf_test/vsf_test.h"

void vsf_usbh_setcfg_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void *__vsf_unit_usbh_malloc(uint_fast32_t size)
{
    return malloc((size_t)size);
}

void *__vsf_unit_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return malloc((size_t)size);
}

void __vsf_unit_usbh_free(void *buffer)
{
    free(buffer);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)this_ptr;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    return VSF_ERR_NONE;
}

bool vsf_arch_low_level_init(void)
{
    return true;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    (void)msg;
    return VSF_ERR_NONE;
}

static vsf_eda_t *__g_cur_eda = NULL;

vsf_eda_t *vsf_eda_get_cur(void)
{
    return __g_cur_eda;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    (void)this_ptr;
    (void)cur_value;
    (void)max_value;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)this_ptr;
    (void)timeout;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

typedef struct usbh_core_mock_t {
    const uint8_t *cfg_desc;
    uint16_t       cfg_len;
    bool           fail_set_cfg;
    uint32_t       probe_cnt;
    uint32_t       disconnect_cnt;
    uint32_t       urb_alloc_cnt;
    uint32_t       urb_free_cnt;
    vk_usbh_hcd_urb_t *last_urb;
} usbh_core_mock_t;

static usbh_core_mock_t __g_core_mock;

static vsf_err_t __mock_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    (void)eda;
    (void)evt;
    (void)hcd;
    return VSF_ERR_NONE;
}

static vk_usbh_hcd_urb_t *__mock_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    __g_core_mock.urb_alloc_cnt++;
    return (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
}

static void __mock_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    if (urb_hcd != NULL) {
        if (urb_hcd->buffer != NULL && urb_hcd->free_buffer != NULL) {
            urb_hcd->free_buffer(urb_hcd->free_buffer_param);
        }
        __g_core_mock.urb_free_cnt++;
        free(urb_hcd);
    }
}

static vsf_err_t __mock_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    __g_core_mock.last_urb = urb_hcd;
    struct usb_ctrlrequest_t *req = &urb_hcd->setup_packet;

    urb_hcd->status = URB_OK;
    urb_hcd->actual_length = 0;

    if (req->bRequest == USB_REQ_GET_DESCRIPTOR) {
        uint8_t dtype = (uint8_t)(req->wValue >> 8);
        if (dtype == USB_DT_DEVICE) {
            static const struct usb_device_desc_t dev_desc = {
                .bLength = USB_DT_DEVICE_SIZE,
                .bDescriptorType = USB_DT_DEVICE,
                .bcdUSB = 0x0200,
                .bDeviceClass = 0xFF,
                .bMaxPacketSize0 = 64,
                .idVendor = 0x1234,
                .idProduct = 0x5678,
                .bcdDevice = 0x0100,
                .bNumConfigurations = 1,
            };
            uint16_t n = req->wLength < sizeof(dev_desc) ? req->wLength : (uint16_t)sizeof(dev_desc);
            memcpy(urb_hcd->buffer, &dev_desc, n);
            urb_hcd->actual_length = n;
        } else if (dtype == USB_DT_CONFIG) {
            uint16_t n = req->wLength < __g_core_mock.cfg_len ? req->wLength : __g_core_mock.cfg_len;
            memcpy(urb_hcd->buffer, __g_core_mock.cfg_desc, n);
            urb_hcd->actual_length = n;
        }
    } else if (req->bRequest == USB_REQ_SET_CONFIGURATION) {
        if (__g_core_mock.fail_set_cfg) {
            urb_hcd->status = URB_FAIL;
        }
    }
    return VSF_ERR_NONE;
}

static void *__mock_cls_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_parser_t *parser_ifs)
{
    (void)usbh;
    (void)dev;
    (void)parser_ifs;
    __g_core_mock.probe_cnt++;
    return &__g_core_mock;
}

static void __mock_cls_disconnect(vk_usbh_t *usbh, vk_usbh_dev_t *dev, void *param)
{
    (void)usbh;
    (void)dev;
    (void)param;
    __g_core_mock.disconnect_cnt++;
}

static const vk_usbh_hcd_drv_t __mock_hcd_drv = {
    .init_evthandler = __mock_hcd_init_evthandler,
    .alloc_urb       = __mock_hcd_alloc_urb,
    .free_urb        = __mock_hcd_free_urb,
    .submit_urb      = __mock_hcd_submit_urb,
};

static const vk_usbh_dev_id_t __mock_cls_ids[] = {
    { VSF_USBH_MATCH_IFS_CLASS(0xFF, 0x00, 0x00) },
};

static const vk_usbh_class_drv_t __mock_cls_drv = {
    .name       = "mock_cls",
    .dev_id_num = dimof(__mock_cls_ids),
    .dev_ids    = __mock_cls_ids,
    .probe      = __mock_cls_probe,
    .disconnect = __mock_cls_disconnect,
};

static void __drive_probe_to_config(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    vsf_eda_t *eda = &usbh->teda.use_as__vsf_eda_t;
    __g_cur_eda = eda;
    usbh->teda.fn.evthandler(eda, VSF_EVT_INIT);
    usbh->teda.fn.evthandler(eda, VSF_EVT_MESSAGE);
    usbh->teda.fn.evthandler(eda, VSF_EVT_MESSAGE);
    usbh->teda.fn.evthandler(eda, VSF_EVT_TIMER);
    usbh->teda.fn.evthandler(eda, VSF_EVT_MESSAGE);
    usbh->teda.fn.evthandler(eda, VSF_EVT_MESSAGE);
    usbh->teda.fn.evthandler(eda, VSF_EVT_MESSAGE);
    (void)dev;
}

static void __test_setcfg_failure_cleans_interfaces(void)
{
    static const uint8_t valid_cfg[] = {
        USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
        USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE, 0,
        1, 1, 0, USB_CONFIG_ATT_ONE, 50,
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0, 0, 0, 0xFF, 0x00, 0x00, 0,
    };

    memset(&__g_core_mock, 0, sizeof(__g_core_mock));
    __g_core_mock.cfg_desc = valid_cfg;
    __g_core_mock.cfg_len = sizeof(valid_cfg);
    __g_core_mock.fail_set_cfg = true;

    vk_usbh_t usbh = { .drv = &__mock_hcd_drv };
    vk_usbh_class_t cls = { .drv = &__mock_cls_drv };
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_init(&usbh));
    usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_INIT);
    vk_usbh_register_class(&usbh, &cls);

    vk_usbh_dev_t *dev = vk_usbh_new_device(&usbh, USB_SPEED_HIGH, NULL, 0);
    VSF_TEST_ASSERT(dev != NULL);

    __drive_probe_to_config(&usbh, dev);
    VSF_TEST_ASSERT_EQ(__g_core_mock.probe_cnt, 1u);
    VSF_TEST_ASSERT(dev->ifs != NULL);
    VSF_TEST_ASSERT_EQ(dev->num_of_ifs, 1u);

    /* Deliver URB_FAIL on SET_CONFIGURATION: interfaces must be rolled back */
    usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
    VSF_TEST_ASSERT_EQ(__g_core_mock.disconnect_cnt, 1u);
    VSF_TEST_ASSERT(dev->ifs == NULL);
    VSF_TEST_ASSERT_EQ(dev->num_of_ifs, 0u);
    VSF_TEST_ASSERT(usbh.parser != NULL);
    VSF_TEST_ASSERT(usbh.parser->desc_device == NULL);

    vk_usbh_disconnect_device(&usbh, dev);
    usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_USER);
    __g_cur_eda = NULL;
    VSF_TEST_ASSERT(usbh.parser == NULL);
    VSF_TEST_ASSERT(usbh.dev_new == NULL);
    VSF_TEST_ASSERT_EQ(__g_core_mock.urb_alloc_cnt, __g_core_mock.urb_free_cnt);
}

static void __test_malformed_cfg_null_parser_alt_guard(void)
{
    /* bNumInterfaces = 1, followed by ifs 0 alt 0, then bogus ifs 1 alt 0 and ifs 1 alt 1 */
    static const uint8_t malformed_cfg[] = {
        USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
        USB_DT_CONFIG_SIZE + 3u * USB_DT_INTERFACE_SIZE, 0,
        1, 1, 0, USB_CONFIG_ATT_ONE, 50,
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0, 0, 0, 0xFF, 0x00, 0x00, 0,
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1, 0, 0, 0xFF, 0x00, 0x00, 0,
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1, 1, 0, 0xFF, 0x00, 0x00, 0,
    };

    memset(&__g_core_mock, 0, sizeof(__g_core_mock));
    __g_core_mock.cfg_desc = malformed_cfg;
    __g_core_mock.cfg_len = sizeof(malformed_cfg);
    __g_core_mock.fail_set_cfg = false;

    vk_usbh_t usbh = { .drv = &__mock_hcd_drv };
    vk_usbh_class_t cls = { .drv = &__mock_cls_drv };
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_init(&usbh));
    usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_INIT);
    vk_usbh_register_class(&usbh, &cls);

    vk_usbh_dev_t *dev = vk_usbh_new_device(&usbh, USB_SPEED_HIGH, NULL, 0);
    VSF_TEST_ASSERT(dev != NULL);

    /* Must not dereference NULL parser_alt; if parse fails or finishes, clean disconnect leaves zero leaks */
    __drive_probe_to_config(&usbh, dev);
    if (usbh.dev_new != NULL) {
        usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
    }
    vk_usbh_disconnect_device(&usbh, dev);
    if (usbh.parser != NULL) {
        usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_USER);
    }
    __g_cur_eda = NULL;
    VSF_TEST_ASSERT(usbh.parser == NULL);
    VSF_TEST_ASSERT_EQ(__g_core_mock.urb_alloc_cnt, __g_core_mock.urb_free_cnt);

    /* bNumInterfaces = 2 with skipped ifs 1 (ifs 0 then ifs 2): num_of_alt == 0 fails cleanly with 0 leaks */
    static const uint8_t skipped_ifs_cfg[] = {
        USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
        USB_DT_CONFIG_SIZE + 2u * USB_DT_INTERFACE_SIZE, 0,
        2, 1, 0, USB_CONFIG_ATT_ONE, 50,
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0, 0, 0, 0xFF, 0x00, 0x00, 0,
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 2, 0, 0, 0xFF, 0x00, 0x00, 0,
    };
    memset(&__g_core_mock, 0, sizeof(__g_core_mock));
    __g_core_mock.cfg_desc = skipped_ifs_cfg;
    __g_core_mock.cfg_len = sizeof(skipped_ifs_cfg);
    memset(&usbh, 0, sizeof(usbh));
    usbh.drv = &__mock_hcd_drv;
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_init(&usbh));
    usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_INIT);
    vk_usbh_register_class(&usbh, &cls);
    dev = vk_usbh_new_device(&usbh, USB_SPEED_HIGH, NULL, 0);
    VSF_TEST_ASSERT(dev != NULL);
    __drive_probe_to_config(&usbh, dev);
    vk_usbh_disconnect_device(&usbh, dev);
    if (usbh.parser != NULL) {
        usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_USER);
    }
    __g_cur_eda = NULL;
    VSF_TEST_ASSERT(usbh.parser == NULL);
    VSF_TEST_ASSERT_EQ(__g_core_mock.urb_alloc_cnt, __g_core_mock.urb_free_cnt);
}

static void __usbh_setcfg_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __test_setcfg_failure_cleans_interfaces();
    } else {
        __test_malformed_cfg_null_parser_alt_guard();
    }
}

static const vsf_test_suite_t s_usbh_setcfg_suite = {
    .name       = "usbh_setcfg",
    .tags       = "unit,usb,usbh,setcfg",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __usbh_setcfg_suite_run,
};

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_ASSERT(vsf_test_register_suite(&engine, &s_usbh_setcfg_suite));
    return vsf_test_cli_run(&engine, argc, argv);
}
