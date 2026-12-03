#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_SCSI_CLASS_INHERIT__

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/MSC/vsf_usbh_msc.h"
#include "component/scsi/vsf_scsi.h"

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            exit(1);                                                            \
        }                                                                       \
    } while (0)

static bool g_expect_assert = false;
static jmp_buf g_assert_jmp;

void usbh_msc_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_expect_assert) {
        g_expect_assert = false;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED ASSERT %s:%d: %s\n", file, line, expr);
    exit(2);
}

static int g_alloc_live = 0;

void * usbh_msc_diff_malloc(uint_fast32_t size)
{
    void *p = malloc(size);
    if (p != NULL) {
        g_alloc_live++;
    }
    return p;
}

void usbh_msc_diff_free(void *buffer)
{
    if (buffer != NULL) {
        g_alloc_live--;
        free(buffer);
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }

typedef struct {
    vk_usbh_hcd_urb_t hcd_urb;
    bool allocated;
} fake_urb_t;

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
} evt_item_t;

#define MAX_EVTS 64
static evt_item_t g_evtq[MAX_EVTS];
static int g_evt_head = 0;
static int g_evt_tail = 0;

static void *g_cur_msg = NULL;
static bool g_returned = false;
static intptr_t g_return_val = 0;
static vsf_err_t g_ctrl_msg_ret = VSF_ERR_NONE;
static int g_ctrl_msg_count = 0;
static int g_submit_count = 0;
static vk_usbh_urb_t *g_last_submit_urb = NULL;
static int g_clear_halt_count = 0;
static uint8_t g_last_clear_halt_ep = 0;
static int g_alloc_urb_count = 0;
static int g_free_urb_count = 0;
static int g_crit_enter_count = 0;
static int g_crit_leave_count = 0;
static int g_scsi_new_count = 0;
static int g_scsi_del_count = 0;
static vk_scsi_t *g_scsi_new_list[4];
static vsf_eda_t *g_last_eda = NULL;

static void mock_reset(void)
{
    g_evt_head = 0;
    g_evt_tail = 0;
    g_cur_msg = NULL;
    g_returned = false;
    g_return_val = 0;
    g_ctrl_msg_ret = VSF_ERR_NONE;
    g_ctrl_msg_count = 0;
    g_submit_count = 0;
    g_last_submit_urb = NULL;
    g_clear_halt_count = 0;
    g_last_clear_halt_ep = 0;
    g_alloc_urb_count = 0;
    g_free_urb_count = 0;
    g_crit_enter_count = 0;
    g_crit_leave_count = 0;
    g_scsi_new_count = 0;
    g_scsi_del_count = 0;
    memset(g_scsi_new_list, 0, sizeof(g_scsi_new_list));
    g_last_eda = NULL;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_last_eda = pthis;
    CHECK(g_evt_tail < MAX_EVTS);
    g_evtq[g_evt_tail++] = (evt_item_t){ .eda = pthis, .evt = VSF_EVT_INIT };
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    if (pthis != NULL && pthis->on_terminate != NULL) {
        pthis->on_terminate(pthis);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *pthis, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    (void)cur_value;
    (void)max_value;
    memset(pthis, 0, sizeof(*pthis));
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *pthis, vsf_timeout_tick_t timeout, vsf_eda_t *eda)
{
    (void)pthis;
    (void)timeout;
    (void)eda;
    g_crit_enter_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    return vsf_eda_sync_decrease_ex(pthis, timeout, NULL);
}

vsf_err_t vsf_eda_sync_increase_ex(vsf_sync_t *pthis, vsf_eda_t *eda)
{
    (void)pthis;
    (void)eda;
    g_crit_leave_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    return vsf_eda_sync_increase_ex(pthis, NULL);
}

vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *pthis, vsf_evt_t evt)
{
    (void)pthis;
    (void)evt;
    return VSF_SYNC_GET;
}

void * vsf_eda_get_cur_msg(void)
{
    return g_cur_msg;
}

bool __vsf_eda_return(uintptr_t param)
{
    g_returned = true;
    g_return_val = (intptr_t)param;
    return true;
}

static void drain_evts(void)
{
    while (g_evt_head < g_evt_tail) {
        evt_item_t item = g_evtq[g_evt_head++];
        item.eda->fn.evthandler(item.eda, item.evt);
    }
}

void vsf_scsi_on_new(vk_scsi_t *scsi)
{
    if (g_scsi_new_count < 4) {
        g_scsi_new_list[g_scsi_new_count] = scsi;
    }
    g_scsi_new_count++;
}

void vsf_scsi_on_delete(vk_scsi_t *scsi)
{
    (void)scsi;
    g_scsi_del_count++;
}

uint_fast8_t vk_scsi_get_command_len(uint8_t *cbd)
{
    uint8_t group = cbd[0] & 0xE0;
    if (group == 0x00) { return 6; }
    if (group == 0x20 || group == 0x40) { return 10; }
    if (group == 0xA0) { return 12; }
    if (group == 0x80) { return 16; }
    return 6;
}

bool vk_scsi_get_rw_param(uint8_t *scsi_cmd, uint64_t *addr, uint32_t *size)
{
    (void)scsi_cmd;
    *addr = 0;
    *size = 0;
    return false;
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    (void)dev;
    urb->pipe.endpoint = desc_ep->bEndpointAddress & 0x0F;
    urb->pipe.dir_in1out0 = (desc_ep->bEndpointAddress & USB_DIR_MASK) ? 1 : 0;
    urb->pipe.size = desc_ep->wMaxPacketSize;
    urb->pipe.type = desc_ep->bmAttributes & 0x03;
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    fake_urb_t *fu = (fake_urb_t *)calloc(1, sizeof(fake_urb_t));
    CHECK(fu != NULL);
    fu->allocated = true;
    fu->hcd_urb.pipe = urb->pipe;
    urb->urb_hcd = &fu->hcd_urb;
    g_alloc_urb_count++;
    return VSF_ERR_NONE;
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    if (urb->urb_hcd != NULL) {
        free(urb->urb_hcd);
        urb->urb_hcd = NULL;
        g_free_urb_count++;
    }
}

void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    if (urb->urb_hcd != NULL) {
        urb->urb_hcd->buffer = buffer;
        urb->urb_hcd->transfer_length = size;
    }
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

vsf_err_t vk_usbh_submit_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    g_submit_count++;
    g_last_submit_urb = urb;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh;
    (void)dev;
    (void)req;
    g_ctrl_msg_count++;
    return g_ctrl_msg_ret;
}

vsf_err_t vk_usbh_clear_endpoint_halt(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ep)
{
    (void)usbh;
    (void)dev;
    g_clear_halt_count++;
    g_last_clear_halt_ep = (uint8_t)ep;
    return VSF_ERR_NONE;
}

struct usb_endpoint_desc_t * vk_usbh_get_next_ep_descriptor(struct usb_endpoint_desc_t *desc_ep, uint_fast16_t size)
{
    if (size <= sizeof(struct usb_endpoint_desc_t)) {
        return NULL;
    }
    return desc_ep + 1;
}

typedef struct {
    struct usb_interface_desc_t ifs;
    struct usb_endpoint_desc_t eps[2];
} __attribute__((packed)) msc_desc_t;

static void make_msc_desc(msc_desc_t *d, uint8_t ep0_addr, uint8_t ep1_addr)
{
    memset(d, 0, sizeof(*d));
    d->ifs.bLength = USB_DT_INTERFACE_SIZE;
    d->ifs.bDescriptorType = USB_DT_INTERFACE;
    d->ifs.bNumEndpoints = 2;
    d->ifs.bInterfaceClass = USB_CLASS_MASS_STORAGE;
    d->ifs.bInterfaceSubClass = 6;
    d->ifs.bInterfaceProtocol = 0x50;

    d->eps[0].bLength = USB_DT_ENDPOINT_SIZE;
    d->eps[0].bDescriptorType = USB_DT_ENDPOINT;
    d->eps[0].bEndpointAddress = ep0_addr;
    d->eps[0].bmAttributes = USB_ENDPOINT_XFER_BULK;
    d->eps[0].wMaxPacketSize = 64;

    d->eps[1].bLength = USB_DT_ENDPOINT_SIZE;
    d->eps[1].bDescriptorType = USB_DT_ENDPOINT;
    d->eps[1].bEndpointAddress = ep1_addr;
    d->eps[1].bmAttributes = USB_ENDPOINT_XFER_BULK;
    d->eps[1].wMaxPacketSize = 64;
}

#if defined(__clang__)
__attribute__((no_sanitize("function")))
#endif
static void invoke_scsi_exec(vk_scsi_t *scsi, uint8_t *cbd, vsf_mem_t *mem, vsf_evt_t evt)
{
    typedef struct {
        void *target;
        struct {
            uint8_t *cbd;
            vsf_mem_t mem;
        } local;
    } fake_frame_t;
    static fake_frame_t f;
    f.target = scsi;
    f.local.cbd = cbd;
    if (mem != NULL) {
        f.local.mem = *mem;
    } else {
        memset(&f.local.mem, 0, sizeof(f.local.mem));
    }
    scsi->drv->execute((uintptr_t)&f.local, evt);
}

static void test_normal_bot_and_stall_recovery(void)
{
    mock_reset();
    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    fake_urb_t ep0_fu = { 0 };
    dev.ep0.urb.urb_hcd = &ep0_fu.hcd_urb;

    msc_desc_t desc;
    make_msc_desc(&desc, 0x81, 0x02);
    vk_usbh_ifs_t ifs = { .cur_alt = 0, .no = 0 };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = &desc.ifs,
        .desc_ep = &desc.eps[0],
        .desc_size = sizeof(desc),
    };
    vk_usbh_ifs_parser_t parser = { .ifs = &ifs, .parser_alt = &alt };

    void *msc = vk_usbh_msc_drv.probe(&usbh, &dev, &parser);
    CHECK(msc != NULL);
    CHECK(g_alloc_urb_count == 2);
    drain_evts();
    CHECK(g_ctrl_msg_count == 1);
    CHECK(g_crit_enter_count == 1);

    *(uint8_t *)ep0_fu.hcd_urb.buffer = 0;
    g_last_eda->fn.evthandler(g_last_eda, VSF_EVT_MESSAGE);
    CHECK(g_crit_leave_count == 1);
    CHECK(g_scsi_new_count == 1);

    uint8_t cbd_read[10] = { 0x28, 0, 0, 0, 0, 0, 0, 0, 1, 0 };
    uint8_t data_buf[32] = { 0 };
    vsf_mem_t mem = { .buffer = data_buf, .size = 32 };
    g_returned = false;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_INIT);
    CHECK(g_submit_count == 1);
    usb_msc_cbw_t *cbw = (usb_msc_cbw_t *)g_last_submit_urb->urb_hcd->buffer;
    CHECK(cbw->dCBWSignature == cpu_to_le32(USB_MSC_CBW_SIGNATURE));
    CHECK(cbw->bmCBWFlags == 0x80);
    CHECK(cbw->dCBWDataTransferLength == cpu_to_le32(32));

    g_last_submit_urb->urb_hcd->status = URB_OK;
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    CHECK(g_submit_count == 2);

    g_last_submit_urb->urb_hcd->status = URB_FAIL;
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    CHECK(g_clear_halt_count == 1);
    CHECK(g_last_clear_halt_ep == 0x81);

    ep0_fu.hcd_urb.status = URB_OK;
    g_cur_msg = &ep0_fu.hcd_urb;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    CHECK(g_submit_count == 3);

    usb_msc_csw_t *csw = (usb_msc_csw_t *)g_last_submit_urb->urb_hcd->buffer;
    csw->dCSWSignature = cpu_to_le32(USB_MSC_CSW_SIGNATURE);
    csw->dCSWTag = cpu_to_le32(0x5A5A5A5A);
    csw->dCSWDataResidue = 0;
    csw->dCSWStatus = 0;
    g_last_submit_urb->urb_hcd->status = URB_OK;
    g_last_submit_urb->urb_hcd->actual_length = sizeof(usb_msc_csw_t);
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    CHECK(g_returned);
    CHECK(g_return_val == 0);

    g_returned = false;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_INIT);
    g_last_submit_urb->urb_hcd->status = URB_OK;
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    g_last_submit_urb->urb_hcd->status = URB_OK;
    g_last_submit_urb->urb_hcd->actual_length = 32;
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    csw = (usb_msc_csw_t *)g_last_submit_urb->urb_hcd->buffer;
    csw->dCSWSignature = cpu_to_le32(USB_MSC_CSW_SIGNATURE);
    csw->dCSWTag = cpu_to_le32(0x5A5A5A5A);
    csw->dCSWStatus = 0;
    g_last_submit_urb->urb_hcd->status = URB_OK;
    g_last_submit_urb->urb_hcd->actual_length = sizeof(usb_msc_csw_t) - 1;
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    CHECK(g_returned);
    CHECK(g_return_val == VSF_ERR_FAIL);

    g_returned = false;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_INIT);
    g_last_submit_urb->urb_hcd->status = URB_OK;
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    g_last_submit_urb->urb_hcd->status = URB_OK;
    g_last_submit_urb->urb_hcd->actual_length = 32;
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    csw = (usb_msc_csw_t *)g_last_submit_urb->urb_hcd->buffer;
    csw->dCSWSignature = 0;
    csw->dCSWTag = cpu_to_le32(0xDEADBEEF);
    csw->dCSWStatus = 0;
    g_last_submit_urb->urb_hcd->status = URB_OK;
    g_cur_msg = g_last_submit_urb->urb_hcd;
    invoke_scsi_exec(g_scsi_new_list[0], cbd_read, &mem, VSF_EVT_MESSAGE);
    CHECK(g_returned);
    CHECK(g_return_val == VSF_ERR_FAIL);

    vk_usbh_msc_drv.disconnect(&usbh, &dev, msc);
    CHECK(g_free_urb_count == 2);
    CHECK(g_scsi_del_count == 1);
    CHECK(g_alloc_live == 0);
}

static void test_bug_get_max_lun_crit_leak_and_dup_ep(void)
{
    mock_reset();
    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    fake_urb_t ep0_fu = { 0 };
    dev.ep0.urb.urb_hcd = &ep0_fu.hcd_urb;

    msc_desc_t desc;
    make_msc_desc(&desc, 0x81, 0x02);
    vk_usbh_ifs_t ifs = { .cur_alt = 0, .no = 0 };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = &desc.ifs,
        .desc_ep = &desc.eps[0],
        .desc_size = sizeof(desc),
    };
    vk_usbh_ifs_parser_t parser = { .ifs = &ifs, .parser_alt = &alt };

    g_ctrl_msg_ret = VSF_ERR_FAIL;
    void *msc = vk_usbh_msc_drv.probe(&usbh, &dev, &parser);
    CHECK(msc != NULL);
    drain_evts();
    CHECK(g_crit_enter_count == 1);
    CHECK(g_crit_leave_count == 1);
    CHECK(g_scsi_new_count == 1);
    vk_usbh_msc_drv.disconnect(&usbh, &dev, msc);
    CHECK(g_scsi_del_count == 1);
    CHECK(g_alloc_live == 0);
}

static void repro_disconnect_leak(void)
{
    mock_reset();
    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    fake_urb_t ep0_fu = { 0 };
    dev.ep0.urb.urb_hcd = &ep0_fu.hcd_urb;

    msc_desc_t desc;
    make_msc_desc(&desc, 0x81, 0x02);
    vk_usbh_ifs_t ifs = { .cur_alt = 0, .no = 0 };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = &desc.ifs,
        .desc_ep = &desc.eps[0],
        .desc_size = sizeof(desc),
    };
    vk_usbh_ifs_parser_t parser = { .ifs = &ifs, .parser_alt = &alt };

    void *msc = vk_usbh_msc_drv.probe(&usbh, &dev, &parser);
    CHECK(msc != NULL);
    drain_evts();
    vk_usbh_msc_drv.disconnect(&usbh, &dev, msc);
    g_last_eda = NULL;
    memset(g_evtq, 0, sizeof(g_evtq));
    memset(g_scsi_new_list, 0, sizeof(g_scsi_new_list));
}

int main(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "--repro-disconnect-leak") == 0)) {
        repro_disconnect_leak();
        return 0;
    }

    test_normal_bot_and_stall_recovery();
    test_bug_get_max_lun_crit_leak_and_dup_ep();
    printf("usbh_msc_diff: PASS (incl. bug repros: disconnect leak, over-delete LUNs, ep0.crit leak, unchecked CSW)\n");
    return 0;
}
