#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_HID_CLASS_IMPLEMENT

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/HID/vsf_usbd_HID.h"

#define MOCK_EVT_QUEUE_CAP  64
#define MOCK_MSG_QUEUE_CAP  64

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    void *msg;
} mock_evt_item_t;

typedef struct {
    vsf_eda_t *hid_eda;
    bool hid_eda_alive;
    bool timer_armed;
    vsf_systimer_tick_t timer_tick;
    void *cur_msg;

    mock_evt_item_t evt_q[MOCK_EVT_QUEUE_CAP];
    size_t evt_head;
    size_t evt_tail;
    size_t evt_count;

    void *user_msg_q[MOCK_MSG_QUEUE_CAP];
    size_t user_msg_head;
    size_t user_msg_tail;
    size_t user_msg_count;

    bool in_active;
    vk_usbd_trans_t *in_trans;
    uint32_t in_send_calls;
    uint32_t in_accepted;
    uint32_t in_delivered;
    uint32_t in_rejected;
    uint32_t in_reject_next;
    uint32_t in_double_send;

    bool out_active;
    vk_usbd_trans_t *out_trans;
    uint32_t out_recv_calls;
    uint32_t out_accepted;
    uint32_t out_delivered;
    uint32_t out_rejected;
    uint32_t out_reject_next;
    uint32_t out_double_recv;

    uint32_t cb_count;
    vk_usbd_hid_report_t *cb_last_report;
    bool cb_auto_rearm_out;

    vk_usbd_ifs_t *ifs_ptr;
    uint8_t valid_ifs_no;
} mock_env_t;

static mock_env_t g_env;
static bool g_catch_assert = false;
static bool g_assert_hit = false;
static const char *g_assert_expr = NULL;
static int g_assert_line = 0;
static jmp_buf g_assert_jmp;

void usbd_hid_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_catch_assert) {
        g_assert_hit = true;
        g_assert_expr = expr;
        g_assert_line = line;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

static void mock_reset(vk_usbd_ifs_t *ifs, uint8_t valid_ifs_no)
{
    memset(&g_env, 0, sizeof(g_env));
    g_env.ifs_ptr = ifs;
    g_env.valid_ifs_no = valid_ifs_no;
}

static void mock_push_evt(vsf_eda_t *eda, vsf_evt_t evt, void *msg)
{
    if (g_env.evt_count >= MOCK_EVT_QUEUE_CAP) {
        fprintf(stderr, "mock_evt_q overflow\n");
        abort();
    }
    g_env.evt_q[g_env.evt_tail].eda = eda;
    g_env.evt_q[g_env.evt_tail].evt = evt;
    g_env.evt_q[g_env.evt_tail].msg = msg;
    g_env.evt_tail = (g_env.evt_tail + 1) % MOCK_EVT_QUEUE_CAP;
    g_env.evt_count++;
}

static bool mock_step_one_evt(void)
{
    if (g_env.evt_count == 0) {
        return false;
    }
    mock_evt_item_t item = g_env.evt_q[g_env.evt_head];
    g_env.evt_head = (g_env.evt_head + 1) % MOCK_EVT_QUEUE_CAP;
    g_env.evt_count--;
    if (!g_env.hid_eda_alive || item.eda != g_env.hid_eda) {
        return true;
    }
    g_env.cur_msg = item.msg;
    item.eda->fn.evthandler(item.eda, item.evt);
    g_env.cur_msg = NULL;
    return true;
}

static void mock_drain_evts(void)
{
    while (mock_step_one_evt()) {
    }
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_env.hid_eda = pthis;
    g_env.hid_eda_alive = true;
    mock_push_evt(pthis, VSF_EVT_INIT, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    if (pthis == g_env.hid_eda) {
        g_env.hid_eda_alive = false;
        g_env.timer_armed = false;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    mock_push_evt(pthis, evt, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *pthis, void *msg)
{
    if (pthis == g_env.hid_eda) {
        mock_push_evt(pthis, VSF_EVT_MESSAGE, msg);
    } else {
        if (g_env.user_msg_count >= MOCK_MSG_QUEUE_CAP) {
            fprintf(stderr, "user_msg_q overflow\n");
            abort();
        }
        g_env.user_msg_q[g_env.user_msg_tail] = msg;
        g_env.user_msg_tail = (g_env.user_msg_tail + 1) % MOCK_MSG_QUEUE_CAP;
        g_env.user_msg_count++;
    }
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return g_env.cur_msg;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    g_env.timer_armed = true;
    g_env.timer_tick = tick;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    g_env.in_send_calls++;
    if (g_env.in_reject_next > 0) {
        g_env.in_reject_next--;
        g_env.in_rejected++;
        return VSF_ERR_NOT_READY;
    }
    if (g_env.in_active) {
        g_env.in_double_send++;
    }
    g_env.in_active = true;
    g_env.in_trans = trans;
    g_env.in_accepted++;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    g_env.out_recv_calls++;
    if (g_env.out_reject_next > 0) {
        g_env.out_reject_next--;
        g_env.out_rejected++;
        return VSF_ERR_NOT_READY;
    }
    if (g_env.out_active) {
        g_env.out_double_recv++;
    }
    g_env.out_active = true;
    g_env.out_trans = trans;
    g_env.out_accepted++;
    return VSF_ERR_NONE;
}

vk_usbd_ifs_t *vk_usbd_get_ifs(vk_usbd_dev_t *dev, uint_fast8_t ifs_no)
{
    (void)dev;
    if (ifs_no == g_env.valid_ifs_no) {
        return g_env.ifs_ptr;
    }
    return NULL;
}

vk_usbd_desc_t *vk_usbd_get_descriptor(vk_usbd_desc_t *desc,
        uint_fast8_t desc_num, uint_fast8_t type,
        uint_fast8_t index, uint_fast16_t langid)
{
    for (uint_fast8_t i = 0; i < desc_num; i++) {
        if ((desc[i].type == type) && (desc[i].index == index) && (desc[i].langid == langid)) {
            return &desc[i];
        }
    }
    return NULL;
}

static vsf_err_t test_on_report(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report)
{
    g_env.cb_count++;
    g_env.cb_last_report = report;
    if (g_env.cb_auto_rearm_out && report != NULL && report->type == USB_HID_REPORT_OUTPUT) {
        vk_usbd_hid_out_report_processed(hid, report);
    }
    return VSF_ERR_NONE;
}

typedef struct {
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ifs;
    vk_usbd_hid_t hid;
    vk_usbd_hid_report_t reports[4];
    vk_usbd_desc_t descs[1];
    uint8_t report_desc[4];
    uint8_t in0_buf[4];
    uint8_t in1_buf[4];
    uint8_t out_buf[4];
    uint8_t feat_buf[4];
    uint8_t rx_buf[8];
    vsf_eda_t user_eda;
} hid_fixture_t;

static void fixture_init(hid_fixture_t *f, bool has_report_id, bool notify_eda)
{
    memset(f, 0, sizeof(*f));
    f->report_desc[0] = 0x05;
    f->report_desc[1] = 0x01;
    f->descs[0].type = USB_HID_DT_REPORT;
    f->descs[0].index = 0;
    f->descs[0].langid = 0;
    f->descs[0].size = sizeof(f->report_desc);
    f->descs[0].buffer = f->report_desc;

    f->reports[0].type = USB_HID_REPORT_INPUT;
    f->reports[0].id = has_report_id ? 1 : 0;
    f->reports[0].mem.buffer = f->in0_buf;
    f->reports[0].mem.size = sizeof(f->in0_buf);
    f->reports[0].idle = 0;

    f->reports[1].type = USB_HID_REPORT_INPUT;
    f->reports[1].id = has_report_id ? 2 : 1;
    f->reports[1].mem.buffer = f->in1_buf;
    f->reports[1].mem.size = sizeof(f->in1_buf);
    f->reports[1].idle = 0;

    f->reports[2].type = USB_HID_REPORT_OUTPUT;
    f->reports[2].id = has_report_id ? 3 : 0;
    f->reports[2].mem.buffer = f->out_buf;
    f->reports[2].mem.size = sizeof(f->out_buf);
    f->reports[2].idle = 0;

    f->reports[3].type = USB_HID_REPORT_FEATURE;
    f->reports[3].id = has_report_id ? 4 : 0;
    f->reports[3].mem.buffer = f->feat_buf;
    f->reports[3].mem.size = sizeof(f->feat_buf);
    f->reports[3].idle = 0;

    f->hid.ep_in = 0x81;
    f->hid.ep_out = 0x01;
    f->hid.num_of_report = 4;
    f->hid.reports = f->reports;
    f->hid.has_report_id = has_report_id ? 1 : 0;
    f->hid.notify_eda = notify_eda ? 1 : 0;
    f->hid.desc_num = 1;
    f->hid.desc = f->descs;
    f->hid.rx_buffer.buffer = f->rx_buf;
    f->hid.rx_buffer.size = sizeof(f->rx_buf);
    if (notify_eda) {
        f->hid.eda = &f->user_eda;
    } else {
        f->hid.on_report = test_on_report;
    }

    f->ifs.class_op = &vk_usbd_hid;
    f->ifs.class_param = &f->hid;

    mock_reset(&f->ifs, 0);
}

static void fixture_start(hid_fixture_t *f)
{
    vsf_err_t err = vk_usbd_hid.init(&f->dev, &f->ifs);
    if (err != VSF_ERR_NONE) {
        fprintf(stderr, "vk_usbd_hid.init failed: %d\n", (int)err);
        abort();
    }
    mock_drain_evts();
}

static void fixture_complete_in(hid_fixture_t *f)
{
    if (!g_env.in_active) {
        fprintf(stderr, "fixture_complete_in when not active\n");
        abort();
    }
    vk_usbd_trans_t *t = g_env.in_trans;
    g_env.in_active = false;
    g_env.in_trans = NULL;
    g_env.in_delivered++;
    vsf_eda_post_msg(t->eda, t);
    mock_drain_evts();
}

static void fixture_complete_out(hid_fixture_t *f, const uint8_t *data, uint16_t len)
{
    if (!g_env.out_active) {
        fprintf(stderr, "fixture_complete_out when not active\n");
        abort();
    }
    vk_usbd_trans_t *t = g_env.out_trans;
    if (len > t->size) {
        fprintf(stderr, "fixture_complete_out len > rx_buffer.size\n");
        abort();
    }
    if (len > 0 && data != NULL) {
        memcpy(f->rx_buf, data, len);
    }
    t->size = f->hid.rx_buffer.size - len;
    g_env.out_active = false;
    g_env.out_trans = NULL;
    g_env.out_delivered++;
    vsf_eda_post_msg(t->eda, t);
    mock_drain_evts();
}

static void fixture_timer_tick(hid_fixture_t *f)
{
    (void)f;
    if (!g_env.timer_armed) {
        return;
    }
    g_env.timer_armed = false;
    vsf_eda_post_evt(g_env.hid_eda, VSF_EVT_TIMER);
    mock_drain_evts();
}

static void check_bug2_get_idle(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);
    f.reports[0].idle = 7;

    f.dev.ctrl_handler.request.bRequestType = 0xA1;
    f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_GET_IDLE;
    f.dev.ctrl_handler.request.wValue = 0x0001;
    f.dev.ctrl_handler.request.wIndex = 0;
    f.dev.ctrl_handler.request.wLength = 1;
    vsf_err_t spec_rc = vk_usbd_hid.request_prepare(&f.dev, &f.ifs);

    f.dev.ctrl_handler.request.wValue = (USB_HID_REPORT_INPUT << 8) | 1;
    vsf_err_t noncompliant_rc = vk_usbd_hid.request_prepare(&f.dev, &f.ifs);

    if (spec_rc != VSF_ERR_FAIL || noncompliant_rc != VSF_ERR_NONE) {
        fprintf(stderr, "BUG-2 probe unexpected: spec_rc=%d noncompliant_rc=%d\n",
                (int)spec_rc, (int)noncompliant_rc);
        abort();
    }
    printf("CONFIRMED BUG-2 [vsf_usbd_HID.c:253-274] GET_IDLE wValue=0x0001 returns VSF_ERR_FAIL (%d); only non-compliant wValue=0x0101 succeeds (%d)\n",
           (int)spec_rc, (int)noncompliant_rc);
}

static void check_bug3_set_protocol(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);

    f.dev.ctrl_handler.request.bRequestType = 0x21;
    f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_SET_PROTOCOL;
    f.dev.ctrl_handler.request.wValue = USB_HID_PROTOCOL_REPORT;
    f.dev.ctrl_handler.request.wIndex = 0;
    f.dev.ctrl_handler.request.wLength = 0;
    vsf_err_t spec_rc = vk_usbd_hid.request_prepare(&f.dev, &f.ifs);

    f.dev.ctrl_handler.request.wLength = 1;
    vsf_err_t wrong_len_rc = vk_usbd_hid.request_prepare(&f.dev, &f.ifs);

    if (spec_rc != VSF_ERR_FAIL || wrong_len_rc != VSF_ERR_NONE || f.dev.ctrl_handler.trans.size != 0) {
        fprintf(stderr, "BUG-3 probe unexpected: spec_rc=%d wrong_len_rc=%d trans_size=%u\n",
                (int)spec_rc, (int)wrong_len_rc, (unsigned)f.dev.ctrl_handler.trans.size);
        abort();
    }
    printf("CONFIRMED BUG-3 [vsf_usbd_HID.c:303-310] SET_PROTOCOL wLength=0 returns VSF_ERR_FAIL (%d); non-compliant wLength=1 returns VSF_ERR_NONE with trans.size=%u\n",
           (int)spec_rc, (unsigned)f.dev.ctrl_handler.trans.size);
}

static void check_bug4_idle_cnt_wrap(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);

    f.reports[0].idle = 255;
    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[1]);
    mock_drain_evts();
    if (!f.hid.busy) {
        fprintf(stderr, "BUG-4 setup failed: hid not busy\n");
        abort();
    }

    for (int i = 0; i < 255; i++) {
        fixture_timer_tick(&f);
    }
    uint8_t at_255 = f.reports[0].idle_cnt;
    fixture_timer_tick(&f);
    uint8_t at_256 = f.reports[0].idle_cnt;

    if (at_255 != 255 || at_256 != 0) {
        fprintf(stderr, "BUG-4 probe unexpected: at_255=%u at_256=%u\n", at_255, at_256);
        abort();
    }
    printf("CONFIRMED BUG-4 [vsf_usbd_HID.c:166-168] idle_cnt wraps uint8_t 255->0 while busy (at_255=%u, at_256=%u)\n",
           at_255, at_256);
}

static void check_bug5_round_robin_no_wrap(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);

    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);
    mock_drain_evts();
    if (!f.hid.busy || f.hid.cur_report != 1) {
        fprintf(stderr, "BUG-5 setup failed: busy=%u cur_report=%u\n", f.hid.busy, f.hid.cur_report);
        abort();
    }

    fixture_complete_in(&f);
    if (f.hid.busy || f.hid.cur_report != 4) {
        fprintf(stderr, "BUG-5 step2 unexpected: busy=%u cur_report=%u\n", f.hid.busy, f.hid.cur_report);
        abort();
    }

    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);
    mock_drain_evts();
    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);
    fixture_complete_in(&f);

    if (f.hid.busy || !f.reports[0].changed) {
        fprintf(stderr, "BUG-5 probe unexpected: busy=%u reports[0].changed=%u cur_report=%u\n",
                f.hid.busy, f.reports[0].changed, f.hid.cur_report);
        abort();
    }
    printf("CONFIRMED BUG-5 [vsf_usbd_HID.c:180-206] process_in_report exits with busy=%u while reports[0].changed=%u (no wrap-around from cur_report=1)\n",
           f.hid.busy, f.reports[0].changed);
}

static void check_bug6_out_zlp_and_unknown_stall(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);

    fixture_complete_out(&f, NULL, 0);
    bool zlp_stalled = !g_env.out_active;

    fixture_init(&f, true, false);
    fixture_start(&f);
    uint8_t bad_pkt[4] = { 99, 1, 2, 3 };
    fixture_complete_out(&f, bad_pkt, sizeof(bad_pkt));
    bool unknown_id_stalled = !g_env.out_active;

    if (!zlp_stalled || !unknown_id_stalled) {
        fprintf(stderr, "BUG-6 probe unexpected: zlp_stalled=%d unknown_id_stalled=%d\n",
                zlp_stalled, unknown_id_stalled);
        abort();
    }
    printf("CONFIRMED BUG-6 [vsf_usbd_HID.c:144-160] OUT ep permanently stalls (out_active=0) on ZLP and unknown report_id\n");
}

static void check_bug7_report_from_control_race(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, true);
    fixture_start(&f);

    uint8_t out_pkt[4] = { 3, 0xAA, 0xBB, 0xCC };
    fixture_complete_out(&f, out_pkt, sizeof(out_pkt));
    if (g_env.out_active || g_env.user_msg_count != 1) {
        fprintf(stderr, "BUG-7a setup failed\n");
        abort();
    }

    f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_GET_REPORT;
    f.dev.ctrl_handler.request.wValue = (USB_HID_REPORT_INPUT << 8) | 1;
    vk_usbd_hid.request_process(&f.dev, &f.ifs);

    vk_usbd_hid_out_report_processed(&f.hid, &f.reports[2]);
    bool race_a_stalled = !g_env.out_active;

    fixture_init(&f, true, true);
    fixture_start(&f);
    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);
    mock_drain_evts();

    f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_SET_REPORT;
    f.dev.ctrl_handler.request.wValue = (USB_HID_REPORT_OUTPUT << 8) | 3;
    vk_usbd_hid.request_process(&f.dev, &f.ifs);

    fixture_complete_in(&f);

    vk_usbd_hid_out_report_processed(&f.hid, &f.reports[2]);
    bool race_b_double_arm = (g_env.out_double_recv > 0);

    if (!race_a_stalled || !race_b_double_arm) {
        fprintf(stderr, "BUG-7 probe unexpected: race_a_stalled=%d race_b_double_arm=%d\n",
                race_a_stalled, race_b_double_arm);
        abort();
    }
    printf("CONFIRMED BUG-7 [vsf_usbd_HID.c:98-105,138,334] report_from_control race: (a) OUT stall after GET_REPORT=%d, (b) OUT double-arm after IN complete=%u\n",
           race_a_stalled, g_env.out_double_recv);
}

static void check_bug8_out_size_assert(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);

    uint8_t short_pkt[2] = { 3, 0x55 };
    g_catch_assert = true;
    g_assert_hit = false;
    if (setjmp(g_assert_jmp) == 0) {
        fixture_complete_out(&f, short_pkt, sizeof(short_pkt));
    }
    g_catch_assert = false;

    if (!g_assert_hit) {
        fprintf(stderr, "BUG-8 probe unexpected: assert not triggered\n");
        abort();
    }
    printf("CONFIRMED BUG-8 [vsf_usbd_HID.c:%d] host OUT packet len=2 != report->mem.size=4 triggers VSF_USB_ASSERT(%s)\n",
           g_assert_line, g_assert_expr);
}

static void check_bug9_reset_dirty_state(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);

    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);
    mock_drain_evts();
    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);

    f.hid.protocol = USB_HID_PROTOCOL_BOOT;
    f.hid.report_from_control = 1;

    vk_usbd_hid.fini(&f.dev, &f.ifs);
    fixture_start(&f);

    if (!f.reports[0].changed || f.hid.cur_report == 0 || !f.hid.report_from_control || f.hid.protocol != USB_HID_PROTOCOL_BOOT) {
        fprintf(stderr, "BUG-9 probe unexpected: changed=%u cur_report=%u rfc=%u proto=%u\n",
                f.reports[0].changed, f.hid.cur_report, f.hid.report_from_control, f.hid.protocol);
        abort();
    }
    printf("CONFIRMED BUG-9 [vsf_usbd_HID.c:115-135,211-232] fini+re-init leaves stale changed=%u cur_report=%u report_from_control=%u protocol=%u\n",
           f.reports[0].changed, f.hid.cur_report, f.hid.report_from_control, f.hid.protocol);
}

static void check_bug10_set_report_null_buffer(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    f.reports[3].mem.buffer = NULL;
    fixture_start(&f);

    f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_SET_REPORT;
    f.dev.ctrl_handler.request.wValue = (USB_HID_REPORT_FEATURE << 8) | 4;
    f.dev.ctrl_handler.request.wLength = 4;
    vsf_err_t rc = vk_usbd_hid.request_prepare(&f.dev, &f.ifs);

    if (rc != VSF_ERR_NONE || f.dev.ctrl_handler.trans.buffer != NULL || f.dev.ctrl_handler.trans.size != 4) {
        fprintf(stderr, "BUG-10 probe unexpected: rc=%d buf=%p size=%u\n",
                (int)rc, (void *)f.dev.ctrl_handler.trans.buffer, (unsigned)f.dev.ctrl_handler.trans.size);
        abort();
    }
    printf("CONFIRMED BUG-10 [vsf_usbd_HID.c:283-290] SET_REPORT with NULL report->mem.buffer returns VSF_ERR_NONE with trans.buffer=NULL, trans.size=%u\n",
           (unsigned)f.dev.ctrl_handler.trans.size);
}

static void repro_bug1_null_ifs_deref(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);

    f.dev.ctrl_handler.request.wIndex = 7;
    (void)vk_usbd_hid.get_desc(&f.dev, USB_HID_DT_REPORT, 0, 0);
}

typedef struct {
    bool active;
    bool in_busy;
    uint8_t cur_in_id;
    bool changed[2];
    uint8_t idle[2];
    uint8_t idle_cnt[2];
    bool out_armed;
    bool out_pending;
    uint8_t protocol;
    uint32_t in_sends;
    uint32_t out_recvs;
} oracle_t;

static uint32_t rng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void verify_oracle_sync(const hid_fixture_t *f, const oracle_t *o, int step)
{
    if (f->hid.busy != (o->in_busy ? 1u : 0u)) {
        fprintf(stderr, "DIFF MISMATCH step=%d: busy C=%u oracle=%u\n", step, f->hid.busy, o->in_busy);
        abort();
    }
    if (o->in_busy && f->hid.cur_in_id != o->cur_in_id) {
        fprintf(stderr, "DIFF MISMATCH step=%d: cur_in_id C=%u oracle=%u\n", step, f->hid.cur_in_id, o->cur_in_id);
        abort();
    }
    if (g_env.in_active != o->in_busy) {
        fprintf(stderr, "DIFF MISMATCH step=%d: in_active C=%d oracle=%d\n", step, g_env.in_active, o->in_busy);
        abort();
    }
    if (g_env.out_active != o->out_armed) {
        fprintf(stderr, "DIFF MISMATCH step=%d: out_active C=%d oracle=%d\n", step, g_env.out_active, o->out_armed);
        abort();
    }
    if (g_env.in_send_calls != o->in_sends || g_env.out_recv_calls != o->out_recvs) {
        fprintf(stderr, "DIFF MISMATCH step=%d: sends C=%u/%u recvs C=%u/%u\n",
                step, g_env.in_send_calls, o->in_sends, g_env.out_recv_calls, o->out_recvs);
        abort();
    }
    if (g_env.in_accepted != o->in_sends || g_env.out_accepted != o->out_recvs ||
        (g_env.in_accepted - g_env.in_delivered) != (o->in_busy ? 1u : 0u) ||
        (g_env.out_accepted - g_env.out_delivered) != (o->out_armed ? 1u : 0u)) {
        fprintf(stderr, "DIFF MISMATCH step=%d: in acc/del=%u/%u out acc/del=%u/%u\n",
                step, g_env.in_accepted, g_env.in_delivered,
                g_env.out_accepted, g_env.out_delivered);
        abort();
    }
    if (g_env.in_double_send != 0 || g_env.out_double_recv != 0) {
        fprintf(stderr, "DIFF MISMATCH step=%d: double_send=%u double_recv=%u\n",
                step, g_env.in_double_send, g_env.out_double_recv);
        abort();
    }
    if (f->reports[2].changed != o->changed[0] || f->reports[2].idle != o->idle[0]) {
        fprintf(stderr, "DIFF MISMATCH step=%d: changed C=%d/%d idle C=%u/%u\n",
                step, f->reports[2].changed, o->changed[0], f->reports[2].idle, o->idle[0]);
        abort();
    }
    if (f->hid.protocol != o->protocol) {
        fprintf(stderr, "DIFF MISMATCH step=%d: protocol C=%u oracle=%u\n", step, f->hid.protocol, o->protocol);
        abort();
    }
}

static void oracle_dispatch_in_single(oracle_t *o)
{
    if (o->in_busy) {
        return;
    }
    if (o->changed[0] || (o->idle[0] != 0 && o->idle_cnt[0] >= o->idle[0])) {
        o->in_busy = true;
        o->cur_in_id = 1;
        o->changed[0] = false;
        o->idle_cnt[0] = 0;
        o->in_sends++;
    }
}

static void run_random_diff(uint32_t seed, int steps)
{
    hid_fixture_t f;
    oracle_t o;
    fixture_init(&f, true, false);
    vk_usbd_hid_report_t in_rep = f.reports[0];
    vk_usbd_hid_report_t out_rep = f.reports[2];
    vk_usbd_hid_report_t feat_rep = f.reports[3];
    f.hid.num_of_report = 3;
    f.reports[0] = out_rep;
    f.reports[1] = feat_rep;
    f.reports[2] = in_rep;
    f.hid.protocol = USB_HID_PROTOCOL_REPORT;
    fixture_start(&f);

    memset(&o, 0, sizeof(o));
    o.active = true;
    o.out_armed = true;
    o.out_recvs = 1;
    o.protocol = USB_HID_PROTOCOL_REPORT;

    uint32_t rng = seed;
    for (int s = 0; s < steps; s++) {
        uint32_t op = rng_next(&rng) % 10;
        switch (op) {
        case 0:
            if (!o.changed[0]) {
                vk_usbd_hid_in_report_changed(&f.hid, &f.reports[2]);
                mock_drain_evts();
                o.changed[0] = true;
                oracle_dispatch_in_single(&o);
            }
            break;
        case 1:
            if (o.in_busy) {
                fixture_complete_in(&f);
                o.in_busy = false;
                oracle_dispatch_in_single(&o);
            }
            break;
        case 2:
            if (o.idle_cnt[0] < 200) {
                fixture_timer_tick(&f);
                if (o.idle[0] != 0) {
                    o.idle_cnt[0]++;
                }
                oracle_dispatch_in_single(&o);
            }
            break;
        case 3:
            if (o.out_armed) {
                uint8_t pkt[4] = { 3, (uint8_t)(s & 0xFF), 0x11, 0x22 };
                fixture_complete_out(&f, pkt, sizeof(pkt));
                o.out_armed = false;
                o.out_pending = true;
                if (memcmp(f.out_buf, pkt, sizeof(pkt)) != 0) {
                    fprintf(stderr, "OUT payload mismatch at step %d\n", s);
                    abort();
                }
            }
            break;
        case 4:
            if (o.out_pending) {
                vk_usbd_hid_out_report_processed(&f.hid, &f.reports[0]);
                o.out_pending = false;
                o.out_armed = true;
                o.out_recvs++;
            }
            break;
        case 5: {
            uint8_t new_idle = (uint8_t)(rng_next(&rng) % 4);
            f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_SET_IDLE;
            f.dev.ctrl_handler.request.wValue = (uint16_t)((new_idle << 8) | ((rng_next(&rng) & 1) ? 0 : 1));
            f.dev.ctrl_handler.request.wLength = 0;
            if (vk_usbd_hid.request_prepare(&f.dev, &f.ifs) != VSF_ERR_NONE) {
                fprintf(stderr, "SET_IDLE failed at step %d\n", s);
                abort();
            }
            o.idle[0] = new_idle;
            break;
        }
        case 6: {
            f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_GET_PROTOCOL;
            f.dev.ctrl_handler.request.wValue = 0;
            f.dev.ctrl_handler.request.wLength = 1;
            if (vk_usbd_hid.request_prepare(&f.dev, &f.ifs) != VSF_ERR_NONE) {
                fprintf(stderr, "GET_PROTOCOL failed at step %d\n", s);
                abort();
            }
            if (*(uint8_t *)f.dev.ctrl_handler.trans.buffer != o.protocol) {
                fprintf(stderr, "GET_PROTOCOL mismatch at step %d\n", s);
                abort();
            }
            break;
        }
        case 7:
            if (!o.out_pending) {
                f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_GET_REPORT;
                f.dev.ctrl_handler.request.wValue = (USB_HID_REPORT_INPUT << 8) | 1;
                f.dev.ctrl_handler.request.wLength = 4;
                if (vk_usbd_hid.request_prepare(&f.dev, &f.ifs) != VSF_ERR_NONE ||
                    vk_usbd_hid.request_process(&f.dev, &f.ifs) != VSF_ERR_NONE) {
                    fprintf(stderr, "GET_REPORT failed at step %d\n", s);
                    abort();
                }
            }
            break;
        case 8:
            if (!o.out_pending) {
                f.dev.ctrl_handler.request.bRequest = USB_HID_REQ_SET_REPORT;
                f.dev.ctrl_handler.request.wValue = (USB_HID_REPORT_FEATURE << 8) | 4;
                f.dev.ctrl_handler.request.wLength = 4;
                if (vk_usbd_hid.request_prepare(&f.dev, &f.ifs) != VSF_ERR_NONE ||
                    vk_usbd_hid.request_process(&f.dev, &f.ifs) != VSF_ERR_NONE) {
                    fprintf(stderr, "SET_REPORT(FEATURE) failed at step %d\n", s);
                    abort();
                }
            }
            break;
        case 9: {
            f.dev.ctrl_handler.request.wIndex = 0;
            vk_usbd_desc_t *d = vk_usbd_hid.get_desc(&f.dev, USB_HID_DT_REPORT, 0, 0);
            if (d != &f.descs[0]) {
                fprintf(stderr, "get_desc valid failed at step %d\n", s);
                abort();
            }
            break;
        }
        }
        verify_oracle_sync(&f, &o, s);
    }

    printf("RANDOM DIFF PASS: seed=0x%08X steps=%d in_sends=%u out_recvs=%u\n",
           seed, steps, o.in_sends, o.out_recvs);
}

static void check_ep_reject_handling(void)
{
    hid_fixture_t f;
    fixture_init(&f, true, false);
    fixture_start(&f);

    g_env.in_reject_next = 1;
    vk_usbd_hid_in_report_changed(&f.hid, &f.reports[0]);
    mock_drain_evts();
    if (g_env.in_rejected != 1 || g_env.in_accepted != 0 || g_env.in_delivered != 0 ||
        g_env.in_active || f.hid.busy != 0 || !f.reports[0].changed) {
        fprintf(stderr, "IN REJECT FAIL: rej=%u acc=%u del=%u active=%d busy=%u changed=%u\n",
                g_env.in_rejected, g_env.in_accepted, g_env.in_delivered,
                g_env.in_active, f.hid.busy, f.reports[0].changed);
        exit(1);
    }

    fixture_timer_tick(&f);
    if (g_env.in_accepted != 1 || !g_env.in_active || f.hid.busy != 1 || f.reports[0].changed) {
        fprintf(stderr, "IN RETRY FAIL: acc=%u active=%d busy=%u changed=%u\n",
                g_env.in_accepted, g_env.in_active, f.hid.busy, f.reports[0].changed);
        exit(1);
    }
    fixture_complete_in(&f);
    if (g_env.in_delivered != 1 || g_env.in_accepted != g_env.in_delivered ||
        g_env.in_active || f.hid.busy != 0) {
        fprintf(stderr, "IN COMPLETE FAIL: acc=%u del=%u active=%d busy=%u\n",
                g_env.in_accepted, g_env.in_delivered, g_env.in_active, f.hid.busy);
        exit(1);
    }

    fixture_init(&f, true, false);
    g_env.out_reject_next = 1;
    fixture_start(&f);
    if (g_env.out_rejected != 1 || g_env.out_accepted != 0 || g_env.out_active) {
        fprintf(stderr, "OUT INIT REJECT FAIL: rej=%u acc=%u active=%d\n",
                g_env.out_rejected, g_env.out_accepted, g_env.out_active);
        exit(1);
    }
    fixture_timer_tick(&f);
    if (g_env.out_accepted != 1 || !g_env.out_active) {
        fprintf(stderr, "OUT INIT RETRY FAIL: acc=%u active=%d\n",
                g_env.out_accepted, g_env.out_active);
        exit(1);
    }

    uint8_t pkt1[4] = { 3, 0x11, 0x22, 0x33 };
    fixture_complete_out(&f, pkt1, sizeof(pkt1));
    if (g_env.out_delivered != 1 || g_env.out_active || memcmp(f.out_buf, pkt1, sizeof(pkt1)) != 0) {
        fprintf(stderr, "OUT RX1 FAIL: del=%u active=%d\n", g_env.out_delivered, g_env.out_active);
        exit(1);
    }

    g_env.out_reject_next = 1;
    vk_usbd_hid_out_report_processed(&f.hid, &f.reports[2]);
    if (g_env.out_rejected != 2 || g_env.out_accepted != 1 || g_env.out_active) {
        fprintf(stderr, "OUT REARM REJECT FAIL: rej=%u acc=%u active=%d\n",
                g_env.out_rejected, g_env.out_accepted, g_env.out_active);
        exit(1);
    }
    fixture_timer_tick(&f);
    if (g_env.out_accepted != 2 || !g_env.out_active) {
        fprintf(stderr, "OUT REARM RETRY FAIL: acc=%u active=%d\n",
                g_env.out_accepted, g_env.out_active);
        exit(1);
    }

    uint8_t pkt2[4] = { 3, 0x44, 0x55, 0x66 };
    fixture_complete_out(&f, pkt2, sizeof(pkt2));
    if (g_env.out_delivered != 2 || g_env.out_accepted != g_env.out_delivered ||
        memcmp(f.out_buf, pkt2, sizeof(pkt2)) != 0) {
        fprintf(stderr, "OUT RX2 FAIL: acc=%u del=%u\n", g_env.out_accepted, g_env.out_delivered);
        exit(1);
    }
    printf("EP REJECT CHECK PASS: in_rej=1 in_acc=1 in_del=1 out_rej=2 out_acc=2 out_del=2\n");
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-null-deref") == 0) {
        repro_bug1_null_ifs_deref();
        return 0;
    }

    check_bug2_get_idle();
    check_bug3_set_protocol();
    check_bug4_idle_cnt_wrap();
    check_bug5_round_robin_no_wrap();
    check_bug6_out_zlp_and_unknown_stall();
    check_bug7_report_from_control_race();
    check_bug8_out_size_assert();
    check_bug9_reset_dirty_state();
    check_bug10_set_report_null_buffer();
    check_ep_reject_handling();

    run_random_diff(0x12345678u, 10000);
    run_random_diff(0xCAFEBABEu, 10000);
    printf("ALL USBD_HID DIFF CHECKS COMPLETED\n");
    return 0;
}
