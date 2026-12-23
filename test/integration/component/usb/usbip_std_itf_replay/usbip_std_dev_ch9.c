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

/*============================ INCLUDES ======================================*/

#define __VSF_USBD_CLASS_INHERIT__

#include "usbip_std_main.h"

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define STD_CH9_VID 0x1209u
#define STD_CH9_PID 0x0101u

/*============================ TYPES =========================================*/

typedef struct ch9_std_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[2];
    uint32_t ifs_init_count[2];
    uint32_t ifs_fini_count[2];
    uint32_t set_ifs_count;
} ch9_std_state_t;

/*============================ PROTOTYPES ====================================*/

static vsf_err_t __ch9_ifs_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __ch9_ifs_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __ch9_ifs_req_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static void __ch9_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static bool __ch9_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __ch9_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __ch9_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vk_usbd_class_op_t __ch9_dummy_class = {
    .init            = __ch9_ifs_init,
    .fini            = __ch9_ifs_fini,
    .request_prepare = __ch9_ifs_req_prepare,
};

static const uint8_t __ch9_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(STD_CH9_VID), USB_DESC_WORD(STD_CH9_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __ch9_cfg_desc[59] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG, USB_DESC_WORD(59u), 2u, 1u, 0u, 0x80u, 50u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 1u, 0xFFu, 0x00u, 0x00u, 0u,
    USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_BULK, USB_DESC_WORD(64u), 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 1u, 0u, 0xFFu, 0x00u, 0x00u, 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1u, 0u, 1u, 0xFFu, 0x00u, 0x00u, 0u,
    USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x02u, USB_ENDPOINT_XFER_BULK, USB_DESC_WORD(64u), 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1u, 1u, 0u, 0xFFu, 0x00u, 0x00u, 0u,
};

static const vk_usbd_desc_t __ch9_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__ch9_dev_desc, sizeof(__ch9_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __ch9_cfg_desc, sizeof(__ch9_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static ch9_std_state_t __s_ch9;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_std_ch9 = {
    .name       = "usb.integ.usbip_std_ch9",
    .tags       = "integration,usb,ch9",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __ch9_setup,
    .run_fn     = __ch9_run,
    .teardown   = __ch9_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_std_ch9);

/*============================ IMPLEMENTATION ================================*/

static vsf_err_t __ch9_ifs_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    uint_fast8_t idx = vk_usbd_get_ifs_no(dev, ifs);
    if (idx < 2u) {
        __s_ch9.ifs_init_count[idx]++;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __ch9_ifs_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    uint_fast8_t idx = vk_usbd_get_ifs_no(dev, ifs);
    if (idx < 2u) {
        __s_ch9.ifs_fini_count[idx]++;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __ch9_ifs_req_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    VSF_UNUSED_PARAM(ifs);
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    if ((req->bRequestType == 0x01u) && (req->bRequest == USB_REQ_SET_INTERFACE)) {
        __s_ch9.set_ifs_count++;
    }
    return VSF_ERR_NONE;
}

static void __ch9_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    ch9_std_state_t *st = user_ctx;

    st->cfg.num_of_ifs = 2u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &__ch9_dummy_class;
    st->ifs[1].class_op = &__ch9_dummy_class;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__ch9_std_desc);
    dev->desc = (vk_usbd_desc_t *)__ch9_std_desc;
    dev->config = &st->cfg;
}

bool usbip_std_dev_start(usbip_e2e_t **out_e2e)
{
    memset(&__s_ch9, 0, sizeof(__s_ch9));
    usbip_e2e_cfg_t cfg = {
        .vid               = STD_CH9_VID,
        .pid               = STD_CH9_PID,
        .expected_if_count = 2u,
        .expected_if_class = 0xFFu,
        .user_ctx          = &__s_ch9,
        .on_init           = __ch9_on_init,
    };
    if (!usbip_e2e_start(&__s_ch9.e2e, &cfg)) {
        return false;
    }
    *out_e2e = &__s_ch9.e2e;
    return true;
}

void usbip_std_dev_stop(void)
{
    usbip_e2e_stop(&__s_ch9.e2e);
}

void usbip_std_dev_handle_cmd(const char *line)
{
    if (strcmp(line, "STATE") == 0) {
        printf("STATE init0=%u init1=%u fini0=%u fini1=%u set_ifs=%u\n",
               __s_ch9.ifs_init_count[0], __s_ch9.ifs_init_count[1],
               __s_ch9.ifs_fini_count[0], __s_ch9.ifs_fini_count[1],
               __s_ch9.set_ifs_count);
    } else {
        printf("ERR unknown_cmd\n");
    }
}

static bool __ch9_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_t *e2e = NULL;
    return usbip_std_dev_start(&e2e);
}

static void __ch9_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_std_dev_stop();
}

static void __ch9_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_ch9.e2e;
    usbip_e2e_desc_summary_t sum;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));

    usbip_e2e_urb_rep_t rep;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x80u, USB_REQ_GET_DESCRIPTOR, 0x0100u, 0u, 8u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, 8u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x80u, USB_REQ_GET_CONFIGURATION, 0u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], 1u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x01u, USB_REQ_SET_INTERFACE, 1u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x81u, USB_REQ_GET_INTERFACE, 0u, 0u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], 1u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x02u, USB_REQ_CLEAR_FEATURE, USB_ENDPOINT_HALT, 0x81u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x80u, 0x7Fu, 0u, 0u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
}
