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

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/MSC/vsf_usbh_msc.h"
#include "component/test/vsf_test/vsf_test.h"

typedef struct msc_probe_env_t {
    uint32_t alloc_cnt;
    uint32_t free_cnt;
    uint32_t urb_alloc_cnt;
    uint32_t urb_free_cnt;
    uint32_t eda_init_cnt;
    uint32_t eda_fini_cnt;
    vsf_eda_t *last_eda;
} msc_probe_env_t;

static msc_probe_env_t __g_msc_env;

void vsf_usbh_msc_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void *vsf_usbh_msc_unit_malloc(uint_fast32_t size)
{
    __g_msc_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void *vsf_usbh_msc_unit_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    __g_msc_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void vsf_usbh_msc_unit_free(void *ptr)
{
    if (ptr != NULL) {
        __g_msc_env.free_cnt++;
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
vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }
vsf_eda_t *vsf_eda_get_cur(void) { return __g_msc_env.last_eda; }
void *vsf_eda_get_cur_msg(void) { return NULL; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max) { (void)this_ptr; (void)cur; (void)max; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t to) { (void)this_ptr; (void)to; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_SYNC_GET; }
vsf_err_t vsf_eda_return_ex(uintptr_t param) { (void)param; return VSF_ERR_NONE; }

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t prio, vsf_eda_feature_t feat)
{
    (void)prio;
    (void)feat;
    __g_msc_env.eda_init_cnt++;
    __g_msc_env.last_eda = this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    __g_msc_env.eda_fini_cnt++;
    if ((this_ptr != NULL) && (this_ptr->on_terminate != NULL)) {
        this_ptr->on_terminate(this_ptr);
    }
    return VSF_ERR_NONE;
}

static vk_usbh_hcd_urb_t *__mock_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    __g_msc_env.urb_alloc_cnt++;
    return (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
}

static void __mock_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    if (urb_hcd != NULL) {
        __g_msc_env.urb_free_cnt++;
        free(urb_hcd);
    }
}

static vsf_err_t __mock_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    (void)urb_hcd;
    return VSF_ERR_NONE;
}

static const vk_usbh_hcd_drv_t __mock_hcd_drv = {
    .alloc_urb  = __mock_hcd_alloc_urb,
    .free_urb   = __mock_hcd_free_urb,
    .submit_urb = __mock_hcd_submit_urb,
};

#define MSC_DESC_BUF_SIZE   (USB_DT_INTERFACE_SIZE + 2u * USB_DT_ENDPOINT_SIZE)

static void __build_msc_descs(uint8_t *buf, uint8_t ep0_addr, uint8_t ep1_addr)
{
    memset(buf, 0, MSC_DESC_BUF_SIZE);
    struct usb_interface_desc_t *ifs = (struct usb_interface_desc_t *)buf;
    ifs->bLength = USB_DT_INTERFACE_SIZE;
    ifs->bDescriptorType = USB_DT_INTERFACE;
    ifs->bNumEndpoints = 2u;
    ifs->bInterfaceClass = USB_CLASS_MASS_STORAGE;
    ifs->bInterfaceSubClass = 6u;
    ifs->bInterfaceProtocol = 0x50u;

    for (uint8_t i = 0; i < 2u; i++) {
        struct usb_endpoint_desc_t *ep = (struct usb_endpoint_desc_t *)(
            buf + USB_DT_INTERFACE_SIZE + i * USB_DT_ENDPOINT_SIZE);
        ep->bLength = USB_DT_ENDPOINT_SIZE;
        ep->bDescriptorType = USB_DT_ENDPOINT;
        ep->bEndpointAddress = (i == 0u) ? ep0_addr : ep1_addr;
        ep->bmAttributes = USB_ENDPOINT_XFER_BULK;
        ep->wMaxPacketSize = 64u;
    }
}

static void __probe_msc_pair(uint8_t ep0_addr, uint8_t ep1_addr, void **out_param)
{
    memset(&__g_msc_env, 0, sizeof(__g_msc_env));

    uint8_t desc[MSC_DESC_BUF_SIZE];
    __build_msc_descs(desc, ep0_addr, ep1_addr);

    vk_usbh_t usbh = { 0 };
    usbh.drv = &__mock_hcd_drv;
    vk_usbh_dev_t dev = { 0 };
    dev.speed = USB_SPEED_FULL;
    dev.devnum = 2u;

    vk_usbh_ifs_t ifs = { .no = 0u, .num_of_alt = 1u, .cur_alt = 0u };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = (struct usb_interface_desc_t *)desc,
        .desc_ep = (struct usb_endpoint_desc_t *)(desc + USB_DT_INTERFACE_SIZE),
        .desc_size = sizeof(desc),
        .num_of_ep = 2u,
    };
    vk_usbh_ifs_parser_t parser_ifs = {
        .parser_alt = &alt,
        .ifs = &ifs,
    };

    void *param = vk_usbh_msc_drv.probe(&usbh, &dev, &parser_ifs);
    if (param != NULL) {
        *out_param = param;
        vk_usbh_msc_drv.disconnect(&usbh, &dev, param);
        if ((__g_msc_env.last_eda != NULL) && (__g_msc_env.last_eda->on_terminate != NULL)) {
            __g_msc_env.last_eda->on_terminate(__g_msc_env.last_eda);
        }
    } else {
        *out_param = NULL;
    }
}

static void __vsf_test_usbh_msc_probe_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        void *param = NULL;
        __probe_msc_pair(USB_DIR_IN | 1u, USB_DIR_OUT | 2u, &param);
        VSF_TEST_ASSERT_CTX(runner, param != NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.urb_alloc_cnt, 2u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.urb_free_cnt, 2u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.alloc_cnt, __g_msc_env.free_cnt);
    } else if (case_idx == 1u) {
        void *param = NULL;
        __probe_msc_pair(USB_DIR_IN | 1u, USB_DIR_IN | 2u, &param);
        VSF_TEST_ASSERT_CTX(runner, param == NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.urb_alloc_cnt, __g_msc_env.urb_free_cnt);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.alloc_cnt, __g_msc_env.free_cnt);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.eda_init_cnt, 0u);

        __probe_msc_pair(USB_DIR_OUT | 1u, USB_DIR_OUT | 2u, &param);
        VSF_TEST_ASSERT_CTX(runner, param == NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.urb_alloc_cnt, __g_msc_env.urb_free_cnt);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.alloc_cnt, __g_msc_env.free_cnt);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_msc_env.eda_init_cnt, 0u);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbh_msc_probe_unit = {
    .name       = "usbh_msc_probe_unit",
    .tags       = "unit,usb,usbh,msc",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_usbh_msc_probe_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbh_msc_probe_unit);
