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
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__

#include "usbip_std_main.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define STD_UAC_VID       0x1209u
#define STD_UAC_PID       0x0104u
#define STD_UAC_PKT_SIZE  192u
#define STD_UAC_ENTITY_FU 2u
#define STD_UAC_CS_MUTE   1u
#define STD_UAC_CS_VOLUME 2u

/*============================ TYPES =========================================*/

typedef struct uac_std_state_t {
    usbip_e2e_t e2e;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[2];
    vk_usbd_uac_ac_t ac;
    vk_usbd_uac_as_t as;
    vk_usbd_uac_entity_t entities[1];
    vk_usbd_uac_control_t controls[2];
    vsf_fifo_stream_t stream;
    uint8_t stream_buf[STD_UAC_PKT_SIZE * 8u];
    uint32_t start_count;
    uint32_t stop_count;
    uint32_t ctrl_set_count;
} uac_std_state_t;

/*============================ PROTOTYPES ====================================*/

static void __uac_on_ctrl_set(vk_usbd_uac_control_t *control);
static void __uac_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
static bool __uac_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __uac_teardown(vsf_test_ctx_t *ctx, const void *inst);
static void __uac_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t __uac_dev_desc[18] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x40u,
    USB_DESC_WORD(STD_UAC_VID), USB_DESC_WORD(STD_UAC_PID), USB_DESC_WORD(0x0100u),
    1u, 2u, 0u, 1u,
};

static const uint8_t __uac_cfg_desc[] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG, USB_DESC_WORD(109u), 2u, 1u, 0u, 0x80u, 50u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 0u, 0x01u, 0x01u, 0x00u, 0u,
    9u, 0x24u, 0x01u, 0x00u, 0x01u, 39u, 0x00u, 1u, 1u,
    12u, 0x24u, 0x02u, 1u, 0x01u, 0x01u, 0u, 2u, 0x03u, 0x00u, 0u, 0u,
    9u, 0x24u, 0x06u, STD_UAC_ENTITY_FU, 1u, 1u, 0x03u, 0x00u, 0u,
    9u, 0x24u, 0x03u, 3u, 0x01u, 0x03u, 0u, STD_UAC_ENTITY_FU, 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1u, 0u, 0u, 0x01u, 0x02u, 0x00u, 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1u, 1u, 1u, 0x01u, 0x02u, 0x00u, 0u,
    7u, 0x24u, 0x01u, 1u, 1u, 0x01u, 0x00u,
    11u, 0x24u, 0x02u, 1u, 2u, 2u, 16u, 1u, 0x80u, 0xBBu, 0x00u,
    9u, USB_DT_ENDPOINT, 0x01u, 0x09u, USB_DESC_WORD(STD_UAC_PKT_SIZE), 1u, 0u, 0u,
    7u, 0x25u, 0x01u, 0x00u, 0u, 0u, 0u,
};

static const vk_usbd_desc_t __uac_std_desc[] = {
    VSF_USBD_DESC_DEVICE(__uac_dev_desc, sizeof(__uac_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __uac_cfg_desc, sizeof(__uac_cfg_desc)),
    VSF_USBD_DESC_STRING(0, 0, usbip_e2e_std_lanid, sizeof(usbip_e2e_std_lanid)),
    VSF_USBD_DESC_STRING(0x0409, 1, usbip_e2e_std_vendor, sizeof(usbip_e2e_std_vendor)),
    VSF_USBD_DESC_STRING(0x0409, 2, usbip_e2e_std_product, sizeof(usbip_e2e_std_product)),
};

static const vk_usbd_uac_control_info_t __uac_mute_info = {
    .selector = STD_UAC_CS_MUTE, .channel = 0u, .size = 1u, .on_set = __uac_on_ctrl_set,
    .min.uval8 = 0u, .max.uval8 = 1u, .res.uval8 = 1u,
};

static const vk_usbd_uac_control_info_t __uac_vol_info = {
    .selector = STD_UAC_CS_VOLUME, .channel = 0u, .size = 2u, .on_set = __uac_on_ctrl_set,
    .min.sval16 = -6400, .max.sval16 = 0, .res.uval16 = 256u,
};

static uac_std_state_t __s_uac;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_usbip_std_uac = {
    .name       = "usb.integ.usbip_std_uac",
    .tags       = "integration,usb,uac",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .setup      = __uac_setup,
    .run_fn     = __uac_run,
    .teardown   = __uac_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_std_uac);

/*============================ IMPLEMENTATION ================================*/

static void __uac_on_ctrl_set(vk_usbd_uac_control_t *control)
{
    VSF_UNUSED_PARAM(control);
    __s_uac.ctrl_set_count++;
}

void vsf_usbd_uac_start_stream(vk_usbd_uac_as_t *uac_as, uint_fast8_t ifs)
{
    VSF_UNUSED_PARAM(uac_as);
    VSF_UNUSED_PARAM(ifs);
    __s_uac.start_count++;
}

void vsf_usbd_uac_stop_stream(vk_usbd_uac_as_t *uac_as, uint_fast8_t ifs)
{
    VSF_UNUSED_PARAM(uac_as);
    VSF_UNUSED_PARAM(ifs);
    __s_uac.stop_count++;
}

static void __uac_on_init(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx)
{
    VSF_UNUSED_PARAM(e2e);
    uac_std_state_t *st = user_ctx;

    st->stream.op = &vsf_fifo_stream_op;
    st->stream.buffer = st->stream_buf;
    st->stream.size = sizeof(st->stream_buf);
    (void)vsf_stream_init(&st->stream.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&st->stream.use_as__vsf_stream_t);

    st->controls[0] = (vk_usbd_uac_control_t){ .info = &__uac_mute_info, .cur.uval8 = 0u };
    st->controls[1] = (vk_usbd_uac_control_t){ .info = &__uac_vol_info, .cur.sval16 = -512 };
    st->entities[0] = (vk_usbd_uac_entity_t){
        .id = STD_UAC_ENTITY_FU, .control_num = 2u, .control = st->controls,
    };
    st->ac.entity_num = 1u;
    st->ac.stream_num = 1u;
    st->ac.entity = st->entities;

    st->as.ep = 1u;
    st->as.packet_size = STD_UAC_PKT_SIZE;
    st->as.stream = &st->stream.use_as__vsf_stream_t;
    st->as.uac_ac = &st->ac;

    st->cfg.num_of_ifs = 2u;
    st->cfg.ifs = st->ifs;
    st->ifs[0].class_op = &vk_usbd_uac_control_class;
    st->ifs[0].class_param = &st->ac;
    st->ifs[1].class_op = &vk_usbd_uac_stream_class;
    st->ifs[1].class_param = &st->as;

    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->num_of_desc = dimof(__uac_std_desc);
    dev->desc = (vk_usbd_desc_t *)__uac_std_desc;
    dev->config = &st->cfg;
}

bool usbip_std_dev_start(usbip_e2e_t **out_e2e)
{
    memset(&__s_uac, 0, sizeof(__s_uac));
    usbip_e2e_cfg_t cfg = {
        .vid               = STD_UAC_VID,
        .pid               = STD_UAC_PID,
        .expected_if_count = 2u,
        .expected_if_class = 0x01u,
        .user_ctx          = &__s_uac,
        .on_init           = __uac_on_init,
    };
    if (!usbip_e2e_start(&__s_uac.e2e, &cfg)) {
        return false;
    }
    *out_e2e = &__s_uac.e2e;
    return true;
}

void usbip_std_dev_stop(void)
{
    usbip_e2e_stop(&__s_uac.e2e);
}

void usbip_std_dev_handle_cmd(const char *line)
{
    if (strcmp(line, "STATE") == 0) {
        uint32_t avail = vsf_stream_get_data_size(&__s_uac.stream.use_as__vsf_stream_t);
        printf("STATE start=%u stop=%u ctrl_sets=%u stream_len=%u\n",
               __s_uac.start_count, __s_uac.stop_count, __s_uac.ctrl_set_count, avail);
    } else if (strncmp(line, "READ_STREAM ", 12) == 0) {
        uint32_t want = (uint32_t)strtoul(line + 12, NULL, 10);
        uint8_t buf[STD_UAC_PKT_SIZE];
        if (want > sizeof(buf)) {
            want = sizeof(buf);
        }
        uint32_t got = vsf_stream_read(&__s_uac.stream.use_as__vsf_stream_t, buf, want);
        printf("STREAM len=%u hex=", got);
        for (uint32_t i = 0u; i < got; i++) {
            printf("%02x", buf[i]);
        }
        printf("\n");
    } else {
        printf("ERR unknown_cmd\n");
    }
}

static bool __uac_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_e2e_t *e2e = NULL;
    return usbip_std_dev_start(&e2e);
}

static void __uac_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    usbip_std_dev_stop();
}

static void __uac_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    usbip_e2e_t *e2e = &__s_uac.e2e;
    usbip_e2e_desc_summary_t sum;
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_attach(e2e, &sum));

    usbip_e2e_urb_rep_t rep;
    uint16_t w_idx = (uint16_t)(STD_UAC_ENTITY_FU << 8);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x81u, (uint16_t)(STD_UAC_CS_MUTE << 8), w_idx, 1u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.data[0], 0u);

    uint8_t vol_bytes[2];
    usbip_e2e_put_le16(vol_bytes, (uint16_t)-512);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0xA1u, 0x81u, (uint16_t)(STD_UAC_CS_VOLUME << 8), w_idx, 2u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rep.data, vol_bytes, 2u);

    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x01u, USB_REQ_SET_INTERFACE, 1u, 1u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);

    uint8_t pcm_tx[STD_UAC_PKT_SIZE];
    for (uint32_t i = 0u; i < STD_UAC_PKT_SIZE; i++) {
        pcm_tx[i] = (uint8_t)(i & 0xFFu);
    }
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_submit(e2e, 1u, USBIP_E2E_DIR_OUT, sizeof(pcm_tx), pcm_tx, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
    usbip_e2e_sleep_ms(10u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_stream_get_data_size(&__s_uac.stream.use_as__vsf_stream_t), STD_UAC_PKT_SIZE);
    VSF_TEST_ASSERT_CTX(ctx, usbip_e2e_ctrl(e2e, 0x01u, USB_REQ_SET_INTERFACE, 0u, 1u, 0u, NULL, &rep));
    VSF_TEST_ASSERT_EQ_CTX(ctx, rep.status, 0);
}
