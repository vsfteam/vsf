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
#define __VSF_USBH_DS4_CLASS_IMPLEMENT

#include "component/usb/vsf_usb_cfg.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HID/vsf_usbh_ds4.h"

#define MAX_EVTS 64

typedef struct {
    uint64_t id;
    uint32_t pre;
    uint32_t cur;
} rec_gamepad_t;

typedef struct {
    uint32_t type;
    uint32_t subtype;
    int64_t value;
} rec_sensor_t;

typedef struct {
    uint8_t id;
    bool is_down;
    uint16_t x;
    uint16_t y;
    bool xy_valid;
    uint16_t width;
    uint16_t height;
} rec_touch_t;

typedef struct {
    bool trap_assert;
    jmp_buf assert_jmp;
    int assert_hits;
    char assert_expr[128];
    char assert_file[256];
    int assert_line;

    bool fail_hid_probe;
    bool fail_set_idle;
    bool fail_send_report;
    bool fail_recv_report;
    bool defer_free_on_disconnect;

    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_parser_t parser_ifs;
    vk_usbh_ds4_t *active_ds4;
    vk_usbh_ds4_t *deferred_free_ds4;
    vsf_eda_evthandler_t evthandler;

    vk_usbh_hcd_urb_t ctrl_urb;
    vk_usbh_hcd_urb_t in_urb;
    vk_usbh_hcd_urb_t out_urb;
    vk_usbh_hcd_urb_t *cur_msg;

    vsf_usbh_urb_complete_t in_complete;
    void *in_complete_param;
    vsf_usbh_urb_complete_t out_complete;
    void *out_complete_param;

    uint8_t *last_out_buf;
    int_fast32_t last_out_size;
    uint8_t last_out_snapshot[sizeof(vsf_usb_ds4_gamepad_out_report_t)];

    bool ep0_crit_held;
    int ep0_buf_free_count;
    int set_idle_count;
    int in_submit_count;
    int out_submit_count;
    int hid_disconnect_count;

    int on_new_count;
    int on_free_count;
    int on_output_count;
    int on_sync_count;
    vk_input_type_t last_new_type;
    vk_input_type_t last_free_type;

    rec_gamepad_t gp_evts[MAX_EVTS];
    int gp_count;
    rec_sensor_t sensor_evts[MAX_EVTS];
    int sensor_count;
    rec_touch_t touch_evts[MAX_EVTS];
    int touch_count;

    uint32_t tick;
} mock_env_t;

static mock_env_t g_env;

void usbh_ds4_diff_assert_fail(const char *expr, const char *file, int line)
{
    g_env.assert_hits++;
    snprintf(g_env.assert_expr, sizeof(g_env.assert_expr), "%s", expr ? expr : "");
    snprintf(g_env.assert_file, sizeof(g_env.assert_file), "%s", file ? file : "");
    g_env.assert_line = line;
    if (g_env.trap_assert) {
        longjmp(g_env.assert_jmp, 1);
    }
    fprintf(stderr, "ASSERT FAIL: %s at %s:%d\n", expr, file, line);
    abort();
}

void * usbh_ds4_diff_malloc(uint_fast32_t size)
{
    return malloc(size);
}

void usbh_ds4_diff_free(void *buffer)
{
    free(buffer);
}

static void reset_events(void)
{
    g_env.gp_count = 0;
    g_env.sensor_count = 0;
    g_env.touch_count = 0;
    g_env.on_sync_count = 0;
}

static void reset_env(void)
{
    if (g_env.deferred_free_ds4 != NULL) {
        free(g_env.deferred_free_ds4);
    }
    memset(&g_env, 0, sizeof(g_env));
    g_env.tick = 100;
}

void * vk_usbh_hid_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
        vk_usbh_ifs_parser_t *parser_ifs, uint_fast32_t obj_size, bool has_hid_desc)
{
    (void)parser_ifs;
    (void)has_hid_desc;
    if (g_env.fail_hid_probe) {
        return NULL;
    }
    vk_usbh_ds4_t *ds4 = (vk_usbh_ds4_t *)calloc(1, obj_size);
    if (ds4 == NULL) {
        return NULL;
    }
    ds4->usbh = usbh;
    ds4->dev = dev;
    g_env.active_ds4 = ds4;
    return ds4;
}

void vk_usbh_hid_disconnect(vk_usbh_hid_teda_t *hid)
{
    g_env.hid_disconnect_count++;
    if (!g_env.defer_free_on_disconnect) {
        free(hid);
        if ((void *)g_env.active_ds4 == (void *)hid) {
            g_env.active_ds4 = NULL;
        }
    } else {
        g_env.deferred_free_ds4 = (vk_usbh_ds4_t *)hid;
    }
}

vsf_err_t __vk_usbh_hid_set_idle_imp(vk_usbh_hid_base_t *hid, uint_fast8_t id, uint_fast8_t duration)
{
    (void)hid;
    (void)id;
    (void)duration;
    g_env.set_idle_count++;
    if (g_env.fail_set_idle) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

vsf_err_t __vk_usbh_hid_recv_report_imp(vk_usbh_hid_teda_t *hid, uint8_t *buffer,
        int_fast32_t size, vsf_usbh_urb_complete_t complete)
{
    (void)buffer;
    (void)size;
    g_env.in_submit_count++;
    if (complete != NULL) {
        g_env.in_complete = complete;
        g_env.in_complete_param = hid;
    }
    if (g_env.fail_recv_report) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    return VSF_ERR_NONE;
}

vsf_err_t __vk_usbh_hid_send_report_imp(vk_usbh_hid_teda_t *hid, uint8_t *buffer,
        int_fast32_t size, vsf_usbh_urb_complete_t complete)
{
    g_env.out_submit_count++;
    g_env.last_out_buf = buffer;
    g_env.last_out_size = size;
    if (buffer != NULL && size > 0 && (size_t)size <= sizeof(g_env.last_out_snapshot)) {
        memcpy(g_env.last_out_snapshot, buffer, (size_t)size);
    }
    if (complete != NULL) {
        g_env.out_complete = complete;
        g_env.out_complete_param = hid;
    }
    if (g_env.fail_send_report) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    return VSF_ERR_NONE;
}

void vk_usbh_urb_free_buffer(vk_usbh_urb_t *urb)
{
    (void)urb;
    g_env.ep0_buf_free_count++;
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
    g_env.ep0_crit_held = false;
    return VSF_ERR_NONE;
}

void * vsf_eda_get_cur_msg(void)
{
    return g_env.cur_msg;
}

vsf_systimer_tick_t vsf_systimer_get_tick(void)
{
    g_env.tick += 5;
    return g_env.tick;
}

vsf_systimer_tick_t vsf_systimer_get_duration(vsf_systimer_tick_t from, vsf_systimer_tick_t to)
{
    return to - from;
}

void vsf_input_on_new_dev(vk_input_type_t type, void *dev)
{
    (void)dev;
    g_env.on_new_count++;
    g_env.last_new_type = type;
}

void vsf_input_on_free_dev(vk_input_type_t type, void *dev)
{
    (void)dev;
    g_env.on_free_count++;
    g_env.last_free_type = type;
}

void vsf_input_on_evt(vk_input_type_t type, vk_input_evt_t *evt)
{
    (void)evt;
    if ((int)type == VSF_INPUT_TYPE_SYNC) {
        g_env.on_sync_count++;
    }
}

void vsf_input_on_gamepad(vk_gamepad_evt_t *gamepad_evt)
{
    if (g_env.gp_count < MAX_EVTS) {
        rec_gamepad_t *r = &g_env.gp_evts[g_env.gp_count++];
        r->id = gamepad_evt->id;
        r->pre = gamepad_evt->pre.valu32;
        r->cur = gamepad_evt->cur.valu32;
    }
}

void vsf_input_on_sensor(vk_sensor_evt_t *sensor_evt)
{
    if (g_env.sensor_count < MAX_EVTS) {
        rec_sensor_t *r = &g_env.sensor_evts[g_env.sensor_count++];
        r->type = vsf_input_sensor_get_type(sensor_evt);
        r->subtype = vsf_input_sensor_get_subtype(sensor_evt);
        r->value = sensor_evt->cur.val64;
    }
}

void vsf_input_on_touchscreen(vk_touchscreen_evt_t *ts_evt)
{
    if (g_env.touch_count < MAX_EVTS) {
        rec_touch_t *r = &g_env.touch_evts[g_env.touch_count++];
        r->id = vsf_input_touchscreen_get_id(ts_evt);
        r->is_down = vsf_input_touchscreen_is_down(ts_evt);
        r->x = vsf_input_touchscreen_get_x(ts_evt);
        r->y = vsf_input_touchscreen_get_y(ts_evt);
        r->xy_valid = vsf_input_touchscreen_is_xy_valid(ts_evt);
        r->width = ts_evt->info.width;
        r->height = ts_evt->info.height;
    }
}

void vsf_usbh_ds4_on_report_output(vk_usbh_ds4_t *ds4)
{
    (void)ds4;
    g_env.on_output_count++;
}

static vk_usbh_ds4_t * drive_probe_only(void)
{
    vk_usbh_ds4_t *ds4 = (vk_usbh_ds4_t *)vk_usbh_ds4_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    if (ds4 != NULL) {
        g_env.evthandler = ds4->user_evthandler;
        ds4->ep0 = &g_env.dev.ep0;
    }
    return ds4;
}

static void drive_init_evt(vk_usbh_ds4_t *ds4)
{
    g_env.ep0_crit_held = true;
    g_env.evthandler(&ds4->use_as__vsf_eda_t, VSF_EVT_INIT);
}

static void drive_ctrl_complete(vk_usbh_ds4_t *ds4, int_fast16_t status)
{
    memset(&g_env.ctrl_urb, 0, sizeof(g_env.ctrl_urb));
    g_env.ctrl_urb.pipe.type = USB_ENDPOINT_XFER_CONTROL;
    g_env.ctrl_urb.status = status;
    g_env.cur_msg = &g_env.ctrl_urb;
    g_env.evthandler(&ds4->use_as__vsf_eda_t, VSF_EVT_MESSAGE);
}

static vk_usbh_ds4_t * drive_probe_to_ready(void)
{
    vk_usbh_ds4_t *ds4 = drive_probe_only();
    if (ds4 == NULL) {
        return NULL;
    }
    drive_init_evt(ds4);
    drive_ctrl_complete(ds4, URB_OK);
    return ds4;
}

static void drive_in_complete(int_fast16_t status, uint8_t *buf, uint32_t actual_len)
{
    memset(&g_env.in_urb, 0, sizeof(g_env.in_urb));
    g_env.in_urb.pipe.type = USB_ENDPOINT_XFER_INT;
    g_env.in_urb.pipe.dir_in1out0 = 1;
    g_env.in_urb.status = status;
    g_env.in_urb.buffer = buf;
    g_env.in_urb.actual_length = actual_len;
    g_env.in_complete(g_env.in_complete_param, &g_env.in_urb);
}

static void drive_out_complete(int_fast16_t status)
{
    memset(&g_env.out_urb, 0, sizeof(g_env.out_urb));
    g_env.out_urb.pipe.type = USB_ENDPOINT_XFER_INT;
    g_env.out_urb.pipe.dir_in1out0 = 0;
    g_env.out_urb.status = status;
    g_env.out_complete(g_env.out_complete_param, &g_env.out_urb);
}

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "CHECK FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

typedef struct {
    bool ready;
    bool out_idle;
    vsf_usb_ds4_gamepad_in_report_t prev_in;
    vsf_usb_ds4_gamepad_out_report_t out_buf;
} oracle_t;

static void oracle_init(oracle_t *o)
{
    memset(o, 0, sizeof(*o));
    o->ready = true;
    o->out_idle = true;
    o->out_buf.id = 0x05;
    o->out_buf.dummyFF = 0xFF;
}

static void build_expected_sensors(const vsf_usb_ds4_gamepad_in_report_t *rep, rec_sensor_t exp[6])
{
    exp[0].type = SENSOR_TYPE_ACC;
    exp[0].subtype = SENSOR_SUBTYPE_X;
    exp[0].value = (int64_t)rep->acc_x;
    exp[1].type = SENSOR_TYPE_ACC;
    exp[1].subtype = SENSOR_SUBTYPE_Y;
    exp[1].value = (int64_t)rep->acc_y;
    exp[2].type = SENSOR_TYPE_ACC;
    exp[2].subtype = SENSOR_SUBTYPE_Z;
    exp[2].value = (int64_t)rep->acc_z;
    exp[3].type = SENSOR_TYPE_GYRO;
    exp[3].subtype = SENSOR_SUBTYPE_PITCH;
    exp[3].value = (int64_t)rep->gyro_pitch * 1024LL;
    exp[4].type = SENSOR_TYPE_GYRO;
    exp[4].subtype = SENSOR_SUBTYPE_YAW;
    exp[4].value = (int64_t)rep->gyro_yaw * 1024LL;
    exp[5].type = SENSOR_TYPE_GYRO;
    exp[5].subtype = SENSOR_SUBTYPE_ROLL;
    exp[5].value = (int64_t)rep->gyro_roll * 1024LL;
}

static bool sensors_axes_match(const rec_sensor_t got[6], const rec_sensor_t exp[6])
{
    for (int i = 0; i < 6; i++) {
        if (got[i].type != exp[i].type || got[i].subtype != exp[i].subtype) {
            return false;
        }
    }
    return true;
}

static bool sensors_values_match(const rec_sensor_t got[6], const rec_sensor_t exp[6])
{
    for (int i = 0; i < 6; i++) {
        if (got[i].value != exp[i].value) {
            return false;
        }
    }
    return true;
}

static void oracle_check_input(oracle_t *o, const vsf_usb_ds4_gamepad_in_report_t *rep)
{
    rec_gamepad_t exp_gp[MAX_EVTS];
    int exp_gp_cnt = 0;
    const uint8_t *pre = (const uint8_t *)&o->prev_in;
    const uint8_t *cur = (const uint8_t *)rep;
    for (int idx = GAMEPAD_ID_NUM - 1; idx >= 0; idx--) {
        const vk_input_item_info_t *info = &vk_ds4u_gamepad_item_info[idx];
        uint32_t pv = (uint32_t)vk_input_buf_get_value((uint8_t *)pre, info->offset, info->bitlen);
        uint32_t cv = (uint32_t)vk_input_buf_get_value((uint8_t *)cur, info->offset, info->bitlen);
        if (cv != pv) {
            exp_gp[exp_gp_cnt].id = info->item;
            exp_gp[exp_gp_cnt].pre = pv;
            exp_gp[exp_gp_cnt].cur = cv;
            exp_gp_cnt++;
        }
    }
    if (exp_gp_cnt > 0) {
        exp_gp[exp_gp_cnt].id = GAMEPAD_ID_DUMMY;
        exp_gp[exp_gp_cnt].pre = exp_gp[exp_gp_cnt - 1].pre;
        exp_gp[exp_gp_cnt].cur = exp_gp[exp_gp_cnt - 1].cur;
        exp_gp_cnt++;
    }

    CHECK(g_env.gp_count == exp_gp_cnt);
    for (int i = 0; i < exp_gp_cnt; i++) {
        CHECK(g_env.gp_evts[i].id == exp_gp[i].id);
        CHECK(g_env.gp_evts[i].pre == exp_gp[i].pre);
        CHECK(g_env.gp_evts[i].cur == exp_gp[i].cur);
    }

    rec_sensor_t exp_sensors[6];
    build_expected_sensors(rep, exp_sensors);
    CHECK(g_env.sensor_count == 6);
    CHECK(sensors_axes_match(g_env.sensor_evts, exp_sensors));
    CHECK(sensors_values_match(g_env.sensor_evts, exp_sensors));

    int exp_touch = 0;
    if (rep->touch[0] > 0) {
        if ((o->prev_in.touch[2] != rep->touch[2]) || !(rep->touch[2] & 0x80)) {
            uint16_t x = (uint16_t)(rep->touch[3] + ((rep->touch[4] & 0x0F) << 8));
            uint16_t y = (uint16_t)(((rep->touch[4] & 0xF0) >> 4) + (rep->touch[5] << 4));
            bool down = !(rep->touch[2] & 0x80);
            CHECK(exp_touch < g_env.touch_count);
            CHECK(g_env.touch_evts[exp_touch].id == 0);
            CHECK(g_env.touch_evts[exp_touch].is_down == down);
            CHECK(g_env.touch_evts[exp_touch].x == x);
            CHECK(g_env.touch_evts[exp_touch].y == y);
            CHECK(g_env.touch_evts[exp_touch].xy_valid == down);
            CHECK(g_env.touch_evts[exp_touch].width == 1920 && g_env.touch_evts[exp_touch].height == 942);
            exp_touch++;
        }
        if ((o->prev_in.touch[6] != rep->touch[6]) || !(rep->touch[6] & 0x80)) {
            uint16_t x = (uint16_t)(rep->touch[7] + ((rep->touch[8] & 0x0F) << 8));
            uint16_t y = (uint16_t)(((rep->touch[8] & 0xF0) >> 4) + (rep->touch[9] << 4));
            bool down = !(rep->touch[6] & 0x80);
            CHECK(exp_touch < g_env.touch_count);
            CHECK(g_env.touch_evts[exp_touch].id == 1);
            CHECK(g_env.touch_evts[exp_touch].is_down == down);
            CHECK(g_env.touch_evts[exp_touch].x == x);
            CHECK(g_env.touch_evts[exp_touch].y == y);
            CHECK(g_env.touch_evts[exp_touch].xy_valid == down);
            exp_touch++;
        }
    }
    CHECK(g_env.touch_count == exp_touch);
    CHECK(g_env.on_sync_count == 1);

    o->prev_in = *rep;
}

static void test_vid_pid_table(void)
{
    static const struct { uint16_t vid; uint16_t pid; } expected[5] = {
        { 0x054C, 0x05C4 },
        { 0x054C, 0x05C5 },
        { 0x054C, 0x09CC },
        { 0x054C, 0x0BA0 },
        { 0x0738, 0x8250 },
    };
    CHECK(strcmp(vk_usbh_ds4_drv.name, "ds4") == 0);
    CHECK(vk_usbh_ds4_drv.dev_id_num == 5);
    for (int i = 0; i < 5; i++) {
        CHECK(vk_usbh_ds4_drv.dev_ids[i].match_vendor == 1);
        CHECK(vk_usbh_ds4_drv.dev_ids[i].match_product == 1);
        CHECK(vk_usbh_ds4_drv.dev_ids[i].idVendor == expected[i].vid);
        CHECK(vk_usbh_ds4_drv.dev_ids[i].idProduct == expected[i].pid);
        CHECK(vk_usbh_ds4_drv.dev_ids[i].match_ifs_class == 1);
        CHECK(vk_usbh_ds4_drv.dev_ids[i].bInterfaceClass == USB_CLASS_HID);
    }
    printf("PASS test_vid_pid_table\n");
}

static void test_lifecycle_and_io(void)
{
    reset_env();
    oracle_t o;
    oracle_init(&o);

    vk_usbh_ds4_t *ds4 = drive_probe_to_ready();
    CHECK(ds4 != NULL);
    CHECK(g_env.ep0_buf_free_count == 1);
    CHECK(g_env.set_idle_count == 1);
    CHECK(!g_env.ep0_crit_held);
    CHECK(g_env.on_new_count == 1 && (int)g_env.last_new_type == VSF_INPUT_TYPE_DS4);
    CHECK(g_env.in_submit_count == 1 && g_env.in_complete != NULL);
    CHECK(vk_usbh_ds4_can_output(ds4));

    vsf_usb_ds4_gamepad_in_report_t rep;
    memset(&rep, 0, sizeof(rep));
    rep.id = 0x01;
    rep.lx = 0x80;
    rep.ly = 0x7F;
    rep.rx = 0x10;
    rep.ry = 0xF0;
    rep.d_pad = 4;
    rep.cross = 1;
    rep.l1 = 1;
    rep.menu_main = 1;
    rep.l2 = 0xAA;
    rep.r2 = 0x55;
    rep.acc_x = -1234;
    rep.acc_y = 2048;
    rep.acc_z = -4096;
    rep.gyro_pitch = 100;
    rep.gyro_yaw = 0;
    rep.gyro_roll = 32767;
    rep.touch[0] = 1;
    rep.touch[2] = 0x01;
    rep.touch[3] = 0x34;
    rep.touch[4] = 0x52;
    rep.touch[5] = 0x1A;
    rep.touch[6] = 0x80;

    reset_events();
    drive_in_complete(URB_OK, (uint8_t *)&rep, sizeof(rep));
    oracle_check_input(&o, &rep);
    CHECK(g_env.in_submit_count == 2);

    uint32_t short_lens[] = { 0, 1, 32, 63, 65 };
    for (size_t i = 0; i < sizeof(short_lens) / sizeof(short_lens[0]); i++) {
        uint8_t buf[65];
        memset(buf, 0xA5, sizeof(buf));
        buf[0] = 0x01;
        reset_events();
        int prev_sub = g_env.in_submit_count;
        drive_in_complete(URB_OK, buf, short_lens[i]);
        CHECK(g_env.gp_count == 0 && g_env.sensor_count == 0 && g_env.touch_count == 0 && g_env.on_sync_count == 0);
        CHECK(g_env.in_submit_count == prev_sub + 1);
    }

    vk_usbh_ds4_set_rumble(ds4, 0x44, 0x88);
    CHECK(!vk_usbh_ds4_can_output(ds4));
    CHECK(g_env.out_submit_count == 1);
    CHECK(g_env.last_out_size == (int_fast32_t)sizeof(vsf_usb_ds4_gamepad_out_report_t));
    vsf_usb_ds4_gamepad_out_report_t *outp = (vsf_usb_ds4_gamepad_out_report_t *)g_env.last_out_snapshot;
    CHECK(outp->id == 0x05 && outp->dummyFF == 0xFF && outp->rumble_l == 0x44 && outp->rumble_r == 0x88);

    drive_out_complete(URB_OK);
    CHECK(vk_usbh_ds4_can_output(ds4));
    CHECK(g_env.on_output_count == 1);

    vk_usbh_ds4_set_led(ds4, 0x11, 0x22, 0x33);
    CHECK(!vk_usbh_ds4_can_output(ds4));
    CHECK(g_env.out_submit_count == 2);
    CHECK(outp->id == 0x05 && outp->dummyFF == 0xFF && outp->led_r == 0x11 && outp->led_g == 0x22 && outp->led_b == 0x33);
    CHECK(outp->rumble_l == 0x44 && outp->rumble_r == 0x88);
    drive_out_complete(URB_OK);
    CHECK(vk_usbh_ds4_can_output(ds4));
    CHECK(g_env.on_output_count == 2);

    vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
    CHECK(g_env.on_free_count == 1 && (int)g_env.last_free_type == VSF_INPUT_TYPE_DS4);
    CHECK(g_env.hid_disconnect_count == 1);
    printf("PASS test_lifecycle_and_io\n");
}

static void test_confirmed_defects(void)
{
    reset_env();
    vk_usbh_ds4_t *ds4 = drive_probe_to_ready();
    int sub_before = g_env.in_submit_count;
    uint8_t dummy[64] = { 0 };
    drive_in_complete(URB_CANCELED, dummy, 0);
    CHECK(g_env.in_submit_count == sub_before + 1);
    drive_in_complete(URB_FAIL, dummy, 0);
    CHECK(g_env.in_submit_count == sub_before + 2);
    printf("CONFIRMED BUG-2 (resubmit on URB_CANCELED/URB_FAIL): in_submit_count %d -> %d\n",
        sub_before, g_env.in_submit_count);

    vsf_usb_ds4_gamepad_in_report_t unk;
    memset(&unk, 0, sizeof(unk));
    unk.id = 0x11;
    unk.lx = 0x77;
    unk.square = 1;
    reset_events();
    drive_in_complete(URB_OK, (uint8_t *)&unk, sizeof(unk));
    CHECK(g_env.gp_count > 0 && g_env.sensor_count == 6 && g_env.on_sync_count == 1);
    printf("CONFIRMED BUG-3 (unknown report_id 0x11 parsed as gamepad): gp=%d sensor=%d sync=%d\n",
        g_env.gp_count, g_env.sensor_count, g_env.on_sync_count);

    g_env.fail_send_report = true;
    CHECK(vk_usbh_ds4_can_output(ds4));
    vk_usbh_ds4_set_rumble(ds4, 10, 20);
    CHECK(!vk_usbh_ds4_can_output(ds4));
    printf("CONFIRMED BUG-5a (send_report error deadlocks out_idle=false): can_output=%d\n",
        vk_usbh_ds4_can_output(ds4));

    g_env.trap_assert = true;
    g_env.assert_hits = 0;
    if (setjmp(g_env.assert_jmp) == 0) {
        vk_usbh_ds4_set_rumble(ds4, 30, 40);
        CHECK(0);
    }
    CHECK(g_env.assert_hits == 1);
    int line_rumble = g_env.assert_line;
    if (setjmp(g_env.assert_jmp) == 0) {
        vk_usbh_ds4_set_led(ds4, 1, 2, 3);
        CHECK(0);
    }
    CHECK(g_env.assert_hits == 2);
    int line_led = g_env.assert_line;
    g_env.trap_assert = false;
    printf("CONFIRMED BUG-5b (concurrent OUT assert-only, no runtime guard): assert lines %d, %d\n",
        line_rumble, line_led);
    vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);

    reset_env();
    g_env.fail_set_idle = true;
    ds4 = drive_probe_only();
    drive_init_evt(ds4);
    CHECK(g_env.set_idle_count == 1);
    CHECK(g_env.ep0_crit_held);
    CHECK(g_env.on_new_count == 0);
    printf("CONFIRMED BUG-6a (set_idle failure leaks ep0.crit): ep0_crit_held=%d on_new=%d\n",
        g_env.ep0_crit_held, g_env.on_new_count);

    vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
    CHECK(g_env.on_free_count == 1 && g_env.on_new_count == 0);
    CHECK(g_env.ep0_crit_held);
    printf("CONFIRMED BUG-6c (disconnect before ready calls unpaired on_free & leaks ep0.crit): on_new=%d on_free=%d ep0_crit_held=%d\n",
        g_env.on_new_count, g_env.on_free_count, g_env.ep0_crit_held);

    reset_env();
    ds4 = drive_probe_only();
    drive_init_evt(ds4);
    drive_ctrl_complete(ds4, URB_CANCELED);
    CHECK(g_env.on_new_count == 1 && g_env.in_submit_count == 1);
    printf("CONFIRMED BUG-6b (SET_IDLE URB_CANCELED still calls on_new & recv_report): on_new=%d in_submit=%d\n",
        g_env.on_new_count, g_env.in_submit_count);

    g_env.defer_free_on_disconnect = true;
    vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
    vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
    CHECK(g_env.on_free_count == 2 && g_env.hid_disconnect_count == 2);
    printf("CONFIRMED BUG-6d (disconnect re-entrancy double on_free/hid_disconnect): on_free=%d hid_disc=%d\n",
        g_env.on_free_count, g_env.hid_disconnect_count);
    reset_env();
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_random_diff(uint32_t seed, int steps)
{
    uint32_t rng = seed;
    oracle_t o;
    vk_usbh_ds4_t *ds4 = NULL;
    int lifecycles = 0, valid_in = 0, short_in = 0, out_sent = 0, out_done = 0;

    reset_env();
    for (int s = 0; s < steps; s++) {
        if (ds4 == NULL) {
            reset_env();
            oracle_init(&o);
            ds4 = drive_probe_to_ready();
            CHECK(ds4 != NULL);
            lifecycles++;
            continue;
        }
        uint32_t r = xorshift32(&rng) % 100;
        if (r < 50) {
            vsf_usb_ds4_gamepad_in_report_t rep;
            uint8_t *raw = (uint8_t *)&rep;
            for (size_t i = 0; i < sizeof(rep); i++) {
                raw[i] = (uint8_t)(xorshift32(&rng) & 0xFF);
            }
            rep.id = 0x01;
            rep.gyro_pitch = (int16_t)(xorshift32(&rng) & 0x7FFF);
            rep.gyro_yaw = (int16_t)(xorshift32(&rng) & 0x7FFF);
            rep.gyro_roll = (int16_t)(xorshift32(&rng) & 0x7FFF);
            reset_events();
            drive_in_complete(URB_OK, raw, sizeof(rep));
            oracle_check_input(&o, &rep);
            valid_in++;
        } else if (r < 65) {
            uint8_t buf[65];
            uint32_t len = xorshift32(&rng) % 66;
            if (len == sizeof(vsf_usb_ds4_gamepad_in_report_t)) {
                len = 63;
            }
            memset(buf, 0, sizeof(buf));
            buf[0] = 0x01;
            reset_events();
            drive_in_complete(URB_OK, buf, len);
            CHECK(g_env.gp_count == 0 && g_env.sensor_count == 0 && g_env.touch_count == 0 && g_env.on_sync_count == 0);
            short_in++;
        } else if (r < 85) {
            CHECK(vk_usbh_ds4_can_output(ds4) == o.out_idle);
            if (o.out_idle) {
                if (xorshift32(&rng) & 1) {
                    uint8_t l = (uint8_t)(xorshift32(&rng) & 0xFF);
                    uint8_t ri = (uint8_t)(xorshift32(&rng) & 0xFF);
                    o.out_buf.rumble_l = l;
                    o.out_buf.rumble_r = ri;
                    o.out_idle = false;
                    vk_usbh_ds4_set_rumble(ds4, l, ri);
                } else {
                    uint8_t cr = (uint8_t)(xorshift32(&rng) & 0xFF);
                    uint8_t cg = (uint8_t)(xorshift32(&rng) & 0xFF);
                    uint8_t cb = (uint8_t)(xorshift32(&rng) & 0xFF);
                    o.out_buf.led_r = cr;
                    o.out_buf.led_g = cg;
                    o.out_buf.led_b = cb;
                    o.out_idle = false;
                    vk_usbh_ds4_set_led(ds4, cr, cg, cb);
                }
                CHECK(!vk_usbh_ds4_can_output(ds4));
                CHECK(memcmp(g_env.last_out_snapshot, &o.out_buf, sizeof(o.out_buf)) == 0);
                out_sent++;
            } else {
                o.out_idle = true;
                drive_out_complete(URB_OK);
                CHECK(vk_usbh_ds4_can_output(ds4));
                out_done++;
            }
        } else if (r < 95) {
            if (!o.out_idle) {
                o.out_idle = true;
                drive_out_complete(URB_OK);
                CHECK(vk_usbh_ds4_can_output(ds4));
                out_done++;
            }
        } else {
            vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
            CHECK(g_env.on_free_count == 1 && g_env.hid_disconnect_count == 1);
            ds4 = NULL;
        }
    }
    if (ds4 != NULL) {
        vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
    }
    printf("PASS test_random_diff: steps=%d lifecycles=%d valid_in=%d short_in=%d out_sent=%d out_done=%d\n",
        steps, lifecycles, valid_in, short_in, out_sent, out_done);
}

static void repro_probe_null(void)
{
    reset_env();
    g_env.fail_hid_probe = true;
    void *res = vk_usbh_ds4_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    printf("probe returned %p\n", res);
}

static void test_sensor_axes_and_values(void)
{
    static const struct {
        int16_t acc_x, acc_y, acc_z;
        int16_t gyro_pitch, gyro_yaw, gyro_roll;
    } cases[] = {
        { 0, 0, 0, 0, 0, 0 },
        { 101, 202, 303, 404, 505, 606 },
        { -101, -202, -303, 0, 1, 32767 },
        { -32768, 0, 32767, 17, 0, 1024 },
    };

    reset_env();
    oracle_t o;
    oracle_init(&o);
    vk_usbh_ds4_t *ds4 = drive_probe_to_ready();
    CHECK(ds4 != NULL);

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        vsf_usb_ds4_gamepad_in_report_t rep;
        memset(&rep, 0, sizeof(rep));
        rep.id = 0x01;
        rep.acc_x = cases[i].acc_x;
        rep.acc_y = cases[i].acc_y;
        rep.acc_z = cases[i].acc_z;
        rep.gyro_pitch = cases[i].gyro_pitch;
        rep.gyro_yaw = cases[i].gyro_yaw;
        rep.gyro_roll = cases[i].gyro_roll;

        reset_events();
        drive_in_complete(URB_OK, (uint8_t *)&rep, sizeof(rep));
        oracle_check_input(&o, &rep);

        if (i == 1) {
            rec_sensor_t exp[6];
            rec_sensor_t mut_swap[6];
            rec_sensor_t mut_scale[6];
            build_expected_sensors(&rep, exp);
            memcpy(mut_swap, g_env.sensor_evts, sizeof(mut_swap));
            mut_swap[3].subtype = SENSOR_SUBTYPE_YAW;
            mut_swap[4].subtype = SENSOR_SUBTYPE_PITCH;
            CHECK(!sensors_axes_match(mut_swap, exp));
            CHECK(sensors_values_match(mut_swap, exp));

            memcpy(mut_scale, g_env.sensor_evts, sizeof(mut_scale));
            mut_scale[3].value = (int64_t)rep.gyro_pitch * 512LL;
            mut_scale[4].value = (int64_t)rep.gyro_yaw * 512LL;
            mut_scale[5].value = (int64_t)rep.gyro_roll * 512LL;
            CHECK(sensors_axes_match(mut_scale, exp));
            CHECK(!sensors_values_match(mut_scale, exp));
        }
    }

    vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
    printf("PASS test_sensor_axes_and_values\n");
}

static void check_sensor_neg_gyro(void)
{
    static const struct {
        int16_t acc_x, acc_y, acc_z;
        int16_t gyro_pitch, gyro_yaw, gyro_roll;
    } neg_cases[] = {
        { -101, -202, -303, -404, -505, -606 },
        { -1234, 0, 2048, -7, 0, 32767 },
        { -32768, 0, 32767, -1, -512, -32768 },
    };

    reset_env();
    oracle_t o;
    oracle_init(&o);
    vk_usbh_ds4_t *ds4 = drive_probe_to_ready();
    CHECK(ds4 != NULL);

    for (size_t i = 0; i < sizeof(neg_cases) / sizeof(neg_cases[0]); i++) {
        vsf_usb_ds4_gamepad_in_report_t rep;
        memset(&rep, 0, sizeof(rep));
        rep.id = 0x01;
        rep.acc_x = neg_cases[i].acc_x;
        rep.acc_y = neg_cases[i].acc_y;
        rep.acc_z = neg_cases[i].acc_z;
        rep.gyro_pitch = neg_cases[i].gyro_pitch;
        rep.gyro_yaw = neg_cases[i].gyro_yaw;
        rep.gyro_roll = neg_cases[i].gyro_roll;

        reset_events();
        drive_in_complete(URB_OK, (uint8_t *)&rep, sizeof(rep));
        oracle_check_input(&o, &rep);
    }

    vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
    printf("PASS check_sensor_neg_gyro\n");
}

static void repro_gyro_ub(void)
{
    reset_env();
    vk_usbh_ds4_t *ds4 = drive_probe_to_ready();
    vsf_usb_ds4_gamepad_in_report_t rep;
    memset(&rep, 0, sizeof(rep));
    rep.id = 0x01;
    rep.gyro_pitch = -1;
    drive_in_complete(URB_OK, (uint8_t *)&rep, sizeof(rep));
    vk_usbh_ds4_drv.disconnect(&g_env.usbh, &g_env.dev, ds4);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-probe-null") == 0) {
        repro_probe_null();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--repro-gyro-ub") == 0) {
        repro_gyro_ub();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--check-neg-gyro") == 0) {
        check_sensor_neg_gyro();
        return 0;
    }

    test_vid_pid_table();
    test_lifecycle_and_io();
    test_sensor_axes_and_values();
    test_confirmed_defects();
    test_random_diff(0xD5401234u ^ 0x5A5A5A5Au, 50000);
    return 0;
}
