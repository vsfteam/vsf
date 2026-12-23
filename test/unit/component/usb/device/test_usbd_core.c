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

#define __VSF_USBD_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"

#include <string.h>

#define CORE_EP_IN      (USB_DIR_IN | 1)
#define CORE_EP_OUT     (USB_DIR_OUT | 2)
#define CORE_CFG_LEN    (USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE * 2 + USB_DT_ENDPOINT_SIZE * 2)

typedef struct core_class_ctx_t {
    bool     fail_init;
    bool     fail_set_alt;
    uint8_t  reject_alt_val;
    uint32_t init_cnt;
    uint32_t fini_cnt;
    uint32_t req_prep_cnt;
    uint32_t req_proc_cnt;
    uint8_t  last_alt_on_proc;
    bool     reject_status_query;
} core_class_ctx_t;

static vsf_err_t __mock_class_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    core_class_ctx_t *ctx = ifs->class_param;
    ctx->init_cnt++;
    return ctx->fail_init ? VSF_ERR_FAIL : VSF_ERR_NONE;
}

static vsf_err_t __mock_class_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    core_class_ctx_t *ctx = ifs->class_param;
    ctx->fini_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_class_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    core_class_ctx_t *ctx = ifs->class_param;
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    ctx->req_prep_cnt++;
    if (    (req->bRequest == USB_REQ_SET_INTERFACE)
        &&  ctx->fail_set_alt
        &&  (req->wValue == ctx->reject_alt_val)) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_class_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    core_class_ctx_t *ctx = ifs->class_param;
    ctx->req_proc_cnt++;
    ctx->last_alt_on_proc = vk_usbd_get_alternate_setting(ifs);
    return VSF_ERR_NONE;
}

static const vk_usbd_class_op_t __mock_class_op = {
    .init            = __mock_class_init,
    .fini            = __mock_class_fini,
    .request_prepare = __mock_class_prepare,
    .request_process = __mock_class_process,
};

static const uint8_t __core_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0200, 0x00, 0x00, 0x00, 64, 0x1234, 0x567B, 0x0100, 0, 0, 0, 1)
};

static const uint8_t __core_cfg_desc[CORE_CFG_LEN] = {
    USB_DESC_CFG(CORE_CFG_LEN, 1, 1, 0, USB_CONFIG_ATT_ONE, 50)
    /* Interface 0 Alt 0 (no EPs) */
    USB_DESC_IFS(0, 0, 0, 0xFF, 0x00, 0x00, 0)
    /* Interface 0 Alt 1 (with IN EP1 & OUT EP2) */
    USB_DESC_IFS(0, 1, 2, 0xFF, 0x00, 0x00, 0)
    USB_DESC_EP(CORE_EP_IN, USB_EP_TYPE_BULK, 64, 0)
    USB_DESC_EP(CORE_EP_OUT, USB_EP_TYPE_ISO, 64, 1)
};

static vk_usbd_desc_t __core_descs[] = {
    VSF_USBD_DESC_DEVICE(__core_dev_desc, sizeof(__core_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __core_cfg_desc, sizeof(__core_cfg_desc)),
};

typedef struct core_fixture_t {
    core_class_ctx_t cls;
    vk_usbd_ifs_t    ifs[1];
    vk_usbd_cfg_t    cfg[1];
    vk_usbd_dev_t    dev;
} core_fixture_t;

static vsf_err_t __core_user_cb(vk_usbd_dev_t *dev, usb_evt_t evt, void *param, void *ctx)
{
    (void)dev;
    (void)param;
    core_class_ctx_t *c = ctx;
    if ((evt == (usb_evt_t)USB_ON_STATUS_QUERY) && c->reject_status_query) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

static void __setup_core_device(core_fixture_t *f)
{
    usbd_unit_mock_reset();
    memset(f, 0, sizeof(*f));

    f->ifs[0].class_op = &__mock_class_op;
    f->ifs[0].class_param = &f->cls;
    f->cfg[0].num_of_ifs = 1;
    f->cfg[0].ifs = f->ifs;

    f->dev.speed = USB_DC_SPEED_FULL;
    f->dev.num_of_config = 1;
    f->dev.num_of_desc = dimof(__core_descs);
    f->dev.desc = __core_descs;
    f->dev.config = f->cfg;
    f->dev.drv = &usbd_unit_mock_dcd;

    usbd_unit_mock_set_user_cb(__core_user_cb, &f->cls);
    vk_usbd_init(&f->dev);
    vk_usbd_connect(&f->dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();
}

static void __configure_core(core_fixture_t *f)
{
    struct usb_ctrlrequest_t set_cfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_cfg, NULL, 0) == VSF_ERR_NONE);
    CHECK(vk_usbd_is_configured(&f->dev));
    CHECK(vk_usbd_get_configuration(&f->dev) == 1u);
}

static void __test_core_control_request_validation(void)
{
    core_fixture_t f;
    __setup_core_device(&f);

    /* Unconfigured GET_CONFIGURATION -> 0 */
    uint8_t cfg_val = 0xFF;
    uint32_t got = 0;
    struct usb_ctrlrequest_t get_cfg = {
        .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_GET_CONFIGURATION,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 1,
    };
    CHECK(usbd_unit_ctrl_in(&get_cfg, &cfg_val, 1, &got) == VSF_ERR_NONE);
    CHECK(got == 1u);
    CHECK(cfg_val == 0u);

    /* GET_CONFIGURATION invalid wLength != 1 -> stall */
    get_cfg.wLength = 2;
    CHECK(usbd_unit_ctrl_in(&get_cfg, &cfg_val, 1, &got) == VSF_ERR_FAIL);

    /* SET_ADDRESS validation: wValue > 127, wLength != 0, wIndex != 0, wrong direction -> stall */
    struct usb_ctrlrequest_t set_addr = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_ADDRESS,
        .wValue = 128,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_addr, NULL, 0) == VSF_ERR_FAIL);
    set_addr.wValue = 5;
    set_addr.wIndex = 1;
    CHECK(usbd_unit_ctrl_out(&set_addr, NULL, 0) == VSF_ERR_FAIL);
    set_addr.wIndex = 0;
    set_addr.wLength = 1;
    CHECK(usbd_unit_ctrl_out(&set_addr, (const uint8_t *)"x", 1) == VSF_ERR_FAIL);
    set_addr.wLength = 0;
    set_addr.bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE;
    CHECK(usbd_unit_ctrl_out(&set_addr, NULL, 0) == VSF_ERR_FAIL);

    /* Valid SET_ADDRESS(7) while unconfigured */
    set_addr.bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE;
    set_addr.wValue = 7;
    CHECK(usbd_unit_ctrl_out(&set_addr, NULL, 0) == VSF_ERR_NONE);
    CHECK(g_usbd_dcd.address == 7u);

    /* GET_INTERFACE / SET_INTERFACE rejected when unconfigured */
    uint8_t alt = 0xFF;
    struct usb_ctrlrequest_t get_ifs = {
        .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest = USB_REQ_GET_INTERFACE,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 1,
    };
    CHECK(usbd_unit_ctrl_in(&get_ifs, &alt, 1, &got) == VSF_ERR_FAIL);

    struct usb_ctrlrequest_t set_ifs = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest = USB_REQ_SET_INTERFACE,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_ifs, NULL, 0) == VSF_ERR_FAIL);

    /* Failed SET_CONFIGURATION(1) rolls back state and does not configure */
    f.cls.fail_init = true;
    struct usb_ctrlrequest_t set_cfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_cfg, NULL, 0) == VSF_ERR_FAIL);
    CHECK(!vk_usbd_is_configured(&f.dev));
    CHECK(vk_usbd_get_configuration(&f.dev) == 0u);
    CHECK(f.cls.init_cnt == 1u);

    /* Succeed SET_CONFIGURATION(1) */
    f.cls.fail_init = false;
    __configure_core(&f);

    /* SET_ADDRESS rejected once configured */
    CHECK(usbd_unit_ctrl_out(&set_addr, NULL, 0) == VSF_ERR_FAIL);

    /* Out-of-bounds interface wIndex >= num_of_ifs -> stall */
    get_ifs.wIndex = 1;
    CHECK(usbd_unit_ctrl_in(&get_ifs, &alt, 1, &got) == VSF_ERR_FAIL);
    set_ifs.wIndex = 1;
    CHECK(usbd_unit_ctrl_out(&set_ifs, NULL, 0) == VSF_ERR_FAIL);

    /* SET_INTERFACE with non-existent alternate setting 2 -> stall */
    set_ifs.wIndex = 0;
    set_ifs.wValue = 2;
    CHECK(usbd_unit_ctrl_out(&set_ifs, NULL, 0) == VSF_ERR_FAIL);
    CHECK(vk_usbd_get_alternate_setting(&f.ifs[0]) == 0u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] core_control_request_validation\n");
}

static void __test_core_set_interface_alt_rollback(void)
{
    core_fixture_t f;
    __setup_core_device(&f);
    __configure_core(&f);

    /* Move alt 0 -> 1 cleanly */
    struct usb_ctrlrequest_t set_alt1 = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest = USB_REQ_SET_INTERFACE,
        .wValue = 1,
        .wIndex = 0,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_alt1, NULL, 0) == VSF_ERR_NONE);
    CHECK(vk_usbd_get_alternate_setting(&f.ifs[0]) == 1u);
    CHECK(f.cls.req_proc_cnt == 1u);
    CHECK(f.cls.last_alt_on_proc == 1u);

    /* Case 1: class request_prepare rejects alt 0 -> immediate rollback to 1 */
    f.cls.fail_set_alt = true;
    f.cls.reject_alt_val = 0;
    struct usb_ctrlrequest_t set_alt0 = set_alt1;
    set_alt0.wValue = 0;
    CHECK(usbd_unit_ctrl_out(&set_alt0, NULL, 0) == VSF_ERR_FAIL);
    CHECK(vk_usbd_get_alternate_setting(&f.ifs[0]) == 1u);
    CHECK(f.cls.req_proc_cnt == 1u);
    f.cls.fail_set_alt = false;

    /* Case 2: USB_ON_STATUS_QUERY fails during SET_INTERFACE(0) -> rollback to 1 */
    f.cls.reject_status_query = true;
    CHECK(usbd_unit_ctrl_out(&set_alt0, NULL, 0) == VSF_ERR_FAIL);
    CHECK(vk_usbd_get_alternate_setting(&f.ifs[0]) == 1u);
    CHECK(f.cls.req_proc_cnt == 1u);
    f.cls.reject_status_query = false;

    /* Case 3: New SETUP aborts pending SET_INTERFACE(0) before STATUS -> rollback to 1 */
    usbd_unit_send_setup(&set_alt0);
    struct usb_ctrlrequest_t get_ifs = {
        .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest = USB_REQ_GET_INTERFACE,
        .wValue = 0,
        .wIndex = 0,
        .wLength = 1,
    };
    uint8_t alt = 0xFF;
    uint32_t got = 0;
    CHECK(usbd_unit_ctrl_in(&get_ifs, &alt, 1, &got) == VSF_ERR_NONE);
    CHECK(alt == 1u);
    CHECK(vk_usbd_get_alternate_setting(&f.ifs[0]) == 1u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] core_set_interface_alt_rollback\n");
}

static void __test_core_endpoint_get_status_and_clear_halt(void)
{
    core_fixture_t f;
    __setup_core_device(&f);
    __configure_core(&f);

    uint8_t st[2] = { 0xFF, 0xFF };
    uint32_t got = 0;

    /* GET_STATUS(Endpoint) with USB_DIR_IN on IN bulk EP and OUT ISO EP */
    struct usb_ctrlrequest_t ep_status = {
        .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT,
        .bRequest = USB_REQ_GET_STATUS,
        .wValue = 0,
        .wIndex = CORE_EP_IN,
        .wLength = 2,
    };
    CHECK(usbd_unit_ctrl_in(&ep_status, st, sizeof(st), &got) == VSF_ERR_NONE);
    CHECK(got == 2u);
    CHECK((st[0] == 0u) && (st[1] == 0u));

    /* Stall ISO OUT EP -> GET_STATUS reports {1, 0} */
    vk_usbd_ep_stall(&f.dev, CORE_EP_OUT);
    ep_status.wIndex = CORE_EP_OUT;
    CHECK(usbd_unit_ctrl_in(&ep_status, st, sizeof(st), &got) == VSF_ERR_NONE);
    CHECK(got == 2u);
    CHECK((st[0] == 1u) && (st[1] == 0u));

    /* GET_STATUS with wrong direction (OUT) must fail */
    ep_status.bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT;
    CHECK(usbd_unit_ctrl_out(&ep_status, NULL, 0) == VSF_ERR_FAIL);

    /* CLEAR_FEATURE(ENDPOINT_HALT) on unmapped EP (0x85) stalls cleanly without assert */
    struct usb_ctrlrequest_t clr_halt = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT,
        .bRequest = USB_REQ_CLEAR_FEATURE,
        .wValue = USB_ENDPOINT_HALT,
        .wIndex = 0x85,
        .wLength = 0,
    };
    CHECK(usbd_unit_ctrl_out(&clr_halt, NULL, 0) == VSF_ERR_FAIL);

    /* CLEAR_FEATURE(ENDPOINT_HALT) on mapped CORE_EP_OUT clears stall */
    clr_halt.wIndex = CORE_EP_OUT;
    CHECK(usbd_unit_ctrl_out(&clr_halt, NULL, 0) == VSF_ERR_NONE);
    CHECK(!g_usbd_dcd.out_ep[2].stalled);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] core_endpoint_get_status_and_clear_halt\n");
}

static void __test_core_teardown_and_unarmed_ep(void)
{
    core_fixture_t f;
    __setup_core_device(&f);
    __configure_core(&f);

    /* Suspend/Resume getters */
    usbd_unit_send_suspend();
    CHECK(vk_usbd_is_suspended(&f.dev));
    usbd_unit_send_resume();
    CHECK(!vk_usbd_is_suspended(&f.dev));

    /* Queue non-EP0 transfers on EP1 IN and EP2 OUT */
    uint8_t in_buf[16] = { 1, 2, 3 };
    uint8_t out_buf[16] = { 0 };
    vk_usbd_trans_t tx_trans = {
        .ep = CORE_EP_IN,
        .feature = USB_DC_FEATURE_TRANSFER,
        .use_as__vsf_mem_t = { .buffer = in_buf, .size = sizeof(in_buf) },
    };
    vk_usbd_trans_t rx_trans = {
        .ep = CORE_EP_OUT,
        .feature = USB_DC_FEATURE_TRANSFER,
        .use_as__vsf_mem_t = { .buffer = out_buf, .size = sizeof(out_buf) },
    };
    CHECK(vk_usbd_ep_send(&f.dev, &tx_trans) == VSF_ERR_NONE);
    CHECK(vk_usbd_ep_recv(&f.dev, &rx_trans) == VSF_ERR_NONE);

    /* Detach tears down configuration, resets alternate_setting, and clears non-EP0 transfers */
    usbd_unit_send_suspend();
    CHECK(vk_usbd_is_suspended(&f.dev));
    usbd_unit_send_detach();
    CHECK(!vk_usbd_is_configured(&f.dev));
    CHECK(!vk_usbd_is_suspended(&f.dev));
    CHECK(vk_usbd_get_configuration(&f.dev) == 0u);
    CHECK(vk_usbd_get_alternate_setting(&f.ifs[0]) == 0u);
    CHECK(f.cls.fini_cnt == 1u);

    /* Completions on unarmed non-EP0 endpoints after teardown stall gracefully instead of asserting */
    usbd_unit_send_ep_in_done(CORE_EP_IN);
    CHECK(g_usbd_dcd.in_ep[1].stalled);
    usbd_unit_send_ep_out(CORE_EP_OUT, out_buf, 8);
    CHECK(g_usbd_dcd.out_ep[2].stalled);

    /* vk_usbd_fini + re-init lifecycle */
    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    CHECK(g_usbd_dcd.fini_cnt == 1u);
    CHECK(g_usbd_dcd.evt_fini_cnt == 1u);

    vk_usbd_init(&f.dev);
    vk_usbd_connect(&f.dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();
    __configure_core(&f);
    CHECK(f.cls.init_cnt == 2u);

    vk_usbd_fini(&f.dev);
    usbd_unit_host_pump();
    printf("[PASS] core_teardown_and_unarmed_ep\n");
}

int main(void)
{
    __test_core_control_request_validation();
    __test_core_set_interface_alt_rollback();
    __test_core_endpoint_get_status_and_clear_halt();
    __test_core_teardown_and_unarmed_ep();
    printf("ALL VSF USBD CORE UNIT TESTS PASSED\n");
    return 0;
}
