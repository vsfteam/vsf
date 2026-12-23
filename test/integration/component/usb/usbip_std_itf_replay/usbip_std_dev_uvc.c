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

#define STD_UVC_VID         0x1209u
#define STD_UVC_PID         0x010Eu
#define STD_UVC_PROBE_SIZE  26u
#define STD_UVC_CS_PROBE    1u
#define STD_UVC_CS_COMMIT   2u
#define STD_UVC_ENTITY_PU   2u
#define STD_UVC_CS_PU_GAIN4 4u

/*============================ TYPES =========================================*/

typedef struct uvc_std_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[2];
    vk_usbd_uvc_t uvc;
    vk_usbd_uvc_entity_t entities[2];
    vk_usbd_uvc_control_t vs_controls[2];
    vk_usbd_uvc_control_t vc_controls[1];
    uint8_t probe_cur[STD_UVC_PROBE_SIZE];
    uint8_t probe_min[STD_UVC_PROBE_SIZE];
    uint8_t probe_max[STD_UVC_PROBE_SIZE];
    uint8_t probe_def[STD_UVC_PROBE_SIZE];
    uint8_t commit_cur[STD_UVC_PROBE_SIZE];
    uint8_t commit_min[STD_UVC_PROBE_SIZE];
    uint8_t commit_max[STD_UVC_PROBE_SIZE];
    uint8_t commit_def[STD_UVC_PROBE_SIZE];
    uint32_t start_count;
    uint32_t stop_count;
    uint32_t on_set_count;
    uint8_t last_arg;
} uvc_std_state_t;

/*============================ PROTOTYPES ====================================*/

static void __uvc_on_ctrl_set(vk_usbd_uvc_control_t *control);
static void __uvc_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static bool __uvc_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __uvc_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __uvc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __uvc_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0xEFu, 0x02u, 0x01u, 0x40u,
    USB_DESC_WORD(STD_UVC_VID), USB_DESC_WORD(STD_UVC_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __uvc_cfg_desc[147] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG, USB_DESC_WORD(147u), 2u, 1u, 0u, 0x80u, 50u,
    8u, USB_DT_INTERFACE_ASSOCIATION, 0u, 2u, 0x0Eu, 0x03u, 0x00u, 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 0u, 0x0Eu, 0x01u, 0x00u, 0u,
    13u, 0x24u, 0x01u, 0x10u, 0x01u, USB_DESC_WORD(41u), 0x00u, 0xE1u, 0xF5u, 0x05u, 1u, 1u,
    8u, 0x24u, 0x02u, 1u, 0x00u, 0x02u, 0u, 0u,
    11u, 0x24u, 0x05u, STD_UVC_ENTITY_PU, 1u, 0u, 0u, 2u, 0x01u, 0x00u, 0u,
    9u, 0x24u, 0x03u, 3u, 0x01u, 0x01u, 0u, STD_UVC_ENTITY_PU, 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1u, 0u, 0u, 0x0Eu, 0x02u, 0x00u, 0u,
    14u, 0x24u, 0x01u, 1u, USB_DESC_WORD(55u), 0x81u, 0u, 3u, 0u, 0u, 0u, 1u, 0u,
    11u, 0x24u, 0x06u, 1u, 1u, 1u, 1u, 0u, 0u, 0u, 0u,
    30u, 0x24u, 0x07u, 1u, 0x00u, USB_DESC_WORD(320u), USB_DESC_WORD(240u),
    0x00u, 0x00u, 0x09u, 0x00u, 0x00u, 0x00u, 0x12u, 0x00u,
    0x00u, 0x58u, 0x02u, 0x00u, 0x15u, 0x16u, 0x05u, 0x00u,
    1u, 0x15u, 0x16u, 0x05u, 0x00u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1u, 1u, 1u, 0x0Eu, 0x02u, 0x00u, 0u,
    7u, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_ISOC | USB_ENDPOINT_SYNC_ASYNC, USB_DESC_WORD(128u), 1u,
};

static const vk_usbd_desc_t __uvc_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__uvc_dev_desc, sizeof(__uvc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __uvc_cfg_desc, sizeof(__uvc_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static uvc_std_state_t __s_uvc;

static const vk_usbd_uvc_control_info_t __uvc_probe_info = {
    .selector   = STD_UVC_CS_PROBE,
    .size       = STD_UVC_PROBE_SIZE,
    .min.buffer = __s_uvc.probe_min,
    .max.buffer = __s_uvc.probe_max,
    .def.buffer = __s_uvc.probe_def,
    .on_set     = __uvc_on_ctrl_set,
};

static const vk_usbd_uvc_control_info_t __uvc_commit_info = {
    .selector   = STD_UVC_CS_COMMIT,
    .size       = STD_UVC_PROBE_SIZE,
    .min.buffer = __s_uvc.commit_min,
    .max.buffer = __s_uvc.commit_max,
    .def.buffer = __s_uvc.commit_def,
    .on_set     = __uvc_on_ctrl_set,
};

static const vk_usbd_uvc_control_info_t __uvc_pu_gain4_info = {
    .selector   = STD_UVC_CS_PU_GAIN4,
    .size       = 4u,
    .min.uval32 = 0u,
    .max.uval32 = 100u,
    .def.uval32 = 50u,
    .on_set     = __uvc_on_ctrl_set,
};

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_std_uvc = {
    .name       = "usb.integ.usbip_std_uvc",
    .tags       = "integration,usb,uvc",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __uvc_setup,
    .run_fn     = __uvc_run,
    .teardown   = __uvc_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_std_uvc);

/*============================ IMPLEMENTATION ================================*/

static void __uvc_fill_vs_ctrl(uint8_t *buf, uint8_t fmt, uint8_t frame, uint32_t interval)
{
    memset(buf, 0, STD_UVC_PROBE_SIZE);
    buf[2] = fmt;
    buf[3] = frame;
    usbip_e2e_put_le32(&buf[4], interval);
    usbip_e2e_put_le32(&buf[18], 320u * 240u * 2u);
    usbip_e2e_put_le32(&buf[22], 128u);
}

static void __uvc_on_ctrl_set(vk_usbd_uvc_control_t *control)
{
    VSF_UNUSED_PARAM(control);
    __s_uvc.on_set_count++;
}

void vsf_usbd_uvc_start_stream(vk_usbd_uvc_t *uvc, uint_fast8_t ifs)
{
    VSF_UNUSED_PARAM(uvc);
    __s_uvc.start_count++;
    __s_uvc.last_arg = (uint8_t)ifs;
}

void vsf_usbd_uvc_stop_stream(vk_usbd_uvc_t *uvc, uint_fast8_t ifs)
{
    VSF_UNUSED_PARAM(uvc);
    __s_uvc.stop_count++;
    __s_uvc.last_arg = (uint8_t)ifs;
}

static void __uvc_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    uvc_std_state_t *st = user_ctx;

    __uvc_fill_vs_ctrl(st->probe_min, 1u, 1u, 333333u);
    __uvc_fill_vs_ctrl(st->probe_max, 1u, 2u, 666666u);
    __uvc_fill_vs_ctrl(st->probe_def, 1u, 1u, 333333u);
    __uvc_fill_vs_ctrl(st->probe_cur, 1u, 1u, 333333u);
    __uvc_fill_vs_ctrl(st->commit_min, 1u, 1u, 333333u);
    __uvc_fill_vs_ctrl(st->commit_max, 1u, 2u, 666666u);
    __uvc_fill_vs_ctrl(st->commit_def, 1u, 1u, 333333u);
    __uvc_fill_vs_ctrl(st->commit_cur, 1u, 1u, 333333u);

    st->vs_controls[0] = (vk_usbd_uvc_control_t){ .info = &__uvc_probe_info, .cur.buffer = st->probe_cur };
    st->vs_controls[1] = (vk_usbd_uvc_control_t){ .info = &__uvc_commit_info, .cur.buffer = st->commit_cur };
    st->vc_controls[0] = (vk_usbd_uvc_control_t){ .info = &__uvc_pu_gain4_info, .cur.uval32 = 0x12345678u };
    st->entities[0] = (vk_usbd_uvc_entity_t){ .id = 0u, .control_num = 2u, .control = st->vs_controls };
    st->entities[1] = (vk_usbd_uvc_entity_t){ .id = STD_UVC_ENTITY_PU, .control_num = 1u, .control = st->vc_controls };

    st->uvc.ep_in = 1u;
    st->uvc.entity_num = 2u;
    st->uvc.entity = st->entities;

    st->cfg.num_of_ifs = 2u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_uvc_control_class;
    st->ifs[0].class_param = &st->uvc;
    st->ifs[1].class_op = &vk_usbd_uvc_stream_class;
    st->ifs[1].class_param = &st->uvc;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__uvc_std_desc);
    dev->desc = (vk_usbd_desc_t *)__uvc_std_desc;
    dev->config = &st->cfg;
}

bool usbip_std_dev_start(usbip_e2e_t **out_e2e)
{
    memset(&__s_uvc, 0, sizeof(__s_uvc));
    usbip_e2e_cfg_t cfg = {
        .vid               = STD_UVC_VID,
        .pid               = STD_UVC_PID,
        .expected_if_count = 2u,
        .expected_if_class = 0x0Eu,
        .user_ctx          = &__s_uvc,
        .on_init           = __uvc_on_init,
    };
    if (!usbip_e2e_start(&__s_uvc.e2e, &cfg)) {
        return false;
    }
    *out_e2e = &__s_uvc.e2e;
    return true;
}

void usbip_std_dev_stop(void)
{
    usbip_e2e_stop(&__s_uvc.e2e);
}

void usbip_std_dev_handle_cmd(const char *line)
{
    if (strcmp(line, "STATE") == 0) {
        printf("STATE start=%u stop=%u on_set=%u last_arg=%u\n",
               __s_uvc.start_count, __s_uvc.stop_count, __s_uvc.on_set_count, (unsigned)__s_uvc.last_arg);
    } else {
        printf("ERR unknown_cmd\n");
    }
}

static bool __uvc_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_t *e2e = NULL;
    return usbip_std_dev_start(&e2e);
}

static void __uvc_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_std_dev_stop();
}

static void __uvc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_uvc.e2e;
    usbip_e2e_desc_summary_t sum;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));

    usbip_e2e_urb_rep_t rep;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x81u, 0x0100u, 1u, STD_UVC_PROBE_SIZE, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.actual_length, STD_UVC_PROBE_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[3], 1u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x85u, 0x0100u, 1u, 2u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le16(rep.data), STD_UVC_PROBE_SIZE);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x81u, 0x0200u, 1u, STD_UVC_PROBE_SIZE, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usbip_e2e_get_le32(&rep.data[4]), 333333u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x84u, 0x0100u, 1u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x86u, 0x0100u, 1u, 1u, NULL, &rep));
    VSF_TEST_ASSERT_NE_CTX(ctx, rep.status, 0);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x01u, USB_REQ_SET_INTERFACE, 1u, 1u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_uvc.start_count, 1u);
}
