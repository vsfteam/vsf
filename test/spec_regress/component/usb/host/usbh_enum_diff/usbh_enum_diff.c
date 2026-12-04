#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/common/usb_desc.h"
#include <assert.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern const char *g_vsf_test_last_assert_file;
extern int g_vsf_test_last_assert_line;
extern jmp_buf g_vsf_test_assert_jmp;

extern void vsf_test_sched_reset(void);
extern void vsf_test_alloc_reset(void);
extern int vsf_test_alloc_live_count(void);
extern void vsf_test_alloc_fail_after(int n);
extern int vsf_test_crit_balance(void);
extern bool vsf_test_timer_is_armed(void);
extern uint32_t vsf_test_timer_ms(void);
extern bool vsf_test_sched_step(void);
extern bool vsf_test_sched_fire_timer(void);
extern int vsf_test_sched_drain(int max_steps);

#define MAX_MOCK_CFGS 2
#define MAX_DESC_BUF  128

typedef struct {
    uint8_t dev_desc[18];
    uint16_t dev_desc_len;
    uint8_t cfg_desc[MAX_MOCK_CFGS][MAX_DESC_BUF];
    uint16_t cfg_desc_len[MAX_MOCK_CFGS];
    int fail_urb_at_submit;
    int fail_urb_always_after;
    int fail_submit_sync_on_req;
    int fail_urb_once_on_req;
    int reset_ticks;
    bool force_short_full_cfg;
} mock_dev_profile_t;

typedef struct {
    int hcd_dev_allocs;
    int hcd_dev_frees;
    int hcd_urb_allocs;
    int hcd_urb_frees;
    int submit_count;
    int reset_count;
    bool fail_alloc_device;
    bool defer_complete;
    vk_usbh_hcd_urb_t *pending_urb;
    struct usb_ctrlrequest_t last_req;
    uint8_t last_addr;
    uint16_t last_ep0_size;
    int reset_ticks_left;
    mock_dev_profile_t profile;
} mock_hcd_t;

static mock_hcd_t s_hcd;
static vk_usbh_t s_usbh;

static int s_hid_live = 0;
static int s_hid_probe_calls = 0;
static int s_hid_disc_calls = 0;
static bool s_hid_fail_probe = false;

static int s_msc_live = 0;
static int s_msc_probe_calls = 0;
static int s_msc_disc_calls = 0;
static bool s_msc_fail_probe = false;

static int s_wild_live = 0;
static int s_wild_probe_calls = 0;
static int s_wild_disc_calls = 0;
static bool s_wild_enable = false;

#define MAX_TRACKED_IFS 4
typedef struct {
    uint32_t magic;
    uint8_t ifs_no;
    uint32_t gen;
} mock_bind_tok_t;

static int s_ifs_probe_cnt[MAX_TRACKED_IFS];
static int s_ifs_disc_cnt[MAX_TRACKED_IFS];
static int s_ifs_live[MAX_TRACKED_IFS];
static uint32_t s_ifs_gen[MAX_TRACKED_IFS];
static uint32_t s_ifs_last_disc_gen[MAX_TRACKED_IFS];

static bool s_reject_on_match = false;
static uint8_t s_last_matched_alt = 0xFF;

vsf_err_t vsf_usbh_on_match_interface(
        vk_usbh_dev_parser_t *parser, vk_usbh_ifs_parser_t *parser_ifs)
{
    (void)parser;
    s_last_matched_alt = parser_ifs->ifs->cur_alt;
    if (s_reject_on_match) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

void vsf_usbh_on_remove_interface(vk_usbh_ifs_t *ifs)
{
    (void)ifs;
}

static void *mock_hid_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_parser_t *parser_ifs)
{
    (void)usbh;
    (void)dev;
    uint8_t no = parser_ifs->ifs->no;
    s_hid_probe_calls++;
    if (no < MAX_TRACKED_IFS) {
        s_ifs_probe_cnt[no]++;
    }
    if (s_hid_fail_probe) {
        return NULL;
    }
    mock_bind_tok_t *tok = (mock_bind_tok_t *)malloc(sizeof(mock_bind_tok_t));
    assert(tok != NULL);
    tok->magic = 0x1111u;
    tok->ifs_no = no;
    if (no < MAX_TRACKED_IFS) {
        s_ifs_gen[no]++;
        tok->gen = s_ifs_gen[no];
        s_ifs_live[no]++;
    } else {
        tok->gen = 0;
    }
    s_hid_live++;
    return tok;
}

static void mock_hid_disconnect(vk_usbh_t *usbh, vk_usbh_dev_t *dev, void *param)
{
    (void)usbh;
    (void)dev;
    mock_bind_tok_t *tok = (mock_bind_tok_t *)param;
    assert(tok != NULL);
    assert(tok->magic == 0x1111u);
    if (tok->ifs_no < MAX_TRACKED_IFS) {
        s_ifs_live[tok->ifs_no]--;
        s_ifs_disc_cnt[tok->ifs_no]++;
        s_ifs_last_disc_gen[tok->ifs_no] = tok->gen;
    }
    free(tok);
    s_hid_live--;
    s_hid_disc_calls++;
}

static void *mock_msc_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_parser_t *parser_ifs)
{
    (void)usbh;
    (void)dev;
    uint8_t no = parser_ifs->ifs->no;
    s_msc_probe_calls++;
    if (no < MAX_TRACKED_IFS) {
        s_ifs_probe_cnt[no]++;
    }
    if (s_msc_fail_probe) {
        return NULL;
    }
    mock_bind_tok_t *tok = (mock_bind_tok_t *)malloc(sizeof(mock_bind_tok_t));
    assert(tok != NULL);
    tok->magic = 0x2222u;
    tok->ifs_no = no;
    if (no < MAX_TRACKED_IFS) {
        s_ifs_gen[no]++;
        tok->gen = s_ifs_gen[no];
        s_ifs_live[no]++;
    } else {
        tok->gen = 0;
    }
    s_msc_live++;
    return tok;
}

static void mock_msc_disconnect(vk_usbh_t *usbh, vk_usbh_dev_t *dev, void *param)
{
    (void)usbh;
    (void)dev;
    mock_bind_tok_t *tok = (mock_bind_tok_t *)param;
    assert(tok != NULL);
    assert(tok->magic == 0x2222u);
    if (tok->ifs_no < MAX_TRACKED_IFS) {
        s_ifs_live[tok->ifs_no]--;
        s_ifs_disc_cnt[tok->ifs_no]++;
        s_ifs_last_disc_gen[tok->ifs_no] = tok->gen;
    }
    free(tok);
    s_msc_live--;
    s_msc_disc_calls++;
}

static void *mock_wild_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_parser_t *parser_ifs)
{
    (void)usbh;
    (void)dev;
    (void)parser_ifs;
    s_wild_probe_calls++;
    if (!s_wild_enable) {
        return NULL;
    }
    int *tok = (int *)malloc(sizeof(int));
    assert(tok != NULL);
    *tok = 0x3333;
    s_wild_live++;
    return tok;
}

static void mock_wild_disconnect(vk_usbh_t *usbh, vk_usbh_dev_t *dev, void *param)
{
    (void)usbh;
    (void)dev;
    assert(param != NULL);
    assert(*(int *)param == 0x3333);
    free(param);
    s_wild_live--;
    s_wild_disc_calls++;
}

static const vk_usbh_dev_id_t s_hid_ids[] = {
    { VSF_USBH_MATCH_IFS_CLASS(0x03, 0x00, 0x00) },
};

static const vk_usbh_dev_id_t s_msc_ids[] = {
    { VSF_USBH_MATCH_IFS_CLASS(0x08, 0x06, 0x50) },
};

static const vk_usbh_dev_id_t s_wild_ids[] = {
    { .match_flags = 0 },
};

static const vk_usbh_class_drv_t s_hid_drv = {
    .name = "mock_hid",
    .dev_id_num = dimof(s_hid_ids),
    .dev_ids = s_hid_ids,
    .probe = mock_hid_probe,
    .disconnect = mock_hid_disconnect,
};

static const vk_usbh_class_drv_t s_msc_drv = {
    .name = "mock_msc",
    .dev_id_num = dimof(s_msc_ids),
    .dev_ids = s_msc_ids,
    .probe = mock_msc_probe,
    .disconnect = mock_msc_disconnect,
};

static const vk_usbh_class_drv_t s_wild_drv = {
    .name = "mock_wild",
    .dev_id_num = dimof(s_wild_ids),
    .dev_ids = s_wild_ids,
    .probe = mock_wild_probe,
    .disconnect = mock_wild_disconnect,
};

static vk_usbh_class_t s_cls_wild = { .drv = &s_wild_drv };
static vk_usbh_class_t s_cls_msc  = { .drv = &s_msc_drv };
static vk_usbh_class_t s_cls_hid  = { .drv = &s_hid_drv };

static vsf_err_t mock_hcd_init(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    (void)eda;
    (void)evt;
    (void)hcd;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_hcd_fini(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_hcd_suspend(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_hcd_resume(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    return VSF_ERR_NONE;
}

static uint_fast16_t mock_hcd_get_frame(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    return 0;
}

static vsf_err_t mock_hcd_alloc_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    (void)hcd;
    if (s_hcd.fail_alloc_device) {
        return VSF_ERR_FAIL;
    }
    dev->dev_priv = (void *)(uintptr_t)0xA5A5;
    s_hcd.hcd_dev_allocs++;
    return VSF_ERR_NONE;
}

static void mock_hcd_free_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    (void)hcd;
    if (dev->dev_priv != NULL) {
        dev->dev_priv = NULL;
        s_hcd.hcd_dev_frees++;
    }
}

static vk_usbh_hcd_urb_t *mock_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    vk_usbh_hcd_urb_t *urb = (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
    assert(urb != NULL);
    s_hcd.hcd_urb_allocs++;
    return urb;
}

static void mock_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    if (s_hcd.pending_urb == urb) {
        s_hcd.pending_urb = NULL;
    }
    if (urb->transfer_flags & __URB_NEED_FREE) {
        vk_usbh_hcd_urb_free_buffer(urb);
        free(urb);
        s_hcd.hcd_urb_frees++;
    }
}

static void mock_hcd_fill_and_complete(vk_usbh_hcd_urb_t *urb)
{
    struct usb_ctrlrequest_t *req = &urb->setup_packet;
    int sub_idx = s_hcd.submit_count;

    if ((s_hcd.profile.fail_urb_at_submit == sub_idx) ||
        (s_hcd.profile.fail_urb_always_after > 0 && sub_idx >= s_hcd.profile.fail_urb_always_after)) {
        urb->status = URB_FAIL;
        urb->actual_length = 0;
        vk_usbh_hcd_urb_complete(urb);
        return;
    }

    if (s_hcd.profile.fail_urb_once_on_req > 0 &&
        req->bRequest == (uint8_t)s_hcd.profile.fail_urb_once_on_req) {
        s_hcd.profile.fail_urb_once_on_req = 0;
        urb->status = URB_FAIL;
        urb->actual_length = 0;
        vk_usbh_hcd_urb_complete(urb);
        return;
    }

    urb->status = URB_OK;
    urb->actual_length = 0;

    if (req->bRequest == USB_REQ_GET_DESCRIPTOR) {
        uint8_t dt = (uint8_t)(req->wValue >> 8);
        uint8_t idx = (uint8_t)(req->wValue & 0xFF);
        const uint8_t *src = NULL;
        uint16_t src_len = 0;
        if (dt == USB_DT_DEVICE) {
            src = s_hcd.profile.dev_desc;
            src_len = s_hcd.profile.dev_desc_len;
        } else if (dt == USB_DT_CONFIG && idx < MAX_MOCK_CFGS) {
            src = s_hcd.profile.cfg_desc[idx];
            src_len = s_hcd.profile.cfg_desc_len[idx];
            if (s_hcd.profile.force_short_full_cfg && req->wLength > 9 && src_len > 9) {
                src_len = (uint16_t)(src_len - 1);
            }
        }
        if (src != NULL && urb->buffer != NULL && urb->transfer_length > 0) {
            uint16_t n = src_len < urb->transfer_length ? src_len : (uint16_t)urb->transfer_length;
            memcpy(urb->buffer, src, n);
            urb->actual_length = n;
        }
    }
    vk_usbh_hcd_urb_complete(urb);
}

static vsf_err_t mock_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    s_hcd.submit_count++;
    s_hcd.last_req = urb->setup_packet;
    s_hcd.last_addr = (uint8_t)urb->pipe.address;
    s_hcd.last_ep0_size = (uint16_t)urb->pipe.size;

    if (s_hcd.profile.fail_submit_sync_on_req > 0 &&
        urb->setup_packet.bRequest == (uint8_t)s_hcd.profile.fail_submit_sync_on_req) {
        return VSF_ERR_FAIL;
    }

    if (s_hcd.defer_complete) {
        s_hcd.pending_urb = urb;
        return VSF_ERR_NONE;
    }
    mock_hcd_fill_and_complete(urb);
    return VSF_ERR_NONE;
}

static vsf_err_t mock_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    return mock_hcd_submit_urb(hcd, urb);
}

static vsf_err_t mock_hcd_reset_dev(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    (void)hcd;
    (void)dev;
    s_hcd.reset_count++;
    s_hcd.reset_ticks_left = s_hcd.profile.reset_ticks;
    return VSF_ERR_NONE;
}

static bool mock_hcd_is_dev_reset(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    (void)hcd;
    (void)dev;
    if (s_hcd.reset_ticks_left > 0) {
        s_hcd.reset_ticks_left--;
        return true;
    }
    return false;
}

static const vk_usbh_hcd_drv_t s_mock_hcd_drv = {
    .init_evthandler = mock_hcd_init,
    .fini = mock_hcd_fini,
    .suspend = mock_hcd_suspend,
    .resume = mock_hcd_resume,
    .get_frame_number = mock_hcd_get_frame,
    .alloc_device = mock_hcd_alloc_device,
    .free_device = mock_hcd_free_device,
    .alloc_urb = mock_hcd_alloc_urb,
    .free_urb = mock_hcd_free_urb,
    .submit_urb = mock_hcd_submit_urb,
    .relink_urb = mock_hcd_relink_urb,
    .reset_dev = mock_hcd_reset_dev,
    .is_dev_reset = mock_hcd_is_dev_reset,
};

static void make_std_dev_desc(uint8_t *out, uint8_t ep0_mps, uint8_t num_cfgs)
{
    memset(out, 0, 18);
    out[0] = 18;
    out[1] = USB_DT_DEVICE;
    out[2] = 0x00; out[3] = 0x02;
    out[7] = ep0_mps;
    out[8] = 0x34; out[9] = 0x12;
    out[10] = 0x78; out[11] = 0x56;
    out[17] = num_cfgs;
}

static uint16_t make_cfg_desc_1ifs(uint8_t *out, uint8_t cfg_val, uint8_t cls, uint8_t sub, uint8_t proto)
{
    uint16_t total = 9 + 9 + 7;
    memset(out, 0, total);
    out[0] = 9; out[1] = USB_DT_CONFIG;
    out[2] = (uint8_t)(total & 0xFF); out[3] = (uint8_t)(total >> 8);
    out[4] = 1;
    out[5] = cfg_val;
    out[7] = 0x80; out[8] = 50;

    uint8_t *i0 = out + 9;
    i0[0] = 9; i0[1] = USB_DT_INTERFACE;
    i0[2] = 0; i0[3] = 0; i0[4] = 1;
    i0[5] = cls; i0[6] = sub; i0[7] = proto;

    uint8_t *e0 = out + 18;
    e0[0] = 7; e0[1] = USB_DT_ENDPOINT;
    e0[2] = 0x81; e0[3] = 0x03; e0[4] = 8; e0[5] = 0; e0[6] = 1;
    return total;
}

static uint16_t make_cfg_desc_2ifs(uint8_t *out, uint8_t cfg_val,
    uint8_t c0, uint8_t s0, uint8_t p0,
    uint8_t c1, uint8_t s1, uint8_t p1)
{
    uint16_t total = 9 + 9 + 7 + 9 + 7;
    memset(out, 0, total);
    out[0] = 9; out[1] = USB_DT_CONFIG;
    out[2] = (uint8_t)(total & 0xFF); out[3] = (uint8_t)(total >> 8);
    out[4] = 2;
    out[5] = cfg_val;
    out[7] = 0x80; out[8] = 50;

    uint8_t *i0 = out + 9;
    i0[0] = 9; i0[1] = USB_DT_INTERFACE;
    i0[2] = 0; i0[3] = 0; i0[4] = 1;
    i0[5] = c0; i0[6] = s0; i0[7] = p0;

    uint8_t *e0 = out + 18;
    e0[0] = 7; e0[1] = USB_DT_ENDPOINT;
    e0[2] = 0x81; e0[3] = 0x03; e0[4] = 8; e0[5] = 0; e0[6] = 1;

    uint8_t *i1 = out + 25;
    i1[0] = 9; i1[1] = USB_DT_INTERFACE;
    i1[2] = 1; i1[3] = 0; i1[4] = 1;
    i1[5] = c1; i1[6] = s1; i1[7] = p1;

    uint8_t *e1 = out + 34;
    e1[0] = 7; e1[1] = USB_DT_ENDPOINT;
    e1[2] = 0x82; e1[3] = 0x02; e1[4] = 64; e1[5] = 0; e1[6] = 0;
    return total;
}

static uint16_t make_cfg_desc_2alt(uint8_t *out, uint8_t cfg_val,
    uint8_t c_alt0, uint8_t c_alt1)
{
    uint16_t total = 9 + 9 + 9 + 7;
    memset(out, 0, total);
    out[0] = 9; out[1] = USB_DT_CONFIG;
    out[2] = (uint8_t)(total & 0xFF); out[3] = (uint8_t)(total >> 8);
    out[4] = 1;
    out[5] = cfg_val;
    out[7] = 0x80; out[8] = 50;

    uint8_t *a0 = out + 9;
    a0[0] = 9; a0[1] = USB_DT_INTERFACE;
    a0[2] = 0; a0[3] = 0; a0[4] = 0;
    a0[5] = c_alt0;

    uint8_t *a1 = out + 18;
    a1[0] = 9; a1[1] = USB_DT_INTERFACE;
    a1[2] = 0; a1[3] = 1; a1[4] = 1;
    a1[5] = c_alt1;

    uint8_t *e1 = out + 27;
    e1[0] = 7; e1[1] = USB_DT_ENDPOINT;
    e1[2] = 0x81; e1[3] = 0x03; e1[4] = 8; e1[5] = 0; e1[6] = 1;
    return total;
}

static void harness_reset(void)
{
    vsf_test_sched_reset();
    vsf_test_alloc_reset();
    memset(&s_hcd, 0, sizeof(s_hcd));
    memset(&s_usbh, 0, sizeof(s_usbh));
    s_hid_live = s_hid_probe_calls = s_hid_disc_calls = 0;
    s_msc_live = s_msc_probe_calls = s_msc_disc_calls = 0;
    s_wild_live = s_wild_probe_calls = s_wild_disc_calls = 0;
    memset(s_ifs_probe_cnt, 0, sizeof(s_ifs_probe_cnt));
    memset(s_ifs_disc_cnt, 0, sizeof(s_ifs_disc_cnt));
    memset(s_ifs_live, 0, sizeof(s_ifs_live));
    memset(s_ifs_gen, 0, sizeof(s_ifs_gen));
    memset(s_ifs_last_disc_gen, 0, sizeof(s_ifs_last_disc_gen));
    s_hid_fail_probe = false;
    s_msc_fail_probe = false;
    s_wild_enable = false;
    s_reject_on_match = false;
    s_last_matched_alt = 0xFF;

    s_usbh.drv = &s_mock_hcd_drv;
    assert(vk_usbh_init(&s_usbh) == VSF_ERR_NONE);
    vk_usbh_register_class(&s_usbh, &s_cls_wild);
    vk_usbh_register_class(&s_usbh, &s_cls_msc);
    vk_usbh_register_class(&s_usbh, &s_cls_hid);
    assert(vsf_test_sched_drain(16) == 1);
}

static void drive_to_quiescent(int max_iters)
{
    for (int i = 0; i < max_iters; i++) {
        if (vsf_test_sched_step()) {
            continue;
        }
        if (s_hcd.pending_urb != NULL) {
            vk_usbh_hcd_urb_t *u = s_hcd.pending_urb;
            s_hcd.pending_urb = NULL;
            mock_hcd_fill_and_complete(u);
            continue;
        }
        if (vsf_test_timer_is_armed()) {
            vsf_test_sched_fire_timer();
            continue;
        }
        break;
    }
}

static void test_targeted_conformance(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);

    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    assert(dev->devnum == 1);
    drive_to_quiescent(64);

    assert(s_usbh.dev_new == NULL);
    assert(s_usbh.parser == NULL);
    assert(dev->devnum == 1);
    assert(dev->num_of_ifs == 1);
    assert(s_hid_live == 1);
    assert(s_wild_probe_calls == 0);
    assert(vsf_test_crit_balance() == 0);
    assert(vsf_bitmap_get(&s_usbh.device_bitmap, 1) != 0);

    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_hid_live == 0);
    assert(s_hid_disc_calls == 1);
    assert(vsf_bitmap_get(&s_usbh.device_bitmap, 1) == 0);
    assert(s_hcd.hcd_dev_allocs == s_hcd.hcd_dev_frees);
    assert(s_hcd.hcd_urb_allocs == s_hcd.hcd_urb_frees);
    assert(vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 8, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.reset_ticks = 2;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[0], 1,
        0x03, 0x00, 0x00, 0x08, 0x06, 0x50);

    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_FULL, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
    assert(s_hcd.reset_count == 1);
    assert(s_usbh.dev_new == NULL);
    assert(s_usbh.parser == NULL);
    assert(s_hid_live == 1 && s_msc_live == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_hid_live == 0 && s_msc_live == 0);
    assert(vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[0], 1,
        0x03, 0x00, 0x00, 0xFF, 0x00, 0x00);
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    drive_to_quiescent(64);
    assert(s_hid_live == 1 && s_msc_live == 0);
    assert(dev->ifs[0].drv == &s_hid_drv);
    assert(dev->ifs[1].drv == NULL);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_hid_live == 0 && vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2alt(s_hcd.profile.cfg_desc[0], 1, 0xFF, 0x03);
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    drive_to_quiescent(64);
    assert(s_hid_live == 1);
    assert(s_last_matched_alt == 1);
    assert(dev->ifs[0].cur_alt == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.profile.fail_urb_at_submit = 1;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    drive_to_quiescent(64);
    assert(s_hcd.reset_count == 1);
    assert(s_hid_live == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.defer_complete = true;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    for (int i = 0; i < 4; i++) {
        vsf_test_sched_step();
        if (s_hcd.pending_urb != NULL) {
            vk_usbh_hcd_urb_t *u = s_hcd.pending_urb;
            s_hcd.pending_urb = NULL;
            mock_hcd_fill_and_complete(u);
        }
    }
    assert(dev->devnum == 1);
    assert(s_usbh.dev_new == dev);
    vk_usbh_disconnect_device(&s_usbh, dev);
    drive_to_quiescent(32);
    assert(s_usbh.dev_new == NULL);
    assert(s_usbh.parser == NULL);
    assert(vsf_bitmap_get(&s_usbh.device_bitmap, 1) == 0);
    assert(vsf_test_alloc_live_count() == 0);

    printf("[PASS] targeted_conformance\n");
}

static uint32_t xorshift32(uint32_t *st)
{
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static void test_random_diff(uint32_t seed, int steps)
{
    harness_reset();
    vk_usbh_dev_t *live_devs[VSF_USBH_CFG_MAX_DEVICE];
    uint8_t ref_addr[VSF_USBH_CFG_MAX_DEVICE];
    int ref_ifs_bound[VSF_USBH_CFG_MAX_DEVICE];
    bool ref_bm[VSF_USBH_CFG_MAX_DEVICE];
    memset(live_devs, 0, sizeof(live_devs));
    memset(ref_addr, 0, sizeof(ref_addr));
    memset(ref_ifs_bound, 0, sizeof(ref_ifs_bound));
    memset(ref_bm, 0, sizeof(ref_bm));
    ref_bm[0] = true;

    int live_cnt = 0;
    int total_bound_ref = 0;
    uint32_t rng = seed;

    for (int step = 0; step < steps; step++) {
        uint32_t r = xorshift32(&rng) % 10;
        bool do_connect = (live_cnt == 0) || (live_cnt < VSF_USBH_CFG_MAX_DEVICE - 1 && r < 6);
        if (do_connect) {
            int slot = -1;
            for (int i = 0; i < VSF_USBH_CFG_MAX_DEVICE - 1; i++) {
                if (live_devs[i] == NULL) {
                    slot = i;
                    break;
                }
            }
            assert(slot >= 0);

            uint8_t expected_addr = 0;
            for (uint8_t a = 1; a < VSF_USBH_CFG_MAX_DEVICE; a++) {
                if (!ref_bm[a]) {
                    expected_addr = a;
                    break;
                }
            }
            assert(expected_addr != 0);

            memset(&s_hcd.profile, 0, sizeof(s_hcd.profile));
            bool high_speed = (xorshift32(&rng) & 1u) != 0;
            uint8_t mps = high_speed ? 64 : 8;
            make_std_dev_desc(s_hcd.profile.dev_desc, mps, 1);
            s_hcd.profile.dev_desc_len = 18;
            s_hcd.profile.reset_ticks = (int)(xorshift32(&rng) % 3);

            uint32_t shape = xorshift32(&rng) % 4;
            int expected_bound = 0;
            if (shape == 0) {
                s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
                expected_bound = 1;
            } else if (shape == 1) {
                s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[0], 1,
                    0x03, 0x00, 0x00, 0x08, 0x06, 0x50);
                expected_bound = 2;
            } else if (shape == 2) {
                s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[0], 1,
                    0x03, 0x00, 0x00, 0xFF, 0x00, 0x00);
                expected_bound = 1;
            } else {
                s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2alt(s_hcd.profile.cfg_desc[0], 1, 0xFF, 0x03);
                expected_bound = 1;
            }

            bool mid_disc_after_addr = (xorshift32(&rng) % 7) == 0;
            s_hcd.defer_complete = mid_disc_after_addr;

            vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh,
                high_speed ? USB_SPEED_HIGH : USB_SPEED_FULL, NULL, 0);
            assert(dev != NULL);
            assert(dev->devnum == expected_addr);

            if (mid_disc_after_addr) {
                int guard = 0;
                while (guard++ < 32 && s_usbh.dev_new != NULL && dev->devnum == 0) {
                    if (!vsf_test_sched_step()) {
                        if (s_hcd.pending_urb != NULL) {
                            vk_usbh_hcd_urb_t *u = s_hcd.pending_urb;
                            s_hcd.pending_urb = NULL;
                            mock_hcd_fill_and_complete(u);
                        } else if (vsf_test_timer_is_armed()) {
                            vsf_test_sched_fire_timer();
                        }
                    }
                }
                assert(dev->devnum == expected_addr);
                vk_usbh_disconnect_device(&s_usbh, dev);
                s_hcd.defer_complete = false;
                drive_to_quiescent(32);
                assert(s_usbh.dev_new == NULL);
                assert(s_usbh.parser == NULL);
            } else {
                drive_to_quiescent(64);
                assert(s_usbh.dev_new == NULL);
                assert(s_usbh.parser == NULL);
                assert(dev->devnum == expected_addr);
                live_devs[slot] = dev;
                ref_addr[slot] = expected_addr;
                ref_ifs_bound[slot] = expected_bound;
                ref_bm[expected_addr] = true;
                live_cnt++;
                total_bound_ref += expected_bound;
            }
        } else {
            int pick = (int)(xorshift32(&rng) % (uint32_t)(VSF_USBH_CFG_MAX_DEVICE - 1));
            for (int k = 0; k < VSF_USBH_CFG_MAX_DEVICE - 1; k++) {
                int idx = (pick + k) % (VSF_USBH_CFG_MAX_DEVICE - 1);
                if (live_devs[idx] != NULL) {
                    vk_usbh_disconnect_device(&s_usbh, live_devs[idx]);
                    ref_bm[ref_addr[idx]] = false;
                    total_bound_ref -= ref_ifs_bound[idx];
                    live_devs[idx] = NULL;
                    ref_addr[idx] = 0;
                    ref_ifs_bound[idx] = 0;
                    live_cnt--;
                    break;
                }
            }
        }

        for (uint8_t a = 1; a < VSF_USBH_CFG_MAX_DEVICE; a++) {
            assert((vsf_bitmap_get(&s_usbh.device_bitmap, a) != 0) == ref_bm[a]);
        }
        assert((s_hid_live + s_msc_live + s_wild_live) == total_bound_ref);
        assert((s_hcd.hcd_dev_allocs - s_hcd.hcd_dev_frees) == live_cnt);
        assert((s_hcd.hcd_urb_allocs - s_hcd.hcd_urb_frees) == live_cnt);
    }

    for (int i = 0; i < VSF_USBH_CFG_MAX_DEVICE - 1; i++) {
        if (live_devs[i] != NULL) {
            vk_usbh_disconnect_device(&s_usbh, live_devs[i]);
            live_devs[i] = NULL;
        }
    }
    assert(s_hid_live == 0 && s_msc_live == 0 && s_wild_live == 0);
    assert(s_hcd.hcd_dev_allocs == s_hcd.hcd_dev_frees);
    assert(s_hcd.hcd_urb_allocs == s_hcd.hcd_urb_frees);
    assert(vsf_test_alloc_live_count() == 0);
    printf("[PASS] random_diff (seed=0x%x, steps=%d)\n", seed, steps);
}

static void test_confirmed_defects_non_crashing(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.defer_complete = true;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL && dev->devnum == 1);
    assert(vsf_test_sched_step());
    assert(dev->devnum == 0);
    assert(s_usbh.parser->devnum_temp == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);
    drive_to_quiescent(16);
    assert(vsf_bitmap_get(&s_usbh.device_bitmap, 1) != 0);
    printf("[DEFECT-CONFIRMED] D2: mid-enum disconnect before SET_ADDRESS leaks device_bitmap bit 1 (dev->devnum==0)\n");

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 0);
    s_hcd.profile.dev_desc_len = 18;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    drive_to_quiescent(64);
    assert(s_usbh.dev_new == NULL && s_usbh.parser == NULL);
    assert(vsf_bitmap_get(&s_usbh.device_bitmap, 1) != 0);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(vsf_bitmap_get(&s_usbh.device_bitmap, 1) == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.profile.fail_urb_always_after = 4;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    drive_to_quiescent(60);
    assert(s_usbh.dev_new == dev);
    assert(s_hcd.reset_count >= 5);
    int leaked_before_disc = vsf_test_alloc_live_count();
    vk_usbh_disconnect_device(&s_usbh, dev);
    drive_to_quiescent(16);
    int leaked_after_disc = vsf_test_alloc_live_count();
    printf("[DEFECT-CONFIRMED] D4: unbounded retry loop (reset_count=%d, still enumerating) + retry desc_device leak (live_after=%d, before=%d)\n",
        s_hcd.reset_count, leaked_after_disc, leaked_before_disc);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 2);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0xFF, 0x00, 0x00);
    s_hcd.profile.cfg_desc_len[1] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[1], 2, 0x03, 0x00, 0x00);
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    drive_to_quiescent(64);
    assert(s_hid_live == 1);
    assert(dev->cur_config == 1);
    uint16_t cfg1_windex = s_hcd.last_req.bRequest == USB_REQ_SET_CONFIGURATION ? 1 : s_hcd.last_req.wIndex;
    (void)cfg1_windex;
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(vsf_test_alloc_live_count() == 1);
    printf("[DEFECT-CONFIRMED] D5: multi-config fallback leaks config 0 dev->ifs (live_allocs=%d after disconnect)\n",
        vsf_test_alloc_live_count());

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.profile.fail_submit_sync_on_req = USB_REQ_SET_CONFIGURATION;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    drive_to_quiescent(64);
    assert(s_usbh.dev_new == NULL && s_usbh.parser == NULL);
    assert(s_hid_live == 0 && s_hid_disc_calls == 1);
    assert(dev->ifs == NULL);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_hid_live == 0 && s_hid_disc_calls == 1);
    printf("[FIXED] D6: SET_CONFIGURATION sync fail disconnects bound interfaces before freeing dev->ifs\n");

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.profile.cfg_desc[0][1] = 0x99;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    drive_to_quiescent(64);
    assert(s_hcd.last_req.bRequest == USB_REQ_SET_CONFIGURATION);
    vk_usbh_disconnect_device(&s_usbh, dev);
    printf("[DEFECT-CONFIRMED] D13: non-USB_DT_CONFIG descriptor returns VSF_ERR_NONE and proceeds to SET_CONFIGURATION\n");

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_reject_on_match = true;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    s_hcd.defer_complete = true;
    drive_to_quiescent(64);
    s_hcd.defer_complete = false;
    assert(s_hid_disc_calls == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 2);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0xFF, 0x00, 0x00);
    s_hcd.profile.cfg_desc_len[1] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[1], 2, 0x03, 0x00, 0x00);
    s_hcd.profile.fail_submit_sync_on_req = USB_REQ_SET_CONFIGURATION;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    s_hcd.defer_complete = true;
    uint16_t observed_windex = 0xFFFF;
    for (int i = 0; i < 64; i++) {
        if (!vsf_test_sched_step()) {
            if (s_hcd.pending_urb != NULL) {
                vk_usbh_hcd_urb_t *u = s_hcd.pending_urb;
                if (u->setup_packet.bRequest == USB_REQ_GET_DESCRIPTOR &&
                    (u->setup_packet.wValue >> 8) == USB_DT_CONFIG &&
                    (u->setup_packet.wValue & 0xFF) == 1) {
                    observed_windex = u->setup_packet.wIndex;
                }
                s_hcd.pending_urb = NULL;
                mock_hcd_fill_and_complete(u);
            } else if (vsf_test_timer_is_armed()) {
                vsf_test_sched_fire_timer();
            } else {
                break;
            }
        }
    }
    assert(observed_windex == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);
    printf("[DEFECT-CONFIRMED] D15: vk_usbh_get_descriptor(USB_DT_CONFIG, idx=1) sends wIndex=%u (expected 0 per USB 2.0 9.4.3)\n",
        (unsigned)observed_windex);
}

static void probe_addr_oob(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    vk_usbh_dev_t *devs[VSF_USBH_CFG_MAX_DEVICE];
    for (int i = 0; i < VSF_USBH_CFG_MAX_DEVICE - 1; i++) {
        devs[i] = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
        assert(devs[i] != NULL);
        drive_to_quiescent(64);
    }
    vk_usbh_dev_t *overflow_dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    printf("probe_addr_oob: overflow_dev=%p devnum=%u\n",
        (void *)overflow_dev, overflow_dev ? (unsigned)overflow_dev->devnum : 0u);
}

static void probe_wtotal_zero(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = 9;
    memset(s_hcd.profile.cfg_desc[0], 0, 9);
    s_hcd.profile.cfg_desc[0][0] = 9;
    s_hcd.profile.cfg_desc[0][1] = USB_DT_CONFIG;
    s_hcd.profile.cfg_desc[0][2] = 0;
    s_hcd.profile.cfg_desc[0][3] = 0;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
}

static void probe_wtotal_short(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = 9;
    memset(s_hcd.profile.cfg_desc[0], 0, 9);
    s_hcd.profile.cfg_desc[0][0] = 9;
    s_hcd.profile.cfg_desc[0][1] = USB_DT_CONFIG;
    s_hcd.profile.cfg_desc[0][2] = 4;
    s_hcd.profile.cfg_desc[0][3] = 0;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
}

static void probe_blen_over(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = 9;
    memset(s_hcd.profile.cfg_desc[0], 0, 9);
    s_hcd.profile.cfg_desc[0][0] = 20;
    s_hcd.profile.cfg_desc[0][1] = USB_DT_CONFIG;
    s_hcd.profile.cfg_desc[0][2] = 9;
    s_hcd.profile.cfg_desc[0][3] = 0;
    s_hcd.profile.cfg_desc[0][4] = 1;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
}

static void probe_blen_zero(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.profile.cfg_desc[0][9] = 0;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
}

static void probe_bnumifs_under(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.profile.cfg_desc[0][4] = 3;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
}

static void probe_retry_desc_leak(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.profile.fail_urb_at_submit = 4;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
    vk_usbh_disconnect_device(&s_usbh, dev);
    printf("probe_retry_desc_leak: live_allocs=%d\n", vsf_test_alloc_live_count());
}

static void probe_ifnum_skip(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    s_hcd.profile.cfg_desc[0][9 + 2] = 1;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
}

static void test_actual_ifs_count_conformance(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0x03, 0x00, 0x00);
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
    assert(dev->num_of_ifs == 1);
    assert(s_ifs_probe_cnt[0] == 1 && s_ifs_probe_cnt[1] == 0);
    assert(s_ifs_live[0] == 1 && s_ifs_live[1] == 0);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_ifs_disc_cnt[0] == 1 && s_ifs_disc_cnt[1] == 0);
    assert(s_ifs_live[0] == 0 && s_ifs_live[1] == 0);
    assert(vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[0], 1,
        0x03, 0x00, 0x00, 0x08, 0x06, 0x50);
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
    assert(dev->num_of_ifs == 2);
    assert(s_ifs_probe_cnt[0] == 1 && s_ifs_probe_cnt[1] == 1);
    assert(s_ifs_live[0] == 1 && s_ifs_live[1] == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_ifs_disc_cnt[0] == 1 && s_ifs_disc_cnt[1] == 1);
    assert(s_ifs_live[0] == 0 && s_ifs_live[1] == 0);
    assert(vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 2);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[0], 1, 0xFF, 0x00, 0x00);
    s_hcd.profile.cfg_desc_len[1] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[1], 2,
        0x03, 0x00, 0x00, 0x08, 0x06, 0x50);
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
    assert(dev->cur_config == 1);
    assert(dev->num_of_ifs == 2);
    assert(s_ifs_probe_cnt[0] == 1 && s_ifs_probe_cnt[1] == 1);
    assert(s_ifs_live[0] == 1 && s_ifs_live[1] == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_ifs_disc_cnt[0] == 1 && s_ifs_disc_cnt[1] == 1);
    assert(s_ifs_live[0] == 0 && s_ifs_live[1] == 0);
    assert(vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 2);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[0], 1,
        0xFF, 0x00, 0x00, 0xFF, 0x00, 0x00);
    s_hcd.profile.cfg_desc_len[1] = make_cfg_desc_1ifs(s_hcd.profile.cfg_desc[1], 2, 0x03, 0x00, 0x00);
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
    assert(dev->cur_config == 1);
    assert(dev->num_of_ifs == 1);
    assert(s_ifs_probe_cnt[0] == 1 && s_ifs_probe_cnt[1] == 0);
    assert(s_ifs_live[0] == 1 && s_ifs_live[1] == 0);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_ifs_disc_cnt[0] == 1 && s_ifs_disc_cnt[1] == 0);
    assert(s_ifs_live[0] == 0 && s_ifs_live[1] == 0);
    assert(vsf_test_alloc_live_count() == 0);

    printf("[PASS] actual_ifs_count_conformance\n");
}

static void test_set_cfg_rollback_and_retry(void)
{
    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[0], 1,
        0x03, 0x00, 0x00, 0x08, 0x06, 0x50);
    s_hcd.profile.fail_submit_sync_on_req = USB_REQ_SET_CONFIGURATION;
    vk_usbh_dev_t *dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(64);
    assert(s_usbh.dev_new == NULL && s_usbh.parser == NULL);
    assert(dev->ifs == NULL && dev->num_of_ifs == 0);
    assert(s_ifs_probe_cnt[0] == 1 && s_ifs_probe_cnt[1] == 1);
    assert(s_ifs_disc_cnt[0] == 1 && s_ifs_disc_cnt[1] == 1);
    assert(s_ifs_live[0] == 0 && s_ifs_live[1] == 0);
    assert(s_ifs_last_disc_gen[0] == 1 && s_ifs_last_disc_gen[1] == 1);
    assert(s_hid_live == 0 && s_msc_live == 0);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_ifs_disc_cnt[0] == 1 && s_ifs_disc_cnt[1] == 1);
    assert(vsf_test_alloc_live_count() == 0);

    harness_reset();
    make_std_dev_desc(s_hcd.profile.dev_desc, 64, 1);
    s_hcd.profile.dev_desc_len = 18;
    s_hcd.profile.cfg_desc_len[0] = make_cfg_desc_2ifs(s_hcd.profile.cfg_desc[0], 1,
        0x03, 0x00, 0x00, 0x08, 0x06, 0x50);
    s_hcd.profile.fail_urb_once_on_req = USB_REQ_SET_CONFIGURATION;
    dev = vk_usbh_new_device(&s_usbh, USB_SPEED_HIGH, NULL, 0);
    assert(dev != NULL);
    drive_to_quiescent(128);
    assert(s_hcd.reset_count == 1);
    assert(s_usbh.dev_new == NULL && s_usbh.parser == NULL);
    assert(dev->num_of_ifs == 2);
    assert(s_ifs_probe_cnt[0] == 2 && s_ifs_probe_cnt[1] == 2);
    assert(s_ifs_disc_cnt[0] == 1 && s_ifs_disc_cnt[1] == 1);
    assert(s_ifs_last_disc_gen[0] == 1 && s_ifs_last_disc_gen[1] == 1);
    assert(s_ifs_gen[0] == 2 && s_ifs_gen[1] == 2);
    assert(s_ifs_live[0] == 1 && s_ifs_live[1] == 1);
    assert(s_hid_live == 1 && s_msc_live == 1);
    vk_usbh_disconnect_device(&s_usbh, dev);
    assert(s_ifs_disc_cnt[0] == 2 && s_ifs_disc_cnt[1] == 2);
    assert(s_ifs_last_disc_gen[0] == 2 && s_ifs_last_disc_gen[1] == 2);
    assert(s_ifs_live[0] == 0 && s_ifs_live[1] == 0);
    assert(s_hid_live == 0 && s_msc_live == 0);
    assert(vsf_test_alloc_live_count() == 0);

    printf("[PASS] set_cfg_rollback_and_retry\n");
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "--probe-addr-oob") == 0) { probe_addr_oob(); return 0; }
        if (strcmp(argv[1], "--probe-wtotal-zero") == 0) { probe_wtotal_zero(); return 0; }
        if (strcmp(argv[1], "--probe-wtotal-short") == 0) { probe_wtotal_short(); return 0; }
        if (strcmp(argv[1], "--probe-blen-over") == 0) { probe_blen_over(); return 0; }
        if (strcmp(argv[1], "--probe-blen-zero") == 0) { probe_blen_zero(); return 0; }
        if (strcmp(argv[1], "--probe-bnumifs-under") == 0) { probe_bnumifs_under(); return 0; }
        if (strcmp(argv[1], "--probe-ifnum-skip") == 0) { probe_ifnum_skip(); return 0; }
        if (strcmp(argv[1], "--probe-retry-desc-leak") == 0) { probe_retry_desc_leak(); return 0; }
        if (strcmp(argv[1], "--defects") == 0) { test_confirmed_defects_non_crashing(); return 0; }
    }

    test_targeted_conformance();
    test_actual_ifs_count_conformance();
    test_set_cfg_rollback_and_retry();
    test_random_diff(0x12345678u, 2000);
    test_random_diff(0xCAFEBABEu, 2000);
    return 0;
}
