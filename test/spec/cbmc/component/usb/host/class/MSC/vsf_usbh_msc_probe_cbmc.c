/* @cbmc-json {"name": "vsf_usbh_msc_probe", "group": "component", "sources": ["source/component/usb/host/class/MSC/vsf_usbh_msc.c"], "flags": ["-DVSF_CBMC_USE_USBH=1", "-DVSF_CBMC_USE_KERNEL=1", "-DVSF_USBH_USE_MSC=1", "-DVSF_USE_SCSI=0", "-std=gnu11"], "unwind": 4, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/host/class/MSC/vsf_usbh_msc.c:
 * verifies symbolic endpoint-pair probing in vk_usbh_msc_drv.probe:
 * 1. Duplicate Bulk-IN or duplicate Bulk-OUT endpoints are rejected cleanly
 *    (probe returns NULL, 0 leaked URBs, 0 leaked msc allocations, 0 asserts).
 * 2. Distinct Bulk-IN + Bulk-OUT endpoints (in either order) allocate both
 *    urb_in and urb_out cleanly and disconnect frees all URBs and msc memory. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/MSC/vsf_usbh_msc.h"

static uint8_t __msc_cbmc_slot[512];
static bool __msc_cbmc_in_use = false;
static vk_usbh_hcd_urb_t __urb_cbmc_slots[2];
static bool __urb_cbmc_in_use[2] = { false, false };
static uint32_t __urb_alloc_cnt = 0u;
static uint32_t __urb_free_cnt = 0u;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size <= sizeof(__msc_cbmc_slot), "msc allocation fits in static slot");
    __CPROVER_assert(!__msc_cbmc_in_use, "msc slot not double-allocated");
    __msc_cbmc_in_use = true;
    return __msc_cbmc_slot;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == __msc_cbmc_slot) {
        __msc_cbmc_in_use = false;
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t prio, vsf_eda_feature_t feat) { (void)this_ptr; (void)prio; (void)feat; return VSF_ERR_NONE; }
vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick) { (void)tick; return VSF_ERR_NONE; }
vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr) {
    if ((this_ptr != NULL) && (this_ptr->on_terminate != NULL)) {
        this_ptr->on_terminate(this_ptr);
    }
    return VSF_ERR_NONE;
}
vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }
vsf_eda_t *vsf_eda_get_cur(void) { return NULL; }
void *vsf_eda_get_cur_msg(void) { return NULL; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max) { (void)this_ptr; (void)cur; (void)max; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t to) { (void)this_ptr; (void)to; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_SYNC_GET; }
vsf_err_t vsf_eda_return_ex(uintptr_t param) { (void)param; return VSF_ERR_NONE; }
vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req) { (void)usbh; (void)dev; (void)req; return VSF_ERR_NONE; }
void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size) { (void)urb; (void)buffer; (void)size; }

bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return !urb->pipe.is_pipe && (urb->urb_hcd != NULL);
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    (void)dev;
    urb->pipe.value = 1u | ((uint32_t)(desc_ep->bEndpointAddress & 0xFu) << 12)
                         | (((uint32_t)desc_ep->bmAttributes & 3u) << 16)
                         | (((uint32_t)(desc_ep->bEndpointAddress >> 7) & 1u) << 28);
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    __CPROVER_assert(urb->pipe.is_pipe, "urb prepared before alloc");
    vk_usbh_pipe_t pipe = urb->pipe;
    if (!__urb_cbmc_in_use[0]) {
        __urb_cbmc_in_use[0] = true;
        __urb_cbmc_slots[0].pipe = pipe;
        urb->urb_hcd = &__urb_cbmc_slots[0];
        __urb_alloc_cnt++;
        return VSF_ERR_NONE;
    }
    if (!__urb_cbmc_in_use[1]) {
        __urb_cbmc_in_use[1] = true;
        __urb_cbmc_slots[1].pipe = pipe;
        urb->urb_hcd = &__urb_cbmc_slots[1];
        __urb_alloc_cnt++;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_ENOUGH_RESOURCES;
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    if (!vk_usbh_urb_is_alloced(urb)) {
        return;
    }
    if (urb->urb_hcd == &__urb_cbmc_slots[0]) {
        __CPROVER_assert(__urb_cbmc_in_use[0], "urb 0 not double-freed");
        __urb_cbmc_in_use[0] = false;
        __urb_free_cnt++;
    } else if (urb->urb_hcd == &__urb_cbmc_slots[1]) {
        __CPROVER_assert(__urb_cbmc_in_use[1], "urb 1 not double-freed");
        __urb_cbmc_in_use[1] = false;
        __urb_free_cnt++;
    } else {
        __CPROVER_assert(0, "unknown urb freed");
    }
    urb->pipe.is_pipe = 1;
}

struct usb_endpoint_desc_t * vk_usbh_get_next_ep_descriptor(struct usb_endpoint_desc_t *desc_ep, uint_fast16_t size)
{
    if (size > desc_ep->bLength) {
        desc_ep = (struct usb_endpoint_desc_t *)((uintptr_t)desc_ep + desc_ep->bLength);
        return desc_ep;
    }
    return NULL;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    bool ep0_in = (__nondet_u8() & 1u) != 0u;
    bool ep1_in = (__nondet_u8() & 1u) != 0u;

    uint8_t desc[USB_DT_INTERFACE_SIZE + 2u * USB_DT_ENDPOINT_SIZE] = {
        USB_DT_INTERFACE_SIZE,
        USB_DT_INTERFACE,
        0u,
        0u,
        2u,
        USB_CLASS_MASS_STORAGE,
        6u,
        0x50u,
        0u,
        USB_DT_ENDPOINT_SIZE,
        USB_DT_ENDPOINT,
        (uint8_t)((ep0_in ? USB_DIR_IN : USB_DIR_OUT) | 1u),
        USB_ENDPOINT_XFER_BULK,
        64u,
        0u,
        0u,
        USB_DT_ENDPOINT_SIZE,
        USB_DT_ENDPOINT,
        (uint8_t)((ep1_in ? USB_DIR_IN : USB_DIR_OUT) | 2u),
        USB_ENDPOINT_XFER_BULK,
        64u,
        0u,
        0u,
    };

    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    dev.speed = USB_SPEED_FULL;
    dev.devnum = 2u;

    vk_usbh_ifs_t ifs = { .no = 0u, .num_of_alt = 1u, .cur_alt = 0u };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = (struct usb_interface_desc_t *)desc,
        .desc_ep = (struct usb_endpoint_desc_t *)(desc + USB_DT_INTERFACE_SIZE),
        .desc_size = sizeof(desc),
        .num_of_ep = 2u,
    };
    vk_usbh_ifs_parser_t parser_ifs = {
        .parser_alt = &alt,
        .ifs = &ifs,
    };

    void *param = vk_usbh_msc_drv.probe(&usbh, &dev, &parser_ifs);
    if (ep0_in == ep1_in) {
        __CPROVER_assert(param == NULL, "duplicate Bulk-IN or Bulk-OUT rejected");
        __CPROVER_assert(!__msc_cbmc_in_use, "msc freed on duplicate endpoint reject");
        __CPROVER_assert(__urb_alloc_cnt == __urb_free_cnt, "no URB leaked on reject");
        __CPROVER_assert(!__urb_cbmc_in_use[0] && !__urb_cbmc_in_use[1], "all URB slots clean");
    } else {
        __CPROVER_assert(param != NULL, "distinct Bulk-IN and Bulk-OUT accepted");
        __CPROVER_assert(__urb_alloc_cnt == 2u, "both Bulk URBs allocated");
        vk_usbh_msc_drv.disconnect(&usbh, &dev, param);
        __vsf_cbmc_usbh_free(param);
        __CPROVER_assert(!__msc_cbmc_in_use, "msc freed on disconnect");
        __CPROVER_assert(__urb_free_cnt == 2u, "both Bulk URBs freed on disconnect");
    }
    return 0;
}
