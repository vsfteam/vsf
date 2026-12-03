#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_UAC_CLASS_IMPLEMENT

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "service/vsf_service.h"
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/UAC/vsf_usbd_UAC.h"

#define MOCK_STREAM_CAP     256
#define MOCK_PKT_SIZE       16
#define ENTITY_FU_ID        2
#define CS_MUTE             1
#define CS_VOLUME           2
#define CH_MASTER           0

typedef struct {
    vsf_stream_t base;
    uint8_t buf[MOCK_STREAM_CAP];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
    bool rx_connected;
    bool tx_connected;
} mock_stream_t;

typedef struct {
    vk_usbd_trans_t *in_trans;
    vk_usbd_trans_t *out_trans;
    bool in_active;
    bool out_active;
    uint32_t in_submit_cnt;
    uint32_t out_submit_cnt;
    bool fail_next_ep_send;
    bool fail_next_ep_recv;

    uint32_t start_stream_cnt;
    uint32_t stop_stream_cnt;
    uint8_t last_start_ifs;
    uint8_t last_stop_ifs;
    bool auto_connect_on_alt;
    mock_stream_t *auto_stream;

    uint32_t mute_onset_cnt;
    uint32_t vol_onset_cnt;
    uint8_t last_mute_val;
    int16_t last_vol_val;
} mock_env_t;

static mock_env_t g_env;
static uint32_t g_bug_hits[8];
static bool g_catch_assert = false;
static bool g_assert_hit = false;
static const char *g_assert_expr = NULL;
static int g_assert_line = 0;
static jmp_buf g_assert_jmp;

void usbd_uac_diff_assert_fail(const char *expr, const char *file, int line)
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

static void check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        abort();
    }
}

#define CHECK(cond) check_true((cond), #cond, __LINE__)

static void mock_stream_init(mock_stream_t *ms)
{
    memset(ms, 0, sizeof(*ms));
}

static uint32_t mock_stream_push(mock_stream_t *ms, const uint8_t *data, uint32_t len)
{
    uint32_t free_space = MOCK_STREAM_CAP - ms->count;
    if (len > free_space) {
        len = free_space;
    }
    if (ms->tail + len > MOCK_STREAM_CAP) {
        memmove(ms->buf, ms->buf + ms->head, ms->count);
        ms->head = 0;
        ms->tail = ms->count;
    }
    if (data != NULL) {
        memcpy(ms->buf + ms->tail, data, len);
    }
    ms->tail += len;
    ms->count += len;
    if (ms->rx_connected && ms->base.rx.evthandler != NULL) {
        ms->base.rx.evthandler(&ms->base, ms->base.rx.param, VSF_STREAM_ON_IN);
    }
    return len;
}

static uint32_t mock_stream_pop(mock_stream_t *ms, uint8_t *data, uint32_t len)
{
    if (len > ms->count) {
        len = ms->count;
    }
    if (data != NULL) {
        memcpy(data, ms->buf + ms->head, len);
    }
    ms->head += len;
    ms->count -= len;
    if (ms->count == 0) {
        ms->head = 0;
        ms->tail = 0;
    }
    if (ms->tx_connected && ms->base.tx.evthandler != NULL) {
        ms->base.tx.evthandler(&ms->base, ms->base.tx.param, VSF_STREAM_ON_OUT);
    }
    return len;
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    ms->rx_connected = true;
    if (stream->rx.evthandler != NULL) {
        stream->rx.evthandler(stream, stream->rx.param, VSF_STREAM_ON_CONNECT);
    }
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    ms->tx_connected = true;
    if (stream->tx.evthandler != NULL) {
        stream->tx.evthandler(stream, stream->tx.param, VSF_STREAM_ON_CONNECT);
    }
}

void vsf_stream_disconnect_rx(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    ms->rx_connected = false;
    stream->rx.evthandler = NULL;
    stream->rx.param = NULL;
}

void vsf_stream_disconnect_tx(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    ms->tx_connected = false;
    stream->tx.evthandler = NULL;
    stream->tx.param = NULL;
}

uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    *ptr = ms->buf + ms->head;
    return ms->count;
}

uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    if (ms->tail + MOCK_PKT_SIZE > MOCK_STREAM_CAP && ms->count <= MOCK_STREAM_CAP - MOCK_PKT_SIZE) {
        memmove(ms->buf, ms->buf + ms->head, ms->count);
        ms->head = 0;
        ms->tail = ms->count;
    }
    *ptr = ms->buf + ms->tail;
    return MOCK_STREAM_CAP - ms->tail;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    if (size > ms->count) {
        size = ms->count;
    }
    if (buf != NULL) {
        memcpy(buf, ms->buf + ms->head, size);
    }
    ms->head += (uint32_t)size;
    ms->count -= (uint32_t)size;
    if (ms->count == 0) {
        ms->head = 0;
        ms->tail = 0;
    }
    return size;
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    uint32_t avail = MOCK_STREAM_CAP - ms->tail;
    if (size > avail) {
        size = avail;
    }
    if (buf != NULL) {
        memcpy(ms->buf + ms->tail, buf, size);
    }
    ms->tail += (uint32_t)size;
    ms->count += (uint32_t)size;
    return size;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

vk_usbd_desc_t *vk_usbd_get_descriptor(vk_usbd_desc_t *desc, uint_fast8_t desc_num,
        uint_fast8_t type, uint_fast8_t index, uint_fast16_t lanid)
{
    for (uint_fast8_t i = 0; i < desc_num; i++) {
        if ((desc[i].type == type) && (desc[i].index == index) && (desc[i].langid == lanid)) {
            return &desc[i];
        }
    }
    return NULL;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    if (g_env.fail_next_ep_send) {
        g_env.fail_next_ep_send = false;
        return VSF_ERR_FAIL;
    }
    g_env.in_active = true;
    g_env.in_trans = trans;
    g_env.in_submit_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    if (g_env.fail_next_ep_recv) {
        g_env.fail_next_ep_recv = false;
        return VSF_ERR_FAIL;
    }
    g_env.out_active = true;
    g_env.out_trans = trans;
    g_env.out_submit_cnt++;
    return VSF_ERR_NONE;
}

void vsf_usbd_uac_start_stream(vk_usbd_uac_as_t *uac_as, uint_fast8_t ifs)
{
    g_env.start_stream_cnt++;
    g_env.last_start_ifs = (uint8_t)ifs;
    if (g_env.auto_connect_on_alt && g_env.auto_stream != NULL && uac_as->stream == NULL) {
        vk_usbd_uac_connect_stream(uac_as, &g_env.auto_stream->base);
    }
}

void vsf_usbd_uac_stop_stream(vk_usbd_uac_as_t *uac_as, uint_fast8_t ifs)
{
    g_env.stop_stream_cnt++;
    g_env.last_stop_ifs = (uint8_t)ifs;
    if (g_env.auto_connect_on_alt && uac_as->stream != NULL) {
        vk_usbd_uac_disconnect_stream(uac_as);
    }
}

static void on_set_mute(vk_usbd_uac_control_t *control)
{
    g_env.mute_onset_cnt++;
    g_env.last_mute_val = control->cur.uval8;
}

static void on_set_vol(vk_usbd_uac_control_t *control)
{
    g_env.vol_onset_cnt++;
    g_env.last_vol_val = control->cur.sval16;
}

static struct {
    uint16_t number;
    vk_usbd_uac2_lay1_t sub;
} VSF_CAL_PACKED const g_uac2_mute_range = {
    .number = 1,
    .sub = { .bMIN = 0, .bMAX = 1, .bRES = 1 },
};

static struct {
    uint16_t number;
    vk_usbd_uac2_lay2_t sub;
} VSF_CAL_PACKED const g_uac2_vol_range = {
    .number = 1,
    .sub = { .wMIN = -2560, .wMAX = 0, .wRES = 256 },
};

static const vk_usbd_uac_control_info_t g_uac1_mute_info = {
    .selector = CS_MUTE,
    .channel = CH_MASTER,
    .size = 1,
    .on_set = on_set_mute,
    .min = { .uval8 = 0 },
    .max = { .uval8 = 1 },
    .res = { .uval8 = 1 },
};

static const vk_usbd_uac_control_info_t g_uac1_vol_info = {
    .selector = CS_VOLUME,
    .channel = CH_MASTER,
    .size = 2,
    .on_set = on_set_vol,
    .min = { .sval16 = -2560 },
    .max = { .sval16 = 0 },
    .res = { .sval16 = 256 },
};

static const vk_usbd_uac2_control_info_t g_uac2_mute_info = {
    .selector = CS_MUTE,
    .channel = CH_MASTER,
    .size = 1,
    .on_set = on_set_mute,
    .range = (const vk_usbd_uac2_range_t *)&g_uac2_mute_range,
};

static const vk_usbd_uac2_control_info_t g_uac2_vol_info = {
    .selector = CS_VOLUME,
    .channel = CH_MASTER,
    .size = 2,
    .on_set = on_set_vol,
    .range = (const vk_usbd_uac2_range_t *)&g_uac2_vol_range,
};

static const vk_usbd_uac2_control_info_t g_uac2_null_range_info = {
    .selector = CS_MUTE,
    .channel = 1,
    .size = 1,
    .on_set = on_set_mute,
    .range = NULL,
};

typedef struct {
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ac_ifs;
    vk_usbd_ifs_t as_ifs;
    vk_usbd_desc_t desc[1];
    struct usb_device_desc_t dev_desc;
    vk_usbd_uac_ac_t ac;
    vk_usbd_uac_as_t as;
    vk_usbd_uac_entity_t entities[1];
    vk_usbd_uac_control_t controls[3];
    mock_stream_t stream;
} uac_fixture_t;

static void fixture_init(uac_fixture_t *f, bool is_uac2, uint8_t ep)
{
    memset(&g_env, 0, sizeof(g_env));
    memset(f, 0, sizeof(*f));
    mock_stream_init(&f->stream);

    f->dev_desc.bLength = sizeof(f->dev_desc);
    f->dev_desc.bDescriptorType = USB_DT_DEVICE;
    if (is_uac2) {
        f->dev_desc.bDeviceClass = 0xEF;
        f->dev_desc.bDeviceSubClass = 0x02;
        f->dev_desc.bDeviceProtocol = 0x01;
        f->controls[0].info2 = &g_uac2_mute_info;
        f->controls[0].cur.uval8 = 0;
        f->controls[1].info2 = &g_uac2_vol_info;
        f->controls[1].cur.sval16 = -512;
        f->controls[2].info2 = &g_uac2_null_range_info;
        f->controls[2].cur.uval8 = 0;
        f->entities[0].control_num = 3;
    } else {
        f->dev_desc.bDeviceClass = 0x00;
        f->dev_desc.bDeviceSubClass = 0x00;
        f->dev_desc.bDeviceProtocol = 0x00;
        f->controls[0].info = &g_uac1_mute_info;
        f->controls[0].cur.uval8 = 0;
        f->controls[1].info = &g_uac1_vol_info;
        f->controls[1].cur.sval16 = -512;
        f->entities[0].control_num = 2;
    }
    f->entities[0].id = ENTITY_FU_ID;
    f->entities[0].control = f->controls;

    f->desc[0].type = USB_DT_DEVICE;
    f->desc[0].index = 0;
    f->desc[0].langid = 0;
    f->desc[0].buffer = (uint8_t *)&f->dev_desc;
    f->desc[0].size = sizeof(f->dev_desc);

    f->dev.desc = f->desc;
    f->dev.num_of_desc = 1;

    f->ac.entity_num = 1;
    f->ac.stream_num = 1;
    f->ac.entity = f->entities;
    f->ac_ifs.class_op = &vk_usbd_uac_control_class;
    f->ac_ifs.class_param = &f->ac;

    f->as.ep = ep;
    f->as.packet_size = MOCK_PKT_SIZE;
    f->as.stream = NULL;
    f->as.uac_ac = &f->ac;
    f->as_ifs.class_op = &vk_usbd_uac_stream_class;
    f->as_ifs.class_param = &f->as;

    CHECK(vk_usbd_uac_control_class.init(&f->dev, &f->ac_ifs) == VSF_ERR_NONE);
    CHECK(vk_usbd_uac_stream_class.init(&f->dev, &f->as_ifs) == VSF_ERR_NONE);
}

static vsf_err_t do_ctrl_req(uac_fixture_t *f, vk_usbd_ifs_t *ifs,
        uint8_t bmRequestType, uint8_t bRequest, uint16_t wValue, uint16_t wIndex,
        uint16_t wLength, const uint8_t *out_payload, uint8_t *in_buf, uint32_t *actual_size)
{
    struct usb_ctrlrequest_t *req = &f->dev.ctrl_handler.request;
    req->bRequestType = bmRequestType;
    req->bRequest = bRequest;
    req->wValue = wValue;
    req->wIndex = wIndex;
    req->wLength = wLength;
    f->dev.ctrl_handler.trans.buffer = NULL;
    f->dev.ctrl_handler.trans.size = 0;

    vsf_err_t err = ifs->class_op->request_prepare(&f->dev, ifs);
    if (err != VSF_ERR_NONE) {
        return err;
    }

    uint32_t xfer_size = f->dev.ctrl_handler.trans.size;
    if (actual_size != NULL) {
        *actual_size = xfer_size;
    }
    if ((bmRequestType & USB_DIR_MASK) == USB_DIR_OUT) {
        if (out_payload != NULL && f->dev.ctrl_handler.trans.buffer != NULL && xfer_size > 0) {
            uint32_t copy_len = wLength < xfer_size ? wLength : xfer_size;
            memcpy(f->dev.ctrl_handler.trans.buffer, out_payload, copy_len);
        }
    } else {
        if (in_buf != NULL && f->dev.ctrl_handler.trans.buffer != NULL && xfer_size > 0) {
            uint32_t copy_len = wLength < xfer_size ? wLength : xfer_size;
            memcpy(in_buf, f->dev.ctrl_handler.trans.buffer, copy_len);
        }
    }

    return ifs->class_op->request_process(&f->dev, ifs);
}

static bool run_catching_assert(void (*fn)(void *), void *arg, int *out_line, const char **out_expr)
{
    g_catch_assert = true;
    g_assert_hit = false;
    g_assert_line = 0;
    g_assert_expr = NULL;
    if (setjmp(g_assert_jmp) == 0) {
        fn(arg);
    }
    g_catch_assert = false;
    if (out_line != NULL) {
        *out_line = g_assert_line;
    }
    if (out_expr != NULL) {
        *out_expr = g_assert_expr;
    }
    return g_assert_hit;
}

static void test_uac1_controls(void)
{
    uac_fixture_t f;
    fixture_init(&f, false, 0x81);
    CHECK(f.ac.version == VK_USB_UAC1);

    uint8_t rx[8] = {0};
    uint32_t sz = 0;
    uint8_t rt_in = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t rt_out = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint16_t idx = (uint16_t)(ENTITY_FU_ID << 8);

    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, USB_UAC_REQ_GET | USB_UAC_REQ_CUR,
            (CS_VOLUME << 8) | CH_MASTER, idx, 2, NULL, rx, &sz) == VSF_ERR_NONE);
    CHECK(sz == 2);
    int16_t v = 0;
    memcpy(&v, rx, 2);
    CHECK(v == -512);
    CHECK(g_env.vol_onset_cnt == 0);

    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, USB_UAC_REQ_GET | USB_UAC_REQ_MIN,
            (CS_VOLUME << 8) | CH_MASTER, idx, 2, NULL, rx, &sz) == VSF_ERR_NONE);
    memcpy(&v, rx, 2);
    CHECK(v == -2560);

    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, USB_UAC_REQ_GET | USB_UAC_REQ_MAX,
            (CS_VOLUME << 8) | CH_MASTER, idx, 2, NULL, rx, &sz) == VSF_ERR_NONE);
    memcpy(&v, rx, 2);
    CHECK(v == 0);

    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, USB_UAC_REQ_GET | USB_UAC_REQ_RES,
            (CS_VOLUME << 8) | CH_MASTER, idx, 2, NULL, rx, &sz) == VSF_ERR_NONE);
    memcpy(&v, rx, 2);
    CHECK(v == 256);

    int16_t new_vol = -1024;
    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_out, USB_UAC_REQ_SET | USB_UAC_REQ_CUR,
            (CS_VOLUME << 8) | CH_MASTER, idx, 2, (const uint8_t *)&new_vol, NULL, &sz) == VSF_ERR_NONE);
    CHECK(f.controls[1].cur.sval16 == -1024);
    CHECK(g_env.vol_onset_cnt == 1);
    CHECK(g_env.last_vol_val == -1024);

    uint8_t padded_mute[4] = { 1, 0xAA, 0xBB, 0xCC };
    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_out, USB_UAC_REQ_SET | USB_UAC_REQ_CUR,
            (CS_MUTE << 8) | CH_MASTER, idx, 4, padded_mute, NULL, &sz) == VSF_ERR_NONE);
    CHECK(sz == 4);
    CHECK(f.controls[0].cur.uval8 == 1);
    CHECK(g_env.mute_onset_cnt == 1);

    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_out, USB_UAC_REQ_SET | USB_UAC_REQ_MIN,
            (CS_VOLUME << 8) | CH_MASTER, idx, 2, (const uint8_t *)&new_vol, NULL, &sz) == VSF_ERR_FAIL);
    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, USB_UAC_REQ_GET | USB_UAC_REQ_CUR,
            (CS_VOLUME << 8) | CH_MASTER, (uint16_t)(99 << 8), 2, NULL, rx, &sz) == VSF_ERR_FAIL);
}

static void test_uac2_onset_inversion_and_set_range(void)
{
    uac_fixture_t f;
    fixture_init(&f, true, 0x81);
    CHECK(f.ac.version == VK_USB_UAC2);

    uint8_t rx[16] = {0};
    uint32_t sz = 0;
    uint8_t rt_in = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t rt_out = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint16_t idx = (uint16_t)(ENTITY_FU_ID << 8);

    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, USB_UAC2_REQ_CUR,
            (CS_MUTE << 8) | CH_MASTER, idx, 1, NULL, rx, &sz) == VSF_ERR_NONE);
    CHECK(sz == 1);
    if (g_env.mute_onset_cnt == 1) {
        g_bug_hits[1]++;
        printf("[CONFIRMED BUG-1a] UAC2 GET_CUR erroneously called on_set (count=%u) at vsf_usbd_UAC.c:343\n",
               g_env.mute_onset_cnt);
    }

    uint8_t new_mute = 1;
    uint32_t before_set = g_env.mute_onset_cnt;
    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_out, USB_UAC2_REQ_CUR,
            (CS_MUTE << 8) | CH_MASTER, idx, 1, &new_mute, NULL, &sz) == VSF_ERR_NONE);
    CHECK(f.controls[0].cur.uval8 == 1);
    if (g_env.mute_onset_cnt == before_set) {
        g_bug_hits[1]++;
        printf("[CONFIRMED BUG-1b] UAC2 SET_CUR failed to call on_set (count stayed %u) at vsf_usbd_UAC.c:343\n",
               g_env.mute_onset_cnt);
    }
    CHECK(g_bug_hits[1] == 2);

    CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, USB_UAC2_REQ_RANGE,
            (CS_VOLUME << 8) | CH_MASTER, idx, 8, NULL, rx, &sz) == VSF_ERR_NONE);
    CHECK(sz == 8);

    f.dev.ctrl_handler.request.bRequestType = rt_out;
    f.dev.ctrl_handler.request.bRequest = USB_UAC2_REQ_RANGE;
    f.dev.ctrl_handler.request.wValue = (CS_VOLUME << 8) | CH_MASTER;
    f.dev.ctrl_handler.request.wIndex = idx;
    f.dev.ctrl_handler.request.wLength = 8;
    vsf_err_t set_range_err = vk_usbd_uac_control_class.request_prepare(&f.dev, &f.ac_ifs);
    if (set_range_err == VSF_ERR_NONE && f.dev.ctrl_handler.trans.buffer == (uint8_t *)&g_uac2_vol_range.number) {
        g_bug_hits[2]++;
        printf("[CONFIRMED BUG-2] UAC2 SET_RANGE accepted (err=%d) with writable buffer pointing to const range at vsf_usbd_UAC.c:273\n",
               (int)set_range_err);
    }
    CHECK(g_bug_hits[2] == 1);
}

typedef struct {
    uac_fixture_t *f;
    uint8_t rt;
    uint8_t req;
    uint16_t val;
    uint16_t idx;
    uint16_t len;
} assert_probe_t;

static void probe_ac_prepare(void *arg)
{
    assert_probe_t *p = (assert_probe_t *)arg;
    p->f->dev.ctrl_handler.request.bRequestType = p->rt;
    p->f->dev.ctrl_handler.request.bRequest = p->req;
    p->f->dev.ctrl_handler.request.wValue = p->val;
    p->f->dev.ctrl_handler.request.wIndex = p->idx;
    p->f->dev.ctrl_handler.request.wLength = p->len;
    (void)vk_usbd_uac_control_class.request_prepare(&p->f->dev, &p->f->ac_ifs);
}

static void test_host_assert_dos_bugs(void)
{
    uac_fixture_t f1;
    fixture_init(&f1, false, 0x81);
    int line = 0;
    const char *expr = NULL;

    assert_probe_t p1 = {
        .f = &f1,
        .rt = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .req = USB_UAC_REQ_GET | USB_UAC_REQ_MEM,
        .val = (CS_MUTE << 8) | CH_MASTER,
        .idx = (uint16_t)(ENTITY_FU_ID << 8),
        .len = 1,
    };
    CHECK(run_catching_assert(probe_ac_prepare, &p1, &line, &expr));
    g_bug_hits[3]++;
    printf("[CONFIRMED BUG-3a] UAC1 GET_MEM triggers VSF_USB_ASSERT(%s) at vsf_usbd_UAC.c:%d\n", expr, line);

    assert_probe_t p2 = {
        .f = &f1,
        .rt = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .req = USB_UAC_REQ_SET | USB_UAC_REQ_CUR,
        .val = (CS_MUTE << 8) | CH_MASTER,
        .idx = (uint16_t)(ENTITY_FU_ID << 8),
        .len = 8,
    };
    CHECK(run_catching_assert(probe_ac_prepare, &p2, &line, &expr));
    g_bug_hits[3]++;
    printf("[CONFIRMED BUG-3b] UAC1 SET_CUR wLength=8 triggers VSF_USB_ASSERT(%s) at vsf_usbd_UAC.c:%d\n", expr, line);

    uac_fixture_t f2;
    fixture_init(&f2, true, 0x81);

    assert_probe_t p3 = {
        .f = &f2,
        .rt = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .req = USB_UAC2_REQ_MEM,
        .val = (CS_MUTE << 8) | CH_MASTER,
        .idx = (uint16_t)(ENTITY_FU_ID << 8),
        .len = 1,
    };
    CHECK(run_catching_assert(probe_ac_prepare, &p3, &line, &expr));
    g_bug_hits[3]++;
    printf("[CONFIRMED BUG-3c] UAC2 REQ_MEM triggers VSF_USB_ASSERT(%s) at vsf_usbd_UAC.c:%d\n", expr, line);

    assert_probe_t p4 = {
        .f = &f2,
        .rt = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .req = USB_UAC2_REQ_CUR,
        .val = (CS_MUTE << 8) | 1,
        .idx = (uint16_t)(ENTITY_FU_ID << 8),
        .len = 1,
    };
    CHECK(run_catching_assert(probe_ac_prepare, &p4, &line, &expr));
    g_bug_hits[3]++;
    printf("[CONFIRMED BUG-3d] UAC2 GET_CUR with range==NULL triggers VSF_USB_ASSERT(%s) at vsf_usbd_UAC.c:%d\n", expr, line);
    CHECK(g_bug_hits[3] == 4);
}

static void test_iso_streaming_and_bugs(void)
{
    uac_fixture_t f_in;
    fixture_init(&f_in, false, 0x81);
    g_env.auto_connect_on_alt = true;
    g_env.auto_stream = &f_in.stream;

    uint8_t std_out = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE;
    CHECK(do_ctrl_req(&f_in, &f_in.as_ifs, std_out, USB_REQ_SET_INTERFACE, 1, 1, 0, NULL, NULL, NULL) == VSF_ERR_NONE);
    CHECK(g_env.start_stream_cnt == 1);
    CHECK(f_in.as.stream == &f_in.stream.base);
    CHECK(!f_in.as.is_submitted);

    uint8_t pkt[MOCK_PKT_SIZE];
    memset(pkt, 0x5A, sizeof(pkt));
    mock_stream_push(&f_in.stream, pkt, MOCK_PKT_SIZE);
    CHECK(f_in.as.is_submitted);
    CHECK(g_env.in_active);
    CHECK(g_env.in_submit_cnt == 1);
    CHECK(g_env.in_trans->size == MOCK_PKT_SIZE);

    g_env.in_active = false;
    g_env.in_trans->size = 0;
    g_env.in_trans->on_finish(g_env.in_trans->param);
    CHECK(!f_in.as.is_submitted);
    CHECK(f_in.stream.count == 0);

    g_env.fail_next_ep_send = true;
    mock_stream_push(&f_in.stream, pkt, MOCK_PKT_SIZE);
    if (f_in.as.is_submitted && !g_env.in_active) {
        g_bug_hits[4]++;
        printf("[CONFIRMED BUG-4b] vk_usbd_ep_send failure leaves is_submitted=true permanently at vsf_usbd_UAC.c:415\n");
    }
    CHECK(g_bug_hits[4] == 1);

    uac_fixture_t f_out;
    fixture_init(&f_out, false, 0x01);
    g_env.auto_connect_on_alt = true;
    g_env.auto_stream = &f_out.stream;

    CHECK(do_ctrl_req(&f_out, &f_out.as_ifs, std_out, USB_REQ_SET_INTERFACE, 1, 1, 0, NULL, NULL, NULL) == VSF_ERR_NONE);
    CHECK(f_out.as.is_submitted);
    CHECK(g_env.out_active);
    CHECK(g_env.out_submit_cnt == 1);

    memset(g_env.out_trans->buffer, 0xA5, MOCK_PKT_SIZE);
    g_env.out_active = false;
    g_env.out_trans->size = 0;
    g_env.out_trans->on_finish(g_env.out_trans->param);
    CHECK(f_out.stream.count == MOCK_PKT_SIZE);
    CHECK(f_out.as.is_submitted);
    CHECK(g_env.out_submit_cnt == 2);

    uint32_t before_short = f_out.stream.count;
    memset(g_env.out_trans->buffer, 0x77, 12);
    g_env.out_active = false;
    g_env.out_trans->size = MOCK_PKT_SIZE - 12;
    g_env.out_trans->on_finish(g_env.out_trans->param);
    if (f_out.stream.count == before_short) {
        g_bug_hits[6]++;
        printf("[CONFIRMED BUG-6] Short iso OUT packet (12/%d bytes, residual trans.size=4) silently dropped at vsf_usbd_UAC.c:457\n",
               MOCK_PKT_SIZE);
    }
    CHECK(g_bug_hits[6] == 1);

    if (vk_usbd_uac_control_class.fini == NULL && vk_usbd_uac_stream_class.fini == NULL) {
        g_bug_hits[5]++;
        printf("[CONFIRMED BUG-5] vk_usbd_uac_control_class.fini and vk_usbd_uac_stream_class.fini are NULL at vsf_usbd_UAC.c:51-61\n");
    }
    CHECK(g_bug_hits[5] == 1);
}

static void test_iso_actual_completion_accounting(void)
{
    uint8_t std_out = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE;

    uac_fixture_t f_in;
    fixture_init(&f_in, false, 0x81);
    g_env.auto_connect_on_alt = true;
    g_env.auto_stream = &f_in.stream;
    CHECK(do_ctrl_req(&f_in, &f_in.as_ifs, std_out, USB_REQ_SET_INTERFACE, 1, 1, 0, NULL, NULL, NULL) == VSF_ERR_NONE);

    uint8_t p1[MOCK_PKT_SIZE];
    uint8_t p2[MOCK_PKT_SIZE];
    uint8_t p3[MOCK_PKT_SIZE];
    memset(p1, 0x11, sizeof(p1));
    memset(p2, 0x22, sizeof(p2));
    memset(p3, 0x33, sizeof(p3));

    mock_stream_push(&f_in.stream, p1, MOCK_PKT_SIZE);
    CHECK(f_in.as.is_submitted && g_env.in_active);
    CHECK(g_env.in_submit_cnt == 1 && g_env.in_trans->size == MOCK_PKT_SIZE);
    g_env.in_active = false;
    g_env.in_trans->size = 0;
    g_env.in_trans->on_finish(g_env.in_trans->param);
    CHECK(f_in.stream.count == 0);
    CHECK(!f_in.as.is_submitted && !g_env.in_active);
    CHECK(g_env.in_submit_cnt == 1);

    mock_stream_push(&f_in.stream, p2, MOCK_PKT_SIZE);
    CHECK(f_in.as.is_submitted && g_env.in_active && g_env.in_submit_cnt == 2);
    mock_stream_push(&f_in.stream, p3, MOCK_PKT_SIZE);
    CHECK(f_in.stream.count == 2 * MOCK_PKT_SIZE);
    CHECK(g_env.in_submit_cnt == 2);

    g_env.in_active = false;
    g_env.in_trans->size = 0;
    g_env.in_trans->on_finish(g_env.in_trans->param);
    CHECK(f_in.stream.count == MOCK_PKT_SIZE);
    CHECK(f_in.as.is_submitted && g_env.in_active);
    CHECK(g_env.in_submit_cnt == 3 && g_env.in_trans->size == MOCK_PKT_SIZE);
    CHECK(g_env.in_trans->buffer[0] == 0x33);

    g_env.in_active = false;
    g_env.in_trans->size = MOCK_PKT_SIZE - 12;
    g_env.in_trans->on_finish(g_env.in_trans->param);
    CHECK(f_in.stream.count == MOCK_PKT_SIZE);
    CHECK(f_in.as.is_submitted && g_env.in_active);
    CHECK(g_env.in_submit_cnt == 4 && g_env.in_trans->size == MOCK_PKT_SIZE);
    CHECK(g_env.in_trans->buffer[0] == 0x33);

    g_env.in_active = false;
    g_env.in_trans->size = MOCK_PKT_SIZE;
    g_env.in_trans->on_finish(g_env.in_trans->param);
    CHECK(f_in.stream.count == MOCK_PKT_SIZE);
    CHECK(f_in.as.is_submitted && g_env.in_active);
    CHECK(g_env.in_submit_cnt == 5 && g_env.in_trans->size == MOCK_PKT_SIZE);
    CHECK(g_env.in_trans->buffer[0] == 0x33);

    g_env.in_active = false;
    g_env.in_trans->size = 0;
    g_env.in_trans->on_finish(g_env.in_trans->param);
    CHECK(f_in.stream.count == 0);
    CHECK(!f_in.as.is_submitted && !g_env.in_active);
    CHECK(g_env.in_submit_cnt == 5);

    uac_fixture_t f_out;
    fixture_init(&f_out, false, 0x01);
    g_env.auto_connect_on_alt = true;
    g_env.auto_stream = &f_out.stream;
    CHECK(do_ctrl_req(&f_out, &f_out.as_ifs, std_out, USB_REQ_SET_INTERFACE, 1, 1, 0, NULL, NULL, NULL) == VSF_ERR_NONE);
    CHECK(f_out.as.is_submitted && g_env.out_active);
    CHECK(g_env.out_submit_cnt == 1 && g_env.out_trans->size == MOCK_PKT_SIZE);

    memset(g_env.out_trans->buffer, 0xA1, MOCK_PKT_SIZE);
    g_env.out_active = false;
    g_env.out_trans->size = 0;
    g_env.out_trans->on_finish(g_env.out_trans->param);
    CHECK(f_out.stream.count == MOCK_PKT_SIZE);
    CHECK(f_out.stream.buf[f_out.stream.head] == 0xA1);
    CHECK(f_out.as.is_submitted && g_env.out_active);
    CHECK(g_env.out_submit_cnt == 2 && g_env.out_trans->size == MOCK_PKT_SIZE);

    memset(g_env.out_trans->buffer, 0xB2, 10);
    g_env.out_active = false;
    g_env.out_trans->size = MOCK_PKT_SIZE - 10;
    g_env.out_trans->on_finish(g_env.out_trans->param);
    CHECK(f_out.stream.count == MOCK_PKT_SIZE);
    CHECK(f_out.as.is_submitted && g_env.out_active);
    CHECK(g_env.out_submit_cnt == 3 && g_env.out_trans->size == MOCK_PKT_SIZE);

    g_env.out_active = false;
    g_env.out_trans->size = MOCK_PKT_SIZE;
    g_env.out_trans->on_finish(g_env.out_trans->param);
    CHECK(f_out.stream.count == MOCK_PKT_SIZE);
    CHECK(f_out.as.is_submitted && g_env.out_active);
    CHECK(g_env.out_submit_cnt == 4 && g_env.out_trans->size == MOCK_PKT_SIZE);

    while (f_out.stream.count < MOCK_STREAM_CAP - MOCK_PKT_SIZE) {
        memset(g_env.out_trans->buffer, 0xC3, MOCK_PKT_SIZE);
        g_env.out_active = false;
        g_env.out_trans->size = 0;
        g_env.out_trans->on_finish(g_env.out_trans->param);
        CHECK(f_out.as.is_submitted && g_env.out_active);
    }
    uint32_t submits_before_full = g_env.out_submit_cnt;
    memset(g_env.out_trans->buffer, 0xD4, MOCK_PKT_SIZE);
    g_env.out_active = false;
    g_env.out_trans->size = 0;
    g_env.out_trans->on_finish(g_env.out_trans->param);
    CHECK(f_out.stream.count == MOCK_STREAM_CAP);
    CHECK(!f_out.as.is_submitted && !g_env.out_active);
    CHECK(g_env.out_submit_cnt == submits_before_full);
}

static void test_dir_mismatch_and_unknown_req_bugs(void)
{
    uac_fixture_t f;
    fixture_init(&f, false, 0x81);
    uint8_t rt_out = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint16_t idx = (uint16_t)(ENTITY_FU_ID << 8);

    f.dev.ctrl_handler.request.bRequestType = rt_out;
    f.dev.ctrl_handler.request.bRequest = USB_UAC_REQ_GET | USB_UAC_REQ_MIN;
    f.dev.ctrl_handler.request.wValue = (CS_VOLUME << 8) | CH_MASTER;
    f.dev.ctrl_handler.request.wIndex = idx;
    f.dev.ctrl_handler.request.wLength = 2;
    vsf_err_t err = vk_usbd_uac_control_class.request_prepare(&f.dev, &f.ac_ifs);
    if (err == VSF_ERR_NONE && f.dev.ctrl_handler.trans.buffer == (uint8_t *)&g_uac1_vol_info.min) {
        g_bug_hits[7]++;
        printf("[CONFIRMED BUG-7a] UAC1 OUT+GET_MIN accepted with buffer pointing to const min at vsf_usbd_UAC.c:245\n");
    }

    uint8_t rt_ep = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_ENDPOINT;
    vsf_err_t err_ac = do_ctrl_req(&f, &f.ac_ifs, rt_ep, 0x01, 0, 0x81, 0, NULL, NULL, NULL);
    vsf_err_t err_as = do_ctrl_req(&f, &f.as_ifs, rt_ep, 0x01, 0, 0x81, 0, NULL, NULL, NULL);
    if (err_ac == VSF_ERR_NONE && err_as == VSF_ERR_NONE) {
        g_bug_hits[7]++;
        printf("[CONFIRMED BUG-7b] Unrecognized USB_RECIP_ENDPOINT requests return VSF_ERR_NONE at vsf_usbd_UAC.c:226-301,476-508\n");
    }
    CHECK(g_bug_hits[7] == 2);
}

static uint32_t g_rng = 0x12345678u;
static uint32_t xorshift32(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

typedef struct {
    bool is_uac2;
    bool is_in;
    uint8_t mute;
    int16_t vol;
    uint8_t alt;
    bool connected;
    uint32_t stream_bytes;
    bool is_submitted;
    uint32_t expected_mute_onset;
    uint32_t expected_vol_onset;
} oracle_t;

static void run_random_diff(bool is_uac2, bool is_in, uint32_t steps)
{
    uac_fixture_t f;
    fixture_init(&f, is_uac2, is_in ? 0x81 : 0x01);
    g_env.auto_connect_on_alt = true;
    g_env.auto_stream = &f.stream;

    oracle_t o;
    memset(&o, 0, sizeof(o));
    o.is_uac2 = is_uac2;
    o.is_in = is_in;
    o.mute = 0;
    o.vol = -512;

    uint8_t rt_in = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t rt_out = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    uint8_t std_out = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE;
    uint16_t idx = (uint16_t)(ENTITY_FU_ID << 8);
    uint8_t pkt[MOCK_PKT_SIZE];
    uint8_t rx[16];
    uint32_t sz = 0;

    for (uint32_t step = 0; step < steps; step++) {
        uint32_t op = xorshift32() % 7;
        if (op == 0) {
            uint8_t req = is_uac2 ? USB_UAC2_REQ_CUR : (USB_UAC_REQ_GET | USB_UAC_REQ_CUR);
            CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, req, (CS_MUTE << 8) | CH_MASTER, idx, 1, NULL, rx, &sz) == VSF_ERR_NONE);
            CHECK(sz == 1 && rx[0] == o.mute);
            if (is_uac2) {
                o.expected_mute_onset++;
            }
        } else if (op == 1) {
            uint8_t new_m = (uint8_t)(xorshift32() & 1u);
            uint8_t req = is_uac2 ? USB_UAC2_REQ_CUR : (USB_UAC_REQ_SET | USB_UAC_REQ_CUR);
            uint16_t wlen = (!is_uac2 && (xorshift32() & 1u)) ? 4 : 1;
            uint8_t payload[4] = { new_m, 0xEE, 0xDD, 0xCC };
            CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_out, req, (CS_MUTE << 8) | CH_MASTER, idx, wlen, payload, NULL, &sz) == VSF_ERR_NONE);
            o.mute = new_m;
            if (!is_uac2) {
                o.expected_mute_onset++;
            }
        } else if (op == 2) {
            int16_t new_v = (int16_t)(-(int32_t)((xorshift32() % 11) * 256));
            uint8_t req = is_uac2 ? USB_UAC2_REQ_CUR : (USB_UAC_REQ_SET | USB_UAC_REQ_CUR);
            CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_out, req, (CS_VOLUME << 8) | CH_MASTER, idx, 2, (const uint8_t *)&new_v, NULL, &sz) == VSF_ERR_NONE);
            o.vol = new_v;
            if (!is_uac2) {
                o.expected_vol_onset++;
            }
        } else if (op == 3) {
            if (is_uac2) {
                CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, USB_UAC2_REQ_RANGE, (CS_VOLUME << 8) | CH_MASTER, idx, 8, NULL, rx, &sz) == VSF_ERR_NONE);
                CHECK(sz == 8);
            } else {
                uint8_t attr = (uint8_t)(USB_UAC_REQ_GET | (USB_UAC_REQ_MIN + (xorshift32() % 3)));
                CHECK(do_ctrl_req(&f, &f.ac_ifs, rt_in, attr, (CS_VOLUME << 8) | CH_MASTER, idx, 2, NULL, rx, &sz) == VSF_ERR_NONE);
                CHECK(sz == 2);
            }
        } else if (op == 4) {
            if (o.alt == 0) {
                CHECK(do_ctrl_req(&f, &f.as_ifs, std_out, USB_REQ_SET_INTERFACE, 1, 1, 0, NULL, NULL, NULL) == VSF_ERR_NONE);
                o.alt = 1;
                o.connected = true;
                if (!o.is_submitted) {
                    if (o.is_in && o.stream_bytes >= MOCK_PKT_SIZE) {
                        o.is_submitted = true;
                    } else if (!o.is_in && (MOCK_STREAM_CAP - o.stream_bytes) >= MOCK_PKT_SIZE) {
                        o.is_submitted = true;
                    }
                }
            } else if (!o.is_submitted) {
                CHECK(do_ctrl_req(&f, &f.as_ifs, std_out, USB_REQ_SET_INTERFACE, 0, 1, 0, NULL, NULL, NULL) == VSF_ERR_NONE);
                o.alt = 0;
                o.connected = false;
            }
        } else if (op == 5) {
            if (o.is_in && (MOCK_STREAM_CAP - o.stream_bytes) >= MOCK_PKT_SIZE) {
                memset(pkt, (int)(step & 0xFF), sizeof(pkt));
                mock_stream_push(&f.stream, pkt, MOCK_PKT_SIZE);
                o.stream_bytes += MOCK_PKT_SIZE;
                if (o.connected && !o.is_submitted && o.stream_bytes >= MOCK_PKT_SIZE) {
                    o.is_submitted = true;
                }
            } else if (!o.is_in && o.stream_bytes >= MOCK_PKT_SIZE) {
                mock_stream_pop(&f.stream, pkt, MOCK_PKT_SIZE);
                o.stream_bytes -= MOCK_PKT_SIZE;
                if (o.connected && !o.is_submitted && (MOCK_STREAM_CAP - o.stream_bytes) >= MOCK_PKT_SIZE) {
                    o.is_submitted = true;
                }
            }
        } else {
            if (o.is_submitted) {
                uint32_t mode = xorshift32() % 4;
                uint32_t residual = (mode == 0) ? (1 + (xorshift32() % (MOCK_PKT_SIZE - 1)))
                                  : (mode == 1) ? MOCK_PKT_SIZE
                                  : 0;
                uint32_t actual = MOCK_PKT_SIZE - residual;
                uint32_t commit = (residual == 0) ? MOCK_PKT_SIZE : 0;
                if (o.is_in) {
                    uint32_t prev_submits = g_env.in_submit_cnt;
                    CHECK(g_env.in_active);
                    CHECK(g_env.in_trans->size == MOCK_PKT_SIZE);
                    g_env.in_active = false;
                    g_env.in_trans->size = residual;
                    g_env.in_trans->on_finish(g_env.in_trans->param);
                    o.stream_bytes -= commit;
                    o.is_submitted = (o.connected && o.stream_bytes >= MOCK_PKT_SIZE);
                    CHECK(g_env.in_submit_cnt == prev_submits + (o.is_submitted ? 1u : 0u));
                    CHECK(commit <= actual);
                } else {
                    uint32_t prev_submits = g_env.out_submit_cnt;
                    CHECK(g_env.out_active);
                    CHECK(g_env.out_trans->size == MOCK_PKT_SIZE);
                    if (actual > 0) {
                        memset(g_env.out_trans->buffer, (int)(step & 0xFF), actual);
                    }
                    g_env.out_active = false;
                    g_env.out_trans->size = residual;
                    g_env.out_trans->on_finish(g_env.out_trans->param);
                    o.stream_bytes += commit;
                    o.is_submitted = (o.connected && (MOCK_STREAM_CAP - o.stream_bytes) >= MOCK_PKT_SIZE);
                    CHECK(g_env.out_submit_cnt == prev_submits + (o.is_submitted ? 1u : 0u));
                    CHECK(commit <= actual);
                }
            }
        }

        CHECK(f.controls[0].cur.uval8 == o.mute);
        CHECK(f.controls[1].cur.sval16 == o.vol);
        CHECK(f.stream.count == o.stream_bytes);
        CHECK(f.as.is_submitted == o.is_submitted);
        CHECK(g_env.mute_onset_cnt == o.expected_mute_onset);
        CHECK(g_env.vol_onset_cnt == o.expected_vol_onset);
    }
}

static void repro_disconnect_null_deref(void)
{
    uac_fixture_t f;
    fixture_init(&f, false, 0x81);
    vk_usbd_uac_connect_stream(&f.as, &f.stream.base);
    uint8_t pkt[MOCK_PKT_SIZE] = {0};
    mock_stream_push(&f.stream, pkt, MOCK_PKT_SIZE);
    CHECK(f.as.is_submitted && g_env.in_active);

    vk_usbd_uac_disconnect_stream(&f.as);
    CHECK(f.as.stream == NULL);

    g_env.in_trans->size = 0;
    g_env.in_trans->on_finish(g_env.in_trans->param);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-disconnect-null-deref") == 0) {
        repro_disconnect_null_deref();
        return 0;
    }

    test_uac1_controls();
    test_uac2_onset_inversion_and_set_range();
    test_host_assert_dos_bugs();
    test_iso_streaming_and_bugs();
    test_iso_actual_completion_accounting();
    test_dir_mismatch_and_unknown_req_bugs();

    run_random_diff(false, true, 5000);
    run_random_diff(false, false, 5000);
    run_random_diff(true, true, 5000);
    run_random_diff(true, false, 5000);

    printf("ALL UAC DIFF TESTS PASSED (20000 randomized steps across UAC1/UAC2 x IN/OUT + targeted bug proofs)\n");
    return 0;
}
