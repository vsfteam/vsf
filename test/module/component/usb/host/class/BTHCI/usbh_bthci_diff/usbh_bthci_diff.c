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

#include "component/usb/vsf_usb_cfg.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/BTHCI/vsf_usbh_BTHCI.h"

#define MAX_URBS 16

typedef struct {
    bool trap_assert;
    jmp_buf assert_jmp;
    int assert_hits;

    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs;
    vk_usbh_ifs_parser_t parser_ifs;
    vk_usbh_ifs_alt_parser_t parser_alt;
    vk_usbh_dev_parser_t desc_parser;
    struct usb_device_desc_t desc_device;
    struct usb_interface_desc_t desc_ifs;
    uint8_t desc_eps_raw[5 * USB_DT_ENDPOINT_SIZE];

    vk_usbh_hcd_urb_t ep0_urb_a;
    vk_usbh_hcd_urb_t ep0_urb_b;
    vk_usbh_hcd_urb_t *cur_msg;

    vsf_eda_t *active_eda;
    vsf_eda_evthandler_t evthandler;
    void (*on_terminate)(vsf_eda_t *);

    bool ep0_crit_held;
    bool fail_next_alloc_urb;
    bool fail_next_submit_urb;
    bool fail_next_ctrl_msg;
    bool realloc_ep0_on_next_ctrl;

    int set_ifs_count;
    int ctrl_msg_count;
    int submit_urb_count;
    int remove_ifs_count;
    int on_new_count;
    int on_del_count;
    int on_packet_count;
    uint8_t last_pkt_type;
    uint16_t last_pkt_size;

    vk_usbh_hcd_urb_t *submitted_urbs[MAX_URBS];
    int submitted_urb_count;

    int bthci_alloc_count;
    int bthci_free_count;
    int urb_alloc_count;
    int urb_free_count;
    int ep0_unlink_count;
    int ep0_clear_complete_count;
} mock_env_t;

static mock_env_t g_env;

void usbh_bthci_diff_assert_fail(const char *expr, const char *file, int line)
{
    g_env.assert_hits++;
    if (g_env.trap_assert) {
        longjmp(g_env.assert_jmp, 1);
    }
    fprintf(stderr, "ASSERT FAIL: %s at %s:%d\n", expr, file, line);
    abort();
}

void * usbh_bthci_diff_malloc(uint_fast32_t size)
{
    g_env.bthci_alloc_count++;
    return malloc(size);
}

void usbh_bthci_diff_free(void *buffer)
{
    if (buffer != NULL) {
        g_env.bthci_free_count++;
    }
    free(buffer);
}

void vsf_usbh_bthci_on_new(void *dev, vk_usbh_dev_id_t *id)
{
    (void)dev;
    (void)id;
    g_env.on_new_count++;
}

void vsf_usbh_bthci_on_del(void *dev)
{
    (void)dev;
    g_env.on_del_count++;
}

void vsf_usbh_bthci_on_packet(void *dev, uint8_t type, uint8_t *packet, uint16_t size)
{
    (void)dev;
    (void)packet;
    g_env.on_packet_count++;
    g_env.last_pkt_type = type;
    g_env.last_pkt_size = size;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    (void)pthis;
    (void)timeout;
    if (g_env.ep0_crit_held) {
        return VSF_ERR_NOT_READY;
    }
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

void * vsf_eda_get_cur_msg(void)
{
    return g_env.cur_msg;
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
    if (g_env.fail_next_alloc_urb) {
        g_env.fail_next_alloc_urb = false;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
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

void vk_usbh_unlink_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    if (urb == &g_env.dev.ep0.urb && g_env.ep0_crit_held) {
        g_env.ep0_unlink_count++;
    }
}

void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param)
{
    if (urb == &g_env.dev.ep0.urb && complete == NULL && param == NULL && g_env.ep0_crit_held) {
        g_env.ep0_clear_complete_count++;
    }
    if (urb->urb_hcd != NULL) {
        urb->urb_hcd->complete = complete;
        urb->urb_hcd->param = param;
    }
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
    if (urb->urb_hcd->buffer != NULL) {
        free(urb->urb_hcd->buffer);
        urb->urb_hcd->buffer = NULL;
    }
    void *buf = calloc(1, size > 0 ? size : 1);
    urb->urb_hcd->buffer = buf;
    urb->urb_hcd->transfer_length = size;
    return buf;
}

void * vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->buffer;
}

int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->status;
}

uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->actual_length;
}

vsf_err_t vk_usbh_set_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ifs, uint_fast8_t alternate)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    (void)alternate;
    g_env.set_ifs_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_submit_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    g_env.submit_urb_count++;
    if (g_env.fail_next_submit_urb) {
        g_env.fail_next_submit_urb = false;
        return VSF_ERR_FAIL;
    }
    if (g_env.submitted_urb_count < MAX_URBS) {
        g_env.submitted_urbs[g_env.submitted_urb_count++] = urb->urb_hcd;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t flags, vsf_eda_t *eda)
{
    (void)flags;
    (void)eda;
    return vk_usbh_submit_urb(usbh, urb);
}

vsf_err_t vk_usbh_control_msg_ex(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
        struct usb_ctrlrequest_t *req, uint_fast16_t flags, vsf_eda_t *eda)
{
    (void)usbh;
    (void)req;
    (void)flags;
    (void)eda;
    g_env.ctrl_msg_count++;
    if (g_env.fail_next_ctrl_msg) {
        g_env.fail_next_ctrl_msg = false;
        return VSF_ERR_FAIL;
    }
    if (g_env.realloc_ep0_on_next_ctrl) {
        g_env.realloc_ep0_on_next_ctrl = false;
        g_env.ep0_urb_b.buffer = dev->ep0.urb.urb_hcd->buffer;
        g_env.ep0_urb_b.transfer_length = dev->ep0.urb.urb_hcd->transfer_length;
        dev->ep0.urb.urb_hcd->buffer = NULL;
        dev->ep0.urb.urb_hcd = &g_env.ep0_urb_b;
    }
    return VSF_ERR_NONE;
}

void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    g_env.remove_ifs_count++;
}

static void free_ep0_buffers(void)
{
    if (g_env.ep0_urb_a.buffer != NULL) {
        free(g_env.ep0_urb_a.buffer);
        g_env.ep0_urb_a.buffer = NULL;
    }
    if (g_env.ep0_urb_b.buffer != NULL) {
        free(g_env.ep0_urb_b.buffer);
        g_env.ep0_urb_b.buffer = NULL;
    }
}

static void reset_env(uint8_t iso_attr)
{
    free_ep0_buffers();
    memset(&g_env, 0, sizeof(g_env));

    g_env.dev.ep0.urb.urb_hcd = &g_env.ep0_urb_a;
    g_env.desc_device.idVendor = 0x0A5C;
    g_env.desc_device.idProduct = 0x21E8;
    g_env.desc_parser.desc_device = &g_env.desc_device;
    g_env.usbh.parser = &g_env.desc_parser;

    g_env.desc_ifs.bLength = USB_DT_INTERFACE_SIZE;
    g_env.desc_ifs.bDescriptorType = USB_DT_INTERFACE;
    g_env.desc_ifs.bInterfaceNumber = 0;
    g_env.desc_ifs.bNumEndpoints = 5;

    struct usb_endpoint_desc_t eps[5];
    memset(eps, 0, sizeof(eps));
    eps[0].bLength = USB_DT_ENDPOINT_SIZE;
    eps[0].bEndpointAddress = USB_DIR_IN | 1;
    eps[0].bmAttributes = USB_ENDPOINT_XFER_INT;
    eps[0].wMaxPacketSize = 16;

    eps[1].bLength = USB_DT_ENDPOINT_SIZE;
    eps[1].bEndpointAddress = USB_DIR_IN | 2;
    eps[1].bmAttributes = USB_ENDPOINT_XFER_BULK;
    eps[1].wMaxPacketSize = 64;

    eps[2].bLength = USB_DT_ENDPOINT_SIZE;
    eps[2].bEndpointAddress = USB_DIR_OUT | 2;
    eps[2].bmAttributes = USB_ENDPOINT_XFER_BULK;
    eps[2].wMaxPacketSize = 64;

    eps[3].bLength = USB_DT_ENDPOINT_SIZE;
    eps[3].bEndpointAddress = USB_DIR_IN | 3;
    eps[3].bmAttributes = iso_attr;
    eps[3].wMaxPacketSize = 48;

    eps[4].bLength = USB_DT_ENDPOINT_SIZE;
    eps[4].bEndpointAddress = USB_DIR_OUT | 3;
    eps[4].bmAttributes = iso_attr;
    eps[4].wMaxPacketSize = 48;

    for (int i = 0; i < 5; i++) {
        memcpy(g_env.desc_eps_raw + i * USB_DT_ENDPOINT_SIZE, &eps[i], USB_DT_ENDPOINT_SIZE);
    }

    g_env.parser_alt.desc_ifs = &g_env.desc_ifs;
    g_env.parser_alt.desc_ep = (struct usb_endpoint_desc_t *)g_env.desc_eps_raw;
    g_env.parser_ifs.ifs = &g_env.ifs;
    g_env.parser_ifs.parser_alt = &g_env.parser_alt;
}

static void * probe_and_ready(void)
{
    reset_env(USB_ENDPOINT_XFER_ISOC);
    void *bthci = vk_usbh_bthci_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    if (bthci == NULL) {
        fprintf(stderr, "FAIL: bthci probe returned NULL\n");
        exit(1);
    }
    g_env.evthandler(g_env.active_eda, VSF_EVT_INIT);
    if (!g_env.ep0_crit_held || g_env.set_ifs_count != 1) {
        fprintf(stderr, "FAIL: init did not claim ep0 or call set_interface\n");
        exit(1);
    }
    g_env.dev.ep0.urb.urb_hcd->status = URB_OK;
    g_env.cur_msg = g_env.dev.ep0.urb.urb_hcd;
    g_env.evthandler(g_env.active_eda, VSF_EVT_MESSAGE);
    if (g_env.ep0_crit_held || g_env.on_new_count != 1 || g_env.submitted_urb_count != 4) {
        fprintf(stderr, "FAIL: init complete mismatch crit=%d on_new=%d submitted=%d\n",
            (int)g_env.ep0_crit_held, g_env.on_new_count, g_env.submitted_urb_count);
        exit(1);
    }
    return bthci;
}

static void test_normal_lifecycle_and_double_buffer(void)
{
    void *bthci = probe_and_ready();
    uint8_t payload[8] = {1, 2, 3, 4, 5, 6, 7, 8};

    if (!vk_usbh_bthci_can_send(bthci, 1)) {
        fprintf(stderr, "FAIL: cmd should be sendable\n");
        exit(1);
    }
    g_env.realloc_ep0_on_next_ctrl = true;
    if (vk_usbh_bthci_send(bthci, 1, payload, 4) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: cmd send failed\n");
        exit(1);
    }
    if (vk_usbh_bthci_can_send(bthci, 1) ||
        vk_usbh_bthci_send(bthci, 1, payload, 4) != VSF_ERR_NOT_AVAILABLE) {
        fprintf(stderr, "FAIL: concurrent cmd should be rejected\n");
        exit(1);
    }

    g_env.dev.ep0.urb.urb_hcd->status = URB_OK;
    g_env.dev.ep0.urb.urb_hcd->actual_length = 4;
    g_env.cur_msg = g_env.dev.ep0.urb.urb_hcd;
    g_env.evthandler(g_env.active_eda, VSF_EVT_MESSAGE);
    if (g_env.ep0_crit_held || !vk_usbh_bthci_can_send(bthci, 1) || g_env.last_pkt_type != (1 | 0x80)) {
        fprintf(stderr, "FAIL: stale ep0 cmd completion did not recover cleanly\n");
        exit(1);
    }

    int before_sub = g_env.submitted_urb_count;
    if (vk_usbh_bthci_send(bthci, 2, payload, 8) != VSF_ERR_NONE ||
        vk_usbh_bthci_send(bthci, 2, payload, 8) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: double-buffered ACL OUT sends failed\n");
        exit(1);
    }
    if (vk_usbh_bthci_can_send(bthci, 2) ||
        vk_usbh_bthci_send(bthci, 2, payload, 8) != VSF_ERR_NOT_AVAILABLE) {
        fprintf(stderr, "FAIL: 3rd ACL OUT should be rejected when both slots busy\n");
        exit(1);
    }
    for (int i = 0; i < 2; i++) {
        vk_usbh_hcd_urb_t *u = g_env.submitted_urbs[before_sub + i];
        u->status = URB_OK;
        u->actual_length = 8;
        g_env.cur_msg = u;
        g_env.evthandler(g_env.active_eda, VSF_EVT_MESSAGE);
    }
    if (!vk_usbh_bthci_can_send(bthci, 2)) {
        fprintf(stderr, "FAIL: ACL OUT should be available after completion\n");
        exit(1);
    }

    vk_usbh_hcd_urb_t *evt_u = g_env.submitted_urbs[0];
    evt_u->status = URB_OK;
    evt_u->actual_length = 6;
    g_env.cur_msg = evt_u;
    g_env.evthandler(g_env.active_eda, VSF_EVT_MESSAGE);
    if (g_env.last_pkt_type != 4 || g_env.last_pkt_size != 6) {
        fprintf(stderr, "FAIL: EVT IN packet callback mismatch\n");
        exit(1);
    }

    vk_usbh_bthci_drv.disconnect(&g_env.usbh, &g_env.dev, bthci);
    if (g_env.on_del_count != 1 || g_env.bthci_alloc_count != g_env.bthci_free_count ||
        g_env.urb_alloc_count != g_env.urb_free_count) {
        fprintf(stderr, "FAIL: disconnect cleanup mismatch alloc=%d/%d urb=%d/%d\n",
            g_env.bthci_alloc_count, g_env.bthci_free_count,
            g_env.urb_alloc_count, g_env.urb_free_count);
        exit(1);
    }
    free_ep0_buffers();
    printf("PASS: test_normal_lifecycle_and_double_buffer\n");
}

static void test_bug_bthci2_send_fail_leaks(void)
{
    void *bthci = probe_and_ready();
    uint8_t payload[4] = {1, 2, 3, 4};

    g_env.fail_next_ctrl_msg = true;
    vsf_err_t err = vk_usbh_bthci_send(bthci, 1, payload, 4);
    if (err == VSF_ERR_NONE || g_env.ep0_crit_held || !vk_usbh_bthci_can_send(bthci, 1)) {
        fprintf(stderr, "FAIL: CMD submit fail should release ep0.crit and busy\n");
        exit(1);
    }

    g_env.fail_next_submit_urb = true;
    err = vk_usbh_bthci_send(bthci, 2, payload, 4);
    if (err == VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: expected ACL submit error\n");
        exit(1);
    }
    if (vk_usbh_bthci_send(bthci, 2, payload, 4) != VSF_ERR_NONE ||
        vk_usbh_bthci_send(bthci, 2, payload, 4) != VSF_ERR_NONE ||
        vk_usbh_bthci_can_send(bthci, 2)) {
        fprintf(stderr, "FAIL: ACL OCB slot0 should be rolled back after submit fail\n");
        exit(1);
    }

    if (vk_usbh_bthci_send(bthci, 1, payload, 4) != VSF_ERR_NONE || !g_env.ep0_crit_held) {
        fprintf(stderr, "FAIL: expected in-flight CMD to hold ep0.crit\n");
        exit(1);
    }

    vk_usbh_bthci_drv.disconnect(&g_env.usbh, &g_env.dev, bthci);
    if (g_env.ep0_crit_held || g_env.ep0_unlink_count == 0 || g_env.ep0_clear_complete_count == 0) {
        fprintf(stderr, "FAIL: disconnect should cancel ep0 urb and clear complete before releasing ep0.crit\n");
        exit(1);
    }
    free_ep0_buffers();
    printf("PASS: test_bug_bthci2_send_fail_leaks\n");
}

static void test_bug_bthci4_and_5(void)
{
    reset_env(0x05);
    void *bthci = vk_usbh_bthci_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs);
    if (bthci == NULL) {
        fprintf(stderr, "FAIL: probe with 0x05 ISO attr failed unexpectedly\n");
        exit(1);
    }
    if (!vk_usbh_bthci_can_send(bthci, 3)) {
        fprintf(stderr, "FAIL: masked bmAttributes=0x05 should recognize SCO endpoint\n");
        exit(1);
    }
    g_env.evthandler(g_env.active_eda, VSF_EVT_INIT);
    g_env.fail_next_alloc_urb = true;
    g_env.dev.ep0.urb.urb_hcd->status = URB_OK;
    g_env.cur_msg = g_env.dev.ep0.urb.urb_hcd;
    g_env.evthandler(g_env.active_eda, VSF_EVT_MESSAGE);
    if (g_env.on_new_count != 0 || g_env.remove_ifs_count != 1) {
        fprintf(stderr, "FAIL: event_icb alloc fail should remove interface (on_new=%d remove_ifs=%d)\n",
            g_env.on_new_count, g_env.remove_ifs_count);
        exit(1);
    }
    vk_usbh_bthci_drv.disconnect(&g_env.usbh, &g_env.dev, bthci);
    free_ep0_buffers();
    printf("PASS: test_bug_bthci4_and_5\n");
}

static void repro_bug_bthci1_probe_null_dev(void)
{
    reset_env(USB_ENDPOINT_XFER_ISOC);
    g_env.desc_eps_raw[0] = 0;
    if (vk_usbh_bthci_drv.probe(&g_env.usbh, &g_env.dev, &g_env.parser_ifs) != NULL) {
        fprintf(stderr, "FAIL: malformed endpoint descriptor should fail probe\n");
        exit(1);
    }
    if (g_env.bthci_alloc_count != g_env.bthci_free_count) {
        fprintf(stderr, "FAIL: probe fail leaked bthci\n");
        exit(1);
    }
    printf("PASS: repro_bug_bthci1_probe_null_dev\n");
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-probe-null-dev") == 0) {
        repro_bug_bthci1_probe_null_dev();
        return 0;
    }

    test_normal_lifecycle_and_double_buffer();
    test_bug_bthci2_send_fail_leaks();
    test_bug_bthci4_and_5();
    repro_bug_bthci1_probe_null_dev();
    printf("ALL BTHCI DIFF CHECKS PASSED\n");
    return 0;
}
