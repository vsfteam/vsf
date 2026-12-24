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
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb);

static vk_usbip_server_t *__g_srv = NULL;
static void *__g_cur_msg = NULL;
static vk_usbip_urb_t *__g_posted_urb = NULL;
static bool __g_force_oom = false;
static uint32_t __g_oom_after_allocs = 0xFFFFFFFFu;
static uint32_t __g_heap_allocs = 0u;
static uint32_t __g_heap_frees = 0u;
static uint32_t __g_heap_live = 0u;
static uint32_t __g_urb_sent_cnt = 0u;
static uint32_t __g_last_actual_len = 0u;
static uint8_t __g_last_payload[256];
static usb_evt_t __g_last_evt = (usb_evt_t)0;
static uint_fast8_t __g_last_evt_ep = 0u;
static uint32_t __g_evt_cnt = 0u;

void vsf_usbip_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

uint_fast16_t bswap_16(uint_fast16_t value16)
{
    uint16_t v = (uint16_t)value16;
    return (uint_fast16_t)(((v & 0x00FFu) << 8) | ((v & 0xFF00u) >> 8));
}

uint_fast32_t bswap_32(uint_fast32_t value32)
{
    uint32_t v = (uint32_t)value32;
    return (uint_fast32_t)(((v & 0x000000FFu) << 24) |
                           ((v & 0x0000FF00u) << 8) |
                           ((v & 0x00FF0000u) >> 8) |
                           ((v & 0xFF000000u) >> 24));
}

void *vsf_heap_malloc(uint_fast32_t size)
{
    if (__g_force_oom || (__g_heap_allocs >= __g_oom_after_allocs)) {
        return NULL;
    }
    void *ptr = malloc(size > 0u ? (size_t)size : 1u);
    if (ptr != NULL) {
        __g_heap_allocs++;
        __g_heap_live++;
    }
    return ptr;
}

void vsf_heap_free(void *buffer)
{
    if (buffer != NULL) {
        __g_heap_frees++;
        if (__g_heap_live > 0u) {
            __g_heap_live--;
        }
        free(buffer);
    }
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    VSF_UNUSED_PARAM(priority);
    VSF_UNUSED_PARAM(feature);
    __g_srv = vsf_container_of(this_ptr, vk_usbip_server_t, teda.use_as__vsf_eda_t);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(this_ptr);
    VSF_UNUSED_PARAM(evt);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    VSF_UNUSED_PARAM(this_ptr);
    __g_posted_urb = (vk_usbip_urb_t *)msg;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return __g_cur_msg;
}

void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
    __g_srv = server;
    server->err = VSF_ERR_NONE;
}

void __vk_usbip_server_backend_close(void)
{
}

void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size)
{
    VSF_UNUSED_PARAM(buff);
    VSF_UNUSED_PARAM(size);
}

void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size)
{
    VSF_UNUSED_PARAM(buff);
    VSF_UNUSED_PARAM(size);
}

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    uint32_t actual = be32_to_cpu(urb->rep.actual_length);
    __g_urb_sent_cnt++;
    __g_last_actual_len = actual;
    if ((urb->dynmem.buffer != NULL) && (actual > 0u) && (actual <= sizeof(__g_last_payload))) {
        memcpy(__g_last_payload, urb->dynmem.buffer, actual);
    }
    __vk_usbip_server_done_urb(__g_srv, urb);
}

static void __test_usbd_evt(void *param, usb_evt_t evt, uint_fast8_t value)
{
    VSF_UNUSED_PARAM(param);
    __g_evt_cnt++;
    __g_last_evt = evt;
    __g_last_evt_ep = value;
}

static void __reset_test_env(vk_usbip_dcd_t *dcd, vk_usbip_dcd_param_t *param, usb_dc_cfg_t *cfg)
{
    __g_cur_msg = NULL;
    __g_posted_urb = NULL;
    __g_force_oom = false;
    __g_oom_after_allocs = 0xFFFFFFFFu;
    __g_heap_allocs = 0u;
    __g_heap_frees = 0u;
    __g_heap_live = 0u;
    __g_urb_sent_cnt = 0u;
    __g_last_actual_len = 0u;
    memset(__g_last_payload, 0, sizeof(__g_last_payload));
    __g_last_evt = (usb_evt_t)0;
    __g_last_evt_ep = 0u;
    __g_evt_cnt = 0u;

    memset(dcd, 0, sizeof(*dcd));
    *(const vk_usbip_dcd_param_t **)&dcd->param = param;
    if (__g_srv != NULL) {
        memset(__g_srv, 0, sizeof(*__g_srv));
    }
    (void)vk_usbip_usbd_init(dcd, cfg);
    vk_usbip_usbd_reset(dcd, cfg);
    vk_usbip_usbd_connect(dcd);
    __g_srv->usbd = dcd;
    __g_srv->err = VSF_ERR_NONE;
    __g_srv->is_connected = true;
}

static void __submit_cmd_urb(uint32_t seqnum, uint32_t dir, uint32_t ep, uint32_t len)
{
    __g_posted_urb = NULL;
    __g_srv->req_state = VSF_USBIP_SERVER_REQ_PARAM;
    __g_srv->command = USBIP_CMD_SUBMIT;
    memset(&__g_srv->req.submit, 0, sizeof(__g_srv->req.submit));
    __g_srv->req.submit.command = cpu_to_be32(USBIP_CMD_SUBMIT);
    __g_srv->req.submit.seqnum = cpu_to_be32(seqnum);
    __g_srv->req.submit.direction = cpu_to_be32(dir);
    __g_srv->req.submit.ep = cpu_to_be32(ep);
    __g_srv->req.submit.transfer_length = cpu_to_be32(len);
    __g_srv->teda.fn.evthandler(&__g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
}

static void __pump_posted_urb(void)
{
    if (__g_posted_urb != NULL) {
        __g_cur_msg = __g_posted_urb;
        __g_posted_urb = NULL;
        __g_srv->teda.fn.evthandler(&__g_srv->teda.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
    }
}

static void __case_in_snapshot_producer_overwrite(vsf_test_ctx_t *runner)
{
    vk_usbip_dcd_param_t param = { .port = 3240u };
    vk_usbip_dcd_t dcd;
    usb_dc_cfg_t cfg = { .evthandler = __test_usbd_evt, .param = NULL };
    __reset_test_env(&dcd, &param, &cfg);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_INTERRUPT, 64u));

    uint8_t in_buf[64];
    uint8_t expected[64];
    for (uint32_t i = 0u; i < sizeof(in_buf); i++) {
        in_buf[i] = (uint8_t)(0x10u + i);
        expected[i] = in_buf[i];
    }

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, in_buf, sizeof(in_buf), false));

    /* Producer mutates shared class buffer before host CMD_SUBMIT arrives */
    memset(in_buf, 0xAAu, sizeof(in_buf));

    __submit_cmd_urb(1u, 1u, 1u, sizeof(in_buf));
    VSF_TEST_ASSERT_CTX(runner, __g_posted_urb != NULL);
    __pump_posted_urb();

    VSF_TEST_ASSERT_EQ_CTX(runner, __g_urb_sent_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_last_actual_len, (uint32_t)sizeof(in_buf));
    VSF_TEST_ASSERT_MEM_EQ_CTX(runner, __g_last_payload, expected, sizeof(expected));

    vk_usbip_usbd_reset(&dcd, &cfg);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_allocs, __g_heap_frees);
}

static void __case_snapshot_reuse_grow_and_oom(vsf_test_ctx_t *runner)
{
    vk_usbip_dcd_param_t param = { .port = 3240u };
    vk_usbip_dcd_t dcd;
    usb_dc_cfg_t cfg = { .evthandler = __test_usbd_evt, .param = NULL };
    __reset_test_env(&dcd, &param, &cfg);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_BULK, 64u));

    uint8_t buf[128];
    uint8_t expected[128];
    for (uint32_t i = 0u; i < 32u; i++) {
        buf[i] = (uint8_t)(0x20u + i);
    }
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, buf, 32u, false));
    uint32_t allocs_after_32 = __g_heap_allocs;
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 1u);
    __submit_cmd_urb(1u, 1u, 1u, 32u);
    __pump_posted_urb();

    /* Shrink to 16B reuses existing 32B snapshot without reallocation */
    for (uint32_t i = 0u; i < 16u; i++) {
        buf[i] = (uint8_t)(0x60u + i);
        expected[i] = buf[i];
    }
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, buf, 16u, false));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_allocs, allocs_after_32 + 2u);
    memset(buf, 0x55u, 16u);
    __submit_cmd_urb(2u, 1u, 1u, 16u);
    __pump_posted_urb();
    VSF_TEST_ASSERT_MEM_EQ_CTX(runner, __g_last_payload, expected, 16u);

    /* Grow to 128B frees 32B snapshot and allocates 128B */
    for (uint32_t i = 0u; i < 128u; i++) {
        buf[i] = (uint8_t)(0x80u ^ i);
        expected[i] = buf[i];
    }
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, buf, 128u, false));
    memset(buf, 0x00u, 128u);
    __submit_cmd_urb(3u, 1u, 1u, 64u);
    __pump_posted_urb();
    VSF_TEST_ASSERT_MEM_EQ_CTX(runner, __g_last_payload, expected, 64u);
    __submit_cmd_urb(4u, 1u, 1u, 64u);
    __pump_posted_urb();
    VSF_TEST_ASSERT_MEM_EQ_CTX(runner, __g_last_payload, expected + 64u, 64u);

    /* OOM on growth fails cleanly without leaking prior snapshot */
    __g_force_oom = true;
    VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, buf, 256u, false), VSF_ERR_FAIL);
    __g_force_oom = false;

    vk_usbip_usbd_fini(&dcd);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_allocs, __g_heap_frees);
}

static void __case_zero_len_and_null_safety(vsf_test_ctx_t *runner)
{
    vk_usbip_dcd_param_t param = { .port = 3240u };
    vk_usbip_dcd_t dcd;
    usb_dc_cfg_t cfg = { .evthandler = __test_usbd_evt, .param = NULL };
    __reset_test_env(&dcd, &param, &cfg);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_INTERRUPT, 64u));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_add(&dcd, 0x01u, USB_EP_TYPE_INTERRUPT, 64u));

    /* Zero-length EP0 IN (wLength=0) control transfer with NULL buffer */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_add(&dcd, 0x80u, USB_EP_TYPE_CONTROL, 64u));
    __submit_cmd_urb(9u, 1u, 0u, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_last_evt, USB_ON_SETUP);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x80u, NULL, 0u, true));
    vk_usbip_usbd_status_stage(&dcd, true);
    VSF_TEST_ASSERT_CTX(runner, __g_posted_urb != NULL);
    __pump_posted_urb();
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_last_actual_len, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0u);

    /* Zero-length IN transfer with NULL buffer neither allocates nor touches memcpy */
    uint32_t allocs_before = __g_heap_allocs;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, NULL, 0u, true));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_allocs, allocs_before);
    __submit_cmd_urb(10u, 1u, 1u, 0u);
    VSF_TEST_ASSERT_CTX(runner, __g_posted_urb != NULL);
    __pump_posted_urb();
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_last_actual_len, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_last_evt, USB_ON_IN);

    /* Zero-length OUT transfer with NULL buffer skips memcpy cleanly */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_recv(&dcd, 0x01u, NULL, 0u));
    __submit_cmd_urb(11u, 0u, 1u, 0u);
    VSF_TEST_ASSERT_CTX(runner, __g_posted_urb != NULL);
    __pump_posted_urb();
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_last_actual_len, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_last_evt, USB_ON_OUT);

    /* Non-zero IN transfer with NULL buffer is rejected cleanly */
    VSF_TEST_ASSERT_EQ_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, NULL, 16u, false), VSF_ERR_FAIL);

    vk_usbip_usbd_reset(&dcd, &cfg);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_allocs, __g_heap_frees);
}

static void __case_reset_and_fini_cleanup(vsf_test_ctx_t *runner)
{
    vk_usbip_dcd_param_t param = { .port = 3240u };
    vk_usbip_dcd_t dcd;
    usb_dc_cfg_t cfg = { .evthandler = __test_usbd_evt, .param = NULL };
    __reset_test_env(&dcd, &param, &cfg);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_INTERRUPT, 64u));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_add(&dcd, 0x82u, USB_EP_TYPE_BULK, 64u));

    uint8_t payload_a[16] = { 1, 2, 3, 4 };
    uint8_t payload_b[24] = { 5, 6, 7, 8 };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, payload_a, sizeof(payload_a), false));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x82u, payload_b, sizeof(payload_b), false));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 2u);

    vk_usbip_usbd_reset(&dcd, &cfg);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0u);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_INTERRUPT, 64u));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, payload_a, sizeof(payload_a), false));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 1u);

    vk_usbip_usbd_fini(&dcd);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_allocs, __g_heap_frees);
}

static void __vsf_test_usbip_dcd_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __case_in_snapshot_producer_overwrite(runner);
    } else if (case_idx == 1u) {
        __case_snapshot_reuse_grow_and_oom(runner);
    } else if (case_idx == 2u) {
        __case_zero_len_and_null_safety(runner);
    } else if (case_idx == 3u) {
        __case_reset_and_fini_cleanup(runner);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_usbip_dcd_unit = {
    .name       = "usbip_dcd_unit",
    .tags       = "unit,usb,usbd,usbip",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 4u,
    .run_fn     = __vsf_test_usbip_dcd_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_dcd_unit);
