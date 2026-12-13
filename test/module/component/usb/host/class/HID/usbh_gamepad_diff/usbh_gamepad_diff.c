#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_HID_CLASS_INHERIT__
#define __VSF_USBH_XB360_CLASS_IMPLEMENT
#define __VSF_USBH_NSPRO_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HID/vsf_usbh_HID.h"
#include "component/usb/host/class/HID/vsf_usbh_xb360.h"
#include "component/usb/host/class/HID/vsf_usbh_nspro.h"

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

    vsf_eda_t *drv_eda;
    bool drv_eda_alive;
    void *last_drv_ptr;
    bool drv_freed;

    mock_evt_t evt_q[MOCK_EVT_Q_CAP];
    size_t evt_head;
    size_t evt_tail;
    size_t evt_count;

    bool ep0_crit_locked;
    vsf_eda_t *ep0_crit_waiter;
    bool inject_crit_busy;

    bool inject_malloc_fail;
    bool inject_in_urb_alloc_fail;
    bool inject_out_urb_alloc_fail;
    bool inject_urb_buf_oom;
    bool inject_get_class_desc_fail;

    bool get_class_desc_called;
    uint16_t get_class_desc_len;
    uint32_t ep0_buf_leaked_on_crit_leave;

    vk_usbh_hcd_urb_t *in_urb_inflight;
    vk_usbh_hcd_urb_t *out_urb_inflight;
    uint32_t in_submit_calls;
    uint32_t out_submit_calls;
    uint32_t out_concurrent_submit;
    uint8_t last_out_bytes[64];
    uint32_t last_out_len;
    uint32_t free_urb_calls;
    uint32_t remove_ifs_calls;

    uint32_t xb360_on_new_calls;
    uint32_t xb360_on_free_calls;
    uint32_t xb360_on_free_after_free;
    uint32_t xb360_on_in_calls;
    uint32_t xb360_on_out_calls;
    vsf_usb_xb360_gamepad_in_report_t xb360_last_in;

    uint32_t nspro_on_new_calls;
    uint32_t nspro_on_free_calls;
    uint32_t nspro_on_free_after_free;
    uint32_t nspro_on_in_calls;
    uint32_t nspro_on_out_calls;
    bool nspro_copy_full_in_on_cb;
    vsf_usb_nspro_gamepad_in_report_t nspro_last_in;

    int32_t live_allocs;
    int32_t live_urb_hcd;
} mock_env_t;

static mock_env_t g_env;

void usbh_gamepad_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

void * usbh_gamepad_diff_malloc(uint_fast32_t size)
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

void usbh_gamepad_diff_free(void *buffer)
{
    if (buffer == NULL) {
        return;
    }
    if (buffer == g_env.last_drv_ptr) {
        g_env.drv_freed = true;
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
    if (!g_env.drv_eda_alive || item.eda != g_env.drv_eda) {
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
    g_env.drv_eda = pthis;
    g_env.drv_eda_alive = true;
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
    g_env.drv_eda_alive = false;
    g_env.drv_eda = NULL;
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
        g_env.ep0_crit_waiter = g_env.drv_eda;
        return VSF_ERR_NOT_READY;
    }
    g_env.ep0_crit_locked = true;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    (void)pthis;
    if (!g_env.dev.ep0.urb.pipe.is_pipe && g_env.dev.ep0.urb.urb_hcd != NULL
        && g_env.dev.ep0.urb.urb_hcd->buffer != NULL) {
        g_env.ep0_buf_leaked_on_crit_leave++;
    }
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
    if (urb->pipe.dir_in1out0 && g_env.inject_in_urb_alloc_fail) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    if (!urb->pipe.dir_in1out0 && g_env.inject_out_urb_alloc_fail) {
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
    void *buf = usbh_gamepad_diff_malloc(size);
    if (buf != NULL) {
        memset(buf, 0, size);
        urb->urb_hcd->buffer = buf;
        urb->urb_hcd->transfer_length = size;
        urb->urb_hcd->free_buffer = usbh_gamepad_diff_free;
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
        g_env.in_urb_inflight = hcd_urb;
    } else {
        if (g_env.out_urb_inflight != NULL) {
            g_env.out_concurrent_submit++;
        }
        g_env.out_submit_calls++;
        g_env.out_urb_inflight = hcd_urb;
        g_env.last_out_len = hcd_urb->transfer_length;
        if (hcd_urb->buffer != NULL && hcd_urb->transfer_length > 0) {
            uint32_t n = hcd_urb->transfer_length < sizeof(g_env.last_out_bytes)
                ? hcd_urb->transfer_length : (uint32_t)sizeof(g_env.last_out_bytes);
            memcpy(g_env.last_out_bytes, hcd_urb->buffer, n);
        }
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_get_class_descriptor(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
        uint_fast16_t ifs, uint_fast8_t type, uint_fast8_t id, uint_fast16_t size)
{
    (void)usbh;
    (void)ifs;
    (void)type;
    (void)id;
    g_env.get_class_desc_called = true;
    g_env.get_class_desc_len = (uint16_t)size;
    if (g_env.inject_get_class_desc_fail) {
        return VSF_ERR_FAIL;
    }
    if (size > 0) {
        vk_usbh_urb_alloc_buffer(&dev->ep0.urb, size);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh;
    (void)dev;
    (void)req;
    return VSF_ERR_NONE;
}

void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    g_env.remove_ifs_calls++;
}

void vsf_usbh_xb360_on_new(vk_usbh_xb360_t *xb360)
{
    (void)xb360;
    g_env.xb360_on_new_calls++;
}

void vsf_usbh_xb360_on_free(vk_usbh_xb360_t *xb360)
{
    (void)xb360;
    g_env.xb360_on_free_calls++;
    if (g_env.drv_freed) {
        g_env.xb360_on_free_after_free++;
    }
}

void vsf_usbh_xb360_on_report_input(vk_usbh_xb360_t *xb360, vsf_usb_xb360_gamepad_in_report_t *report)
{
    (void)xb360;
    g_env.xb360_on_in_calls++;
    if (report != NULL) {
        g_env.xb360_last_in = *report;
    }
}

void vsf_usbh_xb360_on_report_output(vk_usbh_xb360_t *xb360)
{
    (void)xb360;
    g_env.xb360_on_out_calls++;
}

void vsf_usbh_nspro_on_new(vk_usbh_nspro_t *nspro)
{
    (void)nspro;
    g_env.nspro_on_new_calls++;
}

void vsf_usbh_nspro_on_free(vk_usbh_nspro_t *nspro)
{
    (void)nspro;
    g_env.nspro_on_free_calls++;
    if (g_env.drv_freed) {
        g_env.nspro_on_free_after_free++;
    }
}

void vsf_usbh_nspro_on_report_input(vk_usbh_nspro_t *nspro, vsf_usb_nspro_gamepad_in_report_t *report)
{
    (void)nspro;
    g_env.nspro_on_in_calls++;
    if (report != NULL && g_env.nspro_copy_full_in_on_cb) {
        g_env.nspro_last_in = *report;
    }
}

void vsf_usbh_nspro_on_report_output(vk_usbh_nspro_t *nspro)
{
    (void)nspro;
    g_env.nspro_on_out_calls++;
}

typedef struct __attribute__((packed)) {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bEndpointAddress;
    uint8_t bmAttributes;
    uint16_t wMaxPacketSize;
    uint8_t bInterval;
} mock_ep_desc7_t;

typedef struct __attribute__((packed)) {
    struct usb_interface_desc_t ifs;
    uint8_t hid_desc[9];
    mock_ep_desc7_t ep_in;
    mock_ep_desc7_t ep_out;
} mock_gamepad_desc_t;

static mock_gamepad_desc_t g_desc;

static void env_init(uint8_t ifs_no, uint16_t hid_report_desc_len, bool with_hid_desc)
{
    memset(&g_env, 0, sizeof(g_env));
    g_env.nspro_copy_full_in_on_cb = true;

    g_env.dev.ep0.urb.pipe.is_pipe = 0;
    g_env.dev.ep0.urb.urb_hcd = calloc(1, sizeof(vk_usbh_hcd_urb_t));
    g_env.live_urb_hcd++;

    memset(&g_desc, 0, sizeof(g_desc));
    g_desc.ifs.bLength = sizeof(struct usb_interface_desc_t);
    g_desc.ifs.bDescriptorType = USB_DT_INTERFACE;
    g_desc.ifs.bInterfaceNumber = ifs_no;
    g_desc.ifs.bNumEndpoints = 2;

    g_desc.hid_desc[0] = 9;
    g_desc.hid_desc[1] = with_hid_desc ? USB_DT_HID : 0xFF;
    g_desc.hid_desc[2] = 0x11;
    g_desc.hid_desc[3] = 0x01;
    g_desc.hid_desc[4] = 0x00;
    g_desc.hid_desc[5] = 0x01;
    g_desc.hid_desc[6] = USB_DT_REPORT;
    g_desc.hid_desc[7] = (uint8_t)(hid_report_desc_len & 0xFF);
    g_desc.hid_desc[8] = (uint8_t)((hid_report_desc_len >> 8) & 0xFF);

    g_desc.ep_in.bLength = USB_DT_ENDPOINT_SIZE;
    g_desc.ep_in.bDescriptorType = USB_DT_ENDPOINT;
    g_desc.ep_in.bEndpointAddress = USB_DIR_IN | 1;
    g_desc.ep_in.bmAttributes = USB_ENDPOINT_XFER_INT;
    g_desc.ep_in.wMaxPacketSize = 64;
    g_desc.ep_in.bInterval = 4;

    g_desc.ep_out.bLength = USB_DT_ENDPOINT_SIZE;
    g_desc.ep_out.bDescriptorType = USB_DT_ENDPOINT;
    g_desc.ep_out.bEndpointAddress = USB_DIR_OUT | 2;
    g_desc.ep_out.bmAttributes = USB_ENDPOINT_XFER_INT;
    g_desc.ep_out.wMaxPacketSize = 64;
    g_desc.ep_out.bInterval = 4;

    g_env.ifs.no = ifs_no;
    g_env.ifs.cur_alt = 0;
    g_env.parser_alt.desc_ifs = &g_desc.ifs;
    g_env.parser_alt.desc_ep = (struct usb_endpoint_desc_t *)&g_desc.ep_in;
    g_env.parser_alt.desc_size = sizeof(g_desc);
    g_env.parser_ifs.ifs = &g_env.ifs;
    g_env.parser_ifs.parser_alt = &g_env.parser_alt;
}

static void env_teardown(void)
{
    if (g_env.dev.ep0.urb.urb_hcd != NULL) {
        vk_usbh_urb_free_buffer(&g_env.dev.ep0.urb);
        free(g_env.dev.ep0.urb.urb_hcd);
        g_env.dev.ep0.urb.urb_hcd = NULL;
        g_env.live_urb_hcd--;
    }
}

static void complete_ep0(int16_t status, uint32_t actual_len)
{
    g_env.dev.ep0.urb.urb_hcd->status = status;
    g_env.dev.ep0.urb.urb_hcd->actual_length = actual_len;
    mock_push_evt(g_env.drv_eda, VSF_EVT_MESSAGE);
    mock_drain_evts();
}

static void complete_in(int16_t status, const uint8_t *payload, uint32_t len, bool shrink_alloc)
{
    vk_usbh_hcd_urb_t *urb = g_env.in_urb_inflight;
    if (urb == NULL) {
        fprintf(stderr, "complete_in called with no in_urb_inflight\n");
        abort();
    }
    g_env.in_urb_inflight = NULL;
    urb->pipe.is_submitted = 0;
    urb->status = status;
    urb->actual_length = len;
    if (shrink_alloc) {
        if (urb->buffer != NULL && urb->free_buffer != NULL) {
            urb->free_buffer(urb->free_buffer_param);
        }
        uint8_t *short_buf = usbh_gamepad_diff_malloc(len ? len : 1);
        if (payload != NULL && len > 0) {
            memcpy(short_buf, payload, len);
        }
        urb->buffer = short_buf;
        urb->transfer_length = len;
        urb->free_buffer = usbh_gamepad_diff_free;
        urb->free_buffer_param = short_buf;
    } else if (urb->buffer != NULL && payload != NULL && len > 0) {
        uint32_t n = len < urb->transfer_length ? len : urb->transfer_length;
        memcpy(urb->buffer, payload, n);
    }
    if (urb->complete != NULL) {
        urb->complete(urb->param, urb);
    }
}

static void complete_out(int16_t status)
{
    vk_usbh_hcd_urb_t *urb = g_env.out_urb_inflight;
    if (urb == NULL) {
        fprintf(stderr, "complete_out called with no out_urb_inflight\n");
        abort();
    }
    g_env.out_urb_inflight = NULL;
    urb->pipe.is_submitted = 0;
    urb->status = status;
    if (urb->complete != NULL) {
        urb->complete(urb->param, urb);
    }
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                            \
        }                                                                       \
    } while (0)

static void test_xb360_happy_and_ep0_leak(void)
{
    env_init(1, 32, true);
    void *p = vk_usbh_xb360_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(p == NULL);
    CHECK(g_env.xb360_on_new_calls == 0);
    env_teardown();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);

    env_init(0, 32, true);
    vk_usbh_xb360_t *xb360 = vk_usbh_xb360_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(xb360 != NULL);
    g_env.last_drv_ptr = xb360;
    CHECK(g_env.xb360_on_new_calls == 1);

    mock_drain_evts();
    CHECK(g_env.get_class_desc_called);
    CHECK(g_env.ep0_crit_locked);

    complete_ep0(URB_OK, 32);
    CHECK(!g_env.ep0_crit_locked);
    CHECK(g_env.ep0_buf_leaked_on_crit_leave == 1);
    CHECK(g_env.in_urb_inflight != NULL);
    CHECK(g_env.out_urb_inflight != NULL);
    CHECK(g_env.last_out_len == 8);
    CHECK(g_env.last_out_bytes[1] == 0x08);
    CHECK(!xb360->out_idle);

    complete_out(URB_OK);
    CHECK(xb360->out_idle);
    CHECK(g_env.xb360_on_out_calls == 1);

    uint8_t short_pkt[3] = { 0x01, 0x03, 0x02 };
    complete_in(URB_OK, short_pkt, 3, false);
    CHECK(g_env.xb360_on_in_calls == 0);
    CHECK(g_env.in_urb_inflight != NULL);

    vsf_usb_xb360_gamepad_in_report_t rep;
    memset(&rep, 0, sizeof(rep));
    rep.type = 0x00;
    rep.length = 0x14;
    rep.a = 1;
    rep.lt = 0x7F;
    rep.lx = 1234;
    complete_in(URB_OK, (const uint8_t *)&rep, sizeof(rep), false);
    CHECK(g_env.xb360_on_in_calls == 1);
    CHECK(g_env.xb360_last_in.a == 1 && g_env.xb360_last_in.lt == 0x7F && g_env.xb360_last_in.lx == 1234);
    CHECK(g_env.in_urb_inflight != NULL);

    vk_usbh_xb360_drv.disconnect(&g_env.usbh, &g_env.dev, xb360);
    CHECK(g_env.xb360_on_free_calls == 1);
    CHECK(g_env.xb360_on_free_after_free == 0);
    CHECK(g_env.drv_freed);
    env_teardown();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
}

static void test_xb360_defects(void)
{
    env_init(0, 32, true);
    vk_usbh_xb360_t *xb360 = vk_usbh_xb360_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(xb360 != NULL);
    g_env.last_drv_ptr = xb360;
    mock_drain_evts();

    g_env.inject_out_urb_alloc_fail = true;
    complete_ep0(URB_FAIL, 0);
    CHECK(g_env.remove_ifs_calls == 0);
    CHECK(g_env.in_urb_inflight != NULL);
    CHECK(g_env.out_urb_inflight == NULL);
    CHECK(!xb360->out_idle);

    uint32_t before_in = g_env.in_submit_calls;
    complete_in(URB_CANCELED, NULL, 0, false);
    CHECK(g_env.in_submit_calls == before_in + 1);
    CHECK(g_env.in_urb_inflight != NULL);

    vk_usbh_xb360_drv.disconnect(&g_env.usbh, &g_env.dev, xb360);
    env_teardown();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
}

static void test_nspro_happy_handshake(void)
{
    env_init(0, 64, true);
    vk_usbh_nspro_t *nspro = vk_usbh_nspro_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(nspro != NULL);
    g_env.last_drv_ptr = nspro;
    CHECK(g_env.nspro_on_new_calls == 1);

    mock_drain_evts();
    complete_ep0(URB_OK, 64);
    CHECK(!g_env.ep0_crit_locked);
    CHECK(g_env.ep0_buf_leaked_on_crit_leave == 0);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_GET_INFO);
    CHECK(g_env.in_urb_inflight != NULL);
    CHECK(g_env.out_urb_inflight == NULL);

    uint8_t info_pkt[16] = { 0x81, 0x01, 0x00, NSPRO_BOTH, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF };
    complete_in(URB_OK, info_pkt, sizeof(info_pkt), false);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_HANDSHAKE);
    CHECK(nspro->type == NSPRO_BOTH);
    CHECK(nspro->mac[0] == 0xAA && nspro->mac[5] == 0xFF);
    CHECK(g_env.out_urb_inflight != NULL);
    CHECK(g_env.last_out_len == 2 && g_env.last_out_bytes[0] == 0x80 && g_env.last_out_bytes[1] == 0x02);

    complete_out(URB_OK);
    CHECK(g_env.nspro_on_out_calls == 0);
    CHECK(!nspro->out_idle);

    uint8_t hs_pkt[4] = { 0x81, 0x02, 0x00, 0x00 };
    complete_in(URB_OK, hs_pkt, sizeof(hs_pkt), false);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_RUNNING);
    CHECK(g_env.out_urb_inflight != NULL);
    CHECK(g_env.last_out_len == 2 && g_env.last_out_bytes[0] == 0x80 && g_env.last_out_bytes[1] == 0x04);

    complete_out(URB_OK);
    CHECK(nspro->out_idle);
    CHECK(g_env.nspro_on_out_calls == 1);

    vsf_usb_nspro_gamepad_in_report_t rep;
    memset(&rep, 0, sizeof(rep));
    rep.id = 0x30;
    rep.tick = 0x42;
    rep.home = 1;
    complete_in(URB_OK, (const uint8_t *)&rep, sizeof(rep), false);
    CHECK(g_env.nspro_on_in_calls == 1);
    CHECK(g_env.nspro_last_in.id == 0x30 && g_env.nspro_last_in.tick == 0x42 && g_env.nspro_last_in.home == 1);

    vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, nspro);
    CHECK(g_env.nspro_on_free_calls == 1);
    CHECK(g_env.nspro_on_free_after_free == 0);
    env_teardown();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
}

static void test_nspro_defects(void)
{
    env_init(0, 64, true);
    vk_usbh_nspro_t *nspro = vk_usbh_nspro_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(nspro != NULL);
    g_env.last_drv_ptr = nspro;
    mock_drain_evts();

    complete_ep0(URB_FAIL, 0);
    CHECK(g_env.remove_ifs_calls == 0);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_GET_INFO);

    uint32_t before_in = g_env.in_submit_calls;
    complete_in(URB_CANCELED, NULL, 0, false);
    CHECK(g_env.in_submit_calls == before_in + 1);

    uint8_t short_info[2] = { 0x81, 0x01 };
    complete_in(URB_OK, short_info, 2, false);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_HANDSHAKE);
    CHECK(g_env.out_urb_inflight != NULL);

    uint8_t hs_pkt[2] = { 0x81, 0x02 };
    complete_in(URB_OK, hs_pkt, 2, false);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_RUNNING);
    CHECK(g_env.out_concurrent_submit == 1);

    complete_out(URB_FAIL);
    CHECK(nspro->out_idle);
    CHECK(g_env.nspro_on_out_calls == 1);

    uint8_t short_running[4] = { 0x30, 0x11, 0x22, 0x33 };
    complete_in(URB_OK, short_running, 4, false);
    CHECK(g_env.nspro_on_in_calls == 1);

    vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, nspro);
    env_teardown();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);

    env_init(0, 64, true);
    nspro = vk_usbh_nspro_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(nspro != NULL);
    g_env.last_drv_ptr = nspro;
    mock_drain_evts();
    complete_ep0(URB_OK, 64);

    g_env.inject_out_urb_alloc_fail = true;
    uint8_t info_pkt[10] = { 0x81, 0x01, 0x00, NSPRO_LEFT, 1, 2, 3, 4, 5, 6 };
    complete_in(URB_OK, info_pkt, sizeof(info_pkt), false);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_HANDSHAKE);
    CHECK(g_env.out_urb_inflight == NULL);

    vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, nspro);
    env_teardown();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
}

static void test_nspro_silent_peer_and_cancel(void)
{
    env_init(0, 64, true);
    vk_usbh_nspro_t *nspro = vk_usbh_nspro_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(nspro != NULL);
    g_env.last_drv_ptr = nspro;
    mock_drain_evts();
    complete_ep0(URB_OK, 64);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_GET_INFO);
    CHECK(g_env.in_urb_inflight != NULL);
    CHECK(g_env.out_urb_inflight == NULL);

    CHECK(!mock_step_one_evt());
    CHECK(g_env.evt_count == 0);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_GET_INFO);
    CHECK(g_env.remove_ifs_calls == 0);
    CHECK(g_env.nspro_on_free_calls == 0);
    CHECK(g_env.in_urb_inflight != NULL);

    vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, nspro);
    CHECK(g_env.nspro_on_free_calls == 1);
    CHECK(g_env.in_urb_inflight == NULL);
    env_teardown();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);

    env_init(0, 64, true);
    nspro = vk_usbh_nspro_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(nspro != NULL);
    g_env.last_drv_ptr = nspro;
    mock_drain_evts();
    complete_ep0(URB_OK, 64);

    uint8_t info_pkt[10] = { 0x81, 0x01, 0x00, NSPRO_BOTH, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60 };
    complete_in(URB_OK, info_pkt, sizeof(info_pkt), false);
    complete_out(URB_OK);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_HANDSHAKE);
    CHECK(g_env.in_urb_inflight != NULL);
    CHECK(g_env.out_urb_inflight == NULL);

    CHECK(!mock_step_one_evt());
    CHECK(g_env.evt_count == 0);
    CHECK(nspro->start_state == VSF_USBH_NSPRO_HANDSHAKE);
    CHECK(g_env.remove_ifs_calls == 0);
    CHECK(g_env.nspro_on_free_calls == 0);
    CHECK(g_env.in_urb_inflight != NULL);

    vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, nspro);
    CHECK(g_env.nspro_on_free_calls == 1);
    CHECK(g_env.in_urb_inflight == NULL);
    env_teardown();
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
}

static void repro_nspro_short_info_oob(void)
{
    env_init(0, 64, true);
    vk_usbh_nspro_t *nspro = vk_usbh_nspro_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(nspro != NULL);
    g_env.last_drv_ptr = nspro;
    mock_drain_evts();
    complete_ep0(URB_OK, 64);

    uint8_t short_info[2] = { 0x81, 0x01 };
    complete_in(URB_OK, short_info, 2, true);
    vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, nspro);
    env_teardown();
}

static void repro_nspro_running_short_oob(void)
{
    env_init(0, 64, true);
    vk_usbh_nspro_t *nspro = vk_usbh_nspro_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    CHECK(nspro != NULL);
    g_env.last_drv_ptr = nspro;
    mock_drain_evts();
    complete_ep0(URB_OK, 64);

    uint8_t info_pkt[10] = { 0x81, 0x01, 0x00, NSPRO_BOTH, 1, 2, 3, 4, 5, 6 };
    complete_in(URB_OK, info_pkt, sizeof(info_pkt), false);
    complete_out(URB_OK);
    uint8_t hs_pkt[2] = { 0x81, 0x02 };
    complete_in(URB_OK, hs_pkt, sizeof(hs_pkt), false);
    complete_out(URB_OK);

    uint8_t short_rep[4] = { 0x30, 0x01, 0x02, 0x03 };
    complete_in(URB_OK, short_rep, 4, true);
    vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, nspro);
    env_teardown();
}

static uint32_t g_rng = 0x5A17C0DEu;
static uint32_t rng_next(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

static void test_random_differential(uint32_t steps)
{
    uint32_t probes = 0, disconnects = 0, xb360_reports = 0, nspro_reports = 0;
    uint32_t nspro_handshakes = 0, out_completions = 0;

    enum { DEV_NONE = 0, DEV_XB360 = 1, DEV_NSPRO = 2 } cur_kind = DEV_NONE;
    void *cur_dev = NULL;
    bool ep0_pending = false;

    for (uint32_t step = 0; step < steps; step++) {
        if (cur_kind == DEV_NONE) {
            bool is_nspro = (rng_next() & 1u) != 0;
            uint8_t ifs_no = (rng_next() % 5u == 0) ? 1 : 0;
            bool with_hid = (rng_next() % 8u != 0);
            env_init(ifs_no, 32, with_hid);
            if (is_nspro) {
                cur_dev = vk_usbh_nspro_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
                if (cur_dev != NULL) {
                    cur_kind = DEV_NSPRO;
                    g_env.last_drv_ptr = cur_dev;
                    CHECK(g_env.nspro_on_new_calls == 1);
                    mock_drain_evts();
                    ep0_pending = g_env.get_class_desc_called;
                    probes++;
                } else {
                    CHECK(!with_hid);
                    env_teardown();
                    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
                }
            } else {
                cur_dev = vk_usbh_xb360_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
                if (cur_dev != NULL) {
                    cur_kind = DEV_XB360;
                    g_env.last_drv_ptr = cur_dev;
                    CHECK(ifs_no == 0 && with_hid);
                    CHECK(g_env.xb360_on_new_calls == 1);
                    mock_drain_evts();
                    ep0_pending = g_env.get_class_desc_called;
                    probes++;
                } else {
                    CHECK(ifs_no != 0 || !with_hid);
                    env_teardown();
                    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
                }
            }
            continue;
        }

        uint32_t op = rng_next() % 10u;
        if (op == 0) {
            if (cur_kind == DEV_XB360) {
                vk_usbh_xb360_drv.disconnect(&g_env.usbh, &g_env.dev, cur_dev);
                CHECK(g_env.xb360_on_free_calls == 1);
                CHECK(g_env.xb360_on_free_after_free == 0);
            } else {
                vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, cur_dev);
                CHECK(g_env.nspro_on_free_calls == 1);
                CHECK(g_env.nspro_on_free_after_free == 0);
            }
            env_teardown();
            CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
            cur_kind = DEV_NONE;
            cur_dev = NULL;
            ep0_pending = false;
            disconnects++;
        } else if (ep0_pending) {
            complete_ep0((rng_next() % 6u == 0) ? URB_FAIL : URB_OK, 32);
            ep0_pending = false;
            CHECK(!g_env.ep0_crit_locked);
            if (cur_kind == DEV_XB360) {
                CHECK(g_env.ep0_buf_leaked_on_crit_leave == 1);
            } else {
                CHECK(g_env.ep0_buf_leaked_on_crit_leave == 0);
            }
        } else if (op <= 3 && g_env.out_urb_inflight != NULL) {
            complete_out((rng_next() % 5u == 0) ? URB_FAIL : URB_OK);
            out_completions++;
        } else if (g_env.in_urb_inflight != NULL) {
            int16_t st = (rng_next() % 7u == 0) ? URB_CANCELED : URB_OK;
            uint8_t buf[64];
            memset(buf, 0, sizeof(buf));
            if (cur_kind == DEV_XB360) {
                uint32_t len = (rng_next() % 4u == 0) ? 3u : (uint32_t)sizeof(vsf_usb_xb360_gamepad_in_report_t);
                buf[0] = 0x00;
                buf[1] = (uint8_t)len;
                uint32_t prev = g_env.xb360_on_in_calls;
                complete_in(st, buf, len, false);
                if (st == URB_OK && len == sizeof(vsf_usb_xb360_gamepad_in_report_t)) {
                    CHECK(g_env.xb360_on_in_calls == prev + 1);
                    xb360_reports++;
                } else {
                    CHECK(g_env.xb360_on_in_calls == prev);
                }
            } else {
                vk_usbh_nspro_t *nspro = (vk_usbh_nspro_t *)cur_dev;
                vk_usbh_nspro_state_t prev_st = nspro->start_state;
                uint32_t prev_in = g_env.nspro_on_in_calls;
                uint32_t len = 64;
                if (prev_st == VSF_USBH_NSPRO_GET_INFO) {
                    if (rng_next() % 3u != 0) {
                        buf[0] = 0x81;
                        buf[1] = 0x01;
                        buf[3] = NSPRO_BOTH;
                        buf[4] = 0x11;
                    } else {
                        buf[0] = 0x81;
                        buf[1] = 0x99;
                    }
                } else if (prev_st == VSF_USBH_NSPRO_HANDSHAKE) {
                    if (rng_next() % 3u != 0) {
                        buf[0] = 0x81;
                        buf[1] = 0x02;
                    } else {
                        buf[0] = 0x81;
                        buf[1] = 0x99;
                    }
                } else {
                    buf[0] = 0x30;
                    buf[1] = (uint8_t)(step & 0xFF);
                }
                complete_in(st, buf, len, false);
                if (prev_st == VSF_USBH_NSPRO_HANDSHAKE && st == URB_OK && buf[0] == 0x81 && buf[1] == 0x02) {
                    CHECK(nspro->start_state == VSF_USBH_NSPRO_RUNNING);
                    nspro_handshakes++;
                } else if (prev_st == VSF_USBH_NSPRO_RUNNING && st == URB_OK) {
                    CHECK(g_env.nspro_on_in_calls == prev_in + 1);
                    nspro_reports++;
                }
            }
        }
    }

    if (cur_kind == DEV_XB360) {
        vk_usbh_xb360_drv.disconnect(&g_env.usbh, &g_env.dev, cur_dev);
        env_teardown();
    } else if (cur_kind == DEV_NSPRO) {
        vk_usbh_nspro_drv.disconnect(&g_env.usbh, &g_env.dev, cur_dev);
        env_teardown();
    }
    CHECK(g_env.live_allocs == 0 && g_env.live_urb_hcd == 0);
    printf("RANDOM_DIFF OK: steps=%u probes=%u disconnects=%u xb360_reports=%u nspro_handshakes=%u nspro_reports=%u out_completions=%u\n",
        steps, probes, disconnects, xb360_reports, nspro_handshakes, nspro_reports, out_completions);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-nspro-short-oob") == 0) {
        repro_nspro_short_info_oob();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--repro-nspro-running-oob") == 0) {
        repro_nspro_running_short_oob();
        return 0;
    }

    test_xb360_happy_and_ep0_leak();
    printf("T1_XB360_HAPPY_AND_EP0_LEAK OK\n");
    test_xb360_defects();
    printf("T2_XB360_DEFECTS OK\n");
    test_nspro_happy_handshake();
    printf("T3_NSPRO_HAPPY_HANDSHAKE OK\n");
    test_nspro_defects();
    printf("T4_NSPRO_DEFECTS OK\n");
    test_nspro_silent_peer_and_cancel();
    printf("T5_NSPRO_SILENT_PEER_AND_CANCEL OK\n");
    test_random_differential(3000);
    printf("ALL TESTS PASSED\n");
    return 0;
}
