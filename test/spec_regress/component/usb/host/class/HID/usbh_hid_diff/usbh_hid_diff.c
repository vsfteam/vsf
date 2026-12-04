#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_HID_CLASS_INHERIT__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HID/vsf_usbh_HID.h"

#define MOCK_EVT_Q_CAP 64

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
} mock_evt_t;

typedef struct {
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs;
    vk_usbh_ifs_parser_t parser_ifs;
    vk_usbh_ifs_alt_parser_t parser_alt;

    vsf_eda_t *hid_eda;
    bool hid_eda_alive;
    void *last_hid_ptr;
    bool hid_freed;

    mock_evt_t evt_q[MOCK_EVT_Q_CAP];
    size_t evt_head;
    size_t evt_tail;
    size_t evt_count;

    bool ep0_crit_locked;
    vsf_eda_t *ep0_crit_waiter;
    bool inject_crit_busy;

    bool inject_malloc_fail;
    bool inject_urb_alloc_fail;
    bool inject_urb_buf_oom;
    bool inject_get_class_desc_fail;
    bool inject_ctrl_msg_fail;

    bool get_class_desc_called;
    uint16_t get_class_desc_ifs;
    uint8_t get_class_desc_type;
    uint16_t get_class_desc_len;

    uint32_t ctrl_msg_calls;
    struct usb_ctrlrequest_t last_ctrl_req;
    void *last_ctrl_buf;
    uint32_t last_ctrl_len;

    vk_usbh_hcd_urb_t *in_urb_inflight;
    vk_usbh_hcd_urb_t *out_urb_inflight;
    uint32_t in_submit_calls;
    uint32_t out_submit_calls;
    uint32_t in_submit_null_buf;
    uint32_t out_submit_null_buf;
    uint32_t free_urb_calls;
    uint32_t remove_ifs_calls;

    uint8_t on_desc_ret;
    bool on_new_ret;
    bool repro_uaf_in_on_free;
    uint32_t on_desc_calls;
    uint32_t on_desc_last_len;
    uint32_t on_new_calls;
    uint32_t on_free_calls;
    uint32_t on_free_after_hid_freed;
    uint32_t on_free_without_on_new;
    uint32_t on_report_in_calls;
    uint32_t on_report_in_last_len;
    uint32_t on_report_out_calls;
    int16_t on_report_out_last_status;

    int32_t live_allocs;
    int32_t live_urb_hcd;
} mock_env_t;

static mock_env_t g_env;

void usbh_hid_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

void * usbh_hid_diff_malloc(uint_fast32_t size)
{
    if (g_env.inject_malloc_fail) {
        return NULL;
    }
    void *p = malloc(size ? size : 1);
    if (p != NULL) {
        g_env.live_allocs++;
    }
    return p;
}

void usbh_hid_diff_free(void *buffer)
{
    if (buffer == NULL) {
        return;
    }
    if (buffer == g_env.last_hid_ptr) {
        g_env.hid_freed = true;
    }
    g_env.live_allocs--;
    free(buffer);
}

static void mock_push_evt(vsf_eda_t *eda, vsf_evt_t evt)
{
    if (g_env.evt_count >= MOCK_EVT_Q_CAP) {
        fprintf(stderr, "mock evt_q overflow\n");
        abort();
    }
    g_env.evt_q[g_env.evt_tail].eda = eda;
    g_env.evt_q[g_env.evt_tail].evt = evt;
    g_env.evt_tail = (g_env.evt_tail + 1) % MOCK_EVT_Q_CAP;
    g_env.evt_count++;
}

static bool mock_step_one_evt(void)
{
    if (g_env.evt_count == 0) {
        return false;
    }
    mock_evt_t item = g_env.evt_q[g_env.evt_head];
    g_env.evt_head = (g_env.evt_head + 1) % MOCK_EVT_Q_CAP;
    g_env.evt_count--;
    if (!g_env.hid_eda_alive || item.eda != g_env.hid_eda) {
        return true;
    }
    item.eda->fn.evthandler(item.eda, item.evt);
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
    mock_push_evt(pthis, VSF_EVT_INIT);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    mock_push_evt(pthis, evt);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    g_env.hid_eda_alive = false;
    g_env.hid_eda = NULL;
    if (pthis->on_terminate != NULL) {
        pthis->on_terminate(pthis);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    (void)pthis;
    (void)timeout;
    if (g_env.inject_crit_busy || g_env.ep0_crit_locked) {
        g_env.ep0_crit_waiter = g_env.hid_eda;
        return VSF_ERR_NOT_READY;
    }
    g_env.ep0_crit_locked = true;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    (void)pthis;
    g_env.ep0_crit_locked = false;
    if (g_env.ep0_crit_waiter != NULL) {
        vsf_eda_t *w = g_env.ep0_crit_waiter;
        g_env.ep0_crit_waiter = NULL;
        g_env.ep0_crit_locked = true;
        mock_push_evt(w, VSF_EVT_SYNC);
    }
    return VSF_ERR_NONE;
}

int16_t vk_usbh_get_extra_descriptor(uint8_t *buf, uint_fast16_t size,
        uint_fast8_t type, void **ptr)
{
    struct usb_descriptor_header_t *header;
    uint8_t *buf_orig = buf;

    while (size >= sizeof(struct usb_descriptor_header_t)) {
        header = (struct usb_descriptor_header_t *)buf;
        if ((header->bLength < 2) || (size < header->bLength)) {
            break;
        }
        if (header->bDescriptorType == type) {
            *ptr = header;
            return (int16_t)((uint8_t *)header - buf_orig);
        }
        buf += header->bLength;
        size -= header->bLength;
    }
    return -1;
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev,
        struct usb_endpoint_desc_t *desc_ep)
{
    (void)dev;
    memset(urb, 0, sizeof(*urb));
    urb->pipe.is_pipe = 1;
    urb->pipe.endpoint = desc_ep->bEndpointAddress & 0x0F;
    urb->pipe.dir_in1out0 = (desc_ep->bEndpointAddress & USB_DIR_MASK) ? 1 : 0;
    urb->pipe.type = desc_ep->bmAttributes & 0x03;
    urb->pipe.size = desc_ep->wMaxPacketSize;
    urb->pipe.interval = desc_ep->bInterval;
}

bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return (!urb->pipe.is_pipe) && (urb->urb_hcd != NULL);
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    if (g_env.inject_urb_alloc_fail) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    vk_usbh_pipe_t pipe = urb->pipe;
    pipe.is_pipe = 0;
    vk_usbh_hcd_urb_t *hcd_urb = calloc(1, sizeof(vk_usbh_hcd_urb_t));
    if (hcd_urb == NULL) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    hcd_urb->pipe = pipe;
    urb->urb_hcd = hcd_urb;
    g_env.live_urb_hcd++;
    return VSF_ERR_NONE;
}

void vk_usbh_urb_free_buffer(vk_usbh_urb_t *urb)
{
    if (!urb->pipe.is_pipe && urb->urb_hcd != NULL) {
        if (urb->urb_hcd->buffer != NULL && urb->urb_hcd->free_buffer != NULL) {
            urb->urb_hcd->free_buffer(urb->urb_hcd->free_buffer_param);
        }
        urb->urb_hcd->buffer = NULL;
        urb->urb_hcd->free_buffer = NULL;
        urb->urb_hcd->free_buffer_param = NULL;
        urb->urb_hcd->transfer_length = 0;
    }
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    g_env.free_urb_calls++;
    if (vk_usbh_urb_is_alloced(urb)) {
        vk_usbh_hcd_urb_t *hcd_urb = urb->urb_hcd;
        vk_usbh_pipe_t pipe = hcd_urb->pipe;
        if (g_env.in_urb_inflight == hcd_urb) {
            g_env.in_urb_inflight = NULL;
        }
        if (g_env.out_urb_inflight == hcd_urb) {
            g_env.out_urb_inflight = NULL;
        }
        vk_usbh_urb_free_buffer(urb);
        free(hcd_urb);
        g_env.live_urb_hcd--;
        pipe.is_pipe = 1;
        pipe.is_submitted = 0;
        urb->pipe = pipe;
    }
}

void * vk_usbh_urb_alloc_buffer(vk_usbh_urb_t *urb, uint_fast16_t size)
{
    if (g_env.inject_urb_buf_oom) {
        return NULL;
    }
    vk_usbh_urb_free_buffer(urb);
    void *buf = usbh_hid_diff_malloc(size);
    if (buf != NULL) {
        memset(buf, 0, size);
        urb->urb_hcd->buffer = buf;
        urb->urb_hcd->transfer_length = size;
        urb->urb_hcd->free_buffer = usbh_hid_diff_free;
        urb->urb_hcd->free_buffer_param = buf;
    }
    return buf;
}

void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    if (buffer == NULL) {
        urb->urb_hcd->transfer_length = size;
    } else {
        vk_usbh_urb_free_buffer(urb);
        urb->urb_hcd->buffer = buffer;
        urb->urb_hcd->transfer_length = size;
        urb->urb_hcd->free_buffer = NULL;
        urb->urb_hcd->free_buffer_param = NULL;
    }
}

void * vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->buffer;
}

void * vk_usbh_urb_take_buffer(vk_usbh_urb_t *urb)
{
    void *buf = urb->urb_hcd->buffer;
    urb->urb_hcd->buffer = NULL;
    urb->urb_hcd->free_buffer = NULL;
    urb->urb_hcd->free_buffer_param = NULL;
    return buf;
}

void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param)
{
    urb->urb_hcd->complete = complete;
    urb->urb_hcd->param = param;
}

vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb)
{
    if (urb->pipe.is_pipe) {
        return urb->pipe;
    }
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

vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t flags, vsf_eda_t *eda)
{
    (void)usbh;
    (void)flags;
    (void)eda;
    vk_usbh_hcd_urb_t *hcd_urb = urb->urb_hcd;
    hcd_urb->pipe.is_submitted = 1;
    if (hcd_urb->pipe.dir_in1out0) {
        g_env.in_submit_calls++;
        if (hcd_urb->buffer == NULL) {
            g_env.in_submit_null_buf++;
        }
        g_env.in_urb_inflight = hcd_urb;
    } else {
        g_env.out_submit_calls++;
        if (hcd_urb->buffer == NULL) {
            g_env.out_submit_null_buf++;
        }
        g_env.out_urb_inflight = hcd_urb;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_get_class_descriptor(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
        uint_fast16_t ifnum, uint_fast8_t type, uint_fast8_t id, uint_fast16_t size)
{
    (void)usbh;
    (void)dev;
    (void)id;
    g_env.get_class_desc_called = true;
    g_env.get_class_desc_ifs = (uint16_t)ifnum;
    g_env.get_class_desc_type = (uint8_t)type;
    g_env.get_class_desc_len = (uint16_t)size;
    if (g_env.inject_get_class_desc_fail) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh;
    g_env.ctrl_msg_calls++;
    g_env.last_ctrl_req = *req;
    g_env.last_ctrl_buf = dev->ep0.urb.urb_hcd ? dev->ep0.urb.urb_hcd->buffer : NULL;
    g_env.last_ctrl_len = dev->ep0.urb.urb_hcd ? dev->ep0.urb.urb_hcd->transfer_length : 0;
    if (g_env.inject_ctrl_msg_fail) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    g_env.remove_ifs_calls++;
    const vk_usbh_class_drv_t *drv = ifs->drv;
    if (drv != NULL) {
        drv->disconnect(usbh, dev, ifs->param);
        ifs->drv = NULL;
        ifs->param = NULL;
        ifs->cur_alt = 0;
    }
}

uint_fast8_t vsf_usbh_hid_on_desc(vk_usbh_hid_t *hid, uint8_t *desc_buf, uint_fast32_t desc_len)
{
    (void)hid;
    (void)desc_buf;
    g_env.on_desc_calls++;
    g_env.on_desc_last_len = (uint32_t)desc_len;
    return g_env.on_desc_ret;
}

void vsf_usbh_hid_on_report_input(vk_usbh_hid_t *hid, uint8_t *report, uint_fast32_t len)
{
    (void)hid;
    (void)report;
    g_env.on_report_in_calls++;
    g_env.on_report_in_last_len = (uint32_t)len;
}

void vsf_usbh_hid_on_report_output(vk_usbh_hid_t *hid, int_fast16_t status)
{
    (void)hid;
    g_env.on_report_out_calls++;
    g_env.on_report_out_last_status = (int16_t)status;
}

bool vsf_usbh_hid_on_new(vk_usbh_hid_t *hid)
{
    (void)hid;
    g_env.on_new_calls++;
    return g_env.on_new_ret;
}

void vsf_usbh_hid_on_free(vk_usbh_hid_t *hid)
{
    g_env.on_free_calls++;
    if (g_env.hid_freed) {
        g_env.on_free_after_hid_freed++;
    }
    if (g_env.on_new_calls == 0) {
        g_env.on_free_without_on_new++;
    }
    if (g_env.repro_uaf_in_on_free) {
        volatile uint8_t *raw = (volatile uint8_t *)hid;
        volatile uint8_t b = raw[0];
        (void)b;
    }
}

typedef struct __attribute__((packed)) {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bEndpointAddress;
    uint8_t bmAttributes;
    uint16_t wMaxPacketSize;
    uint8_t bInterval;
} test_ep_desc7_t;

typedef struct __attribute__((packed)) {
    struct usb_interface_desc_t ifs;
    uint8_t hid_bLength;
    uint8_t hid_bDescriptorType;
    uint16_t hid_bcdHID;
    uint8_t hid_bCountryCode;
    uint8_t hid_bNumDescriptors;
    uint8_t hid_bReportType;
    uint16_t hid_wReportLen;
    test_ep_desc7_t ep_in;
    test_ep_desc7_t ep_out;
} test_hid_desc_bundle_t;

static void init_ep0_urb(void)
{
    g_env.dev.ep0.urb.pipe.is_pipe = 1;
    g_env.dev.ep0.urb.pipe.endpoint = 0;
    g_env.dev.ep0.urb.pipe.type = USB_ENDPOINT_XFER_CONTROL;
    g_env.dev.ep0.urb.pipe.size = 64;
    if (vk_usbh_alloc_urb(&g_env.usbh, &g_env.dev, &g_env.dev.ep0.urb) != VSF_ERR_NONE) {
        abort();
    }
}

static void cleanup_ep0_urb(void)
{
    if (vk_usbh_urb_is_alloced(&g_env.dev.ep0.urb)) {
        vk_usbh_free_urb(&g_env.usbh, &g_env.dev.ep0.urb);
    }
}

static void env_reset(uint8_t ifs_no)
{
    memset(&g_env, 0, sizeof(g_env));
    g_env.ifs.no = ifs_no;
    g_env.ifs.cur_alt = 0;
    g_env.ifs.num_of_alt = 1;
    g_env.on_desc_ret = 16;
    g_env.on_new_ret = true;
    init_ep0_urb();
}

static void build_bundle(test_hid_desc_bundle_t *b, uint8_t ifs_no, uint16_t report_desc_len,
        bool with_out_ep, uint8_t in_ep_attr)
{
    memset(b, 0, sizeof(*b));
    b->ifs.bLength = USB_DT_INTERFACE_SIZE;
    b->ifs.bDescriptorType = USB_DT_INTERFACE;
    b->ifs.bInterfaceNumber = ifs_no;
    b->ifs.bNumEndpoints = with_out_ep ? 2 : 1;
    b->ifs.bInterfaceClass = USB_CLASS_HID;

    b->hid_bLength = 9;
    b->hid_bDescriptorType = USB_DT_HID;
    b->hid_bcdHID = 0x0111;
    b->hid_bCountryCode = 0;
    b->hid_bNumDescriptors = 1;
    b->hid_bReportType = USB_DT_REPORT;
    b->hid_wReportLen = report_desc_len;

    b->ep_in.bLength = USB_DT_ENDPOINT_SIZE;
    b->ep_in.bDescriptorType = USB_DT_ENDPOINT;
    b->ep_in.bEndpointAddress = USB_DIR_IN | 1;
    b->ep_in.bmAttributes = in_ep_attr;
    b->ep_in.wMaxPacketSize = 64;
    b->ep_in.bInterval = 1;

    b->ep_out.bLength = USB_DT_ENDPOINT_SIZE;
    b->ep_out.bDescriptorType = USB_DT_ENDPOINT;
    b->ep_out.bEndpointAddress = USB_DIR_OUT | 2;
    b->ep_out.bmAttributes = USB_ENDPOINT_XFER_INT;
    b->ep_out.wMaxPacketSize = 64;
    b->ep_out.bInterval = 1;
}

static vk_usbh_hid_teda_t * probe_bundle(test_hid_desc_bundle_t *b)
{
    g_env.parser_alt.desc_ifs = &b->ifs;
    g_env.parser_alt.desc_ep = (struct usb_endpoint_desc_t *)&b->ep_in;
    g_env.parser_alt.desc_size = sizeof(*b);
    g_env.parser_alt.num_of_ep = b->ifs.bNumEndpoints;
    g_env.parser_ifs.ifs = &g_env.ifs;
    g_env.parser_ifs.parser_alt = &g_env.parser_alt;

    void *param = vk_usbh_hid_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    if (param != NULL) {
        g_env.ifs.drv = &vk_usbh_hid_drv;
        g_env.ifs.param = param;
        g_env.last_hid_ptr = param;
        g_env.hid_freed = false;
    }
    return (vk_usbh_hid_teda_t *)param;
}

static void complete_ep0_desc(int16_t status, uint16_t actual_len)
{
    if (status == URB_OK && actual_len > 0) {
        uint8_t *buf = vk_usbh_urb_alloc_buffer(&g_env.dev.ep0.urb, actual_len);
        if (buf == NULL) {
            abort();
        }
        memset(buf, 0xA5, actual_len);
    }
    g_env.dev.ep0.urb.urb_hcd->status = status;
    g_env.dev.ep0.urb.urb_hcd->actual_length = actual_len;
    if (g_env.hid_eda_alive) {
        mock_push_evt(g_env.hid_eda, VSF_EVT_MESSAGE);
    }
    mock_drain_evts();
}

static void complete_in_urb(int16_t status, uint32_t actual_len)
{
    vk_usbh_hcd_urb_t *u = g_env.in_urb_inflight;
    if (u == NULL) {
        fprintf(stderr, "complete_in_urb with no inflight URB\n");
        abort();
    }
    g_env.in_urb_inflight = NULL;
    u->status = status;
    u->actual_length = actual_len;
    if (u->complete != NULL) {
        u->complete(u->param, u);
    }
}

static void complete_out_urb(int16_t status)
{
    vk_usbh_hcd_urb_t *u = g_env.out_urb_inflight;
    if (u == NULL) {
        fprintf(stderr, "complete_out_urb with no inflight URB\n");
        abort();
    }
    g_env.out_urb_inflight = NULL;
    u->status = status;
    if (u->complete != NULL) {
        u->complete(u->param, u);
    }
}

#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL %s: %s (line %d)\n", __func__, (msg), __LINE__); \
            abort();                                                            \
        }                                                                       \
    } while (0)

static void test_normal_lifecycle_and_reports(void)
{
    env_reset(0);
    test_hid_desc_bundle_t b;
    build_bundle(&b, 0, 32, true, USB_ENDPOINT_XFER_INT);

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe succeeded");
    mock_drain_evts();
    CHECK(g_env.ep0_crit_locked, "ep0 crit held during GET_DESCRIPTOR");
    CHECK(g_env.get_class_desc_called && g_env.get_class_desc_type == USB_DT_REPORT && g_env.get_class_desc_len == 32,
          "get_class_descriptor invoked");

    complete_ep0_desc(URB_OK, 32);
    CHECK(!g_env.ep0_crit_locked, "ep0 crit released");
    CHECK(g_env.on_desc_calls == 1 && g_env.on_desc_last_len == 32, "on_desc called");
    CHECK(g_env.on_new_calls == 1, "on_new called");
    CHECK(g_env.in_urb_inflight != NULL && g_env.in_submit_calls == 1, "initial IN URB submitted");

    complete_in_urb(URB_OK, 8);
    CHECK(g_env.on_report_in_calls == 1 && g_env.on_report_in_last_len == 8, "IN report delivered");
    CHECK(g_env.in_urb_inflight != NULL && g_env.in_submit_calls == 2, "IN URB auto-resubmitted");

    uint8_t out_buf[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(vk_usbh_hid_send_report(hid, out_buf, sizeof(out_buf)) == VSF_ERR_NONE, "send_report ok");
    CHECK(g_env.out_urb_inflight != NULL && g_env.out_submit_calls == 1, "OUT URB submitted");
    CHECK(vk_usbh_hid_get_tx_report(hid) == out_buf, "get_tx_report matches");
    complete_out_urb(URB_OK);

    CHECK(vk_usbh_hid_set_idle(hid, 0, 10) == VSF_ERR_NONE, "set_idle ok");
    CHECK(g_env.last_ctrl_req.bRequest == 0x0A && g_env.last_ctrl_req.wIndex == 0, "set_idle request ok");

    vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
    CHECK(g_env.in_urb_inflight == NULL && g_env.out_urb_inflight == NULL, "URBs cleared");
    CHECK(g_env.on_free_calls == 1, "on_free called");
    CHECK(g_env.on_free_after_hid_freed == 1, "BUG-1 observed: hid freed before on_free");
    cleanup_ep0_urb();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "no leaks");
    printf("PASS test_normal_lifecycle_and_reports (BUG-1 UAF ordering observed=%u)\n",
           g_env.on_free_after_hid_freed);
}

static void test_bug2_crit_leak_on_desc_submit_fail(void)
{
    env_reset(0);
    test_hid_desc_bundle_t b;
    build_bundle(&b, 0, 32, false, USB_ENDPOINT_XFER_INT);
    g_env.inject_get_class_desc_fail = true;

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe succeeded");
    mock_drain_evts();

    CHECK(g_env.remove_ifs_calls == 1, "remove_interface called on desc submit fail");
    CHECK(g_env.ep0_crit_locked == true, "BUG-2 confirmed: dev->ep0.crit leaked locked");
    cleanup_ep0_urb();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "no leaks");
    printf("PASS test_bug2_crit_leak_on_desc_submit_fail (BUG-2 confirmed: ep0_crit_locked=%d)\n",
           (int)g_env.ep0_crit_locked);
}

static void test_bug3_wrong_windex_on_composite(void)
{
    env_reset(2);
    test_hid_desc_bundle_t b;
    build_bundle(&b, 2, 24, true, USB_ENDPOINT_XFER_INT);

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe succeeded");
    mock_drain_evts();
    CHECK(g_env.get_class_desc_ifs == 2, "get_class_descriptor uses ifs->no=2");
    complete_ep0_desc(URB_OK, 24);

    uint8_t feat[8] = {0x55};
    CHECK(vk_usbh_hid_set_idle(hid, 1, 5) == VSF_ERR_NONE, "set_idle ok");
    CHECK(g_env.last_ctrl_req.wIndex == 2, "set_idle uses ifs->no=2");

    CHECK(vk_usbh_hid_send_report_req(hid, 0x0301, feat, sizeof(feat)) == VSF_ERR_NONE, "send_report_req ok");
    CHECK(g_env.last_ctrl_req.bRequest == 0x09, "SET_REPORT opcode");
    CHECK(g_env.last_ctrl_req.wIndex == 0, "BUG-3 confirmed: SET_REPORT hardcoded wIndex=0 instead of 2");

    CHECK(vk_usbh_hid_recv_report_req(hid, 0x0301, feat, sizeof(feat)) == VSF_ERR_NONE, "recv_report_req ok");
    CHECK(g_env.last_ctrl_req.bRequest == 0x01, "GET_REPORT opcode");
    CHECK(g_env.last_ctrl_req.wIndex == 0, "BUG-3 confirmed: GET_REPORT hardcoded wIndex=0 instead of 2");

    vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
    cleanup_ep0_urb();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "no leaks");
    printf("PASS test_bug3_wrong_windex_on_composite (BUG-3 confirmed: SET/GET_REPORT wIndex=0 on ifs=2)\n");
}

static void test_bug4_resubmit_on_cancel_and_err(void)
{
    env_reset(0);
    test_hid_desc_bundle_t b;
    build_bundle(&b, 0, 16, false, USB_ENDPOINT_XFER_INT);

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe succeeded");
    mock_drain_evts();
    complete_ep0_desc(URB_OK, 16);
    CHECK(g_env.in_submit_calls == 1, "initial IN submitted");

    complete_in_urb(URB_CANCELED, 0);
    CHECK(g_env.on_report_in_calls == 0, "no report delivered on cancel");
    CHECK(g_env.in_submit_calls == 2 && g_env.in_urb_inflight != NULL,
          "BUG-4 confirmed: IN URB resubmitted on URB_CANCELED");

    complete_in_urb(URB_FAIL, 0);
    CHECK(g_env.in_submit_calls == 3 && g_env.in_urb_inflight != NULL,
          "BUG-4 confirmed: IN URB resubmitted on URB_FAIL");

    vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
    cleanup_ep0_urb();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "no leaks");
    printf("PASS test_bug4_resubmit_on_cancel_and_err (BUG-4 confirmed: submits=%u after cancel+fail)\n",
           g_env.in_submit_calls);
}

static void test_bug5_oom_urb_alloc_buffer(void)
{
    env_reset(0);
    test_hid_desc_bundle_t b;
    build_bundle(&b, 0, 16, true, USB_ENDPOINT_XFER_INT);
    g_env.on_new_ret = false;

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe succeeded");
    mock_drain_evts();
    complete_ep0_desc(URB_OK, 16);

    g_env.inject_urb_buf_oom = true;
    CHECK(vk_usbh_hid_recv_report(hid, NULL, 16) == VSF_ERR_NONE, "recv_report ignored OOM");
    CHECK(g_env.in_submit_null_buf == 1, "BUG-5 confirmed: IN URB submitted with NULL buffer on OOM");

    CHECK(vk_usbh_hid_recv_report_req(hid, 0x0301, NULL, 16) == VSF_ERR_NONE, "recv_report_req ignored OOM");
    CHECK(g_env.last_ctrl_buf == NULL, "BUG-5 confirmed: GET_REPORT submitted with NULL buffer on OOM");

    vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
    cleanup_ep0_urb();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "no leaks");
    printf("PASS test_bug5_oom_urb_alloc_buffer (BUG-5 confirmed: in_null_buf=%u)\n",
           g_env.in_submit_null_buf);
}

static void test_bug6_zero_desc_len_stale_ep0(void)
{
    env_reset(0);
    test_hid_desc_bundle_t b;
    build_bundle(&b, 0, 0, false, USB_ENDPOINT_XFER_INT);

    uint8_t *stale = vk_usbh_urb_alloc_buffer(&g_env.dev.ep0.urb, 12);
    CHECK(stale != NULL, "alloc stale ep0 buf");
    g_env.dev.ep0.urb.urb_hcd->status = URB_OK;
    g_env.dev.ep0.urb.urb_hcd->actual_length = 12;

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe accepted desc_len=0");
    mock_drain_evts();

    CHECK(!g_env.get_class_desc_called, "get_class_descriptor skipped for desc_len=0");
    CHECK(g_env.on_desc_calls == 1 && g_env.on_desc_last_len == 12,
          "BUG-6 confirmed: stale ep0->urb buffer consumed and freed as HID report desc");

    vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
    cleanup_ep0_urb();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "no leaks");
    printf("PASS test_bug6_zero_desc_len_stale_ep0 (BUG-6 confirmed: stale_len=%u)\n",
           g_env.on_desc_last_len);
}

static void test_bug7_ep_bmattributes_unmasked(void)
{
    env_reset(0);
    test_hid_desc_bundle_t b;
    build_bundle(&b, 0, 16, false, USB_ENDPOINT_XFER_INT | 0x10);

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe succeeded");
    CHECK(hid->urb_in.pipe.is_pipe == 0 && hid->urb_in.pipe.endpoint == 0,
          "BUG-7 confirmed: bmAttributes=0x13 not recognized as INT endpoint");

    vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
    cleanup_ep0_urb();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "no leaks");
    printf("PASS test_bug7_ep_bmattributes_unmasked (BUG-7 confirmed)\n");
}

static void test_bug8_on_free_without_on_new(void)
{
    env_reset(0);
    test_hid_desc_bundle_t b;
    build_bundle(&b, 0, 16, false, USB_ENDPOINT_XFER_INT);
    g_env.on_desc_ret = 0;

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe succeeded");
    mock_drain_evts();
    complete_ep0_desc(URB_OK, 16);

    CHECK(g_env.on_new_calls == 0, "on_new never called when on_desc returns 0");
    CHECK(g_env.on_free_calls == 1 && g_env.on_free_without_on_new == 1,
          "BUG-8 confirmed: on_free called without matching on_new");

    cleanup_ep0_urb();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "no leaks");
    printf("PASS test_bug8_on_free_without_on_new (BUG-8 confirmed)\n");
}

static void repro_uaf_crash(void)
{
    env_reset(0);
    g_env.repro_uaf_in_on_free = true;
    test_hid_desc_bundle_t b;
    build_bundle(&b, 0, 16, false, USB_ENDPOINT_XFER_INT);

    vk_usbh_hid_teda_t *hid = probe_bundle(&b);
    CHECK(hid != NULL, "probe succeeded");
    mock_drain_evts();
    complete_ep0_desc(URB_OK, 16);
    vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
    cleanup_ep0_urb();
}

static void repro_short_hid_desc_oob(void)
{
    env_reset(0);
    uint8_t *raw = malloc(USB_DT_INTERFACE_SIZE + 4);
    if (raw == NULL) {
        abort();
    }
    memset(raw, 0, USB_DT_INTERFACE_SIZE + 4);
    struct usb_interface_desc_t *ifs = (struct usb_interface_desc_t *)raw;
    ifs->bLength = USB_DT_INTERFACE_SIZE;
    ifs->bDescriptorType = USB_DT_INTERFACE;
    ifs->bNumEndpoints = 0;
    ifs->bInterfaceClass = USB_CLASS_HID;

    raw[USB_DT_INTERFACE_SIZE + 0] = 4;
    raw[USB_DT_INTERFACE_SIZE + 1] = USB_DT_HID;
    raw[USB_DT_INTERFACE_SIZE + 2] = 0x11;
    raw[USB_DT_INTERFACE_SIZE + 3] = 0x01;

    g_env.parser_alt.desc_ifs = ifs;
    g_env.parser_alt.desc_ep = NULL;
    g_env.parser_alt.desc_size = USB_DT_INTERFACE_SIZE + 4;
    g_env.parser_alt.num_of_ep = 0;
    g_env.parser_ifs.ifs = &g_env.ifs;
    g_env.parser_ifs.parser_alt = &g_env.parser_alt;

    void *param = vk_usbh_hid_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    if (param != NULL) {
        g_env.ifs.drv = &vk_usbh_hid_drv;
        g_env.ifs.param = param;
        vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
    }
    free(raw);
    cleanup_ep0_urb();
}

static uint32_t rng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_random_diff_stress(uint32_t steps)
{
    uint32_t seed = 0xC0FFEE42u;
    uint32_t probes = 0, completes_in = 0, completes_out = 0, ctrls = 0, disconnects = 0;
    enum { PH_IDLE, PH_WAIT_DESC, PH_READY } ref_phase = PH_IDLE;
    bool ref_auto = false;
    uint8_t ref_ifs = 0;
    vk_usbh_hid_teda_t *cur_hid = NULL;
    test_hid_desc_bundle_t bundle;
    uint8_t tx_buf[16];

    memset(tx_buf, 0x3C, sizeof(tx_buf));

    for (uint32_t i = 0; i < steps; i++) {
        uint32_t r = rng_next(&seed);
        if (ref_phase == PH_IDLE) {
            ref_ifs = (uint8_t)(r & 1u);
            env_reset(ref_ifs);
            g_env.on_desc_ret = ((r >> 1) & 7u) == 0 ? 0 : 16;
            g_env.on_new_ret = ((r >> 4) & 1u) != 0;
            ref_auto = g_env.on_new_ret;
            build_bundle(&bundle, ref_ifs, 24, true, USB_ENDPOINT_XFER_INT);
            cur_hid = probe_bundle(&bundle);
            CHECK(cur_hid != NULL, "fuzz probe");
            mock_drain_evts();
            CHECK(g_env.ep0_crit_locked, "fuzz ep0 crit held");
            ref_phase = PH_WAIT_DESC;
            probes++;
        } else if (ref_phase == PH_WAIT_DESC) {
            if ((r & 7u) == 0) {
                vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
                g_env.ep0_crit_locked = false;
                cleanup_ep0_urb();
                CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "fuzz leak check (early disconnect)");
                cur_hid = NULL;
                ref_phase = PH_IDLE;
                disconnects++;
            } else {
                bool desc_ok = ((r >> 3) & 3u) != 0;
                complete_ep0_desc(desc_ok ? URB_OK : URB_FAIL, desc_ok ? 24 : 0);
                CHECK(!g_env.ep0_crit_locked, "fuzz ep0 crit released");
                if (!desc_ok || g_env.on_desc_ret == 0) {
                    CHECK(g_env.ifs.drv == NULL, "fuzz removed on desc fail");
                    cleanup_ep0_urb();
                    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "fuzz leak check (desc fail)");
                    cur_hid = NULL;
                    ref_phase = PH_IDLE;
                    disconnects++;
                } else {
                    CHECK(g_env.on_new_calls == 1, "fuzz on_new");
                    if (ref_auto) {
                        CHECK(g_env.in_urb_inflight != NULL, "fuzz auto IN inflight");
                    }
                    ref_phase = PH_READY;
                }
            }
        } else {
            uint32_t op = r % 6u;
            if (op == 0) {
                if (g_env.in_urb_inflight != NULL) {
                    uint32_t before_in = g_env.on_report_in_calls;
                    complete_in_urb(URB_OK, 8);
                    if (ref_auto) {
                        CHECK(g_env.on_report_in_calls == before_in + 1, "fuzz IN delivered");
                        CHECK(g_env.in_urb_inflight != NULL, "fuzz IN auto-resubmitted");
                    }
                    completes_in++;
                } else if (!ref_auto) {
                    CHECK(vk_usbh_hid_recv_report(cur_hid, NULL, 16) == VSF_ERR_NONE, "fuzz manual IN submit");
                }
            } else if (op == 1) {
                if (g_env.out_urb_inflight == NULL) {
                    CHECK(vk_usbh_hid_send_report(cur_hid, tx_buf, sizeof(tx_buf)) == VSF_ERR_NONE, "fuzz OUT submit");
                } else {
                    complete_out_urb(URB_OK);
                    completes_out++;
                }
            } else if (op == 2) {
                CHECK(vk_usbh_hid_set_idle(cur_hid, 0, (uint8_t)(r >> 8)) == VSF_ERR_NONE, "fuzz set_idle");
                CHECK(g_env.last_ctrl_req.wIndex == ref_ifs, "fuzz set_idle wIndex");
                ctrls++;
            } else if (op == 3) {
                CHECK(vk_usbh_hid_send_report_req(cur_hid, 0x0301, tx_buf, 8) == VSF_ERR_NONE, "fuzz set_report");
                ctrls++;
            } else if (op == 4) {
                CHECK(vk_usbh_hid_recv_report_req(cur_hid, 0x0301, tx_buf, 8) == VSF_ERR_NONE, "fuzz get_report");
                ctrls++;
            } else {
                vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
                CHECK(g_env.in_urb_inflight == NULL && g_env.out_urb_inflight == NULL, "fuzz URBs freed");
                cleanup_ep0_urb();
                CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "fuzz leak check (disconnect)");
                cur_hid = NULL;
                ref_phase = PH_IDLE;
                disconnects++;
            }
        }
    }

    if (ref_phase != PH_IDLE) {
        vk_usbh_remove_interface(&g_env.usbh, &g_env.dev, &g_env.ifs);
        cleanup_ep0_urb();
        CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0, "fuzz final leak check");
    } else {
        cleanup_ep0_urb();
    }

    printf("PASS test_random_diff_stress: steps=%u probes=%u in_done=%u out_done=%u ctrls=%u disconnects=%u\n",
           steps, probes, completes_in, completes_out, ctrls, disconnects);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-uaf") == 0) {
        repro_uaf_crash();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--repro-oob") == 0) {
        repro_short_hid_desc_oob();
        return 0;
    }

    test_normal_lifecycle_and_reports();
    test_bug2_crit_leak_on_desc_submit_fail();
    test_bug3_wrong_windex_on_composite();
    test_bug4_resubmit_on_cancel_and_err();
    test_bug5_oom_urb_alloc_buffer();
    test_bug6_zero_desc_len_stale_ep0();
    test_bug7_ep_bmattributes_unmasked();
    test_bug8_on_free_without_on_new();
    test_random_diff_stress(50000);
    return 0;
}
