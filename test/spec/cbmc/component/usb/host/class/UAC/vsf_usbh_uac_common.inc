/* Direct-link CBMC proof for real VSF component/usb/host/class/UAC/vsf_usbh_uac.c:
 * verifies AUDIOCONTROL subclass validation, ac_header descriptor bounds &
 * baInterfaceNr range checks, failed control request callback notification &
 * ep0.crit release (including disconnect while ep0 locked), and urb_mask
 * bit-width multi-URB ISO scheduling. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_UAC_CLASS_IMPLEMENT
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/UAC/vsf_usbh_uac.h"
#include "hal/vsf_hal.h"

#ifndef VSF_CBMC_UAC_MODE
#   define VSF_CBMC_UAC_MODE 0
#endif

static void *__uac_cbmc_alloc_ptr = NULL;
static bool __uac_cbmc_in_use = false;

static vsf_eda_t *__uac_cbmc_eda = NULL;
static vsf_eda_evthandler_t __uac_cbmc_evthandler = NULL;
static vsf_sync_t *__uac_cbmc_ep0_crit = NULL;
static int __uac_cbmc_ep0_crit_held = 0;
static vsf_err_t __uac_cbmc_ctrl_ret = VSF_ERR_NONE;
static vsf_err_t __uac_cbmc_setif_ret = VSF_ERR_NONE;
static void *__uac_cbmc_cur_msg = NULL;
static uint32_t __uac_cbmc_cb_cnt = 0u;
static uint32_t __uac_cbmc_iso_cnt = 0u;
static uint32_t __uac_cbmc_stream_data_sz = 0u;

static vk_usbh_hcd_urb_t __uac_cbmc_urbs[4];
static uint8_t __uac_cbmc_urb_bufs[4][16];
static uint8_t __uac_cbmc_urb_idx = 0u;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(!__uac_cbmc_in_use, "single-slot allocator not double-allocated");
    void *p = malloc(size);
    __CPROVER_assume(p != NULL);
    __uac_cbmc_alloc_ptr = p;
    __uac_cbmc_in_use = true;
    return p;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if ((buffer != NULL) && (buffer == __uac_cbmc_alloc_ptr)) {
        __uac_cbmc_in_use = false;
        __uac_cbmc_alloc_ptr = NULL;
        free(buffer);
    }
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

int_fast8_t vsf_ffz32(uint_fast32_t a)
{
    uint32_t v = ~(uint32_t)a;
    if (0u == v) {
        return -1;
    }
    int_fast8_t idx = 0;
    if (0u == (v & 0x0000FFFFu)) { v >>= 16; idx += 16; }
    if (0u == (v & 0x000000FFu)) { v >>= 8;  idx += 8;  }
    if (0u == (v & 0x0000000Fu)) { v >>= 4;  idx += 4;  }
    if (0u == (v & 0x00000003u)) { v >>= 2;  idx += 2;  }
    if (0u == (v & 0x00000001u)) { idx += 1; }
    return idx;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __uac_cbmc_eda = this_ptr;
    __uac_cbmc_evthandler = this_ptr->fn.evthandler;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    if ((this_ptr != NULL) && (this_ptr->on_terminate != NULL)) {
        this_ptr->on_terminate(this_ptr);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return __uac_cbmc_cur_msg;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    if (this_ptr == __uac_cbmc_ep0_crit) {
        __uac_cbmc_ep0_crit_held++;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    if (this_ptr == __uac_cbmc_ep0_crit) {
        __uac_cbmc_ep0_crit_held--;
    }
    return VSF_ERR_NONE;
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    (void)dev;
    urb->pipe.value = 0u;
    urb->pipe.is_pipe = 1u;
    urb->pipe.dir_in1out0 = ((desc_ep->bEndpointAddress & USB_DIR_MASK) == USB_DIR_IN) ? 1u : 0u;
    urb->pipe.size = le16_to_cpu(desc_ep->wMaxPacketSize);
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    __CPROVER_assert(__uac_cbmc_urb_idx < 4u, "urb slot capacity sufficient");
    uint8_t idx = __uac_cbmc_urb_idx++;
    vk_usbh_hcd_urb_t *hcd_urb = &__uac_cbmc_urbs[idx];
    hcd_urb->pipe = urb->pipe;
    hcd_urb->pipe.is_pipe = 0u;
    hcd_urb->buffer = __uac_cbmc_urb_bufs[idx];
    urb->urb_hcd = hcd_urb;
    return VSF_ERR_NONE;
}

void *vk_usbh_urb_alloc_buffer(vk_usbh_urb_t *urb, uint_fast16_t size)
{
    (void)size;
    return ((urb != NULL) && !urb->pipe.is_pipe && (urb->urb_hcd != NULL)) ? urb->urb_hcd->buffer : NULL;
}

void *vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb)
{
    return ((urb != NULL) && !urb->pipe.is_pipe && (urb->urb_hcd != NULL)) ? urb->urb_hcd->buffer : NULL;
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    if ((urb != NULL) && !urb->pipe.is_pipe && (urb->urb_hcd != NULL)) {
        vk_usbh_pipe_t pipe = urb->urb_hcd->pipe;
        pipe.is_pipe = 1u;
        urb->pipe = pipe;
    }
}

bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return (urb != NULL) && !urb->pipe.is_pipe && (urb->urb_hcd != NULL);
}

vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb)
{
    if (urb != NULL) {
        if (urb->pipe.is_pipe) {
            return urb->pipe;
        }
        if (urb->urb_hcd != NULL) {
            return urb->urb_hcd->pipe;
        }
    }
    vk_usbh_pipe_t pipe = { 0 };
    return pipe;
}

void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    if ((urb != NULL) && (urb->urb_hcd != NULL)) {
        urb->urb_hcd->buffer = buffer;
        urb->urb_hcd->transfer_length = size;
    }
}

int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb)
{
    return ((urb != NULL) && (urb->urb_hcd != NULL)) ? urb->urb_hcd->status : URB_FAIL;
}

uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb)
{
    return ((urb != NULL) && (urb->urb_hcd != NULL)) ? urb->urb_hcd->actual_length : 0u;
}

void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param)
{
    (void)urb;
    (void)complete;
    (void)param;
}

uint_fast16_t vk_usbh_get_frame(vk_usbh_t *usbh)
{
    (void)usbh;
    return 10u;
}

vsf_err_t vk_usbh_set_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ifnum, uint_fast8_t alternate)
{
    (void)usbh;
    (void)dev;
    (void)ifnum;
    (void)alternate;
    return __uac_cbmc_setif_ret;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh;
    (void)dev;
    (void)req;
    return __uac_cbmc_ctrl_ret;
}

vsf_err_t vk_usbh_submit_urb_iso(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t start_frame)
{
    (void)usbh;
    (void)urb;
    (void)start_frame;
    __uac_cbmc_iso_cnt++;
    return VSF_ERR_NONE;
}

uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream)
{
    (void)stream;
    return __uac_cbmc_stream_data_sz;
}

uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *stream)
{
    (void)stream;
    return __uac_cbmc_stream_data_sz;
}

uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    static uint8_t rbuf[8];
    *ptr = rbuf;
    return __uac_cbmc_stream_data_sz;
}

uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    static uint8_t wbuf[8];
    *ptr = wbuf;
    return __uac_cbmc_stream_data_sz;
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    return size;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    return size;
}

void vsf_stream_connect_tx(vsf_stream_t *stream) { (void)stream; }
void vsf_stream_connect_rx(vsf_stream_t *stream) { (void)stream; }
void vsf_stream_disconnect_tx(vsf_stream_t *stream) { (void)stream; }
void vsf_stream_disconnect_rx(vsf_stream_t *stream) { (void)stream; }

#if VSF_CBMC_UAC_MODE == 1
static void __uac_req_cb(void *uac_ptr, void *param)
{
    (void)uac_ptr;
    (void)param;
    __uac_cbmc_cb_cnt++;
}
#endif

static uint8_t __uac_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __uac_fill_ac_desc(uint8_t *ac_buf, uint8_t subclass, uint16_t total_len,
                               uint8_t in_coll, uint8_t if_nr)
{
    struct usb_interface_desc_t *ifd = (struct usb_interface_desc_t *)ac_buf;
    ifd->bLength = USB_DT_INTERFACE_SIZE;
    ifd->bDescriptorType = USB_DT_INTERFACE;
    ifd->bInterfaceClass = USB_CLASS_AUDIO;
    ifd->bInterfaceSubClass = subclass;
    usb_uac_ac_interface_header_desc_t *ach =
        (usb_uac_ac_interface_header_desc_t *)(ac_buf + USB_DT_INTERFACE_SIZE);
    ach->bLength = sizeof(*ach);
    ach->bDescriptorType = USB_DT_CS_INTERFACE;
    ach->bDescriptorSubtype = 0x01u;
    ach->bcdADC = cpu_to_le16(0x0100u);
    ach->wTotalLength = cpu_to_le16(total_len);
    ach->bInCollection = in_coll;
    ach->baInterfaceNr[0] = if_nr;
}

#if VSF_CBMC_UAC_MODE == 0
int main(void)
{
    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    vk_usbh_ifs_t ifs = { .drv = &vk_usbh_uac_drv };
    vk_usbh_hcd_urb_t ep0_urb = { 0 };
    dev.ep0.urb.urb_hcd = &ep0_urb;
    dev.ifs = &ifs;
    dev.num_of_ifs = 1u;

    uint8_t ac_buf[sizeof(struct usb_interface_desc_t) + sizeof(usb_uac_ac_interface_header_desc_t)] = { 0 };
    uint8_t scenario = __uac_nondet_u8();
    __CPROVER_assume(scenario <= 4u);

    uint8_t subclass = (scenario == 0u) ? 0x02u : 0x01u;
    uint16_t tlen = (scenario == 1u) ? 256u : ((scenario == 2u) ? 4u : (uint16_t)sizeof(usb_uac_ac_interface_header_desc_t));
    uint8_t in_coll = (scenario == 3u) ? 1u : 0u;
    uint8_t if_nr = (scenario == 3u) ? 3u : 0u;
    __uac_fill_ac_desc(ac_buf, subclass, tlen, in_coll, if_nr);

    vk_usbh_ifs_alt_parser_t alt = { .desc_ifs = (struct usb_interface_desc_t *)ac_buf, .desc_size = sizeof(ac_buf) };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = &ifs };
    vk_usbh_dev_parser_t dev_parser = { .parser_ifs = &parser_ifs, .num_of_ifs = 1u };
    usbh.parser = &dev_parser;

    void *uac = vk_usbh_uac_drv.probe(&usbh, &dev, &parser_ifs);
    if (scenario <= 3u) {
        __CPROVER_assert(uac == NULL, "malformed or out-of-range UAC probe rejected");
        __CPROVER_assert(!__uac_cbmc_in_use, "no memory leak on UAC probe rejection");
    } else {
        __CPROVER_assert((uac != NULL) && (__uac_cbmc_eda != NULL), "valid minimal AC probe succeeds");
        vk_usbh_uac_drv.disconnect(&usbh, &dev, uac);
        __CPROVER_assert(!__uac_cbmc_in_use, "disconnect frees uac instance");
    }
    return 0;
}
#elif VSF_CBMC_UAC_MODE == 1
int main(void)
{
    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    vk_usbh_ifs_t ifs = { .drv = &vk_usbh_uac_drv };
    vk_usbh_hcd_urb_t ep0_urb = { 0 };
    dev.ep0.urb.urb_hcd = &ep0_urb;
    dev.ifs = &ifs;
    dev.num_of_ifs = 1u;
    __uac_cbmc_ep0_crit = &dev.ep0.crit;

    uint8_t ac_buf[sizeof(struct usb_interface_desc_t) + sizeof(usb_uac_ac_interface_header_desc_t)] = { 0 };
    __uac_fill_ac_desc(ac_buf, 0x01u, (uint16_t)sizeof(usb_uac_ac_interface_header_desc_t), 0u, 0u);
    vk_usbh_ifs_alt_parser_t alt = { .desc_ifs = (struct usb_interface_desc_t *)ac_buf, .desc_size = sizeof(ac_buf) };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = &ifs };
    vk_usbh_dev_parser_t dev_parser = { .parser_ifs = &parser_ifs, .num_of_ifs = 1u };
    usbh.parser = &dev_parser;

    void *uac = vk_usbh_uac_drv.probe(&usbh, &dev, &parser_ifs);
    __CPROVER_assert((uac != NULL) && (__uac_cbmc_evthandler != NULL), "valid AC probe succeeds");

    uint8_t fail_ctrl = __uac_nondet_u8();
    __CPROVER_assume(fail_ctrl <= 1u);
    struct usb_ctrlrequest_t req = { .bRequestType = 0x21u, .bRequest = 0x01u };
    __uac_cbmc_ctrl_ret = (fail_ctrl != 0u) ? VSF_ERR_FAIL : VSF_ERR_NONE;
    __CPROVER_assert(VSF_ERR_NONE == __vsf_usbh_uac_submit_req(uac, NULL, &req, __uac_req_cb, NULL), "submit req queued");
    __uac_cbmc_evthandler(__uac_cbmc_eda, VSF_EVT_USER + 0x300);

    if (fail_ctrl != 0u) {
        __CPROVER_assert(__uac_cbmc_cb_cnt == 1u, "failed ctrl msg invokes on_finish callback");
        __CPROVER_assert(__uac_cbmc_ep0_crit_held == 0, "ep0.crit unlocked after ctrl msg fail");
    } else {
        __CPROVER_assert(__uac_cbmc_ep0_crit_held == 1, "ep0.crit held while ctrl msg pending");
    }
    vk_usbh_uac_drv.disconnect(&usbh, &dev, uac);
    __CPROVER_assert(__uac_cbmc_ep0_crit_held == 0, "disconnect releases ep0.crit");
    __CPROVER_assert(!__uac_cbmc_in_use, "disconnect frees uac instance");
    return 0;
}
#else
int main(void)
{
    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    vk_usbh_ifs_t ifs[2] = { { .drv = &vk_usbh_uac_drv, .num_of_alt = 1u }, { .num_of_alt = 2u } };
    vk_usbh_hcd_urb_t ep0_urb = { 0 };
    dev.ep0.urb.urb_hcd = &ep0_urb;
    dev.ifs = ifs;
    dev.num_of_ifs = 2u;
    __uac_cbmc_ep0_crit = &dev.ep0.crit;

    uint8_t ac_buf[sizeof(struct usb_interface_desc_t) + sizeof(usb_uac_ac_interface_header_desc_t)] = { 0 };
    struct usb_interface_desc_t *ac_ifd = (struct usb_interface_desc_t *)ac_buf;
    ac_ifd->bLength = USB_DT_INTERFACE_SIZE;
    ac_ifd->bDescriptorType = USB_DT_INTERFACE;
    ac_ifd->bInterfaceClass = USB_CLASS_AUDIO;
    ac_ifd->bInterfaceSubClass = 0x01u;
    usb_uac_ac_interface_header_desc_t *ach =
        (usb_uac_ac_interface_header_desc_t *)(ac_buf + USB_DT_INTERFACE_SIZE);
    ach->bLength = sizeof(*ach);
    ach->bDescriptorType = USB_DT_CS_INTERFACE;
    ach->bDescriptorSubtype = 0x01u;
    ach->bcdADC = cpu_to_le16(0x0100u);
    ach->wTotalLength = cpu_to_le16((uint16_t)sizeof(*ach));
    ach->bInCollection = 1u;
    ach->baInterfaceNr[0] = 1u;

    struct usb_interface_desc_t as_alt0 = {
        .bLength = USB_DT_INTERFACE_SIZE, .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 1u, .bAlternateSetting = 0u, .bNumEndpoints = 0u,
        .bInterfaceClass = USB_CLASS_AUDIO, .bInterfaceSubClass = 0x02u,
    };
    uint8_t as_alt1_buf[USB_DT_INTERFACE_SIZE + sizeof(usb_uac_as_interface_desc_t) +
                        sizeof(usb_uac_as_format_i_desc_t) + USB_DT_ENDPOINT_SIZE] = { 0 };
    struct usb_interface_desc_t *as_ifd = (struct usb_interface_desc_t *)as_alt1_buf;
    as_ifd->bLength = USB_DT_INTERFACE_SIZE;
    as_ifd->bDescriptorType = USB_DT_INTERFACE;
    as_ifd->bInterfaceNumber = 1u;
    as_ifd->bAlternateSetting = 1u;
    as_ifd->bNumEndpoints = 1u;
    as_ifd->bInterfaceClass = USB_CLASS_AUDIO;
    as_ifd->bInterfaceSubClass = 0x02u;

    usb_uac_as_interface_desc_t *as_cs = (usb_uac_as_interface_desc_t *)(as_alt1_buf + USB_DT_INTERFACE_SIZE);
    as_cs->bLength = sizeof(*as_cs);
    as_cs->bDescriptorType = USB_DT_CS_INTERFACE;
    as_cs->bDescriptorSubtype = 0x01u;
    as_cs->wFormatTag = cpu_to_le16(USB_UAC_FORMAT_PCM);

    usb_uac_as_format_i_desc_t *fmt1 =
        (usb_uac_as_format_i_desc_t *)(as_alt1_buf + USB_DT_INTERFACE_SIZE + sizeof(*as_cs));
    fmt1->bLength = sizeof(*fmt1);
    fmt1->bDescriptorType = USB_DT_CS_INTERFACE;
    fmt1->bDescriptorSubtype = 0x02u;
    fmt1->bFormatType = 1u;
    fmt1->bNrChannels = 2u;
    fmt1->bSubframeSize = 2u;
    fmt1->tSamFreq[0][0] = 0xE8u;
    fmt1->tSamFreq[0][1] = 0x03u;

    uint8_t *iso_ep = as_alt1_buf + sizeof(as_alt1_buf) - USB_DT_ENDPOINT_SIZE;
    iso_ep[0] = USB_DT_ENDPOINT_SIZE;
    iso_ep[1] = USB_DT_ENDPOINT;
    iso_ep[2] = 0x01u;
    iso_ep[3] = USB_EP_TYPE_ISO;
    iso_ep[4] = 64u;
    iso_ep[6] = 1u;

    vk_usbh_ifs_alt_parser_t ac_alt = { .desc_ifs = ac_ifd, .desc_size = sizeof(ac_buf) };
    vk_usbh_ifs_alt_parser_t as_alts[2] = {
        { .desc_ifs = &as_alt0, .desc_size = sizeof(as_alt0) },
        { .desc_ifs = as_ifd, .desc_ep = (struct usb_endpoint_desc_t *)iso_ep,
          .desc_size = sizeof(as_alt1_buf), .num_of_ep = 1u },
    };
    vk_usbh_ifs_parser_t parsers[2] = {
        { .parser_alt = &ac_alt, .ifs = &ifs[0] },
        { .parser_alt = as_alts, .ifs = &ifs[1] },
    };
    vk_usbh_dev_parser_t dev_parser = { .parser_ifs = parsers, .num_of_ifs = 2u };
    usbh.parser = &dev_parser;

    void *uac = vk_usbh_uac_drv.probe(&usbh, &dev, &parsers[0]);
    __CPROVER_assert((uac != NULL) && (__uac_cbmc_eda != NULL), "UAC stream probe succeeds");

    vsf_stream_t stream = { 0 };
    __CPROVER_assert(VSF_ERR_NONE == vsf_usbh_uac_connect_stream(uac, 0u, &stream), "connect stream succeeds");
    __uac_cbmc_stream_data_sz = 8u;
    __uac_cbmc_evthandler(__uac_cbmc_eda, VSF_EVT_USER + 0x200);
    __uac_cbmc_evthandler(__uac_cbmc_eda, VSF_EVT_USER + 0x200);
    __CPROVER_assert(__uac_cbmc_iso_cnt == 2u, "both ISO URBs scheduled via urb_mask bit width");

    vk_usbh_uac_drv.disconnect(&usbh, &dev, uac);
    __CPROVER_assert(!__uac_cbmc_in_use, "disconnect cleans up uac stream instance");
    return 0;
}
#endif
