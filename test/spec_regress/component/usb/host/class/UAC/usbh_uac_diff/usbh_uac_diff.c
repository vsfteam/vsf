#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_UAC_CLASS_IMPLEMENT

#include "component/usb/vsf_usb_cfg.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/UAC/vsf_usbh_uac.h"
#include "hal/vsf_hal.h"

#define MAX_EVTS 32
#define MAX_ISO_SUBS 16

typedef struct {
    struct usb_interface_desc_t desc_ifs;
    usb_uac_ac_interface_header_desc_t ac_hdr;
    uint8_t extra_ifs_nr;
} VSF_CAL_PACKED ac_desc_blob_t;

typedef struct {
    struct usb_interface_desc_t desc_ifs;
    usb_uac_as_interface_desc_t as_desc;
    usb_uac_as_format_i_desc_t fmt_desc;
} VSF_CAL_PACKED as_alt1_blob_t;

typedef struct {
    vk_usbh_hcd_urb_t *urb_hcd;
    vsf_usbh_urb_complete_t complete;
    void *param;
    uint16_t start_frame;
} iso_sub_t;

typedef struct {
    bool trap_assert;
    jmp_buf assert_jmp;
    int assert_hits;

    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_dev_parser_t desc_parser;
    vk_usbh_ifs_t ifs_arr[3];
    vk_usbh_ifs_parser_t parser_ifs[3];
    vk_usbh_ifs_alt_parser_t ac_alts[1];
    vk_usbh_ifs_alt_parser_t as0_alts[2];
    vk_usbh_ifs_alt_parser_t as1_alts[2];

    ac_desc_blob_t ac_blob;
    struct usb_interface_desc_t as0_alt0;
    as_alt1_blob_t as0_alt1;
    struct usb_endpoint_desc_t as0_ep;
    struct usb_interface_desc_t as1_alt0;
    as_alt1_blob_t as1_alt1;
    struct usb_endpoint_desc_t as1_ep;

    vk_usbh_hcd_urb_t ep0_urb;
    vk_usbh_hcd_urb_t *cur_msg;

    vsf_eda_t *active_eda;
    vsf_eda_evthandler_t evthandler;
    void (*on_terminate)(vsf_eda_t *);

    vsf_evt_t evt_q[MAX_EVTS];
    int evt_q_head;
    int evt_q_tail;

    bool ep0_crit_held;
    bool fail_next_ctrl_msg;
    uint16_t cur_frame;
    uint8_t last_set_ifs;
    uint8_t last_set_alt;
    int set_ifs_count;
    int ctrl_msg_count;
    int on_new_count;
    int req_finish_count;

    iso_sub_t iso_subs[MAX_ISO_SUBS];
    int iso_sub_count;

    vsf_stream_t in_stream;
    vsf_stream_t out_stream;
    uint32_t in_stream_free;
    uint32_t out_stream_data;
    int stream_write_count;
    int stream_read_count;
    int stream_connect_tx_count;
    int stream_disconnect_tx_count;
    int stream_connect_rx_count;
    int stream_disconnect_rx_count;

    int uac_alloc_count;
    int uac_free_count;
    int urb_alloc_count;
    int urb_free_count;
} mock_env_t;

static mock_env_t g_env;

void usbh_uac_diff_assert_fail(const char *expr, const char *file, int line)
{
    g_env.assert_hits++;
    if (g_env.trap_assert) {
        longjmp(g_env.assert_jmp, 1);
    }
    fprintf(stderr, "ASSERT FAIL: %s at %s:%d\n", expr, file, line);
    abort();
}

void * usbh_uac_diff_malloc(uint_fast32_t size)
{
    g_env.uac_alloc_count++;
    return malloc(size);
}

void usbh_uac_diff_free(void *buffer)
{
    if (buffer != NULL) {
        g_env.uac_free_count++;
    }
    free(buffer);
}

void vsf_usbh_uac_on_new(void *uac, usb_uac_ac_interface_header_desc_t *ac_header)
{
    (void)uac;
    (void)ac_header;
    g_env.on_new_count++;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return 0;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t origlevel)
{
    (void)origlevel;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    (void)pthis;
    (void)timeout;
    g_env.ep0_crit_held = true;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    (void)pthis;
    g_env.ep0_crit_held = false;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_env.active_eda = pthis;
    g_env.evthandler = pthis->fn.evthandler;
    g_env.on_terminate = pthis->on_terminate;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    if (pthis != NULL && pthis->on_terminate != NULL) {
        pthis->on_terminate(pthis);
    }
    g_env.active_eda = NULL;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    (void)pthis;
    if (g_env.evt_q_tail < MAX_EVTS) {
        g_env.evt_q[g_env.evt_q_tail++] = evt;
    }
    return VSF_ERR_NONE;
}

void * vsf_eda_get_cur_msg(void)
{
    return g_env.cur_msg;
}

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & (1UL << i)) == 0) {
            return i;
        }
    }
    return -1;
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    (void)dev;
    urb->urb_hcd = NULL;
    urb->pipe.is_pipe = 1;
    urb->pipe.endpoint = desc_ep->bEndpointAddress & 0x0F;
    urb->pipe.dir_in1out0 = (desc_ep->bEndpointAddress & USB_DIR_MASK) == USB_DIR_IN ? 1 : 0;
    urb->pipe.type = desc_ep->bmAttributes & USB_ENDPOINT_XFERTYPE_MASK;
    urb->pipe.size = desc_ep->wMaxPacketSize;
}

bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return !urb->pipe.is_pipe && (urb->urb_hcd != NULL);
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    vk_usbh_hcd_urb_t *u = (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
    if (u == NULL) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    u->pipe = urb->pipe;
    u->pipe.is_pipe = 0;
    urb->urb_hcd = u;
    g_env.urb_alloc_count++;
    return VSF_ERR_NONE;
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    if (vk_usbh_urb_is_alloced(urb)) {
        vk_usbh_pipe_t pipe = urb->urb_hcd->pipe;
        if (urb->urb_hcd->buffer != NULL) {
            free(urb->urb_hcd->buffer);
            urb->urb_hcd->buffer = NULL;
        }
        free(urb->urb_hcd);
        urb->urb_hcd = NULL;
        urb->pipe = pipe;
        urb->pipe.is_pipe = 1;
        g_env.urb_free_count++;
    }
}

void * vk_usbh_urb_alloc_buffer(vk_usbh_urb_t *urb, uint_fast16_t size)
{
    void *buf = calloc(1, size > 0 ? size : 1);
    urb->urb_hcd->buffer = buf;
    urb->urb_hcd->transfer_length = size;
    return buf;
}

void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    urb->urb_hcd->buffer = buffer;
    urb->urb_hcd->transfer_length = size;
}

void * vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->buffer;
}

vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb)
{
    return vk_usbh_urb_is_alloced(urb) ? urb->urb_hcd->pipe : urb->pipe;
}

int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->status;
}

uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->actual_length;
}

void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param)
{
    urb->urb_hcd->complete = complete;
    urb->urb_hcd->param = param;
}

uint_fast16_t vk_usbh_get_frame(vk_usbh_t *usbh)
{
    (void)usbh;
    return g_env.cur_frame;
}

vsf_err_t vk_usbh_submit_urb_iso(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t start_frame)
{
    (void)usbh;
    if (g_env.iso_sub_count < MAX_ISO_SUBS) {
        iso_sub_t *s = &g_env.iso_subs[g_env.iso_sub_count++];
        s->urb_hcd = urb->urb_hcd;
        s->complete = urb->urb_hcd->complete;
        s->param = urb->urb_hcd->param;
        s->start_frame = (uint16_t)start_frame;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_set_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ifs, uint_fast8_t alternate)
{
    (void)usbh;
    (void)dev;
    g_env.last_set_ifs = (uint8_t)ifs;
    g_env.last_set_alt = (uint8_t)alternate;
    g_env.set_ifs_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh;
    (void)dev;
    (void)req;
    g_env.ctrl_msg_count++;
    if (g_env.fail_next_ctrl_msg) {
        g_env.fail_next_ctrl_msg = false;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    (void)stream;
    g_env.stream_connect_tx_count++;
}

void vsf_stream_disconnect_tx(vsf_stream_t *stream)
{
    (void)stream;
    g_env.stream_disconnect_tx_count++;
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    (void)stream;
    g_env.stream_connect_rx_count++;
}

void vsf_stream_disconnect_rx(vsf_stream_t *stream)
{
    (void)stream;
    g_env.stream_disconnect_rx_count++;
}

uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *stream)
{
    (void)stream;
    return g_env.in_stream_free;
}

uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream)
{
    (void)stream;
    return g_env.out_stream_data;
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    g_env.stream_write_count++;
    return size;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    if (buf != NULL) {
        memset(buf, 0x5A, size);
    }
    g_env.stream_read_count++;
    if (g_env.out_stream_data >= size) {
        g_env.out_stream_data -= (uint32_t)size;
    } else {
        g_env.out_stream_data = 0;
    }
    return size;
}

static void drain_evts(void)
{
    while (g_env.evt_q_head < g_env.evt_q_tail) {
        vsf_evt_t e = g_env.evt_q[g_env.evt_q_head++];
        g_env.evthandler(g_env.active_eda, e);
    }
    g_env.evt_q_head = 0;
    g_env.evt_q_tail = 0;
}

static void complete_ep0(int16_t status)
{
    g_env.ep0_urb.pipe.endpoint = 0;
    g_env.ep0_urb.status = status;
    g_env.cur_msg = &g_env.ep0_urb;
    g_env.evthandler(g_env.active_eda, VSF_EVT_MESSAGE);
}

static void reset_env(void)
{
    memset(&g_env, 0, sizeof(g_env));
    g_env.cur_frame = 10;
    g_env.dev.ep0.urb.urb_hcd = &g_env.ep0_urb;

    g_env.ac_blob.desc_ifs.bLength = USB_DT_INTERFACE_SIZE;
    g_env.ac_blob.desc_ifs.bDescriptorType = USB_DT_INTERFACE;
    g_env.ac_blob.desc_ifs.bInterfaceNumber = 0;
    g_env.ac_blob.desc_ifs.bInterfaceClass = USB_CLASS_AUDIO;
    g_env.ac_blob.desc_ifs.bInterfaceSubClass = 0x01;

    g_env.ac_blob.ac_hdr.bLength = sizeof(usb_uac_ac_interface_header_desc_t) + 1;
    g_env.ac_blob.ac_hdr.bDescriptorType = USB_DT_CS_INTERFACE;
    g_env.ac_blob.ac_hdr.bDescriptorSubtype = 0x01;
    g_env.ac_blob.ac_hdr.bcdADC = 0x0100;
    g_env.ac_blob.ac_hdr.wTotalLength = sizeof(usb_uac_ac_interface_header_desc_t) + 1;
    g_env.ac_blob.ac_hdr.bInCollection = 2;
    g_env.ac_blob.ac_hdr.baInterfaceNr[0] = 1;
    g_env.ac_blob.extra_ifs_nr = 2;

    g_env.as0_alt0.bLength = USB_DT_INTERFACE_SIZE;
    g_env.as0_alt0.bInterfaceClass = USB_CLASS_AUDIO;
    g_env.as0_alt0.bInterfaceSubClass = 0x02;
    g_env.as0_alt0.bNumEndpoints = 0;

    g_env.as0_alt1.desc_ifs.bLength = USB_DT_INTERFACE_SIZE;
    g_env.as0_alt1.desc_ifs.bInterfaceClass = USB_CLASS_AUDIO;
    g_env.as0_alt1.desc_ifs.bInterfaceSubClass = 0x02;
    g_env.as0_alt1.desc_ifs.bNumEndpoints = 1;
    g_env.as0_alt1.as_desc.bLength = sizeof(usb_uac_as_interface_desc_t);
    g_env.as0_alt1.as_desc.wFormatTag = USB_UAC_FORMAT_PCM;
    g_env.as0_alt1.fmt_desc.bNrChannels = 1;
    g_env.as0_alt1.fmt_desc.bSubframeSize = 2;
    g_env.as0_alt1.fmt_desc.tSamFreq[0][0] = 0x80;
    g_env.as0_alt1.fmt_desc.tSamFreq[0][1] = 0x3E;
    g_env.as0_alt1.fmt_desc.tSamFreq[0][2] = 0x00;

    g_env.as0_ep.bLength = USB_DT_ENDPOINT_SIZE;
    g_env.as0_ep.bEndpointAddress = USB_DIR_IN | 1;
    g_env.as0_ep.bmAttributes = USB_EP_TYPE_ISO;
    g_env.as0_ep.wMaxPacketSize = 32;

    g_env.as1_alt0 = g_env.as0_alt0;
    g_env.as1_alt1 = g_env.as0_alt1;
    g_env.as1_alt1.fmt_desc.bNrChannels = 2;
    g_env.as1_alt1.fmt_desc.bSubframeSize = 2;
    g_env.as1_alt1.fmt_desc.tSamFreq[0][0] = 0x80;
    g_env.as1_alt1.fmt_desc.tSamFreq[0][1] = 0xBB;
    g_env.as1_alt1.fmt_desc.tSamFreq[0][2] = 0x00;

    g_env.as1_ep.bLength = USB_DT_ENDPOINT_SIZE;
    g_env.as1_ep.bEndpointAddress = USB_DIR_OUT | 2;
    g_env.as1_ep.bmAttributes = USB_EP_TYPE_ISO;
    g_env.as1_ep.wMaxPacketSize = 192;

    g_env.ifs_arr[0].num_of_alt = 1;
    g_env.ifs_arr[1].num_of_alt = 2;
    g_env.ifs_arr[2].num_of_alt = 2;

    g_env.ac_alts[0].desc_ifs = &g_env.ac_blob.desc_ifs;
    g_env.ac_alts[0].desc_size = sizeof(g_env.ac_blob);
    g_env.as0_alts[0].desc_ifs = &g_env.as0_alt0;
    g_env.as0_alts[1].desc_ifs = &g_env.as0_alt1.desc_ifs;
    g_env.as0_alts[1].desc_ep = &g_env.as0_ep;
    g_env.as1_alts[0].desc_ifs = &g_env.as1_alt0;
    g_env.as1_alts[1].desc_ifs = &g_env.as1_alt1.desc_ifs;
    g_env.as1_alts[1].desc_ep = &g_env.as1_ep;

    g_env.parser_ifs[0].ifs = &g_env.ifs_arr[0];
    g_env.parser_ifs[0].parser_alt = g_env.ac_alts;
    g_env.parser_ifs[1].ifs = &g_env.ifs_arr[1];
    g_env.parser_ifs[1].parser_alt = g_env.as0_alts;
    g_env.parser_ifs[2].ifs = &g_env.ifs_arr[2];
    g_env.parser_ifs[2].parser_alt = g_env.as1_alts;

    g_env.desc_parser.num_of_ifs = 3;
    g_env.desc_parser.parser_ifs = g_env.parser_ifs;
    g_env.usbh.parser = &g_env.desc_parser;
}

static void on_req_finish(void *uac_ptr, void *param)
{
    (void)uac_ptr;
    (void)param;
    g_env.req_finish_count++;
}

static void test_normal_uac_lifecycle_and_bug_uac4(void)
{
    reset_env();
    void *uac = vk_usbh_uac_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs[0]);
    if (uac == NULL) {
        fprintf(stderr, "FAIL: uac probe returned NULL\n");
        exit(1);
    }
    g_env.evthandler(g_env.active_eda, VSF_EVT_INIT);
    if (g_env.on_new_count != 1) {
        fprintf(stderr, "FAIL: on_new not called\n");
        exit(1);
    }

    vk_usbh_uac_stream_t *s_in = vsf_usbh_uac_get_stream_info(uac, 0);
    vk_usbh_uac_stream_t *s_out = vsf_usbh_uac_get_stream_info(uac, 1);
    if (!s_in->is_in || s_in->sample_rate != 16000 || s_out->is_in || s_out->sample_rate != 48000) {
        fprintf(stderr, "FAIL: parsed stream info mismatch\n");
        exit(1);
    }

    if (vsf_usbh_uac_connect_stream(uac, 0, &g_env.in_stream) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: connect IN stream failed\n");
        exit(1);
    }
    drain_evts();
    if (g_env.last_set_ifs != 1 || g_env.last_set_alt != 1 || !g_env.ep0_crit_held) {
        fprintf(stderr, "FAIL: expected SET_INTERFACE(1, 1)\n");
        exit(1);
    }
    complete_ep0(URB_OK);
    if (g_env.ep0_crit_held || g_env.stream_connect_tx_count != 1) {
        fprintf(stderr, "FAIL: IN stream connect complete mismatch\n");
        exit(1);
    }

    g_env.in_stream_free = 256;
    g_env.in_stream.tx.evthandler(&g_env.in_stream, g_env.in_stream.tx.param, VSF_STREAM_ON_TX);
    drain_evts();
    g_env.in_stream.tx.evthandler(&g_env.in_stream, g_env.in_stream.tx.param, VSF_STREAM_ON_TX);
    drain_evts();
    if (g_env.iso_sub_count != 2) {
        fprintf(stderr, "FAIL: double-buffered ISO IN should submit 2 URBs (iso_sub_count=%d)\n",
            g_env.iso_sub_count);
        exit(1);
    }

    g_env.iso_subs[0].urb_hcd->actual_length = 32;
    g_env.iso_subs[0].complete(g_env.iso_subs[0].param, g_env.iso_subs[0].urb_hcd);
    if (g_env.stream_write_count != 1) {
        fprintf(stderr, "FAIL: ISO IN completion did not write to stream\n");
        exit(1);
    }

    if (vsf_usbh_uac_connect_stream(uac, 1, &g_env.out_stream) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: connect OUT stream failed\n");
        exit(1);
    }
    drain_evts();
    complete_ep0(URB_OK);

    int sub_before_out = g_env.iso_sub_count;
    g_env.out_stream_data = 192;
    g_env.out_stream.rx.evthandler(&g_env.out_stream, g_env.out_stream.rx.param, VSF_STREAM_ON_RX);
    drain_evts();
    if (g_env.iso_sub_count != sub_before_out + 1 || g_env.stream_read_count != 1) {
        fprintf(stderr, "FAIL: OUT ISO frame 1 mismatch\n");
        exit(1);
    }
    g_env.iso_subs[g_env.iso_sub_count - 1].complete(
        g_env.iso_subs[g_env.iso_sub_count - 1].param,
        g_env.iso_subs[g_env.iso_sub_count - 1].urb_hcd);
    if (g_env.iso_sub_count != sub_before_out + 1) {
        fprintf(stderr, "FAIL: OUT ISO with empty stream should not resubmit\n");
        exit(1);
    }

    vsf_usbh_uac_disconnect_stream(uac, 0);
    drain_evts();
    if (g_env.last_set_ifs != 1 || g_env.last_set_alt != 0) {
        fprintf(stderr, "FAIL: expected SET_INTERFACE(1, 0) on stream disconnect\n");
        exit(1);
    }
    complete_ep0(URB_OK);

    struct usb_ctrlrequest_t req = { 0 };
    if (__vsf_usbh_uac_submit_req(uac, NULL, &req, on_req_finish, NULL) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: submit_req failed\n");
        exit(1);
    }
    drain_evts();
    complete_ep0(URB_OK);
    if (g_env.req_finish_count != 1 || g_env.ep0_crit_held) {
        fprintf(stderr, "FAIL: submit_req completion mismatch\n");
        exit(1);
    }

    vk_usbh_uac_drv.disconnect(&g_env.usbh, &g_env.dev, uac);
    if (g_env.uac_alloc_count != g_env.uac_free_count || g_env.urb_alloc_count != g_env.urb_free_count) {
        fprintf(stderr, "FAIL: UAC resource leak uac=%d/%d urb=%d/%d\n",
            g_env.uac_alloc_count, g_env.uac_free_count,
            g_env.urb_alloc_count, g_env.urb_free_count);
        exit(1);
    }
    printf("PASS: test_normal_uac_lifecycle_and_bug_uac4\n");
}

static void test_bug_uac6_req_fail_and_disconnect_crit_leak(void)
{
    reset_env();
    void *uac = vk_usbh_uac_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs[0]);
    g_env.evthandler(g_env.active_eda, VSF_EVT_INIT);

    struct usb_ctrlrequest_t req = { 0 };
    g_env.fail_next_ctrl_msg = true;
    __vsf_usbh_uac_submit_req(uac, NULL, &req, on_req_finish, NULL);
    drain_evts();
    if (g_env.req_finish_count != 1) {
        fprintf(stderr, "FAIL: sync ctrl_msg fail should notify on_finish\n");
        exit(1);
    }
    if (__vsf_usbh_uac_submit_req(uac, NULL, &req, on_req_finish, NULL) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: is_req_pending should clear after sync ctrl_msg fail\n");
        exit(1);
    }
    drain_evts();
    complete_ep0(URB_OK);

    vsf_usbh_uac_connect_stream(uac, 0, &g_env.in_stream);
    drain_evts();
    vk_usbh_uac_drv.disconnect(&g_env.usbh, &g_env.dev, uac);
    if (g_env.ep0_crit_held) {
        fprintf(stderr, "FAIL: disconnect should release held ep0.crit\n");
        exit(1);
    }
    printf("PASS: test_bug_uac6_req_fail_and_disconnect_crit_leak\n");
}

static void repro_bug_uac1_total_len_underflow(void)
{
    reset_env();
    g_env.ac_blob.ac_hdr.wTotalLength = 2;
    void *uac = vk_usbh_uac_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs[0]);
    if (uac != NULL) {
        fprintf(stderr, "FAIL: wTotalLength < sizeof(ac_header) should be rejected\n");
        exit(1);
    }

    reset_env();
    g_env.ac_blob.ac_hdr.wTotalLength = sizeof(g_env.ac_blob) + 64;
    uac = vk_usbh_uac_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs[0]);
    if (uac != NULL) {
        fprintf(stderr, "FAIL: wTotalLength > remaining descriptor buffer should be rejected\n");
        exit(1);
    }
    printf("PASS: repro_bug_uac1_total_len_underflow\n");
}

static void repro_bug_uac2_non_ac_null(void)
{
    reset_env();
    g_env.ac_blob.desc_ifs.bInterfaceSubClass = 0x02;
    if (vk_usbh_uac_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs[0]) != NULL) {
        fprintf(stderr, "FAIL: non-AC subclass should return NULL\n");
        exit(1);
    }
    printf("PASS: repro_bug_uac2_non_ac_null\n");
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-total-len-underflow") == 0) {
        repro_bug_uac1_total_len_underflow();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--repro-non-ac-null") == 0) {
        repro_bug_uac2_non_ac_null();
        return 0;
    }

    test_normal_uac_lifecycle_and_bug_uac4();
    test_bug_uac6_req_fail_and_disconnect_crit_leak();
    repro_bug_uac1_total_len_underflow();
    repro_bug_uac2_non_ac_null();
    printf("ALL UAC DIFF CHECKS PASSED\n");
    return 0;
}
