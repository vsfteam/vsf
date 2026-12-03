#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_HID_CLASS_INHERIT__
#define __VSF_USBH_XB1_CLASS_IMPLEMENT

#include "component/usb/vsf_usb_cfg.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/XB1/vsf_usbh_xb1.h"

#define MAX_EVTS 64

typedef struct {
    uint64_t id;
    uint32_t pre;
    uint32_t cur;
} rec_gp_t;

typedef struct {
    bool trap_assert;
    jmp_buf assert_jmp;
    int assert_hits;
    int assert_line;

    bool fail_hid_probe;
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs;
    vk_usbh_ifs_alt_parser_t alt_parser;
    struct usb_interface_desc_t desc_ifs;
    vk_usbh_ifs_parser_t parser_ifs;
    vk_usbh_xb1_t *active_xb1;

    vk_usbh_hcd_urb_t in_urb;
    vk_usbh_hcd_urb_t out_urb;
    vk_usbh_hcd_urb_t *cur_msg;

    uint8_t last_out_buf[64];
    int_fast32_t last_out_size;
    int in_submit_cnt;
    int out_submit_cnt;
    int hid_disconnect_cnt;
    int ep0_crit_leave_cnt;
    int on_new_cnt;
    int on_free_cnt;
    int on_output_cnt;
    int on_sync_cnt;

    rec_gp_t gp_evts[MAX_EVTS];
    int gp_cnt;
    uint32_t tick;
    uint32_t bug_hits[5];
} xb1_env_t;

static xb1_env_t g_env;

void usbh_xb1_diff_assert_fail(const char *expr, const char *file, int line)
{
    g_env.assert_hits++;
    g_env.assert_line = line;
    if (g_env.trap_assert) {
        longjmp(g_env.assert_jmp, 1);
    }
    fprintf(stderr, "ASSERT FAIL: %s at %s:%d\n", expr, file, line);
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

void * usbh_xb1_diff_malloc(uint_fast32_t size)
{
    return malloc(size);
}

void usbh_xb1_diff_free(void *buffer)
{
    free(buffer);
}

vsf_systimer_tick_t vsf_systimer_get_tick(void)
{
    g_env.tick += 10;
    return g_env.tick;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick;
}

vsf_systimer_tick_t vsf_systimer_get_duration(vsf_systimer_tick_t from_time, vsf_systimer_tick_t to_time)
{
    return to_time - from_time;
}

vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->pipe;
}

int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->status;
}

uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->actual_length;
}

void * vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->buffer;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    (void)pthis;
    g_env.ep0_crit_leave_cnt++;
    return VSF_ERR_NONE;
}

void * vsf_eda_get_cur_msg(void)
{
    return g_env.cur_msg;
}

void * vk_usbh_hid_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
        vk_usbh_ifs_parser_t *parser_ifs, uint_fast32_t obj_size, bool has_hid_desc)
{
    (void)parser_ifs;
    (void)has_hid_desc;
    if (g_env.fail_hid_probe) {
        return NULL;
    }
    vk_usbh_xb1_t *xb1 = (vk_usbh_xb1_t *)calloc(1, obj_size);
    if (xb1 == NULL) {
        return NULL;
    }
    xb1->usbh = usbh;
    xb1->dev = dev;
    g_env.active_xb1 = xb1;
    return xb1;
}

void vk_usbh_hid_disconnect(vk_usbh_hid_teda_t *hid)
{
    g_env.hid_disconnect_cnt++;
    if (g_env.active_xb1 == (vk_usbh_xb1_t *)hid) {
        g_env.active_xb1 = NULL;
    }
    free(hid);
}

vsf_err_t __vk_usbh_hid_recv_report_imp(vk_usbh_hid_teda_t *hid, uint8_t *buffer,
        int_fast32_t size, vsf_usbh_urb_complete_t complete)
{
    (void)hid;
    (void)buffer;
    (void)size;
    (void)complete;
    g_env.in_submit_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vk_usbh_hid_send_report_imp(vk_usbh_hid_teda_t *hid, uint8_t *buffer,
        int_fast32_t size, vsf_usbh_urb_complete_t complete)
{
    (void)hid;
    (void)complete;
    g_env.out_submit_cnt++;
    g_env.last_out_size = size;
    if (buffer != NULL && size > 0) {
        size_t n = (size_t)size < sizeof(g_env.last_out_buf) ? (size_t)size : sizeof(g_env.last_out_buf);
        memcpy(g_env.last_out_buf, buffer, n);
    }
    return VSF_ERR_NONE;
}

void vsf_input_on_new_dev(vk_input_type_t type, void *dev)
{
    (void)type;
    (void)dev;
    g_env.on_new_cnt++;
}

void vsf_input_on_free_dev(vk_input_type_t type, void *dev)
{
    (void)type;
    (void)dev;
    g_env.on_free_cnt++;
}

void vsf_input_on_gamepad(vk_gamepad_evt_t *gamepad_evt)
{
    if (gamepad_evt->id == GAMEPAD_ID_DUMMY) {
        g_env.on_sync_cnt++;
        return;
    }
    if (g_env.gp_cnt < MAX_EVTS) {
        g_env.gp_evts[g_env.gp_cnt].id = gamepad_evt->id;
        g_env.gp_evts[g_env.gp_cnt].pre = gamepad_evt->pre.valu32;
        g_env.gp_evts[g_env.gp_cnt].cur = gamepad_evt->cur.valu32;
        g_env.gp_cnt++;
    }
}

void vsf_usbh_xb1_on_report_output(vk_usbh_xb1_t *xb1)
{
    (void)xb1;
    g_env.on_output_cnt++;
}

static void reset_env(void)
{
    uint32_t saved_bugs[5];
    memcpy(saved_bugs, g_env.bug_hits, sizeof(saved_bugs));
    if (g_env.active_xb1 != NULL) {
        free(g_env.active_xb1);
    }
    memset(&g_env, 0, sizeof(g_env));
    memcpy(g_env.bug_hits, saved_bugs, sizeof(saved_bugs));
    g_env.tick = 100;
    g_env.ifs.cur_alt = 0;
    g_env.desc_ifs.bInterfaceNumber = 0;
    g_env.alt_parser.desc_ifs = &g_env.desc_ifs;
    g_env.parser_ifs.ifs = &g_env.ifs;
    g_env.parser_ifs.parser_alt = &g_env.alt_parser;
}

static vk_usbh_xb1_t *probe_and_init(void)
{
    vk_usbh_xb1_t *xb1 = (vk_usbh_xb1_t *)vk_usbh_xb1_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(xb1 != NULL);
    CHECK(g_env.on_new_cnt == 1);
    xb1->user_evthandler(&xb1->use_as__vk_usbh_hid_teda_t.use_as__vsf_teda_t.use_as__vsf_eda_t, VSF_EVT_INIT);
    CHECK(g_env.ep0_crit_leave_cnt == 1);
    CHECK(g_env.in_submit_cnt == 1);
    return xb1;
}

static void feed_in_urb(vk_usbh_xb1_t *xb1, int16_t status, uint8_t *buf, uint32_t len)
{
    memset(&g_env.in_urb, 0, sizeof(g_env.in_urb));
    g_env.in_urb.pipe.dir_in1out0 = 1;
    g_env.in_urb.status = status;
    g_env.in_urb.buffer = buf;
    g_env.in_urb.actual_length = len;
    g_env.cur_msg = &g_env.in_urb;
    xb1->user_evthandler(&xb1->use_as__vk_usbh_hid_teda_t.use_as__vsf_teda_t.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
}

static void feed_out_urb(vk_usbh_xb1_t *xb1, int16_t status)
{
    memset(&g_env.out_urb, 0, sizeof(g_env.out_urb));
    g_env.out_urb.pipe.dir_in1out0 = 0;
    g_env.out_urb.status = status;
    g_env.cur_msg = &g_env.out_urb;
    xb1->user_evthandler(&xb1->use_as__vk_usbh_hid_teda_t.use_as__vsf_teda_t.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
}

static void test_normal_lifecycle(void)
{
    reset_env();
    g_env.desc_ifs.bInterfaceNumber = 1;
    CHECK(vk_usbh_xb1_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs) == NULL);

    g_env.desc_ifs.bInterfaceNumber = 0;
    vk_usbh_xb1_t *xb1 = probe_and_init();

    uint8_t pair_pkt[32];
    memset(pair_pkt, 0, sizeof(pair_pkt));
    pair_pkt[0] = 0x02;
    pair_pkt[1] = 0x20;
    feed_in_urb(xb1, URB_OK, pair_pkt, sizeof(pair_pkt));
    CHECK(g_env.out_submit_cnt == 1);
    CHECK(g_env.last_out_size == 5);
    CHECK(g_env.last_out_buf[0] == 0x05 && g_env.last_out_buf[1] == 0x20 && g_env.last_out_buf[3] == 1);

    feed_out_urb(xb1, URB_OK);
    CHECK(g_env.on_output_cnt == 1);

    uint8_t zero_pkt[4] = { 0 };
    feed_in_urb(xb1, URB_OK, zero_pkt, 0);
    CHECK(g_env.gp_cnt == 0);

    uint8_t short_in[4] = { 0x20, 0x00, 0x01, 0x0e };
    feed_in_urb(xb1, URB_OK, short_in, sizeof(short_in));
    CHECK(g_env.gp_cnt == 0);

    vsf_usb_xb1_gamepad_in_report_t rep;
    memset(&rep, 0, sizeof(rep));
    rep.data0 = 0x20;
    rep.data1 = 0x00;
    rep.number = 1;
    rep.data3 = 0x0e;
    rep.a = 1;
    rep.lx = 1234;
    rep.lt = 512;
    feed_in_urb(xb1, URB_OK, (uint8_t *)&rep, sizeof(rep));
    CHECK(g_env.gp_cnt >= 3);
    CHECK(g_env.on_sync_cnt == 1);

    vk_usbh_xb1_drv.disconnect(&g_env.usbh, &g_env.dev, xb1);
    CHECK(g_env.on_free_cnt == 1);
    CHECK(g_env.hid_disconnect_cnt == 1);
    CHECK(g_env.active_xb1 == NULL);
}

static void test_repro_bugs(void)
{
    reset_env();
    vk_usbh_xb1_t *xb1 = probe_and_init();

    uint8_t home_pkt[6] = { 0x07, 0x30, 0x05, 0x02, 0x01, 0x00 };
    feed_in_urb(xb1, URB_OK, home_pkt, sizeof(home_pkt));
    CHECK(g_env.out_submit_cnt == 1);
    CHECK(g_env.last_out_buf[0] == 0x01 && g_env.last_out_buf[1] == 0x20 && g_env.last_out_buf[2] == 0x05);

    feed_out_urb(xb1, URB_OK);
    CHECK(g_env.out_submit_cnt == 1);
    CHECK(g_env.on_output_cnt == 1);

    uint8_t pair_pkt[32];
    memset(pair_pkt, 0, sizeof(pair_pkt));
    pair_pkt[0] = 0x02;
    pair_pkt[1] = 0x20;
    feed_in_urb(xb1, URB_OK, pair_pkt, sizeof(pair_pkt));
    CHECK(g_env.out_submit_cnt == 2);

    g_env.trap_assert = true;
    g_env.assert_hits = 0;
    if (setjmp(g_env.assert_jmp) == 0) {
        feed_in_urb(xb1, URB_OK, pair_pkt, sizeof(pair_pkt));
    }
    g_env.trap_assert = false;
    CHECK(g_env.assert_hits == 0);
    CHECK(g_env.out_submit_cnt == 2);

    int prev_in = g_env.in_submit_cnt;
    feed_in_urb(xb1, URB_FAIL, pair_pkt, 0);
    CHECK(g_env.in_submit_cnt == prev_in + 1);

    prev_in = g_env.in_submit_cnt;
    feed_in_urb(xb1, URB_CANCELED, pair_pkt, 0);
    CHECK(g_env.in_submit_cnt == prev_in);

    vk_usbh_xb1_drv.disconnect(&g_env.usbh, &g_env.dev, xb1);
}

static void repro_short_pkt_oob(void)
{
    reset_env();
    vk_usbh_xb1_t *xb1 = probe_and_init();
    uint8_t *one_byte = (uint8_t *)malloc(1);
    CHECK(one_byte != NULL);
    one_byte[0] = 0x20;
    feed_in_urb(xb1, URB_OK, one_byte, 1);
    free(one_byte);
    vk_usbh_xb1_drv.disconnect(&g_env.usbh, &g_env.dev, xb1);
}

static uint32_t g_rng = 0x55AA1234u;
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
    reset_env();
    vk_usbh_xb1_t *xb1 = probe_and_init();
    vsf_usb_xb1_gamepad_in_report_t rep;
    memset(&rep, 0, sizeof(rep));
    rep.data0 = 0x20;
    rep.data1 = 0x00;
    rep.data3 = 0x0e;
    bool oracle_out_idle = true;
    int oracle_out_done = 0;

    for (uint32_t i = 0; i < 3000; i++) {
        uint32_t op = next_u32() % 4;
        if (op == 0 && oracle_out_idle) {
            uint8_t pair_pkt[32];
            memset(pair_pkt, 0, sizeof(pair_pkt));
            pair_pkt[0] = 0x02;
            pair_pkt[1] = 0x20;
            feed_in_urb(xb1, URB_OK, pair_pkt, sizeof(pair_pkt));
            oracle_out_idle = false;
        } else if (op == 1 && !oracle_out_idle) {
            feed_out_urb(xb1, URB_OK);
            oracle_out_idle = true;
            oracle_out_done++;
            CHECK(g_env.on_output_cnt == oracle_out_done);
        } else if (op == 2) {
            g_env.gp_cnt = 0;
            rep.a = (uint8_t)(next_u32() & 1u);
            rep.b = (uint8_t)(next_u32() & 1u);
            rep.lx = (int16_t)(next_u32() & 0x7FFFu);
            feed_in_urb(xb1, URB_OK, (uint8_t *)&rep, sizeof(rep));
        } else {
            uint8_t short_buf[4] = { 0x20, 0x00, 0x00, 0x00 };
            feed_in_urb(xb1, URB_OK, short_buf, (next_u32() & 1u) ? 0u : 4u);
        }
    }
    vk_usbh_xb1_drv.disconnect(&g_env.usbh, &g_env.dev, xb1);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-short-pkt-oob") == 0) {
        repro_short_pkt_oob();
        return 0;
    }
    test_normal_lifecycle();
    test_repro_bugs();
    repro_short_pkt_oob();
    test_random_diff();
    printf("USBH_XB1_DIFF PASS\n");
    return 0;
}
