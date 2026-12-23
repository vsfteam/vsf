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

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/host/vsf_usbh.h"
#include "component/test/vsf_test/vsf_test.h"

typedef enum cfg_desc_scenario_t {
    CFG_DESC_VALID = 0,
    CFG_DESC_BAD_TYPE_IN_FULL = 1,
    CFG_DESC_BAD_TYPE_IN_SIZE = 2,
} cfg_desc_scenario_t;

typedef struct cfg_desc_env_t {
    cfg_desc_scenario_t scenario;
    uint32_t alloc_cnt;
    uint32_t free_cnt;
    uint32_t urb_alloc_cnt;
    uint32_t urb_free_cnt;
    int32_t sync_balance;
    uint32_t class_probe_cnt;
    uint32_t class_disconnect_cnt;
    uint32_t get_cfg_size_cnt;
    uint32_t get_cfg_full_cnt;
    uint32_t set_cfg_cnt;
    vk_usbh_hcd_urb_t *pending_urb;
    vsf_evt_t queued_evts[16];
    uint8_t q_head;
    uint8_t q_tail;
    vsf_eda_t *usbh_eda;
    bool timer_pending;
} cfg_desc_env_t;

static cfg_desc_env_t __g_env;
static int __g_dummy_ifs_param;

void vsf_usbh_cfg_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void *vsf_usbh_cfg_unit_malloc(uint_fast32_t size)
{
    __g_env.alloc_cnt++;
    return calloc(1, (size_t)(size > 0u ? size : 1u));
}

void *vsf_usbh_cfg_unit_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return vsf_usbh_cfg_unit_malloc(size);
}

void vsf_usbh_cfg_unit_free(void *ptr)
{
    if (ptr != NULL) {
        __g_env.free_cnt++;
        free(ptr);
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
int_fast8_t __vsf_arch_ffs(uintalu_t a) { return a ? (int_fast8_t)__builtin_ctzll((unsigned long long)a) : -1; }
int_fast8_t __vsf_arch_ffz(uintalu_t a) { return __vsf_arch_ffs(~a); }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_err_t vsf_teda_cancel_timer(void) { __g_env.timer_pending = false; return VSF_ERR_NONE; }
vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr) { (void)this_ptr; __g_env.timer_pending = false; return VSF_ERR_NONE; }
vsf_eda_t *vsf_eda_get_cur(void) { return __g_env.usbh_eda; }
void *vsf_eda_get_cur_msg(void) { return __g_env.pending_urb; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max) { (void)this_ptr; (void)cur; (void)max; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t to) { (void)this_ptr; (void)to; __g_env.sync_balance++; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr) { (void)this_ptr; __g_env.sync_balance--; return VSF_ERR_NONE; }
vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_SYNC_GET; }
vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }

static void __push_evt(vsf_evt_t evt)
{
    uint8_t next = (uint8_t)((__g_env.q_tail + 1u) % 16u);
    if (next != __g_env.q_head) {
        __g_env.queued_evts[__g_env.q_tail] = evt;
        __g_env.q_tail = next;
    }
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    __g_env.timer_pending = true;
    __push_evt(VSF_EVT_TIMER);
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t prio, vsf_eda_feature_t feat)
{
    (void)prio;
    (void)feat;
    __g_env.usbh_eda = this_ptr;
    __push_evt(VSF_EVT_INIT);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    __push_evt(evt);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    __g_env.pending_urb = (vk_usbh_hcd_urb_t *)msg;
    __push_evt(VSF_EVT_MESSAGE);
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    (void)eda; (void)evt; (void)hcd;
    return VSF_ERR_NONE;
}

static vk_usbh_hcd_urb_t *__mock_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    __g_env.urb_alloc_cnt++;
    return (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
}

static void __mock_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    if (urb_hcd != NULL) {
        __g_env.urb_free_cnt++;
        vk_usbh_hcd_urb_free_buffer(urb_hcd);
        free(urb_hcd);
    }
}

static vsf_err_t __mock_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    static const uint8_t k_dev_desc[18] = {
        18u, USB_DT_DEVICE, 0x00u, 0x02u, 0u, 0u, 0u, 64u,
        0x34u, 0x12u, 0x78u, 0x56u, 0x00u, 0x01u, 0u, 0u, 0u, 1u
    };
    static const uint8_t k_valid_cfg_18[18] = {
        9u, USB_DT_CONFIG, 18u, 0u, 1u, 1u, 0u, 0x80u, 50u,
        9u, USB_DT_INTERFACE, 0u, 0u, 0u, 0xFFu, 0u, 0u, 0u
    };
    static const uint8_t k_hdr_valid_9[9] = {
        9u, USB_DT_CONFIG, 9u, 0u, 0u, 1u, 0u, 0x80u, 50u
    };
    static const uint8_t k_hdr_bad_full_9[9] = {
        9u, USB_DT_DEVICE, 9u, 0u, 0u, 1u, 0u, 0x80u, 50u
    };
    static const uint8_t k_hdr_bad_size_9[9] = {
        9u, USB_DT_STRING, 18u, 0u, 0u, 1u, 0u, 0x80u, 50u
    };

    struct usb_ctrlrequest_t *req = &urb_hcd->setup_packet;
    if ((req->bRequest == USB_REQ_GET_DESCRIPTOR) && ((req->wValue >> 8) == USB_DT_DEVICE)) {
        uint32_t copy_len = req->wLength < sizeof(k_dev_desc) ? req->wLength : sizeof(k_dev_desc);
        memcpy(urb_hcd->buffer, k_dev_desc, copy_len);
        urb_hcd->actual_length = copy_len;
    } else if ((req->bRequest == USB_REQ_GET_DESCRIPTOR) && ((req->wValue >> 8) == USB_DT_CONFIG)) {
        if (req->wLength == 9u) {
            __g_env.get_cfg_size_cnt++;
            if (__g_env.scenario == CFG_DESC_VALID) {
                memcpy(urb_hcd->buffer, k_valid_cfg_18, 9u);
            } else if (__g_env.scenario == CFG_DESC_BAD_TYPE_IN_FULL) {
                memcpy(urb_hcd->buffer, k_hdr_valid_9, 9u);
            } else {
                memcpy(urb_hcd->buffer, k_hdr_bad_size_9, 9u);
            }
            urb_hcd->actual_length = 9u;
        } else {
            __g_env.get_cfg_full_cnt++;
            memcpy(urb_hcd->buffer, k_valid_cfg_18, sizeof(k_valid_cfg_18));
            urb_hcd->actual_length = sizeof(k_valid_cfg_18);
        }
    } else if (req->bRequest == USB_REQ_SET_CONFIGURATION) {
        __g_env.set_cfg_cnt++;
    }

    if ((__g_env.scenario == CFG_DESC_BAD_TYPE_IN_FULL)
        && (req->bRequest == USB_REQ_GET_DESCRIPTOR)
        && (req->wValue == ((USB_DT_CONFIG << 8) + 0u))
        && (req->wLength == 9u)
        && (__g_env.get_cfg_size_cnt >= 2u)) {
        memcpy(urb_hcd->buffer, k_hdr_bad_full_9, 9u);
        urb_hcd->actual_length = 9u;
    }

    urb_hcd->status = URB_OK;
    vk_usbh_hcd_urb_complete(urb_hcd);
    return VSF_ERR_NONE;
}

static void *__mock_class_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_parser_t *parser_ifs)
{
    (void)usbh; (void)dev; (void)parser_ifs;
    __g_env.class_probe_cnt++;
    return &__g_dummy_ifs_param;
}

static void __mock_class_disconnect(vk_usbh_t *usbh, vk_usbh_dev_t *dev, void *param)
{
    (void)usbh; (void)dev; (void)param;
    __g_env.class_disconnect_cnt++;
}

static const vk_usbh_hcd_drv_t __mock_hcd_drv = {
    .init_evthandler = __mock_hcd_init_evthandler,
    .alloc_urb       = __mock_hcd_alloc_urb,
    .free_urb        = __mock_hcd_free_urb,
    .submit_urb      = __mock_hcd_submit_urb,
};

static const vk_usbh_dev_id_t __mock_dev_ids[] = {
    { .match_ifs_class = true, .bInterfaceClass = 0xFFu },
};

static const vk_usbh_class_drv_t __mock_class_drv = {
    .name       = "mock_vendor",
    .dev_id_num = dimof(__mock_dev_ids),
    .dev_ids    = __mock_dev_ids,
    .probe      = __mock_class_probe,
    .disconnect = __mock_class_disconnect,
};

static vk_usbh_dev_t *__drive_enum(cfg_desc_scenario_t scenario, vk_usbh_t *usbh, vk_usbh_class_t *cls)
{
    memset(&__g_env, 0, sizeof(__g_env));
    __g_env.scenario = scenario;
    memset(usbh, 0, sizeof(*usbh));
    memset(cls, 0, sizeof(*cls));
    usbh->drv = &__mock_hcd_drv;
    cls->drv = &__mock_class_drv;

    vk_usbh_init(usbh);
    vk_usbh_register_class(usbh, cls);
    while (__g_env.q_head != __g_env.q_tail) {
        vsf_evt_t evt = __g_env.queued_evts[__g_env.q_head];
        __g_env.q_head = (uint8_t)((__g_env.q_head + 1u) % 16u);
        __g_env.usbh_eda->fn.evthandler(__g_env.usbh_eda, evt);
    }

    vk_usbh_dev_t *dev = vk_usbh_new_device(usbh, USB_SPEED_HIGH, NULL, 0u);
    while (__g_env.q_head != __g_env.q_tail) {
        vsf_evt_t evt = __g_env.queued_evts[__g_env.q_head];
        __g_env.q_head = (uint8_t)((__g_env.q_head + 1u) % 16u);
        __g_env.usbh_eda->fn.evthandler(__g_env.usbh_eda, evt);
    }
    return dev;
}

static void __vsf_test_usbh_config_desc_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    vk_usbh_t usbh;
    vk_usbh_class_t cls;

    if (case_idx == 0u) {
        vk_usbh_dev_t *dev = __drive_enum(CFG_DESC_VALID, &usbh, &cls);
        VSF_TEST_ASSERT_CTX(runner, dev != NULL);
        VSF_TEST_ASSERT_CTX(runner, usbh.dev_new == NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.class_probe_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.set_cfg_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.sync_balance, 0);
        vk_usbh_disconnect_device(&usbh, dev);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.class_disconnect_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.alloc_cnt, __g_env.free_cnt);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.urb_alloc_cnt, __g_env.urb_free_cnt);
    } else if (case_idx == 1u) {
        vk_usbh_dev_t *dev = __drive_enum(CFG_DESC_BAD_TYPE_IN_FULL, &usbh, &cls);
        VSF_TEST_ASSERT_CTX(runner, dev != NULL);
        VSF_TEST_ASSERT_CTX(runner, usbh.dev_new == NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.get_cfg_size_cnt, 2u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.set_cfg_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.class_probe_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.sync_balance, 0);
        vk_usbh_disconnect_device(&usbh, dev);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.alloc_cnt, __g_env.free_cnt);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.urb_alloc_cnt, __g_env.urb_free_cnt);
    } else if (case_idx == 2u) {
        vk_usbh_dev_t *dev = __drive_enum(CFG_DESC_BAD_TYPE_IN_SIZE, &usbh, &cls);
        VSF_TEST_ASSERT_CTX(runner, dev != NULL);
        VSF_TEST_ASSERT_CTX(runner, usbh.dev_new == NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.get_cfg_size_cnt, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.get_cfg_full_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.set_cfg_cnt, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.sync_balance, 0);
        vk_usbh_disconnect_device(&usbh, dev);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.alloc_cnt, __g_env.free_cnt);
        VSF_TEST_ASSERT_EQ_CTX(runner, __g_env.urb_alloc_cnt, __g_env.urb_free_cnt);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbh_config_desc_unit = {
    .name       = "usbh_config_desc_unit",
    .tags       = "unit,usb,usbh,config_desc",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_usbh_config_desc_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbh_config_desc_unit);
