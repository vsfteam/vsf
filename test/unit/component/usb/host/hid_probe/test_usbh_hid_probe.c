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
#define __VSF_USBH_HID_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HID/vsf_usbh_HID.h"
#include "component/test/vsf_test/vsf_test.h"

extern void * vk_usbh_hid_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
            vk_usbh_ifs_parser_t *parser_ifs, uint_fast32_t obj_size, bool has_hid_desc);
extern void vk_usbh_hid_disconnect(vk_usbh_hid_teda_t *hid);

typedef struct hid_probe_env_t {
    uint32_t alloc_cnt;
    uint32_t free_cnt;
    uint32_t eda_init_cnt;
    uint32_t post_evt_cnt;
    uint32_t remove_ifs_cnt;
    uint32_t ctrl_msg_cnt;
    uint32_t on_desc_cnt;
    uint32_t custom_user_init_cnt;
    uint8_t *last_on_desc_buf;
    uint32_t last_on_desc_len;
    vsf_eda_t *last_eda;
    vsf_evt_t last_posted_evt;
} hid_probe_env_t;

static hid_probe_env_t __g_hid_env;

void vsf_usbh_hid_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void *vsf_usbh_hid_unit_malloc(uint_fast32_t size)
{
    __g_hid_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void *vsf_usbh_hid_unit_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    __g_hid_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void vsf_usbh_hid_unit_free(void *ptr)
{
    if (ptr != NULL) {
        __g_hid_env.free_cnt++;
        free(ptr);
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
int_fast8_t __vsf_arch_ffs(uintalu_t a) { return a ? (int_fast8_t)__builtin_ctzll((unsigned long long)a) : -1; }
int_fast8_t __vsf_arch_ffz(uintalu_t a) { return __vsf_arch_ffs(~a); }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick) { (void)tick; return VSF_ERR_NONE; }
vsf_err_t vsf_teda_cancel_timer(void) { return VSF_ERR_NONE; }
vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_eda_t *vsf_eda_get_cur(void) { return __g_hid_env.last_eda; }
void *vsf_eda_get_cur_msg(void) { return NULL; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max) { (void)this_ptr; (void)cur; (void)max; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t to) { (void)this_ptr; (void)to; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_SYNC_GET; }

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t prio, vsf_eda_feature_t feat)
{
    (void)prio;
    (void)feat;
    __g_hid_env.eda_init_cnt++;
    __g_hid_env.last_eda = this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    if ((this_ptr != NULL) && (this_ptr->on_terminate != NULL)) {
        this_ptr->on_terminate(this_ptr);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    __g_hid_env.post_evt_cnt++;
    __g_hid_env.last_posted_evt = evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }

uint_fast8_t vsf_usbh_hid_on_desc(vk_usbh_hid_t *hid, uint8_t *desc_buf, uint_fast32_t desc_len)
{
    (void)hid;
    __g_hid_env.on_desc_cnt++;
    __g_hid_env.last_on_desc_buf = desc_buf;
    __g_hid_env.last_on_desc_len = (uint32_t)desc_len;
    return 8u;
}

static vsf_err_t __mock_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    (void)urb_hcd;
    __g_hid_env.ctrl_msg_cnt++;
    return VSF_ERR_NONE;
}

static void __mock_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    (void)urb_hcd;
}

static const vk_usbh_hcd_drv_t __mock_hcd_drv = {
    .free_urb   = __mock_free_urb,
    .submit_urb = __mock_submit_urb,
};

static void __custom_no_hid_desc_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __g_hid_env.custom_user_init_cnt++;
    }
}

static void __setup_hid_probe_ctx(
    uint8_t *desc_buf, uint16_t desc_len_field, bool with_hid_desc,
    vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_hcd_urb_t *ep0_urb_hcd,
    vk_usbh_ifs_t *ifs, vk_usbh_ifs_alt_parser_t *alt, vk_usbh_ifs_parser_t *parser_ifs,
    uint8_t *stale_buf)
{
    memset(&__g_hid_env, 0, sizeof(__g_hid_env));
    memset(usbh, 0, sizeof(*usbh));
    memset(dev, 0, sizeof(*dev));
    memset(ep0_urb_hcd, 0, sizeof(*ep0_urb_hcd));
    memset(ifs, 0, sizeof(*ifs));
    memset(alt, 0, sizeof(*alt));
    memset(parser_ifs, 0, sizeof(*parser_ifs));

    uint8_t ifs_bytes[USB_DT_INTERFACE_SIZE + 9u + USB_DT_ENDPOINT_SIZE] = {
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 1u, USB_CLASS_HID, 0u, 0u, 0u,
        9u, USB_DT_HID, 0x11u, 0x01u, 0u, 1u, USB_DT_REPORT,
        (uint8_t)(desc_len_field & 0xFFu), (uint8_t)(desc_len_field >> 8),
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_INT, 8u, 0u, 10u,
    };
    memcpy(desc_buf, ifs_bytes, sizeof(ifs_bytes));

    usbh->drv = &__mock_hcd_drv;
    dev->speed = USB_SPEED_FULL;
    dev->devnum = 2u;
    dev->is_ep0_rdy = true;
    ep0_urb_hcd->status = URB_OK;
    ep0_urb_hcd->buffer = stale_buf;
    ep0_urb_hcd->transfer_length = 16u;
    ep0_urb_hcd->actual_length = 16u;
    dev->ep0.urb.urb_hcd = ep0_urb_hcd;

    ifs->no = 0u;
    ifs->num_of_alt = 1u;
    ifs->cur_alt = 0u;
    ifs->drv = &vk_usbh_hid_drv;

    alt->desc_ifs = (struct usb_interface_desc_t *)desc_buf;
    if (!with_hid_desc) {
        memcpy(desc_buf + USB_DT_INTERFACE_SIZE,
               ifs_bytes + USB_DT_INTERFACE_SIZE + 9u,
               USB_DT_ENDPOINT_SIZE);
    }
    alt->desc_ep = (struct usb_endpoint_desc_t *)(desc_buf + USB_DT_INTERFACE_SIZE + (with_hid_desc ? 9u : 0u));
    alt->desc_size = sizeof(ifs_bytes);
    alt->num_of_ep = 1u;

    parser_ifs->parser_alt = alt;
    parser_ifs->ifs = ifs;
}

static void __vsf_test_usbh_hid_probe_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    uint8_t desc_buf[USB_DT_INTERFACE_SIZE + 9u + USB_DT_ENDPOINT_SIZE];
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_hcd_urb_t ep0_urb_hcd;
    vk_usbh_ifs_t ifs;
    vk_usbh_ifs_alt_parser_t alt;
    vk_usbh_ifs_parser_t parser_ifs;
    uint8_t *stale_buf = (uint8_t *)malloc(16u);
    VSF_TEST_ASSERT_CTX(runner, stale_buf != NULL);

    if (case_idx == 0u) {
        __setup_hid_probe_ctx(desc_buf, 25u, true, &usbh, &dev, &ep0_urb_hcd, &ifs, &alt, &parser_ifs, stale_buf);
        void *param = vk_usbh_hid_drv.probe(&usbh, &dev, &parser_ifs);
        VSF_TEST_ASSERT_CTX(runner, param != NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.eda_init_cnt, 1u);
        __g_hid_env.last_eda->fn.evthandler(__g_hid_env.last_eda, VSF_EVT_INIT);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.ctrl_msg_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.on_desc_cnt, 0u);
        vk_usbh_hid_drv.disconnect(&usbh, &dev, param);
        if ((ep0_urb_hcd.buffer != NULL) && (ep0_urb_hcd.buffer != stale_buf)) {
            vk_usbh_urb_free_buffer(&dev.ep0.urb);
        }
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.alloc_cnt, __g_hid_env.free_cnt);
        free(stale_buf);
    } else if (case_idx == 1u) {
        __setup_hid_probe_ctx(desc_buf, 0u, true, &usbh, &dev, &ep0_urb_hcd, &ifs, &alt, &parser_ifs, stale_buf);
        void *param = vk_usbh_hid_drv.probe(&usbh, &dev, &parser_ifs);
        if (param != NULL) {
            __g_hid_env.last_eda->fn.evthandler(__g_hid_env.last_eda, VSF_EVT_INIT);
            if (__g_hid_env.post_evt_cnt > 0u) {
                __g_hid_env.last_eda->fn.evthandler(__g_hid_env.last_eda, __g_hid_env.last_posted_evt);
            }
            vk_usbh_hid_drv.disconnect(&usbh, &dev, param);
        }
        VSF_TEST_ASSERT_CTX(runner, param == NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.on_desc_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.alloc_cnt, __g_hid_env.free_cnt);
        VSF_TEST_ASSERT_CTX(runner, ep0_urb_hcd.buffer == stale_buf);
        free(stale_buf);
    } else if (case_idx == 2u) {
        __setup_hid_probe_ctx(desc_buf, 0u, false, &usbh, &dev, &ep0_urb_hcd, &ifs, &alt, &parser_ifs, stale_buf);
        vk_usbh_hid_teda_t *hid = vk_usbh_hid_probe(&usbh, &dev, &parser_ifs, sizeof(vk_usbh_hid_teda_t), false);
        VSF_TEST_ASSERT_CTX(runner, hid != NULL);
        hid->user_evthandler = __custom_no_hid_desc_evthandler;
        __g_hid_env.last_eda->fn.evthandler(__g_hid_env.last_eda, VSF_EVT_INIT);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.post_evt_cnt, 1u);
        __g_hid_env.last_eda->fn.evthandler(__g_hid_env.last_eda, __g_hid_env.last_posted_evt);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.custom_user_init_cnt, 1u);
        vk_usbh_hid_disconnect(hid);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_hid_env.alloc_cnt, __g_hid_env.free_cnt);
        free(stale_buf);
    } else {
        free(stale_buf);
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbh_hid_probe_unit = {
    .name       = "usbh_hid_probe_unit",
    .tags       = "unit,usb,usbh,hid",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_usbh_hid_probe_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbh_hid_probe_unit);
