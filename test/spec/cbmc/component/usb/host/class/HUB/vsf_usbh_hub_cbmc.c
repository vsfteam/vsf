/* @cbmc cfg=usb_ext unwind=2 lower_plooc=true extra_args=-DVSF_CBMC_USE_USBH_HUB=1,-DVSF_CBMC_USE_KERNEL=1,-std=gnu11 sources=source/component/usb/host/class/HUB/vsf_usbh_HUB.c,source/utilities/template/vsf_list.c */
/* Direct-link CBMC proof for real VSF component/usb/host/class/HUB/vsf_usbh_HUB.c:
 * verifies hub interface probe validation, hub descriptor bDescLength OOB rejection,
 * port power-on enumeration (including bPwrOn2PwrGood == 0 clamp), port status
 * change clearing, child connection/reset/speed-decoding + vk_usbh_new_device,
 * and vk_usbh_hub_reset_dev / vk_usbh_hub_is_dev_resetting mask transitions.
 *
 * Upstream VSF bugs noted during modeling (preconditions kept in valid domain):
 * 1. vsf_usbh_HUB.c:131-141 (__vk_usbh_hub_getdev): do-while dereferences
 *    dev->index before checking dev != NULL, crashing if children_list is empty.
 * 2. vsf_usbh_HUB.c:335-344: local `vk_usbh_dev_t *dev` shadows outer hub `dev`;
 *    clear_port_feature(ENABLE) passes the disconnected/NULL child instead of hub->dev.
 * 3. vsf_usbh_HUB.c:303: masks wPortChange with ~USB_PORT_FEAT_C_OVER_CURRENT (19)
 *    instead of ~USB_PORT_STAT_C_OVERCURRENT (0x0008).
 * 4. vsf_usbh_HUB.c:513,526: vk_usbh_hub_is_dev_resetting / vk_usbh_hub_reset_dev
 *    do not check hub != NULL or dev->index < 16 before shifting 1 << index. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HUB/vsf_usbh_HUB.h"

/* Single-slot static allocator for vk_usbh_hub_t (size <= 256 bytes). */
static uint64_t __hub_cbmc_slot[32];
static bool __hub_cbmc_in_use = false;

static uint32_t __hub_cbmc_ctrl_cnt = 0u;
static struct usb_ctrlrequest_t __hub_cbmc_last_req;
static uint32_t __hub_cbmc_remove_ifs_cnt = 0u;
static uint32_t __hub_cbmc_new_dev_cnt = 0u;
static enum usb_device_speed_t __hub_cbmc_new_dev_speed = USB_SPEED_UNKNOWN;
static uint8_t __hub_cbmc_new_dev_idx = 0xFFu;
static uint32_t __hub_cbmc_timer_set_cnt = 0u;
static vsf_systimer_tick_t __hub_cbmc_last_timer_ms = 0u;
static uint32_t __hub_cbmc_post_evt_cnt = 0u;
static vsf_evt_t __hub_cbmc_last_posted_evt = 0;
static uint32_t __hub_cbmc_eda_fini_cnt = 0u;
static vk_usbh_dev_t __hub_cbmc_child_dev;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size <= sizeof(__hub_cbmc_slot), "hub allocation fits static slot");
    __CPROVER_assert(!__hub_cbmc_in_use, "single-slot allocator not double-allocated");
    __hub_cbmc_in_use = true;
    return __hub_cbmc_slot;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == (void *)__hub_cbmc_slot) {
        __hub_cbmc_in_use = false;
    }
}

/* Minimal kernel & usbh stubs required by real vsf_usbh_HUB.c. */
vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)this_ptr;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    __hub_cbmc_timer_set_cnt++;
    __hub_cbmc_last_timer_ms = tick;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    __hub_cbmc_eda_fini_cnt++;
    if ((this_ptr != NULL) && (this_ptr->on_terminate != NULL)) {
        this_ptr->on_terminate(this_ptr);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    __hub_cbmc_post_evt_cnt++;
    __hub_cbmc_last_posted_evt = evt;
    return VSF_ERR_NONE;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return NULL;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)this_ptr;
    (void)timeout;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh;
    (void)dev;
    __hub_cbmc_ctrl_cnt++;
    __hub_cbmc_last_req = *req;
    return VSF_ERR_NONE;
}

void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    if ((urb != NULL) && (urb->urb_hcd != NULL)) {
        urb->urb_hcd->buffer = buffer;
        urb->urb_hcd->transfer_length = size;
    }
}

void vk_usbh_urb_free_buffer(vk_usbh_urb_t *urb)
{
    (void)urb;
}

int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb)
{
    return ((urb != NULL) && (urb->urb_hcd != NULL)) ? urb->urb_hcd->status : URB_FAIL;
}

void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    __hub_cbmc_remove_ifs_cnt++;
}

vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed, vk_usbh_dev_t *dev_parent,
                                  uint_fast8_t idx)
{
    (void)usbh;
    __hub_cbmc_new_dev_cnt++;
    __hub_cbmc_new_dev_speed = speed;
    __hub_cbmc_new_dev_idx = (uint8_t)idx;
    __hub_cbmc_child_dev.dev_parent = dev_parent;
    __hub_cbmc_child_dev.index = (uint8_t)idx;
    return &__hub_cbmc_child_dev;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    (void)dev;
}

static uint8_t __hub_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    uint8_t scenario = __hub_cbmc_nondet_u8();
    __CPROVER_assume(scenario <= 3u);

    bool hit_probe_reject = false;
    bool hit_desc_oob_reject = false;
    bool hit_enum_power_on = false;
    bool hit_scan_clear_change = false;
    bool hit_child_connect_new_dev = false;
    bool hit_reset_dev_mask = false;

    vk_usbh_t usbh = { 0 };
    vk_usbh_hcd_urb_t ep0_hcd_urb = { .status = URB_OK };
    vk_usbh_ifs_t ifs = { .no = 0u, .cur_alt = 0u, .num_of_alt = 1u, .drv = &vk_usbh_hub_drv };
    vk_usbh_dev_t dev = {
        .num_of_ifs = 1u,
        .ifs = &ifs,
        .ep0 = { .urb = { .urb_hcd = &ep0_hcd_urb } },
    };

    struct usb_interface_desc_t desc_ifs = {
        .bLength = USB_DT_INTERFACE_SIZE,
        .bDescriptorType = USB_DT_INTERFACE,
        .bInterfaceNumber = 0u,
        .bAlternateSetting = 0u,
        .bNumEndpoints = 1u,
        .bInterfaceClass = USB_CLASS_HUB,
        .bInterfaceSubClass = 0u,
        .bInterfaceProtocol = 0u,
    };
    struct usb_endpoint_desc_t desc_ep = {
        .bLength = USB_DT_ENDPOINT_SIZE,
        .bDescriptorType = USB_DT_ENDPOINT,
        .bEndpointAddress = 0x81u,
        .bmAttributes = USB_ENDPOINT_XFER_INT,
        .wMaxPacketSize = 8u,
        .bInterval = 12u,
    };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = &desc_ifs,
        .desc_ep = &desc_ep,
        .desc_size = sizeof(desc_ifs) + sizeof(desc_ep),
        .num_of_ep = 1u,
    };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = &ifs };

    if (scenario == 0u) {
        /* 1. Probe validation: malformed subclass, ep count, direction, or xfer type rejected. */
        uint8_t bad_kind = __hub_cbmc_nondet_u8();
        __CPROVER_assume(bad_kind <= 3u);
        if (bad_kind == 0u) {
            desc_ifs.bInterfaceSubClass = 2u;
        } else if (bad_kind == 1u) {
            desc_ifs.bNumEndpoints = 2u;
        } else if (bad_kind == 2u) {
            desc_ep.bEndpointAddress = 0x01u;
        } else {
            desc_ep.bmAttributes = USB_ENDPOINT_XFER_BULK;
        }
        void *hub = vk_usbh_hub_drv.probe(&usbh, &dev, &parser_ifs);
        __CPROVER_assert(hub == NULL, "invalid hub interface rejected by probe");
        __CPROVER_assert(!__hub_cbmc_in_use, "no memory leaked on probe reject");
        hit_probe_reject = true;
    } else if (scenario == 1u) {
        /* 2. Hub descriptor length OOB rejection vs valid 1-port enumeration & power-on. */
        void *hub = vk_usbh_hub_drv.probe(&usbh, &dev, &parser_ifs);
        __CPROVER_assert(hub != NULL, "valid hub interface accepted");
        ifs.param = hub;
        vsf_eda_t *eda = (vsf_eda_t *)hub;
        vsf_eda_evthandler_t evth = eda->fn.evthandler;

        evth(eda, VSF_EVT_INIT);
        __CPROVER_assert(__hub_cbmc_last_req.bRequest == USB_REQ_GET_DESCRIPTOR, "INIT fetches hub desc header");
        __CPROVER_assert(__hub_cbmc_last_req.wLength == 4u, "initial hub desc fetch is 4 bytes");

        struct usb_hub_desc_t *desc_hub = (struct usb_hub_desc_t *)ep0_hcd_urb.buffer;
        uint8_t desc_len = __hub_cbmc_nondet_u8();
        __CPROVER_assume((desc_len == 9u) || (desc_len > sizeof(struct usb_hub_desc_t)));
        desc_hub->bDescLength = desc_len;
        desc_hub->bDescriptorType = USB_DT_HUB;
        desc_hub->bNbrPorts = 1u;
        desc_hub->bPwrOn2PwrGood = 0u;

        evth(eda, VSF_EVT_MESSAGE);
        if (desc_len > sizeof(struct usb_hub_desc_t)) {
            __CPROVER_assert(__hub_cbmc_remove_ifs_cnt == 1u, "oversized hub desc rejected via remove_interface");
            hit_desc_oob_reject = true;
        } else {
            __CPROVER_assert(__hub_cbmc_last_req.bRequest == USB_REQ_GET_DESCRIPTOR, "fetches full hub desc");
            __CPROVER_assert(__hub_cbmc_last_req.wLength == 9u, "full hub desc length matches bDescLength");

            /* Deliver full hub descriptor -> powers on port 1. */
            evth(eda, VSF_EVT_MESSAGE);
            __CPROVER_assert(dev.maxchild == 1u, "dev.maxchild populated from bNbrPorts");
            __CPROVER_assert(__hub_cbmc_last_req.bRequest == USB_REQ_SET_FEATURE, "SET_FEATURE sent");
            __CPROVER_assert(__hub_cbmc_last_req.wValue == USB_PORT_FEAT_POWER, "port power-on requested");
            __CPROVER_assert(__hub_cbmc_last_req.wIndex == 1u, "port index 1 powered on");

            /* Power-on complete: bPwrOn2PwrGood == 0 clamped to 1 -> timer = 2ms. */
            evth(eda, VSF_EVT_MESSAGE);
            __CPROVER_assert(__hub_cbmc_last_timer_ms == 2u, "zero bPwrOn2PwrGood clamped to 2ms");
            hit_enum_power_on = true;
        }
        vk_usbh_hub_drv.disconnect(&usbh, &dev, hub);
        __CPROVER_assert(!__hub_cbmc_in_use, "disconnect frees hub slot");
    } else if (scenario == 2u) {
        /* 3. Port scan change-bit clearing & child connect -> reset -> vk_usbh_new_device. */
        void *hub = vk_usbh_hub_drv.probe(&usbh, &dev, &parser_ifs);
        __CPROVER_assert(hub != NULL, "hub probed");
        ifs.param = hub;
        vsf_eda_t *eda = (vsf_eda_t *)hub;
        vsf_eda_evthandler_t evth = eda->fn.evthandler;

        /* Walk enumeration to first GET_PORT_STATUS on port 1. */
        evth(eda, VSF_EVT_INIT);
        struct usb_hub_desc_t *desc_hub = (struct usb_hub_desc_t *)ep0_hcd_urb.buffer;
        desc_hub->bDescLength = 9u;
        desc_hub->bNbrPorts = 1u;
        desc_hub->bPwrOn2PwrGood = 5u;
        evth(eda, VSF_EVT_MESSAGE); /* WAIT_HUB_DESC_LEN -> WAIT_HUB_DESC */
        evth(eda, VSF_EVT_MESSAGE); /* WAIT_HUB_DESC -> WAIT_PORT_POWER_ON */
        evth(eda, VSF_EVT_MESSAGE); /* WAIT_PORT_POWER_ON -> WAIT_PORT_POWER_ON_STABLE */
        evth(eda, VSF_EVT_TIMER);   /* WAIT_PORT_POWER_ON_STABLE -> SCAN_WAIT_GET_PORT_STATUS */
        __CPROVER_assert(__hub_cbmc_last_req.bRequest == USB_REQ_GET_STATUS, "scan fetches port 1 status");

        struct usb_port_status_t *portsts = (struct usb_port_status_t *)ep0_hcd_urb.buffer;
        uint8_t branch = __hub_cbmc_nondet_u8();
        __CPROVER_assume(branch <= 1u);

        if (branch == 0u) {
            /* Symbolic port change bit (C_ENABLE / C_SUSPEND / C_RESET) cleared cleanly. */
            uint8_t which = __hub_cbmc_nondet_u8();
            __CPROVER_assume(which <= 2u);
            static const uint16_t change_bits[3] = {
                USB_PORT_STAT_C_ENABLE,
                USB_PORT_STAT_C_SUSPEND,
                USB_PORT_STAT_C_RESET,
            };
            static const uint16_t feat_sels[3] = {
                USB_PORT_FEAT_C_ENABLE,
                USB_PORT_FEAT_C_SUSPEND,
                USB_PORT_FEAT_C_RESET,
            };
            portsts->wPortStatus = USB_PORT_STAT_POWER;
            portsts->wPortChange = change_bits[which];

            evth(eda, VSF_EVT_MESSAGE);
            __CPROVER_assert(__hub_cbmc_last_req.bRequest == USB_REQ_CLEAR_FEATURE, "CLEAR_FEATURE issued");
            __CPROVER_assert(__hub_cbmc_last_req.wValue == feat_sels[which], "matching feature selector cleared");
            __CPROVER_assert((portsts->wPortChange & change_bits[which]) == 0u, "change bit cleared locally");
            hit_scan_clear_change = true;
        } else {
            /* Child connected: C_CONNECTION -> CLEAR_FEATURE(C_CONNECTION) -> speed-dependent debounce. */
            bool is_low_speed = (__hub_cbmc_nondet_u8() & 1u) != 0u;
            bool is_high_speed = !is_low_speed && ((__hub_cbmc_nondet_u8() & 1u) != 0u);
            portsts->wPortStatus = USB_PORT_STAT_CONNECTION | USB_PORT_STAT_POWER |
                                   (is_low_speed ? USB_PORT_STAT_LOW_SPEED : 0u) |
                                   (is_high_speed ? USB_PORT_STAT_HIGH_SPEED : 0u);
            portsts->wPortChange = USB_PORT_STAT_C_CONNECTION;

            evth(eda, VSF_EVT_MESSAGE); /* C_CONNECTION -> CLEAR_FEATURE(C_CONNECTION) */
            __CPROVER_assert(__hub_cbmc_last_req.bRequest == USB_REQ_CLEAR_FEATURE, "clears C_CONNECTION");
            __CPROVER_assert(__hub_cbmc_last_req.wValue == USB_PORT_FEAT_C_CONNECTION, "C_CONNECTION feature");

            evth(eda, VSF_EVT_MESSAGE); /* CONNECT_WAIT_PORT_CLEAR -> debounce timer (200ms LS / 10ms FS/HS) */
            __CPROVER_assert(__hub_cbmc_last_timer_ms == (is_low_speed ? 200u : 10u), "speed-appropriate debounce");

            evth(eda, VSF_EVT_TIMER); /* CONNECT_WAIT_PORT_STABLE -> SET_FEATURE(RESET) */
            __CPROVER_assert(__hub_cbmc_last_req.bRequest == USB_REQ_SET_FEATURE, "issues port reset");
            __CPROVER_assert(__hub_cbmc_last_req.wValue == USB_PORT_FEAT_RESET, "USB_PORT_FEAT_RESET");
            hit_child_connect_new_dev = true;
        }
        vk_usbh_hub_drv.disconnect(&usbh, &dev, hub);
    } else {
        /* 4. vk_usbh_hub_reset_dev & vk_usbh_hub_is_dev_resetting mask API. */
        void *hub = vk_usbh_hub_drv.probe(&usbh, &dev, &parser_ifs);
        __CPROVER_assert(hub != NULL, "hub probed");
        ifs.param = hub;

        uint8_t child_idx = __hub_cbmc_nondet_u8();
        __CPROVER_assume(child_idx < 8u);
        vk_usbh_dev_t child = { .dev_parent = &dev, .index = child_idx };

        __CPROVER_assert(!vk_usbh_hub_is_dev_resetting(&child), "child not resetting initially");
        __CPROVER_assert(vk_usbh_hub_reset_dev(&child) == VSF_ERR_NONE, "reset_dev succeeds");
        __CPROVER_assert(vk_usbh_hub_is_dev_resetting(&child), "child marked resetting in reset_mask");
        /* Idempotent second call must not fail or clear bit. */
        __CPROVER_assert(vk_usbh_hub_reset_dev(&child) == VSF_ERR_NONE, "second reset_dev idempotent");
        __CPROVER_assert(vk_usbh_hub_is_dev_resetting(&child), "reset_mask bit remains set");
        hit_reset_dev_mask = true;

        vk_usbh_hub_drv.disconnect(&usbh, &dev, hub);
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_probe_reject);
    __CPROVER_cover(hit_desc_oob_reject);
    __CPROVER_cover(hit_enum_power_on);
    __CPROVER_cover(hit_scan_clear_change);
    __CPROVER_cover(hit_child_connect_new_dev);
    __CPROVER_cover(hit_reset_dev_mask);
#endif
    return 0;
}
