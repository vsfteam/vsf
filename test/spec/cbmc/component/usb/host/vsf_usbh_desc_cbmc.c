/* @cbmc cfg=usb unwind=6 lower_plooc=true extra_args=-DVSF_CBMC_USE_USBH=1,-DVSF_CBMC_USE_KERNEL=1,-std=gnu11 sources=source/component/usb/host/vsf_usbh.c,source/component/usb/host/class/HID/vsf_usbh_HID.c,source/utilities/template/vsf_list.c,source/utilities/template/vsf_bitmap.c,source/hal/arch/vsf_arch_abstraction.c */
/* Direct-link CBMC proof for real VSF component/usb/host/vsf_usbh.c and
 * component/usb/host/class/HID/vsf_usbh_hid.c:
 * verifies untrusted USB descriptor TLV parsing in vk_usbh_get_extra_descriptor
 * and vk_usbh_get_next_ep_descriptor (zero-length infinite-loop rejection,
 * truncated-descriptor OOB safety, USB_DT_SS_ENDPOINT_COMP bounds, invalid
 * bLength/bDescriptorType handling) and vk_usbh_hid_probe / vk_usbh_get_pipe_from_ep_desc. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_HID_CLASS_IMPLEMENT
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HID/vsf_usbh_HID.h"

extern void *vk_usbh_hid_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_parser_t *parser_ifs,
                               uint_fast32_t obj_size, bool has_hid_desc);

/* Minimal static-slot allocator & kernel stubs required by real vsf_usbh.c and vsf_usbh_hid.c. */
static vk_usbh_hid_teda_t __usbh_cbmc_hid_slot;
static bool __usbh_cbmc_hid_in_use = false;

static bool __desc_cbmc_hit_tlv_found = false;
static bool __desc_cbmc_hit_tlv_zero_len_reject = false;
static bool __desc_cbmc_hit_tlv_truncated_reject = false;
static bool __desc_cbmc_hit_tlv_not_found = false;
static bool __desc_cbmc_hit_hid_probe_ok = false;
static bool __desc_cbmc_hit_hid_probe_reject = false;
static bool __desc_cbmc_hit_next_ep_ok = false;
static bool __desc_cbmc_hit_next_ep_ss_comp = false;
static bool __desc_cbmc_hit_next_ep_reject = false;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size <= sizeof(__usbh_cbmc_hid_slot), "usbh_malloc fits in static slot");
    __CPROVER_assert(!__usbh_cbmc_hid_in_use, "single-slot allocator not double-allocated");
    __usbh_cbmc_hid_in_use = true;
    return &__usbh_cbmc_hid_slot;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == &__usbh_cbmc_hid_slot) {
        __usbh_cbmc_hid_in_use = false;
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
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    (void)msg;
    return VSF_ERR_NONE;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return NULL;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    (void)this_ptr;
    (void)cur_value;
    (void)max_value;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)this_ptr;
    (void)timeout;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

static uint8_t __usbh_desc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint16_t __usbh_desc_nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

enum {
    USBH_DESC_TLV_MAX = 8,
    USBH_NEXT_EP_MAX  = 12,
};

static void __desc_cbmc_scenario_tlv(void)
{
    uint8_t buf[USBH_DESC_TLV_MAX];
    __CPROVER_havoc_object(&buf);

    uint16_t size = __usbh_desc_nondet_u16();
    __CPROVER_assume(size <= USBH_DESC_TLV_MAX);
    uint8_t target_type = __usbh_desc_nondet_u8();
    void *found_ptr = NULL;

    int16_t off = vk_usbh_get_extra_descriptor(buf, size, target_type, &found_ptr);
    if (off >= 0) {
        __CPROVER_assert((uint32_t)off + 2u <= (uint32_t)size, "match header within buffer");
        __CPROVER_assert(found_ptr == (void *)(buf + off), "returned ptr matches offset");
        uint8_t blen = buf[off];
        uint8_t btype = buf[off + 1];
        __CPROVER_assert(blen >= 2u, "matched descriptor has bLength >= 2");
        __CPROVER_assert((uint32_t)off + (uint32_t)blen <= (uint32_t)size, "matched descriptor fits in size");
        __CPROVER_assert(btype == target_type, "matched descriptor has target type");
        __desc_cbmc_hit_tlv_found = true;
    } else {
        __CPROVER_assert(off == -1, "miss returns -1");
        if ((size >= 2u) && (buf[0] == 0u)) {
            __desc_cbmc_hit_tlv_zero_len_reject = true;
        } else if ((size >= 2u) && (buf[0] > size)) {
            __desc_cbmc_hit_tlv_truncated_reject = true;
        } else {
            __desc_cbmc_hit_tlv_not_found = true;
        }
    }
}

static void __desc_cbmc_scenario_hid_probe(void)
{
    uint8_t desc_buf[USB_DT_INTERFACE_SIZE + 9u + USB_DT_ENDPOINT_SIZE] = {
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 1u, USB_CLASS_HID, 0u, 0u, 0u,
        9u, USB_DT_HID, 0x11u, 0x01u, 0u, 1u, USB_DT_REPORT, 0x40u, 0x00u,
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_INT, 64u, 0u, 1u,
    };

    bool corrupt_hid_type = (__usbh_desc_nondet_u8() & 1u) != 0u;
    bool corrupt_ep_len = (__usbh_desc_nondet_u8() & 1u) != 0u;
    uint8_t interval = __usbh_desc_nondet_u8();
    __CPROVER_assume((interval >= 1u) && (interval <= 16u));
    desc_buf[USB_DT_INTERFACE_SIZE + 9u + 6u] = interval;

    if (corrupt_hid_type) {
        desc_buf[USB_DT_INTERFACE_SIZE + 1u] = 0xFFu;
    }
    if (corrupt_ep_len) {
        desc_buf[USB_DT_INTERFACE_SIZE + 9u] = 4u;
    }

    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    dev.speed = USB_SPEED_FULL;
    dev.devnum = 2u;

    vk_usbh_ifs_t ifs = { .no = 0u, .num_of_alt = 1u, .cur_alt = 0u };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = (struct usb_interface_desc_t *)&desc_buf[0],
        .desc_ep = (struct usb_endpoint_desc_t *)&desc_buf[USB_DT_INTERFACE_SIZE + 9u],
        .desc_size = sizeof(desc_buf),
        .num_of_ep = 1u,
    };
    vk_usbh_ifs_parser_t parser_ifs = {
        .parser_alt = &alt,
        .ifs = &ifs,
    };

    vk_usbh_hid_teda_t *hid = vk_usbh_hid_probe(&usbh, &dev, &parser_ifs, sizeof(vk_usbh_hid_teda_t), true);
    if (corrupt_hid_type || corrupt_ep_len) {
        __CPROVER_assert(hid == NULL, "malformed HID/EP descriptor rejected cleanly");
        __desc_cbmc_hit_hid_probe_reject = true;
    } else {
        __CPROVER_assert(hid != NULL, "valid HID descriptor probe succeeds");
        __CPROVER_assert(hid->desc_len == 0x40u, "HID report descriptor length parsed");
        __CPROVER_assert(vk_usbh_urb_is_valid(&hid->urb_in), "interrupt IN URB pipe prepared");
        __CPROVER_assert(hid->urb_in.pipe.interval == interval, "FS INT interval preserved");
        __vsf_cbmc_usbh_free(hid);
        __desc_cbmc_hit_hid_probe_ok = true;
    }
}

static void __desc_cbmc_scenario_hs_pipe(void)
{
    vk_usbh_dev_t dev = { 0 };
    dev.speed = USB_SPEED_HIGH;
    dev.devnum = 3u;
    uint8_t interval = __usbh_desc_nondet_u8();
    __CPROVER_assume((interval >= 1u) && (interval <= 16u));

    struct usb_endpoint_desc_t ep = {
        .bLength = USB_DT_ENDPOINT_SIZE,
        .bDescriptorType = USB_DT_ENDPOINT,
        .bEndpointAddress = 0x82u,
        .bmAttributes = USB_ENDPOINT_XFER_INT,
        .wMaxPacketSize = 64u,
        .bInterval = interval,
    };
    vk_usbh_pipe_t pipe = vk_usbh_get_pipe_from_ep_desc(&dev, &ep);
    __CPROVER_assert(pipe.is_pipe == 1u, "pipe valid bit set");
    __CPROVER_assert(pipe.endpoint == 2u, "endpoint number decoded");
    __CPROVER_assert(pipe.dir_in1out0 == 1u, "IN direction decoded");
    __CPROVER_assert(pipe.interval == (uint16_t)(1u << (interval - 1u)), "HS INT interval = 2^(bInterval-1)");
}

static void __desc_cbmc_scenario_next_ep(void)
{
    uint8_t buf[USBH_NEXT_EP_MAX];
    __CPROVER_havoc_object(&buf);

    uint16_t size = __usbh_desc_nondet_u16();
    __CPROVER_assume(size <= USBH_NEXT_EP_MAX);
    bool pass_null = (__usbh_desc_nondet_u8() & 1u) != 0u;
    struct usb_endpoint_desc_t *arg = pass_null ? NULL : (struct usb_endpoint_desc_t *)buf;

    struct usb_endpoint_desc_t *next = vk_usbh_get_next_ep_descriptor(arg, size);
    if (pass_null) {
        __CPROVER_assert(next == NULL, "NULL descriptor returns NULL");
        __desc_cbmc_hit_next_ep_reject = true;
    } else if (next != NULL) {
        uintptr_t off = (uintptr_t)next - (uintptr_t)buf;
        __CPROVER_assert((size >= 2u) && (buf[0] >= 2u) && ((uintptr_t)buf[0] < (uintptr_t)size),
                         "initial descriptor fits before next");
        __CPROVER_assert((off >= (uintptr_t)buf[0]) && (off + 2u <= (uintptr_t)size),
                         "next descriptor header within bounds");
        __CPROVER_assert((next->bLength >= 2u) && (off + (uintptr_t)next->bLength <= (uintptr_t)size),
                         "next descriptor payload fits within size");
        if (buf[buf[0] + 1u] == USB_DT_SS_ENDPOINT_COMP) {
            __CPROVER_assert(off == (uintptr_t)buf[0] + (uintptr_t)buf[buf[0]],
                             "USB_DT_SS_ENDPOINT_COMP skipped accurately");
            __desc_cbmc_hit_next_ep_ss_comp = true;
        } else {
            __CPROVER_assert(off == (uintptr_t)buf[0], "adjacent descriptor returned directly");
            __desc_cbmc_hit_next_ep_ok = true;
        }
    } else {
        __desc_cbmc_hit_next_ep_reject = true;
    }
}

int main(void)
{
    uint8_t scenario = __usbh_desc_nondet_u8();
    __CPROVER_assume(scenario <= 3u);

    if (scenario == 0u) {
        __desc_cbmc_scenario_tlv();
    } else if (scenario == 1u) {
        __desc_cbmc_scenario_hid_probe();
    } else if (scenario == 2u) {
        __desc_cbmc_scenario_hs_pipe();
    } else {
        __desc_cbmc_scenario_next_ep();
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(__desc_cbmc_hit_tlv_found);
    __CPROVER_cover(__desc_cbmc_hit_tlv_zero_len_reject);
    __CPROVER_cover(__desc_cbmc_hit_tlv_truncated_reject);
    __CPROVER_cover(__desc_cbmc_hit_tlv_not_found);
    __CPROVER_cover(__desc_cbmc_hit_hid_probe_ok);
    __CPROVER_cover(__desc_cbmc_hit_hid_probe_reject);
    __CPROVER_cover(__desc_cbmc_hit_next_ep_ok);
    __CPROVER_cover(__desc_cbmc_hit_next_ep_ss_comp);
    __CPROVER_cover(__desc_cbmc_hit_next_ep_reject);
#endif
    return 0;
}
