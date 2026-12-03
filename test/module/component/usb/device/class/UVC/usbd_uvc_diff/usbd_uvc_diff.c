#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_UVC_CLASS_IMPLEMENT

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/UVC/vsf_usbd_UVC.h"

#define UVC_ENTITY_VS       0
#define UVC_ENTITY_CT       1
#define UVC_CS_PROBE        1
#define UVC_CS_COMMIT       2
#define UVC_CS_EXPOSURE     4
#define UVC_CS_BRIGHTNESS   2

typedef struct {
    uint32_t start_cnt;
    uint32_t stop_cnt;
    uint_fast8_t last_start_arg;
    uint_fast8_t last_stop_arg;
    uint32_t ep_send_cnt;
    vk_usbd_dev_t *last_send_dev;
    vk_usbd_trans_t *last_send_trans;
    bool ep_in_flight;
    uint32_t on_set_probe_cnt;
    uint32_t on_set_commit_cnt;
    uint32_t on_set_bright_cnt;
} uvc_env_t;

static uvc_env_t g_env;
static vsf_eda_t g_dummy_eda;
static bool g_catch_assert = false;
static jmp_buf g_assert_jmp;
static uint32_t g_bug_hits[6];

void usbd_uvc_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_catch_assert) {
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

static void check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        abort();
    }
}

#define CHECK(cond) check_true((cond), #cond, __LINE__)

vsf_eda_t * vsf_eda_get_cur(void)
{
    return &g_dummy_eda;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    g_env.ep_send_cnt++;
    g_env.last_send_dev = dev;
    g_env.last_send_trans = trans;
    g_env.ep_in_flight = true;
    return VSF_ERR_NONE;
}

void vsf_usbd_uvc_start_stream(vk_usbd_uvc_t *uvc, uint_fast8_t ifs)
{
    (void)uvc;
    g_env.start_cnt++;
    g_env.last_start_arg = ifs;
}

void vsf_usbd_uvc_stop_stream(vk_usbd_uvc_t *uvc, uint_fast8_t ifs)
{
    (void)uvc;
    g_env.stop_cnt++;
    g_env.last_stop_arg = ifs;
}

static void on_set_probe(vk_usbd_uvc_control_t *control)
{
    (void)control;
    g_env.on_set_probe_cnt++;
}

static void on_set_commit(vk_usbd_uvc_control_t *control)
{
    (void)control;
    g_env.on_set_commit_cnt++;
}

static void on_set_bright(vk_usbd_uvc_control_t *control)
{
    (void)control;
    g_env.on_set_bright_cnt++;
}

static usb_uvc_vs_t g_probe_cur;
static usb_uvc_vs_t g_probe_def = { .bFormatIndex = 1, .bFrameIndex = 1, .dwFrameInterval = 333333 };
static usb_uvc_vs_t g_probe_min = { .bFormatIndex = 1, .bFrameIndex = 1, .dwFrameInterval = 166666 };
static usb_uvc_vs_t g_probe_max = { .bFormatIndex = 1, .bFrameIndex = 1, .dwFrameInterval = 666666 };
static usb_uvc_vs_t g_commit_cur;

static const vk_usbd_uvc_control_info_t g_vs_probe_info = {
    .selector = UVC_CS_PROBE,
    .size = 26,
    .min = { .buffer = &g_probe_min },
    .max = { .buffer = &g_probe_max },
    .def = { .buffer = &g_probe_def },
    .on_set = on_set_probe,
};

static const vk_usbd_uvc_control_info_t g_vs_commit_info = {
    .selector = UVC_CS_COMMIT,
    .size = 26,
    .min = { .buffer = &g_probe_min },
    .max = { .buffer = &g_probe_max },
    .def = { .buffer = &g_probe_def },
    .on_set = on_set_commit,
};

static const vk_usbd_uvc_control_info_t g_ct_bright_info = {
    .selector = UVC_CS_BRIGHTNESS,
    .size = 2,
    .min = { .uval16 = 0 },
    .max = { .uval16 = 100 },
    .def = { .uval16 = 50 },
    .on_set = on_set_bright,
};

static const vk_usbd_uvc_control_info_t g_ct_exposure_info = {
    .selector = UVC_CS_EXPOSURE,
    .size = 4,
    .min = { .uval32 = 10 },
    .max = { .uval32 = 1000 },
    .def = { .uval32 = 100 },
    .on_set = NULL,
};

static vk_usbd_uvc_control_t g_vs_ctrls[2];
static vk_usbd_uvc_control_t g_ct_ctrls[2];
static vk_usbd_uvc_entity_t g_entities[2];
static vk_usbd_uvc_t g_uvc;
static vk_usbd_dev_t g_dev;
static vk_usbd_ifs_t g_vc_ifs;
static vk_usbd_ifs_t g_vs_ifs;

static void setup_fixture(void)
{
    memset(&g_env, 0, sizeof(g_env));
    memset(&g_probe_cur, 0, sizeof(g_probe_cur));
    memset(&g_commit_cur, 0, sizeof(g_commit_cur));
    memset(&g_uvc, 0, sizeof(g_uvc));
    memset(&g_dev, 0, sizeof(g_dev));
    memset(&g_vc_ifs, 0, sizeof(g_vc_ifs));
    memset(&g_vs_ifs, 0, sizeof(g_vs_ifs));

    g_vs_ctrls[0].info = &g_vs_probe_info;
    g_vs_ctrls[0].cur.buffer = &g_probe_cur;
    g_vs_ctrls[1].info = &g_vs_commit_info;
    g_vs_ctrls[1].cur.buffer = &g_commit_cur;

    g_ct_ctrls[0].info = &g_ct_bright_info;
    g_ct_ctrls[0].cur.uval16 = 50;
    g_ct_ctrls[1].info = &g_ct_exposure_info;
    g_ct_ctrls[1].cur.uval32 = 100;

    g_entities[0].id = UVC_ENTITY_VS;
    g_entities[0].control_num = 2;
    g_entities[0].control = g_vs_ctrls;

    g_entities[1].id = UVC_ENTITY_CT;
    g_entities[1].control_num = 2;
    g_entities[1].control = g_ct_ctrls;

    g_uvc.ep_in = 0x81;
    g_uvc.entity_num = 2;
    g_uvc.entity = g_entities;

    g_vc_ifs.class_param = &g_uvc;
    g_vs_ifs.class_param = &g_uvc;

    CHECK(vk_usbd_uvc_control_class.init(&g_dev, &g_vc_ifs) == VSF_ERR_NONE);
    CHECK(vk_usbd_uvc_stream_class.init(&g_dev, &g_vs_ifs) == VSF_ERR_NONE);
}

static vsf_err_t do_ctrl_req(vk_usbd_ifs_t *ifs, uint8_t req_type, uint8_t req,
                             uint16_t wval, uint16_t widx, const void *in_data, uint32_t in_len)
{
    memset(&g_dev.ctrl_handler, 0, sizeof(g_dev.ctrl_handler));
    g_dev.ctrl_handler.request.bRequestType = req_type;
    g_dev.ctrl_handler.request.bRequest = req;
    g_dev.ctrl_handler.request.wValue = wval;
    g_dev.ctrl_handler.request.wIndex = widx;
    g_dev.ctrl_handler.request.wLength = (uint16_t)in_len;

    vsf_err_t err = vk_usbd_uvc_stream_class.request_prepare(&g_dev, ifs);
    if (err != VSF_ERR_NONE) {
        return err;
    }
    if (in_data != NULL && g_dev.ctrl_handler.trans.buffer != NULL &&
        g_dev.ctrl_handler.trans.size >= (int32_t)in_len) {
        memcpy(g_dev.ctrl_handler.trans.buffer, in_data, in_len);
    }
    return vk_usbd_uvc_stream_class.request_process(&g_dev, ifs);
}

static void test_probe_commit_and_stream(void)
{
    setup_fixture();

    uint8_t class_in = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t class_out = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t std_out = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE;

    CHECK(do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_DEF,
                      (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 26) == VSF_ERR_NONE);
    CHECK(g_dev.ctrl_handler.trans.buffer == (uint8_t *)&g_probe_def);
    CHECK(g_dev.ctrl_handler.trans.size == 26);

    CHECK(do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_MIN,
                      (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 26) == VSF_ERR_NONE);
    CHECK(g_dev.ctrl_handler.trans.buffer == (uint8_t *)&g_probe_min);

    CHECK(do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_MAX,
                      (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 26) == VSF_ERR_NONE);
    CHECK(g_dev.ctrl_handler.trans.buffer == (uint8_t *)&g_probe_max);

    CHECK(do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_LEN,
                      (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 2) == VSF_ERR_NONE);
    CHECK(g_dev.ctrl_handler.trans.size == sizeof(uint16_t));
    CHECK(*(uint16_t *)g_dev.ctrl_handler.trans.buffer == 26);

    CHECK(do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_RES,
                      (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 26) == VSF_ERR_FAIL);
    CHECK(do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_INFO,
                      (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 1) == VSF_ERR_FAIL);
    CHECK(do_ctrl_req(&g_vs_ifs, class_out, USB_UVC_REQ_SET | USB_UVC_REQ_MIN,
                      (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 26) == VSF_ERR_FAIL);

    usb_uvc_vs_t req_probe = g_probe_def;
    req_probe.bFrameIndex = 2;
    CHECK(do_ctrl_req(&g_vs_ifs, class_out, USB_UVC_REQ_SET | USB_UVC_REQ_CUR,
                      (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, &req_probe, 26) == VSF_ERR_NONE);
    CHECK(g_probe_cur.bFrameIndex == 2);
    CHECK(g_env.on_set_probe_cnt == 1);

    CHECK(do_ctrl_req(&g_vs_ifs, class_out, USB_UVC_REQ_SET | USB_UVC_REQ_CUR,
                      (UVC_CS_COMMIT << 8), (UVC_ENTITY_VS << 8) | 1, &req_probe, 26) == VSF_ERR_NONE);
    CHECK(g_commit_cur.bFrameIndex == 2);
    CHECK(g_env.on_set_commit_cnt == 1);

    uint16_t new_bright = 77;
    CHECK(do_ctrl_req(&g_vc_ifs, class_out, USB_UVC_REQ_SET | USB_UVC_REQ_CUR,
                      (UVC_CS_BRIGHTNESS << 8), (UVC_ENTITY_CT << 8) | 0, &new_bright, 2) == VSF_ERR_NONE);
    CHECK(g_ct_ctrls[0].cur.uval16 == 77);
    CHECK(g_env.on_set_bright_cnt == 1);

    CHECK(do_ctrl_req(&g_vs_ifs, std_out, USB_REQ_SET_INTERFACE, 1, 1, NULL, 0) == VSF_ERR_NONE);
    CHECK(g_env.start_cnt == 1 && g_env.last_start_arg == 1);

    uint8_t frame_pkt[16] = { 0x02, 0x01, 0xAA, 0x55 };
    CHECK(vk_usbd_uvc_send_packet(&g_uvc, frame_pkt, sizeof(frame_pkt)) == VSF_ERR_NONE);
    CHECK(g_env.ep_send_cnt == 1);
    CHECK(g_env.last_send_dev == &g_dev);
    CHECK(g_env.last_send_trans == &g_uvc.trans_in);
    CHECK(g_uvc.trans_in.ep == 0x81);
    CHECK(g_uvc.trans_in.use_as__vsf_mem_t.buffer == frame_pkt);
    CHECK(g_uvc.trans_in.use_as__vsf_mem_t.size == sizeof(frame_pkt));

    CHECK(do_ctrl_req(&g_vs_ifs, std_out, USB_REQ_SET_INTERFACE, 0, 1, NULL, 0) == VSF_ERR_NONE);
    CHECK(g_env.stop_cnt == 1 && g_env.last_stop_arg == 0);
}

static void test_repro_bugs(void)
{
    setup_fixture();
    uint8_t class_in = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t class_out = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;

    memset(&g_dev.ctrl_handler, 0, sizeof(g_dev.ctrl_handler));
    g_dev.ctrl_handler.request.bRequestType = class_in;
    g_dev.ctrl_handler.request.bRequest = USB_UVC_REQ_GET | USB_UVC_REQ_CUR;
    g_dev.ctrl_handler.request.wValue = (UVC_CS_EXPOSURE << 8);
    g_dev.ctrl_handler.request.wIndex = (UVC_ENTITY_CT << 8) | 0;
    g_dev.ctrl_handler.request.wLength = 4;
    CHECK(vk_usbd_uvc_control_class.request_prepare(&g_dev, &g_vc_ifs) == VSF_ERR_NONE);
    CHECK(g_dev.ctrl_handler.trans.buffer == (uint8_t *)&g_ct_ctrls[1].cur.uval32);

    memset(&g_dev.ctrl_handler, 0, sizeof(g_dev.ctrl_handler));
    g_dev.ctrl_handler.request.bRequestType = class_out;
    g_dev.ctrl_handler.request.bRequest = USB_UVC_REQ_SET | USB_UVC_REQ_CUR;
    g_dev.ctrl_handler.request.wValue = (UVC_CS_EXPOSURE << 8);
    g_dev.ctrl_handler.request.wIndex = (UVC_ENTITY_CT << 8) | 0;
    g_dev.ctrl_handler.request.wLength = 4;
    CHECK(vk_usbd_uvc_control_class.request_prepare(&g_dev, &g_vc_ifs) == VSF_ERR_NONE);
    CHECK(g_dev.ctrl_handler.trans.buffer == (uint8_t *)&g_ct_ctrls[1].cur.uval8);

    vsf_err_t unk_err = do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | 0x09,
                                    (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 26);
    CHECK(unk_err == VSF_ERR_FAIL);

    vk_usbd_uvc_t vs_only;
    memset(&vs_only, 0, sizeof(vs_only));
    vs_only.ep_in = 0x82;
    vk_usbd_ifs_t vs_only_ifs;
    memset(&vs_only_ifs, 0, sizeof(vs_only_ifs));
    vs_only_ifs.class_param = &vs_only;
    CHECK(vk_usbd_uvc_stream_class.init(&g_dev, &vs_only_ifs) == VSF_ERR_NONE);
    CHECK(vs_only.dev == &g_dev);
    CHECK(vk_usbd_uvc_control_class.fini != NULL && vk_usbd_uvc_stream_class.fini != NULL);
    CHECK(vk_usbd_uvc_stream_class.fini(&g_dev, &vs_only_ifs) == VSF_ERR_NONE);
    CHECK(vs_only.dev == NULL);

    uint8_t p1[8] = { 1 }, p2[8] = { 2 };
    CHECK(vk_usbd_uvc_send_packet(&g_uvc, p1, sizeof(p1)) == VSF_ERR_NONE);
    CHECK(g_env.ep_in_flight);
    CHECK(vk_usbd_uvc_send_packet(&g_uvc, p2, sizeof(p2)) == VSF_ERR_BUSY);
    CHECK(g_uvc.trans_in.use_as__vsf_mem_t.buffer == p1);
    g_uvc.trans_in.use_as__vsf_mem_t.size = 0;
    CHECK(vk_usbd_uvc_send_packet(&g_uvc, p2, sizeof(p2)) == VSF_ERR_NONE);
    CHECK(g_uvc.trans_in.use_as__vsf_mem_t.buffer == p2);
}

static uint32_t g_rng = 0x12345678u;
static uint32_t next_u32(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

static void test_random_diff(void)
{
    setup_fixture();
    uint8_t class_in = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t class_out = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t std_out = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE;

    uint16_t oracle_bright = 50;
    uint32_t oracle_start = 0;
    uint32_t oracle_stop = 0;
    uint32_t oracle_tx = 0;
    uint8_t frame[12];

    for (uint32_t step = 0; step < 5000; step++) {
        uint32_t op = next_u32() % 6;
        if (op == 0) {
            uint16_t v = (uint16_t)(next_u32() % 101);
            CHECK(do_ctrl_req(&g_vc_ifs, class_out, USB_UVC_REQ_SET | USB_UVC_REQ_CUR,
                              (UVC_CS_BRIGHTNESS << 8), (UVC_ENTITY_CT << 8) | 0, &v, 2) == VSF_ERR_NONE);
            oracle_bright = v;
            CHECK(g_ct_ctrls[0].cur.uval16 == oracle_bright);
        } else if (op == 1) {
            CHECK(do_ctrl_req(&g_vc_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_CUR,
                              (UVC_CS_BRIGHTNESS << 8), (UVC_ENTITY_CT << 8) | 0, NULL, 2) == VSF_ERR_NONE);
            CHECK(*(uint16_t *)g_dev.ctrl_handler.trans.buffer == oracle_bright);
        } else if (op == 2) {
            uint8_t alt = (uint8_t)(next_u32() & 1u);
            CHECK(do_ctrl_req(&g_vs_ifs, std_out, USB_REQ_SET_INTERFACE, alt, 1, NULL, 0) == VSF_ERR_NONE);
            if (alt == 0) {
                oracle_stop++;
            } else {
                oracle_start++;
            }
            CHECK(g_env.start_cnt == oracle_start);
            CHECK(g_env.stop_cnt == oracle_stop);
        } else if (op == 3) {
            memset(frame, (int)(step & 0xFF), sizeof(frame));
            CHECK(vk_usbd_uvc_send_packet(&g_uvc, frame, sizeof(frame)) == VSF_ERR_NONE);
            oracle_tx++;
            CHECK(g_env.ep_send_cnt == oracle_tx);
            g_env.ep_in_flight = false;
            g_uvc.trans_in.use_as__vsf_mem_t.size = 0;
        } else if (op == 4) {
            CHECK(do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_CUR,
                              (0x7Fu << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 26) == VSF_ERR_FAIL);
        } else {
            CHECK(do_ctrl_req(&g_vs_ifs, class_in, USB_UVC_REQ_GET | USB_UVC_REQ_LEN,
                              (UVC_CS_PROBE << 8), (UVC_ENTITY_VS << 8) | 1, NULL, 2) == VSF_ERR_NONE);
            CHECK(*(uint16_t *)g_dev.ctrl_handler.trans.buffer == 26);
        }
    }
}

int main(void)
{
    test_probe_commit_and_stream();
    test_repro_bugs();
    test_random_diff();
    printf("USBD_UVC_DIFF PASS (bugs: size4_ptr=%u unknown_get=%u vs_init_null=%u no_fini=%u tx_overlap=%u)\n",
           g_bug_hits[0], g_bug_hits[1], g_bug_hits[2], g_bug_hits[3], g_bug_hits[4]);
    return 0;
}
