#define __VSF_SIMPLE_STREAM_CLASS_IMPLEMENT
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_CDC_CLASS_INHERIT__
#define __VSF_USBD_CDCACM_CLASS_IMPLEMENT

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "service/simple_stream/vsf_simple_stream.h"
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/CDC/vsf_usbd_CDC.h"
#include "component/usb/device/class/CDC/vsf_usbd_CDCACM.h"

#define MOCK_STREAM_CAP     256
#define MOCK_ENCAP_CAP      128
#define MOCK_EP_NOTIFY      1
#define MOCK_EP_IN          2
#define MOCK_EP_OUT         3

typedef struct {
    vsf_stream_t base;
    uint8_t buf[MOCK_STREAM_CAP];
    size_t head;
    size_t tail;
    size_t count;
    bool rx_connected;
    bool tx_connected;
} mock_stream_t;

typedef struct {
    uint32_t send_stream_calls;
    uint32_t recv_stream_calls;
    uint32_t send_stream_null_dev_calls;
    uint32_t recv_stream_null_dev_calls;
    vk_usbd_ep_stream_t *last_tx_ep_stream;
    vk_usbd_ep_stream_t *last_rx_ep_stream;
    uint32_t last_tx_size_arg;
    uint32_t last_rx_size_arg;
    bool tx_in_flight;
    bool rx_armed;

    vsf_err_t cb_set_line_coding_ret;
    vsf_err_t cb_set_control_line_ret;
    vsf_err_t cb_send_break_ret;
    vsf_err_t cb_on_cmd_ret;
    vsf_err_t cb_on_resp_ret;

    uint32_t cb_set_line_coding_cnt;
    uint32_t cb_set_control_line_cnt;
    uint32_t cb_send_break_cnt;
    uint32_t cb_on_cmd_cnt;
    uint32_t cb_on_resp_cnt;
    uint8_t cb_last_control_line;
    usb_cdcacm_line_coding_t cb_last_line_coding;
} mock_env_t;

static mock_env_t g_env;
static bool g_catch_assert = false;
static bool g_assert_hit = false;
static const char *g_assert_expr = NULL;
static int g_assert_line = 0;
static jmp_buf g_assert_jmp;

void cpu_to_le32s(uint32_t *p)
{
    *p = cpu_to_le32(*p);
}

void le32_to_cpus(uint32_t *p)
{
    *p = le32_to_cpu(*p);
}

void usbd_cdcacm_diff_assert_fail(const char *expr, const char *file, int line)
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

static void check_fail(const char *msg, int line)
{
    fprintf(stderr, "FAIL line %d: %s\n", line, msg);
    exit(1);
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            check_fail(#cond, __LINE__);                                        \
        }                                                                       \
    } while (0)

static mock_stream_t *to_mock_stream(vsf_stream_t *s)
{
    return (mock_stream_t *)s;
}

static void mock_stream_reset(mock_stream_t *ms)
{
    memset(ms, 0, sizeof(*ms));
}

static size_t mock_stream_push(mock_stream_t *ms, const uint8_t *data, size_t len)
{
    size_t n = 0;
    while (n < len && ms->count < MOCK_STREAM_CAP) {
        ms->buf[ms->tail] = data[n++];
        ms->tail = (ms->tail + 1) % MOCK_STREAM_CAP;
        ms->count++;
    }
    return n;
}

static size_t mock_stream_pop(mock_stream_t *ms, uint8_t *out, size_t len)
{
    size_t n = 0;
    while (n < len && ms->count > 0) {
        out[n++] = ms->buf[ms->head];
        ms->head = (ms->head + 1) % MOCK_STREAM_CAP;
        ms->count--;
    }
    return n;
}

bool vsf_stream_is_rx_connected(vsf_stream_t *stream)
{
    return stream != NULL && to_mock_stream(stream)->rx_connected;
}

bool vsf_stream_is_tx_connected(vsf_stream_t *stream)
{
    return stream != NULL && to_mock_stream(stream)->tx_connected;
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    if (stream != NULL) {
        to_mock_stream(stream)->rx_connected = true;
    }
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    if (stream != NULL) {
        to_mock_stream(stream)->tx_connected = true;
    }
}

void vsf_stream_disconnect_rx(vsf_stream_t *stream)
{
    if (stream != NULL) {
        to_mock_stream(stream)->rx_connected = false;
    }
}

void vsf_stream_disconnect_tx(vsf_stream_t *stream)
{
    if (stream != NULL) {
        to_mock_stream(stream)->tx_connected = false;
    }
}

vsf_err_t vk_usbd_ep_send_stream(vk_usbd_ep_stream_t *stream_ep, uint_fast32_t size)
{
    g_env.send_stream_calls++;
    g_env.last_tx_ep_stream = stream_ep;
    g_env.last_tx_size_arg = (uint32_t)size;
    if (stream_ep->dev == NULL) {
        g_env.send_stream_null_dev_calls++;
    }
    if (stream_ep->stream != NULL) {
        vsf_stream_connect_rx(stream_ep->stream);
    }
    g_env.tx_in_flight = false;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv_stream(vk_usbd_ep_stream_t *stream_ep, uint_fast32_t size)
{
    g_env.recv_stream_calls++;
    g_env.last_rx_ep_stream = stream_ep;
    g_env.last_rx_size_arg = (uint32_t)size;
    if (stream_ep->dev == NULL) {
        g_env.recv_stream_null_dev_calls++;
    }
    if (stream_ep->stream != NULL) {
        vsf_stream_connect_tx(stream_ep->stream);
    }
    g_env.rx_armed = true;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_cb_set_line_coding(usb_cdcacm_line_coding_t *lc)
{
    g_env.cb_set_line_coding_cnt++;
    g_env.cb_last_line_coding = *lc;
    return g_env.cb_set_line_coding_ret;
}

static vsf_err_t mock_cb_set_control_line(uint8_t control_line)
{
    g_env.cb_set_control_line_cnt++;
    g_env.cb_last_control_line = control_line;
    return g_env.cb_set_control_line_ret;
}

static vsf_err_t mock_cb_send_break(void)
{
    g_env.cb_send_break_cnt++;
    return g_env.cb_send_break_ret;
}

static vsf_err_t mock_cb_on_cmd(vk_usbd_cdc_encapsulate_t *cmd)
{
    (void)cmd;
    g_env.cb_on_cmd_cnt++;
    return g_env.cb_on_cmd_ret;
}

static vsf_err_t mock_cb_on_resp(vk_usbd_cdc_encapsulate_t *resp)
{
    (void)resp;
    g_env.cb_on_resp_cnt++;
    return g_env.cb_on_resp_ret;
}

typedef struct {
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ifs_ctrl;
    vk_usbd_ifs_t ifs_data;
    vk_usbd_cdcacm_t acm;
    mock_stream_t tx_stream;
    mock_stream_t rx_stream;
    uint8_t cmd_buf[MOCK_ENCAP_CAP];
    uint8_t resp_buf[MOCK_ENCAP_CAP];
} harness_t;

static void harness_init_ex(harness_t *h, bool enable_encap, bool bind_tx, bool bind_rx)
{
    memset(&g_env, 0, sizeof(g_env));
    memset(h, 0, sizeof(*h));
    mock_stream_reset(&h->tx_stream);
    mock_stream_reset(&h->rx_stream);

    h->acm.ep.notify = MOCK_EP_NOTIFY;
    h->acm.ep.in = MOCK_EP_IN;
    h->acm.ep.out = MOCK_EP_OUT;
    h->acm.stream.tx.stream = bind_tx ? &h->tx_stream.base : NULL;
    h->acm.stream.rx.stream = bind_rx ? &h->rx_stream.base : NULL;
    h->acm.line_coding.bitrate = 115200;
    h->acm.line_coding.stop = USB_CDC_ACM_STOPBIT_1;
    h->acm.line_coding.parity = USB_CDC_ACM_PARITY_NONE;
    h->acm.line_coding.datalen = 8;
    h->acm.callback.set_line_coding = mock_cb_set_line_coding;
    h->acm.callback.set_control_line = mock_cb_set_control_line;
    h->acm.callback.send_break = mock_cb_send_break;

    if (enable_encap) {
        h->acm.cmd.buffer = h->cmd_buf;
        h->acm.cmd.size = sizeof(h->cmd_buf);
        h->acm.cmd.on_cmd = mock_cb_on_cmd;
        h->acm.resp.buffer = h->resp_buf;
        h->acm.resp.size = 64;
        h->acm.resp.on_resp = mock_cb_on_resp;
        for (size_t i = 0; i < sizeof(h->resp_buf); i++) {
            h->resp_buf[i] = (uint8_t)(0xA0u + (i & 0x3Fu));
        }
    }

    h->ifs_ctrl.class_op = &vk_usbd_cdcacm_control;
    h->ifs_ctrl.class_param = &h->acm;
    h->ifs_data.class_op = &vk_usbd_cdcacm_data;
    h->ifs_data.class_param = &h->acm;
}

static void harness_init(harness_t *h, bool enable_encap)
{
    harness_init_ex(h, enable_encap, true, true);
}

static void setup_req(harness_t *h, uint8_t bmRequestType, uint8_t bRequest,
                      uint16_t wValue, uint16_t wIndex, uint16_t wLength)
{
    memset(&h->dev.ctrl_handler, 0, sizeof(h->dev.ctrl_handler));
    h->dev.ctrl_handler.request.bRequestType = bmRequestType;
    h->dev.ctrl_handler.request.bRequest = bRequest;
    h->dev.ctrl_handler.request.wValue = wValue;
    h->dev.ctrl_handler.request.wIndex = wIndex;
    h->dev.ctrl_handler.request.wLength = wLength;
}

static void encode_line_coding(uint8_t out[7], uint32_t bitrate, uint8_t stop, uint8_t parity, uint8_t datalen)
{
    out[0] = (uint8_t)(bitrate & 0xFFu);
    out[1] = (uint8_t)((bitrate >> 8) & 0xFFu);
    out[2] = (uint8_t)((bitrate >> 16) & 0xFFu);
    out[3] = (uint8_t)((bitrate >> 24) & 0xFFu);
    out[4] = stop;
    out[5] = parity;
    out[6] = datalen;
}

static void test_normal_lifecycle_and_requests(void)
{
    harness_t h;
    harness_init(&h, true);

    CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_NONE);
    CHECK(g_env.cb_set_line_coding_cnt == 1);
    CHECK(h.acm.control_line == 0);
    CHECK(h.acm.stream.tx.dev == &h.dev);
    CHECK(h.acm.stream.tx.ep == MOCK_EP_IN);
    CHECK(h.acm.stream.tx.zlp == true);
    CHECK(h.acm.stream.rx.dev == &h.dev);
    CHECK(h.acm.stream.rx.ep == MOCK_EP_OUT);
    CHECK(h.acm.stream.rx.zlp == false);

    uint8_t lc_wire[7];
    encode_line_coding(lc_wire, 921600, USB_CDC_ACM_STOPBIT_2, USB_CDC_ACM_PARITY_EVEN, 8);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.size == 7);
    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer == (uint8_t *)&h.acm.line_coding);
    memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, lc_wire, 7);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(h.acm.line_coding.bitrate == 921600);
    CHECK(h.acm.line_coding.stop == USB_CDC_ACM_STOPBIT_2);
    CHECK(h.acm.line_coding.parity == USB_CDC_ACM_PARITY_EVEN);
    CHECK(h.acm.line_coding.datalen == 8);
    CHECK(g_env.send_stream_calls == 1);
    CHECK(g_env.recv_stream_calls == 1);
    CHECK(h.tx_stream.rx_connected);
    CHECK(h.rx_stream.tx_connected);

    setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_GET_LINE_CODING, 0, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.size == 7);
    CHECK(memcmp(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, lc_wire, 7) == 0);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 6);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_LINE_CODING, 1, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);
    setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_GET_LINE_CODING, 0, 0, 8);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);

    for (uint16_t v = 0; v <= 3; v++) {
        setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                  USB_CDCACM_REQ_SET_CONTROL_LINE_STATE, v, 0, 0);
        CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
        CHECK(h.acm.control_line == v);
        CHECK(g_env.cb_last_control_line == v);
        CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    }
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_CONTROL_LINE_STATE, 4, 0, 0);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_CONTROL_LINE_STATE, 1, 0, 1);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);

    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SEND_BREAK, 0xFFFF, 0, 0);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(g_env.cb_send_break_cnt == 1);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SEND_BREAK, 0, 0, 2);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);

    uint8_t cmd_payload[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCREQ_SEND_ENCAPSULATED_COMMAND, 0, 0, 8);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer == h.cmd_buf);
    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.size == 8);
    memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, cmd_payload, 8);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(g_env.cb_on_cmd_cnt == 1);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCREQ_SEND_ENCAPSULATED_COMMAND, 0, 0, MOCK_ENCAP_CAP + 1);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);

    setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCREQ_GET_ENCAPSULATED_RESPONSE, 0, 0, 32);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer == h.resp_buf);
    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.size == 32);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(g_env.cb_on_resp_cnt == 1);

    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE, 0x7F, 0, 0, 0);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_FAIL);

    printf("[PASS] test_normal_lifecycle_and_requests\n");
}

static void test_bug1_ctrl_line_no_rollback(void)
{
    harness_t h;
    harness_init(&h, false);
    CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_NONE);
    CHECK(h.acm.control_line == 0);

    g_env.cb_set_control_line_ret = VSF_ERR_FAIL;
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_CONTROL_LINE_STATE, USB_CDCACM_CONTROLLINE_DTR | USB_CDCACM_CONTROLLINE_RTS, 0, 0);
    vsf_err_t rc = vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl);
    CHECK(rc == VSF_ERR_FAIL);
    CHECK(h.acm.control_line == 3);
    printf("[BUG-1 CONFIRMED] vsf_usbd_CDCACM.c:105-109 SET_CONTROL_LINE_STATE failed (rc=%d) yet mutated acm->control_line 0 -> %u\n",
           (int)rc, (unsigned)h.acm.control_line);
}

static void test_bug2_line_coding_inplace_corruption(void)
{
    harness_t h;
    harness_init(&h, false);
    CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_NONE);
    CHECK(h.acm.line_coding.bitrate == 115200);

    uint8_t bad_lc[7];
    encode_line_coding(bad_lc, 1234567, 9, 9, 99);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, bad_lc, 7);

    g_env.cb_set_line_coding_ret = VSF_ERR_FAIL;
    vsf_err_t rc = vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl);
    CHECK(rc == VSF_ERR_FAIL);
    CHECK(h.acm.line_coding.bitrate == 1234567);
    CHECK(h.acm.line_coding.datalen == 99);
    printf("[BUG-2 CONFIRMED] vsf_usbd_CDCACM.c:87,135-140 SET_LINE_CODING failed (rc=%d) yet corrupted acm->line_coding in-place (bitrate=%u, datalen=%u)\n",
           (int)rc, (unsigned)h.acm.line_coding.bitrate, (unsigned)h.acm.line_coding.datalen);
}

static void test_bug3_missing_direction_checks(void)
{
    harness_t h;
    harness_init(&h, false);
    CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_NONE);

    setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_GET_LINE_CODING, 0, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer == (uint8_t *)&h.acm.line_coding);

    setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_CONTROL_LINE_STATE, 1, 0, 0);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SEND_BREAK, 0, 0, 0);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCREQ_SEND_ENCAPSULATED_COMMAND, 0, 0, 0);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCREQ_GET_ENCAPSULATED_RESPONSE, 0, 0, 0);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    printf("[BUG-3 CONFIRMED] vsf_usbd_CDCACM.c:81-118 & vsf_usbd_CDC.c:106-123 accept reversed bRequestType directions and 0-len unconfigured encap requests\n");
}

static void test_bug4_missing_fini_reset_dirty(void)
{
    harness_t h;
    harness_init(&h, false);

    CHECK(vk_usbd_cdc_data.fini == NULL);
    CHECK(vk_usbd_cdcacm_data.fini == NULL);
    CHECK(vk_usbd_cdc_control.fini == NULL);
    CHECK(vk_usbd_cdcacm_control.fini == NULL);

    CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_NONE);

    uint8_t lc_wire[7];
    encode_line_coding(lc_wire, 115200, 0, 0, 8);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, lc_wire, 7);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(g_env.send_stream_calls == 1 && g_env.recv_stream_calls == 1);

    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_CONTROL_LINE_STATE, 3, 0, 0);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    CHECK(h.acm.control_line == 3);

    if (h.ifs_data.class_op->fini != NULL) {
        h.ifs_data.class_op->fini(&h.dev, &h.ifs_data);
    }
    g_env.tx_in_flight = false;
    g_env.rx_armed = false;

    CHECK(h.tx_stream.rx_connected == true);
    CHECK(h.rx_stream.tx_connected == true);
    CHECK(h.acm.control_line == 3);

    CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_NONE);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, lc_wire, 7);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    CHECK(g_env.send_stream_calls == 1);
    CHECK(g_env.recv_stream_calls == 1);
    CHECK(g_env.rx_armed == false);
    printf("[BUG-4 CONFIRMED] vsf_usbd_CDC.c:46-48 & vsf_usbd_CDCACM.c:51-54 missing .fini leaves streams connected across USB RESET; re-enumeration skips vk_usbd_ep_send_stream/recv_stream (rx_armed=%d)\n",
           (int)g_env.rx_armed);
}

static void test_bug5_connect_unbound_null_dev(void)
{
    harness_t h;
    harness_init(&h, false);

    g_env.cb_set_line_coding_ret = VSF_ERR_FAIL;
    CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_FAIL);
    CHECK(h.acm.stream.tx.dev == NULL);
    CHECK(h.acm.stream.rx.dev == NULL);

    g_env.cb_set_line_coding_ret = VSF_ERR_NONE;
    uint8_t lc_wire[7];
    encode_line_coding(lc_wire, 115200, 0, 0, 8);
    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
    memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, lc_wire, 7);
    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    CHECK(g_env.send_stream_null_dev_calls == 1);
    CHECK(g_env.recv_stream_null_dev_calls == 1);
    printf("[BUG-5 CONFIRMED] vsf_usbd_CDCACM.c:141 calls vk_usbd_cdc_data_connect with stream.tx/rx.dev==NULL after failed data_init (null_dev_calls tx=%u rx=%u)\n",
           g_env.send_stream_null_dev_calls, g_env.recv_stream_null_dev_calls);
}

static void test_bug6_encap_resp_wlength_mutation_zlp(void)
{
    harness_t h;
    harness_init(&h, true);
    CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_NONE);
    h.acm.resp.size = 64;

    setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
              USB_CDCREQ_GET_ENCAPSULATED_RESPONSE, 0, 0, 256);
    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);

    uint32_t trans_size = h.dev.ctrl_handler.trans.use_as__vsf_mem_t.size;
    uint16_t req_wlength = h.dev.ctrl_handler.request.wLength;
    bool usbd_zlp_expr = (trans_size > 0) && (trans_size < req_wlength);
    CHECK(trans_size == 64);
    CHECK(req_wlength == 64);
    CHECK(usbd_zlp_expr == false);
    printf("[BUG-6 CONFIRMED] vsf_usbd_CDC.c:115-117 mutates request->wLength 256 -> %u, suppressing vsf_usbd ZLP (trans.size < request.wLength is false)\n",
           (unsigned)req_wlength);
}

typedef struct {
    bool active;
    bool bind_tx;
    bool bind_rx;
    usb_cdcacm_line_coding_t line_coding;
    uint8_t control_line;
    bool tx_connected;
    bool rx_connected;
    uint32_t tx_starts;
    uint32_t rx_starts;
    uint32_t cb_lc_cnt;
    uint32_t cb_cl_cnt;
    uint32_t cb_brk_cnt;
    uint32_t cb_cmd_cnt;
    uint32_t cb_resp_cnt;
    uint8_t tx_ref[MOCK_STREAM_CAP];
    size_t tx_head;
    size_t tx_tail;
    size_t tx_cnt;
    uint8_t rx_ref[MOCK_STREAM_CAP];
    size_t rx_head;
    size_t rx_tail;
    size_t rx_cnt;
} ref_model_t;

static uint32_t rng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void assert_model_eq(const harness_t *h, const ref_model_t *r)
{
    CHECK(h->acm.line_coding.bitrate == r->line_coding.bitrate);
    CHECK(h->acm.line_coding.stop == r->line_coding.stop);
    CHECK(h->acm.line_coding.parity == r->line_coding.parity);
    CHECK(h->acm.line_coding.datalen == r->line_coding.datalen);
    CHECK(h->acm.control_line == r->control_line);
    CHECK(h->tx_stream.rx_connected == r->tx_connected);
    CHECK(h->rx_stream.tx_connected == r->rx_connected);
    CHECK(g_env.send_stream_calls == r->tx_starts);
    CHECK(g_env.recv_stream_calls == r->rx_starts);
    CHECK(g_env.cb_set_line_coding_cnt == r->cb_lc_cnt);
    CHECK(g_env.cb_set_control_line_cnt == r->cb_cl_cnt);
    CHECK(g_env.cb_send_break_cnt == r->cb_brk_cnt);
    CHECK(g_env.cb_on_cmd_cnt == r->cb_cmd_cnt);
    CHECK(g_env.cb_on_resp_cnt == r->cb_resp_cnt);
    CHECK(h->tx_stream.count == r->tx_cnt);
    CHECK(h->rx_stream.count == r->rx_cnt);
}

static void test_random_differential_fuzz(void)
{
    static const uint32_t seeds[3] = {0x13579BDFu, 0x2468ACE1u, 0xC0DECACAu};
    static const struct {
        bool bind_tx;
        bool bind_rx;
    } cfgs[3] = {
        {true, false},
        {false, true},
        {true, true},
    };
    const uint32_t steps_per_seed = 4000;
    uint32_t total_steps = 0;

    for (size_t c = 0; c < 3; c++) {
        for (size_t s = 0; s < 3; s++) {
            uint32_t rng = seeds[s] ^ (uint32_t)(c * 0x9E3779B9u);
            harness_t h;
            ref_model_t r;
            harness_init_ex(&h, true, cfgs[c].bind_tx, cfgs[c].bind_rx);
            memset(&r, 0, sizeof(r));
            r.bind_tx = cfgs[c].bind_tx;
            r.bind_rx = cfgs[c].bind_rx;
            r.line_coding = h.acm.line_coding;

            for (uint32_t step = 0; step < steps_per_seed; step++) {
                total_steps++;
                uint32_t op = rng_next(&rng) % 10;

                if (!r.active) {
                    bool cb_ok = (rng_next(&rng) & 3u) != 0;
                    g_env.cb_set_line_coding_ret = cb_ok ? VSF_ERR_NONE : VSF_ERR_FAIL;
                    vsf_err_t rc = vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data);
                    r.cb_lc_cnt++;
                    r.control_line = 0;
                    if (cb_ok) {
                        CHECK(rc == VSF_ERR_NONE);
                        r.active = true;
                    } else {
                        CHECK(rc == VSF_ERR_FAIL);
                    }
                    g_env.cb_set_line_coding_ret = VSF_ERR_NONE;
                    assert_model_eq(&h, &r);
                    continue;
                }

                switch (op) {
                case 0: {
                    uint32_t rates[4] = {9600, 57600, 115200, 921600};
                    uint32_t br = rates[rng_next(&rng) & 3u];
                    uint8_t st = (uint8_t)(rng_next(&rng) % 3u);
                    uint8_t pa = (uint8_t)(rng_next(&rng) % 3u);
                    uint8_t dl = (uint8_t)(5u + (rng_next(&rng) % 4u));
                    uint8_t wire[7];
                    encode_line_coding(wire, br, st, pa, dl);
                    setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                              USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
                    CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                    memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, wire, 7);
                    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                    r.line_coding.bitrate = br;
                    r.line_coding.stop = st;
                    r.line_coding.parity = pa;
                    r.line_coding.datalen = dl;
                    r.cb_lc_cnt++;
                    if (r.bind_tx && !r.tx_connected) {
                        r.tx_connected = true;
                        r.tx_starts++;
                    }
                    if (r.bind_rx && !r.rx_connected) {
                        r.rx_connected = true;
                        r.rx_starts++;
                    }
                    break;
                }
            case 1: {
                setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                          USB_CDCACM_REQ_GET_LINE_CODING, 0, 0, 7);
                CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                uint8_t exp[7];
                encode_line_coding(exp, r.line_coding.bitrate, r.line_coding.stop,
                                   r.line_coding.parity, r.line_coding.datalen);
                CHECK(memcmp(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, exp, 7) == 0);
                CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                break;
            }
            case 2: {
                uint16_t val = (uint16_t)(rng_next(&rng) % 6u);
                setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                          USB_CDCACM_REQ_SET_CONTROL_LINE_STATE, val, 0, 0);
                vsf_err_t rc = vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl);
                if (val <= 3u) {
                    CHECK(rc == VSF_ERR_NONE);
                    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                    r.control_line = (uint8_t)val;
                    r.cb_cl_cnt++;
                } else {
                    CHECK(rc == VSF_ERR_FAIL);
                }
                break;
            }
            case 3: {
                bool cb_ok = (rng_next(&rng) & 3u) != 0;
                g_env.cb_send_break_ret = cb_ok ? VSF_ERR_NONE : VSF_ERR_FAIL;
                setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                          USB_CDCACM_REQ_SEND_BREAK, (uint16_t)rng_next(&rng), 0, 0);
                vsf_err_t rc = vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl);
                r.cb_brk_cnt++;
                if (cb_ok) {
                    CHECK(rc == VSF_ERR_NONE);
                    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                } else {
                    CHECK(rc == VSF_ERR_FAIL);
                }
                g_env.cb_send_break_ret = VSF_ERR_NONE;
                break;
            }
            case 4: {
                uint16_t len = (uint16_t)(1u + (rng_next(&rng) % (MOCK_ENCAP_CAP + 16u)));
                setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                          USB_CDCREQ_SEND_ENCAPSULATED_COMMAND, 0, 0, len);
                vsf_err_t rc = vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl);
                if (len <= MOCK_ENCAP_CAP) {
                    CHECK(rc == VSF_ERR_NONE);
                    CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.size == len);
                    CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                    r.cb_cmd_cnt++;
                } else {
                    CHECK(rc == VSF_ERR_FAIL);
                }
                break;
            }
            case 5: {
                uint16_t len = (uint16_t)(1u + (rng_next(&rng) % 64u));
                setup_req(&h, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                          USB_CDCREQ_GET_ENCAPSULATED_RESPONSE, 0, 0, len);
                CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                CHECK(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.size == len);
                CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
                r.cb_resp_cnt++;
                break;
            }
            case 6: {
                if (r.tx_connected && r.tx_cnt < MOCK_STREAM_CAP) {
                    uint8_t b = (uint8_t)(rng_next(&rng) & 0xFFu);
                    CHECK(mock_stream_push(&h.tx_stream, &b, 1) == 1);
                    r.tx_ref[r.tx_tail] = b;
                    r.tx_tail = (r.tx_tail + 1) % MOCK_STREAM_CAP;
                    r.tx_cnt++;
                }
                break;
            }
            case 7: {
                if (r.tx_connected && r.tx_cnt > 0) {
                    uint8_t got = 0;
                    CHECK(mock_stream_pop(&h.tx_stream, &got, 1) == 1);
                    uint8_t exp = r.tx_ref[r.tx_head];
                    r.tx_head = (r.tx_head + 1) % MOCK_STREAM_CAP;
                    r.tx_cnt--;
                    CHECK(got == exp);
                }
                break;
            }
            case 8: {
                if (r.rx_connected) {
                    if ((rng_next(&rng) & 1u) && r.rx_cnt < MOCK_STREAM_CAP) {
                        uint8_t b = (uint8_t)(rng_next(&rng) & 0xFFu);
                        CHECK(mock_stream_push(&h.rx_stream, &b, 1) == 1);
                        r.rx_ref[r.rx_tail] = b;
                        r.rx_tail = (r.rx_tail + 1) % MOCK_STREAM_CAP;
                        r.rx_cnt++;
                    } else if (r.rx_cnt > 0) {
                        uint8_t got = 0;
                        CHECK(mock_stream_pop(&h.rx_stream, &got, 1) == 1);
                        uint8_t exp = r.rx_ref[r.rx_head];
                        r.rx_head = (r.rx_head + 1) % MOCK_STREAM_CAP;
                        r.rx_cnt--;
                        CHECK(got == exp);
                    }
                }
                break;
            }
            case 9: {
                if ((rng_next(&rng) & 7u) == 0) {
                    vsf_stream_disconnect_rx(&h.tx_stream.base);
                    vsf_stream_disconnect_tx(&h.rx_stream.base);
                    h.tx_stream.head = h.tx_stream.tail = h.tx_stream.count = 0;
                    h.rx_stream.head = h.rx_stream.tail = h.rx_stream.count = 0;
                    h.acm.control_line = 0;
                    r.active = false;
                    r.tx_connected = false;
                    r.rx_connected = false;
                    r.control_line = 0;
                    r.tx_head = r.tx_tail = r.tx_cnt = 0;
                    r.rx_head = r.rx_tail = r.rx_cnt = 0;
                }
                break;
            }
            }
                assert_model_eq(&h, &r);
            }
        }
    }

    printf("[PASS] test_random_differential_fuzz (%u steps across 3 binding configs x 3 seeds)\n", total_steps);
}

static void repro_bug7_null_class_param_deref(void)
{
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ifs;
    memset(&dev, 0, sizeof(dev));
    memset(&ifs, 0, sizeof(ifs));
    ifs.class_op = &vk_usbd_cdcacm_data;
    ifs.class_param = NULL;
    (void)vk_usbd_cdcacm_data.init(&dev, &ifs);
}

static void test_cdc_data_null_assert(void)
{
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ifs;
    memset(&dev, 0, sizeof(dev));
    memset(&ifs, 0, sizeof(ifs));
    ifs.class_op = &vk_usbd_cdc_data;
    ifs.class_param = NULL;

    g_catch_assert = true;
    g_assert_hit = false;
    g_assert_expr = NULL;
    g_assert_line = 0;
    if (setjmp(g_assert_jmp) == 0) {
        (void)vk_usbd_cdc_data.init(&dev, &ifs);
    }
    g_catch_assert = false;
    CHECK(g_assert_hit);
    CHECK(g_assert_expr != NULL && strstr(g_assert_expr, "pthis") != NULL);
    CHECK(g_assert_line == 57);
    printf("[PASS] test_cdc_data_null_assert (hit VSF_USB_ASSERT(%s) at vsf_usbd_CDC.c:%d)\n",
           g_assert_expr, g_assert_line);
}

static bool check_dir_binding_contract(bool bind_tx, bool bind_rx,
                                       bool tx_conn, bool rx_conn,
                                       uint32_t tx_starts, uint32_t rx_starts,
                                       bool lc_ok)
{
    if (!bind_tx && !bind_rx) {
        return false;
    }
    if (tx_conn != (lc_ok && bind_tx)) {
        return false;
    }
    if (rx_conn != (lc_ok && bind_rx)) {
        return false;
    }
    if (tx_starts != ((lc_ok && bind_tx) ? 1u : 0u)) {
        return false;
    }
    if (rx_starts != ((lc_ok && bind_rx) ? 1u : 0u)) {
        return false;
    }
    return true;
}

static void test_directional_stream_binding(void)
{
    static const struct {
        const char *name;
        bool bind_tx;
        bool bind_rx;
    } cfgs[3] = {
        {"tx_only", true, false},
        {"rx_only", false, true},
        {"both", true, true},
    };

    for (size_t i = 0; i < 3; i++) {
        harness_t h;
        harness_init_ex(&h, false, cfgs[i].bind_tx, cfgs[i].bind_rx);
        CHECK(vk_usbd_cdcacm_data.init(&h.dev, &h.ifs_data) == VSF_ERR_NONE);
        CHECK(check_dir_binding_contract(
            cfgs[i].bind_tx, cfgs[i].bind_rx,
            h.tx_stream.rx_connected, h.rx_stream.tx_connected,
            g_env.send_stream_calls, g_env.recv_stream_calls, false));

        uint8_t lc1[7];
        encode_line_coding(lc1, 115200, USB_CDC_ACM_STOPBIT_1, USB_CDC_ACM_PARITY_NONE, 8);
        setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                  USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
        CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
        memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, lc1, 7);
        CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
        CHECK(check_dir_binding_contract(
            cfgs[i].bind_tx, cfgs[i].bind_rx,
            h.tx_stream.rx_connected, h.rx_stream.tx_connected,
            g_env.send_stream_calls, g_env.recv_stream_calls, true));

        uint8_t lc2[7];
        encode_line_coding(lc2, 921600, USB_CDC_ACM_STOPBIT_2, USB_CDC_ACM_PARITY_EVEN, 8);
        setup_req(&h, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                  USB_CDCACM_REQ_SET_LINE_CODING, 0, 0, 7);
        CHECK(vk_usbd_cdcacm_control.request_prepare(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
        memcpy(h.dev.ctrl_handler.trans.use_as__vsf_mem_t.buffer, lc2, 7);
        CHECK(vk_usbd_cdcacm_control.request_process(&h.dev, &h.ifs_ctrl) == VSF_ERR_NONE);
        CHECK(check_dir_binding_contract(
            cfgs[i].bind_tx, cfgs[i].bind_rx,
            h.tx_stream.rx_connected, h.rx_stream.tx_connected,
            g_env.send_stream_calls, g_env.recv_stream_calls, true));

        if (cfgs[i].bind_tx) {
            uint8_t in_b = 0x5Au, out_b = 0;
            CHECK(mock_stream_push(&h.tx_stream, &in_b, 1) == 1);
            CHECK(mock_stream_pop(&h.tx_stream, &out_b, 1) == 1 && out_b == in_b);
        }
        if (cfgs[i].bind_rx) {
            uint8_t in_b = 0xA5u, out_b = 0;
            CHECK(mock_stream_push(&h.rx_stream, &in_b, 1) == 1);
            CHECK(mock_stream_pop(&h.rx_stream, &out_b, 1) == 1 && out_b == in_b);
        }
    }

    CHECK(!check_dir_binding_contract(true, false, true, true, 1u, 1u, true));
    CHECK(!check_dir_binding_contract(false, true, true, true, 1u, 1u, true));
    CHECK(!check_dir_binding_contract(true, false, false, false, 0u, 0u, true));
    CHECK(!check_dir_binding_contract(false, true, false, false, 0u, 0u, true));
    CHECK(!check_dir_binding_contract(true, false, true, false, 2u, 0u, true));
    CHECK(!check_dir_binding_contract(false, true, false, true, 0u, 2u, true));
    CHECK(!check_dir_binding_contract(true, true, true, true, 2u, 1u, true));

    printf("[PASS] test_directional_stream_binding (tx_only, rx_only, both, idempotent reconfig, mutant checks)\n");
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-null-deref") == 0) {
        repro_bug7_null_class_param_deref();
        return 0;
    }

    test_normal_lifecycle_and_requests();
    test_directional_stream_binding();
    test_cdc_data_null_assert();
    test_bug1_ctrl_line_no_rollback();
    test_bug2_line_coding_inplace_corruption();
    test_bug3_missing_direction_checks();
    test_bug4_missing_fini_reset_dirty();
    test_bug5_connect_unbound_null_dev();
    test_bug6_encap_resp_wlength_mutation_zlp();
    test_random_differential_fuzz();

    printf("ALL CDC/CDCACM DIFFERENTIAL TESTS PASSED\n");
    return 0;
}
