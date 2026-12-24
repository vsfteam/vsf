/* @cbmc-json {"name": "vsf_usbh_xb1", "group": "component", "sources": ["source/component/usb/host/class/XB1/vsf_usbh_xb1.c"], "flags": ["-DVSF_CBMC_USE_USBH=1", "-DVSF_USBH_USE_XB1=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 2, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/host/class/XB1/vsf_usbh_xb1.c:
 * verifies short IN report guard (len < 2 avoids OOB read on data[1]),
 * pairing packet out_idle guard, home-button ack deferral + home_got clearing
 * across OUT completions, and URB_CANCELED / is_disconnected non-rearm. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_HID_CLASS_INHERIT__
#define __VSF_USBH_XB1_CLASS_IMPLEMENT
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/XB1/vsf_usbh_xb1.h"

static vk_usbh_xb1_t __xb1_cbmc_slot;
static bool __xb1_cbmc_in_use = false;
static vsf_eda_evthandler_t __xb1_cbmc_evthandler = NULL;
static void *__xb1_cbmc_cur_msg = NULL;
static int __xb1_cbmc_ep0_crit_held = 1;
static uint32_t __xb1_cbmc_recv_cnt = 0u;
static uint32_t __xb1_cbmc_send_cnt = 0u;
static uint32_t __xb1_cbmc_out_cb_cnt = 0u;
static vk_usbh_hcd_urb_t __xb1_cbmc_in_urb;
static vk_usbh_hcd_urb_t __xb1_cbmc_out_urb;
static vk_usbh_dev_t *__xb1_cbmc_dev = NULL;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    (void)size;
    return NULL;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)size;
    (void)alignment;
    return NULL;
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    (void)buffer;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

void *vsf_eda_get_cur_msg(void)
{
    return __xb1_cbmc_cur_msg;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    __xb1_cbmc_ep0_crit_held--;
    return VSF_ERR_NONE;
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

void *vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->buffer;
}

void *vk_usbh_hid_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_parser_t *parser_ifs,
                        uint_fast32_t obj_size, bool has_hid_desc)
{
    (void)usbh;
    (void)parser_ifs;
    (void)has_hid_desc;
    __CPROVER_assert(obj_size <= sizeof(__xb1_cbmc_slot), "xb1 fits static slot");
    __CPROVER_assert(!__xb1_cbmc_in_use, "single-slot allocator not double-allocated");
    __xb1_cbmc_in_use = true;
    memset(&__xb1_cbmc_slot, 0, sizeof(__xb1_cbmc_slot));
    __xb1_cbmc_slot.dev = dev;
    return &__xb1_cbmc_slot;
}

void vk_usbh_hid_disconnect(vk_usbh_hid_teda_t *hid)
{
    vk_usbh_xb1_t *xb1 = (vk_usbh_xb1_t *)hid;
    /* Simulate an IN URB completion arriving right before EDA termination completes. */
    __xb1_cbmc_in_urb.status = URB_OK;
    __xb1_cbmc_in_urb.actual_length = 0u;
    __xb1_cbmc_cur_msg = &__xb1_cbmc_in_urb;
    __xb1_cbmc_evthandler(&xb1->use_as__vsf_teda_t.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
    __xb1_cbmc_in_use = false;
}

vsf_err_t __vk_usbh_hid_recv_report_imp(vk_usbh_hid_teda_t *hid, uint8_t *buffer, int_fast32_t size,
                                        vsf_usbh_urb_complete_t complete)
{
    (void)hid;
    (void)buffer;
    (void)size;
    (void)complete;
    __xb1_cbmc_recv_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vk_usbh_hid_send_report_imp(vk_usbh_hid_teda_t *hid, uint8_t *buffer, int_fast32_t size,
                                        vsf_usbh_urb_complete_t complete)
{
    (void)hid;
    (void)buffer;
    (void)size;
    (void)complete;
    __xb1_cbmc_send_cnt++;
    return VSF_ERR_NONE;
}

void vsf_usbh_xb1_on_report_output(vk_usbh_xb1_t *xb1)
{
    (void)xb1;
    __xb1_cbmc_out_cb_cnt++;
}

static uint8_t __xb1_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __xb1_init_fixture(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs,
                               vk_usbh_xb1_t **out_xb1)
{
    __xb1_cbmc_dev = dev;
    struct usb_interface_desc_t desc_ifs = {
        .bLength = USB_DT_INTERFACE_SIZE, .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 0u, .bNumEndpoints = 2u, .bInterfaceClass = USB_CLASS_VENDOR_SPEC,
    };
    vk_usbh_ifs_alt_parser_t alt = { .desc_ifs = &desc_ifs, .desc_size = sizeof(desc_ifs) };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = ifs };

    void *ptr = vk_usbh_xb1_drv.probe(usbh, dev, &parser_ifs);
    __CPROVER_assert(ptr != NULL, "xb1 probe succeeds");
    vk_usbh_xb1_t *xb1 = (vk_usbh_xb1_t *)ptr;
    __xb1_cbmc_evthandler = xb1->user_evthandler;
    __CPROVER_assert(__xb1_cbmc_evthandler != NULL, "xb1 evthandler installed");

    __xb1_cbmc_in_urb.pipe.dir_in1out0 = 1u;
    __xb1_cbmc_out_urb.pipe.dir_in1out0 = 0u;
    __xb1_cbmc_evthandler(&xb1->use_as__vsf_teda_t.use_as__vsf_eda_t, VSF_EVT_INIT);
    __CPROVER_assert((__xb1_cbmc_ep0_crit_held == 0) && (xb1->out_idle == 1u), "init releases ep0.crit and marks out_idle");
    __CPROVER_assert(__xb1_cbmc_recv_cnt == 1u, "init arms initial IN URB");
    *out_xb1 = xb1;
}

int main(void)
{
    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    vk_usbh_ifs_t ifs = { .drv = &vk_usbh_xb1_drv };
    vk_usbh_xb1_t *xb1 = NULL;
    __xb1_init_fixture(&usbh, &dev, &ifs, &xb1);
    vsf_eda_t *eda = &xb1->use_as__vsf_teda_t.use_as__vsf_eda_t;

    /* 1. Short IN report (0 or 1 byte on 1-byte buffer) must not read data[1] OOB. */
    uint8_t short_len = __xb1_nondet_u8();
    __CPROVER_assume(short_len <= 1u);
    uint8_t short_buf[1] = { 0x20u };
    __xb1_cbmc_in_urb.status = URB_OK;
    __xb1_cbmc_in_urb.actual_length = short_len;
    __xb1_cbmc_in_urb.buffer = short_buf;
    __xb1_cbmc_cur_msg = &__xb1_cbmc_in_urb;
    __xb1_cbmc_evthandler(eda, VSF_EVT_MESSAGE);
    __CPROVER_assert(__xb1_cbmc_recv_cnt == 2u, "short report safely re-arms IN URB");

    /* 2. Pairing request sets out_idle=0; second pairing while busy must not assert or send. */
    uint8_t pair_buf[32] = { 0x02u, 0x20u };
    __xb1_cbmc_in_urb.actual_length = 32u;
    __xb1_cbmc_in_urb.buffer = pair_buf;
    __xb1_cbmc_cur_msg = &__xb1_cbmc_in_urb;
    __xb1_cbmc_evthandler(eda, VSF_EVT_MESSAGE);
    __CPROVER_assert((xb1->out_idle == 0u) && (__xb1_cbmc_send_cnt == 1u), "first pairing starts cmd");

    __xb1_cbmc_evthandler(eda, VSF_EVT_MESSAGE);
    __CPROVER_assert(__xb1_cbmc_send_cnt == 1u, "duplicate pairing while !out_idle ignored");

    /* 3. Home report while !out_idle defers ack via home_got=1 without clobbering active OUT. */
    uint8_t home_buf[6] = { 0x07u, 0x30u, 0x5Au, 0u, 0u, 0u };
    __xb1_cbmc_in_urb.actual_length = 6u;
    __xb1_cbmc_in_urb.buffer = home_buf;
    __xb1_cbmc_cur_msg = &__xb1_cbmc_in_urb;
    __xb1_cbmc_evthandler(eda, VSF_EVT_MESSAGE);
    __CPROVER_assert((xb1->home_got == 1u) && (xb1->home_seq == 0x5Au) && (__xb1_cbmc_send_cnt == 1u),
                     "home report deferred while OUT busy");

    /* 4. First OUT completion clears home_got and sends deferred ack; second notifies output. */
    __xb1_cbmc_cur_msg = &__xb1_cbmc_out_urb;
    __xb1_cbmc_evthandler(eda, VSF_EVT_MESSAGE);
    __CPROVER_assert((xb1->home_got == 0u) && (xb1->out_idle == 0u) && (__xb1_cbmc_send_cnt == 2u),
                     "OUT completion sends deferred home ack and clears home_got");

    __xb1_cbmc_evthandler(eda, VSF_EVT_MESSAGE);
    __CPROVER_assert((xb1->out_idle == 1u) && (__xb1_cbmc_send_cnt == 2u) && (__xb1_cbmc_out_cb_cnt == 1u),
                     "next OUT completion completes cleanly without duplicate ack");

    /* 5. URB_CANCELED and disconnect prevent re-arming IN URB. */
    uint32_t recv_before_cancel = __xb1_cbmc_recv_cnt;
    __xb1_cbmc_in_urb.status = URB_CANCELED;
    __xb1_cbmc_cur_msg = &__xb1_cbmc_in_urb;
    __xb1_cbmc_evthandler(eda, VSF_EVT_MESSAGE);
    __CPROVER_assert(__xb1_cbmc_recv_cnt == recv_before_cancel, "URB_CANCELED does not re-arm IN URB");

    vk_usbh_xb1_drv.disconnect(&usbh, &dev, xb1);
    __CPROVER_assert((!__xb1_cbmc_in_use) && (__xb1_cbmc_recv_cnt == recv_before_cancel),
                     "disconnect frees xb1 and does not re-arm IN URB");
    return 0;
}
