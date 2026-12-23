/* @cbmc-json {"name": "vsf_usbh_hid_probe", "group": "component", "sources": ["source/component/usb/host/class/HID/vsf_usbh_HID.c"], "flags": ["-DVSF_CBMC_USE_USBH=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 4, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/host/class/HID/vsf_usbh_HID.c:
 * verifies symbolic wDescriptorLength handling:
 * 1. wDescriptorLength == 0 with has_hid_desc=true is rejected cleanly at probe
 *    (returns NULL, 0 leaked hid slots, 0 EDA init, stale ep0->urb buffer untouched).
 * 2. Defense-in-depth in __vk_usbh_hid_probe_evthandler: if desc_len == 0 for
 *    __vk_usbh_hid_evthandler, VSF_EVT_SYNC removes the interface without falling
 *    through to __vk_usbh_hid_evthandler or reading stale ep0->urb.
 * 3. wDescriptorLength > 0 succeeds and preserves desc_len; has_hid_desc=false
 *    still enters non-HID user_evthandler cleanly. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_HID_CLASS_IMPLEMENT
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HID/vsf_usbh_HID.h"

extern void * vk_usbh_hid_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
            vk_usbh_ifs_parser_t *parser_ifs, uint_fast32_t obj_size, bool has_hid_desc);
extern void vk_usbh_hid_disconnect(vk_usbh_hid_teda_t *hid);

static uint8_t __hid_cbmc_slot[512];
static bool __hid_cbmc_in_use = false;
static uint32_t __hid_on_desc_cnt = 0u;
static uint32_t __hid_remove_ifs_cnt = 0u;
static uint32_t __hid_post_evt_cnt = 0u;
static vsf_eda_t *__hid_last_eda = NULL;
static vsf_evt_t __hid_last_posted_evt = 0;
static uint32_t __hid_custom_user_cnt = 0u;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size <= sizeof(__hid_cbmc_slot), "hid allocation fits static slot");
    __CPROVER_assert(!__hid_cbmc_in_use, "hid slot not double-allocated");
    __hid_cbmc_in_use = true;
    return __hid_cbmc_slot;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == __hid_cbmc_slot) {
        __hid_cbmc_in_use = false;
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick) { (void)tick; return VSF_ERR_NONE; }
vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_eda_t *vsf_eda_get_cur(void) { return __hid_last_eda; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max) { (void)this_ptr; (void)cur; (void)max; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t to) { (void)this_ptr; (void)to; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t prio, vsf_eda_feature_t feat)
{
    (void)prio;
    (void)feat;
    __hid_last_eda = this_ptr;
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
    __hid_post_evt_cnt++;
    __hid_last_posted_evt = evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }

int16_t vk_usbh_get_extra_descriptor(uint8_t *buf, uint_fast16_t size, uint_fast8_t type, void **ptr)
{
    uint16_t pos = 0u;
    while ((pos + 2u) <= size) {
        uint8_t blen = buf[pos];
        if ((blen < 2u) || ((uint32_t)pos + blen > size)) {
            break;
        }
        if (buf[pos + 1u] == type) {
            *ptr = buf + pos;
            return (int16_t)pos;
        }
        pos += blen;
    }
    return -1;
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    (void)dev;
    urb->pipe.value = 1u | ((uint32_t)(desc_ep->bEndpointAddress & 0xFu) << 12)
                         | (((uint32_t)desc_ep->bmAttributes & 3u) << 16)
                         | (((uint32_t)(desc_ep->bEndpointAddress >> 7) & 1u) << 28);
}

bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return !urb->pipe.is_pipe && (urb->urb_hcd != NULL);
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb) { (void)usbh; (void)dev; (void)urb; return VSF_ERR_NONE; }
void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb) { (void)usbh; (void)urb; }
void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size) { (void)urb; (void)buffer; (void)size; }
void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param) { (void)urb; (void)complete; (void)param; }
void *vk_usbh_urb_alloc_buffer(vk_usbh_urb_t *urb, uint_fast16_t size) { (void)urb; (void)size; return NULL; }
void *vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb) { return urb->urb_hcd->buffer; }
void *vk_usbh_urb_take_buffer(vk_usbh_urb_t *urb) {
    void *b = urb->urb_hcd->buffer;
    urb->urb_hcd->buffer = NULL;
    return b;
}
int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb) { return urb->urb_hcd->status; }
uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb) { return urb->urb_hcd->actual_length; }
vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t flags, vsf_eda_t *eda) { (void)usbh; (void)urb; (void)flags; (void)eda; return VSF_ERR_NONE; }
vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req) { (void)usbh; (void)dev; (void)req; return VSF_ERR_NONE; }
vsf_err_t vk_usbh_get_class_descriptor(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast16_t ifs, uint_fast8_t type, uint_fast8_t id, uint_fast16_t size) { (void)usbh; (void)dev; (void)ifs; (void)type; (void)id; (void)size; return VSF_ERR_NONE; }
void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs) { (void)usbh; (void)dev; (void)ifs; __hid_remove_ifs_cnt++; }

uint_fast8_t vsf_usbh_hid_on_desc(vk_usbh_hid_t *hid, uint8_t *desc_buf, uint_fast32_t desc_len)
{
    (void)hid;
    (void)desc_buf;
    (void)desc_len;
    __hid_on_desc_cnt++;
    return 8u;
}

static void __cbmc_custom_user_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __hid_custom_user_cnt++;
    }
}

static uint16_t __nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    uint16_t wlen = __nondet_u16();
    bool has_hid_desc = (__nondet_u8() & 1u) != 0u;
    if (!has_hid_desc) {
        wlen = 0u;
    }

    uint8_t stale_buf[16] = { 0 };
    uint8_t desc_buf[USB_DT_INTERFACE_SIZE + 9u + USB_DT_ENDPOINT_SIZE] = {
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 1u, USB_CLASS_HID, 0u, 0u, 0u,
        9u, USB_DT_HID, 0x11u, 0x01u, 0u, 1u, USB_DT_REPORT,
        (uint8_t)(wlen & 0xFFu), (uint8_t)(wlen >> 8),
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_INT, 8u, 0u, 10u,
    };

    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    vk_usbh_hcd_urb_t ep0_urb_hcd = {
        .status = URB_OK,
        .buffer = stale_buf,
        .transfer_length = sizeof(stale_buf),
        .actual_length = sizeof(stale_buf),
    };
    dev.speed = USB_SPEED_FULL;
    dev.devnum = 2u;
    dev.ep0.urb.urb_hcd = &ep0_urb_hcd;

    vk_usbh_ifs_t ifs = { .no = 0u, .num_of_alt = 1u, .cur_alt = 0u, .drv = &vk_usbh_hid_drv };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = (struct usb_interface_desc_t *)desc_buf,
        .desc_ep = (struct usb_endpoint_desc_t *)(desc_buf + USB_DT_INTERFACE_SIZE + 9u),
        .desc_size = sizeof(desc_buf),
        .num_of_ep = 1u,
    };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = &ifs };

    if (has_hid_desc) {
        void *param = vk_usbh_hid_drv.probe(&usbh, &dev, &parser_ifs);
        if (wlen == 0u) {
            __CPROVER_assert(param == NULL, "zero wDescriptorLength rejected cleanly at probe");
            __CPROVER_assert(!__hid_cbmc_in_use, "hid slot not leaked on zero desc_len");
            __CPROVER_assert(ep0_urb_hcd.buffer == stale_buf, "stale ep0 buffer untouched");
            __CPROVER_assert(__hid_on_desc_cnt == 0u, "on_desc never invoked");
        } else {
            __CPROVER_assert(param != NULL, "non-zero wDescriptorLength probe succeeds");
            vk_usbh_hid_teda_t *hid = (vk_usbh_hid_teda_t *)param;
            __CPROVER_assert(hid->desc_len == wlen, "desc_len captured");
            /* Also prove defense-in-depth if desc_len were 0 at VSF_EVT_SYNC. */
            hid->desc_len = 0u;
            __hid_last_eda->fn.evthandler(__hid_last_eda, VSF_EVT_INIT);
            __CPROVER_assert(__hid_post_evt_cnt == 0u, "zero desc_len never falls through to user_evthandler");
            __CPROVER_assert(__hid_remove_ifs_cnt == 1u, "zero desc_len removes interface");
            __CPROVER_assert(ep0_urb_hcd.buffer == stale_buf, "stale ep0 buffer still untouched");
            vk_usbh_hid_drv.disconnect(&usbh, &dev, param);
            __CPROVER_assert(!__hid_cbmc_in_use, "hid slot freed on disconnect");
        }
    } else {
        vk_usbh_hid_teda_t *hid = vk_usbh_hid_probe(&usbh, &dev, &parser_ifs, sizeof(vk_usbh_hid_teda_t), false);
        __CPROVER_assert(hid != NULL, "has_hid_desc=false probe still succeeds");
        hid->user_evthandler = __cbmc_custom_user_evthandler;
        __hid_last_eda->fn.evthandler(__hid_last_eda, VSF_EVT_INIT);
        __CPROVER_assert(__hid_post_evt_cnt == 1u, "non-HID user_evthandler triggered");
        __hid_last_eda->fn.evthandler(__hid_last_eda, __hid_last_posted_evt);
        __CPROVER_assert(__hid_custom_user_cnt == 1u, "custom user_evthandler ran");
        vk_usbh_hid_disconnect(hid);
        __CPROVER_assert(!__hid_cbmc_in_use, "hid slot freed on disconnect");
    }
    return 0;
}
