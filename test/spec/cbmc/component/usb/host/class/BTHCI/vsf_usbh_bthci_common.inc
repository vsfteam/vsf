/* Direct-link CBMC proof for real VSF component/usb/host/class/BTHCI/vsf_usbh_BTHCI.c
 * (PR #405): proves probe failure cleanup passes non-NULL bthci->usbh/dev to
 * free_urb, bmAttributes masks USB_ENDPOINT_XFERTYPE_MASK, ACL IN/OUT counts use
 * ACL macros instead of SCO macros, and ep0.crit / ocb->is_busy roll back cleanly
 * on set_interface failure, disconnect, and failed cmd/acl sends. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifndef VSF_CBMC_BTHCI_MODE
#define VSF_CBMC_BTHCI_MODE 0
#endif

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/BTHCI/vsf_usbh_BTHCI.h"

enum {
    BTHCI_CBMC_MAX_URBS = 8,
};

static uint64_t          __bthci_slot[128];
static bool              __bthci_in_use = false;
static vk_usbh_hcd_urb_t __urb_pool[BTHCI_CBMC_MAX_URBS];
static uint8_t           __urb_next = 0u;
static uint8_t           __urb_bufs[BTHCI_CBMC_MAX_URBS][64];
static int32_t           __ep0_crit_depth = 0;
static vsf_err_t         __set_ifs_ret = VSF_ERR_NONE;
static vsf_err_t         __ctrl_msg_ret = VSF_ERR_NONE;
static vsf_err_t         __submit_urb_ret = VSF_ERR_NONE;
static uint32_t          __submit_cnt = 0u;
static uint32_t          __remove_ifs_cnt = 0u;
static uint32_t          __unlink_cnt = 0u;
static vk_usbh_hcd_urb_t __ep0_hcd_urb;
static vsf_eda_t        *__last_eda = NULL;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size <= sizeof(__bthci_slot), "bthci fits static slot");
    __CPROVER_assert(!__bthci_in_use, "single bthci slot not double allocated");
    __bthci_in_use = true;
    return __bthci_slot;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == (void *)__bthci_slot) {
        __CPROVER_assert(__bthci_in_use, "no double free bthci");
        __bthci_in_use = false;
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms) { return (vsf_systimer_tick_t)time_ms; }

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __last_eda = this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    if ((this_ptr != NULL) && (this_ptr->on_terminate != NULL)) {
        this_ptr->on_terminate(this_ptr);
    }
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void) { return NULL; }

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)this_ptr;
    (void)timeout;
    __ep0_crit_depth++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    __CPROVER_assert(__ep0_crit_depth > 0, "ep0 crit release matches acquire");
    __ep0_crit_depth--;
    return VSF_ERR_NONE;
}

vk_usbh_pipe_t vk_usbh_get_pipe_from_ep_desc(vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    vk_usbh_pipe_t p = {
        .is_pipe = 1u,
        .size = le16_to_cpu(desc_ep->wMaxPacketSize),
        .endpoint = desc_ep->bEndpointAddress & 0x0Fu,
        .type = desc_ep->bmAttributes & 0x03u,
        .speed = dev->speed,
        .address = dev->devnum,
        .dir_in1out0 = (desc_ep->bEndpointAddress & USB_DIR_IN) != 0u ? 1u : 0u,
    };
    return p;
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    urb->pipe = vk_usbh_get_pipe_from_ep_desc(dev, desc_ep);
}

bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return (urb != NULL) && !urb->pipe.is_pipe && (urb->urb_hcd != NULL);
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    if (__urb_next >= BTHCI_CBMC_MAX_URBS) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    uint8_t idx = __urb_next++;
    __urb_pool[idx].pipe = urb->pipe;
    urb->urb_hcd = &__urb_pool[idx];
    return VSF_ERR_NONE;
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    __CPROVER_assert(usbh != NULL, "free_urb receives non-NULL usbh");
    if (vk_usbh_urb_is_alloced(urb)) {
        urb->pipe = urb->urb_hcd->pipe;
        urb->pipe.is_pipe = 1u;
        urb->urb_hcd = NULL;
    }
}

void vk_usbh_unlink_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    __CPROVER_assert(usbh != NULL, "unlink_urb receives non-NULL usbh");
    (void)urb;
    __unlink_cnt++;
}

void *vk_usbh_urb_alloc_buffer(vk_usbh_urb_t *urb, uint_fast16_t size)
{
    if ((urb == NULL) || (urb->urb_hcd == NULL) || (size > 64u)) {
        return NULL;
    }
    urb->urb_hcd->buffer = __urb_bufs[0];
    urb->urb_hcd->transfer_length = size;
    return __urb_bufs[0];
}

void *vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb) { return urb->urb_hcd->buffer; }
void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    if ((urb != NULL) && (urb->urb_hcd != NULL)) {
        urb->urb_hcd->buffer = buffer;
        urb->urb_hcd->transfer_length = size;
    }
}
int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb) { return urb->urb_hcd->status; }
uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb) { return urb->urb_hcd->actual_length; }

void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param)
{
    if ((urb != NULL) && (urb->urb_hcd != NULL)) {
        urb->urb_hcd->complete = complete;
        urb->urb_hcd->param = param;
    }
}

vsf_err_t vk_usbh_submit_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)urb;
    __submit_cnt++;
    return __submit_urb_ret;
}

vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t flags, vsf_eda_t *eda)
{
    (void)usbh;
    (void)urb;
    (void)flags;
    (void)eda;
    __submit_cnt++;
    return __submit_urb_ret;
}

vsf_err_t vk_usbh_set_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ifs, uint_fast8_t alt)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    (void)alt;
    return __set_ifs_ret;
}

vsf_err_t vk_usbh_control_msg_ex(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
                                 struct usb_ctrlrequest_t *req, uint_fast16_t flags, vsf_eda_t *eda)
{
    (void)usbh;
    (void)dev;
    (void)req;
    (void)flags;
    (void)eda;
    return __ctrl_msg_ret;
}

void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    __remove_ifs_cnt++;
}

static void __write_ep_desc(uint8_t *dst, uint8_t addr, uint8_t attr, uint16_t mps, uint8_t interval)
{
    dst[0] = USB_DT_ENDPOINT_SIZE;
    dst[1] = USB_DT_ENDPOINT;
    dst[2] = addr;
    dst[3] = attr;
    dst[4] = (uint8_t)(mps & 0xFFu);
    dst[5] = (uint8_t)(mps >> 8);
    dst[6] = interval;
}

static void __init_bthci_descriptors(struct usb_interface_desc_t *desc_ifs,
                                     uint8_t ep_buf[3u * USB_DT_ENDPOINT_SIZE],
                                     vk_usbh_ifs_alt_parser_t *alt,
                                     vk_usbh_ifs_t *ifs,
                                     vk_usbh_ifs_parser_t *parser_ifs)
{
    memset(desc_ifs, 0, sizeof(*desc_ifs));
    desc_ifs->bLength = USB_DT_INTERFACE_SIZE;
    desc_ifs->bDescriptorType = USB_DT_INTERFACE;
    desc_ifs->bInterfaceNumber = 0u;
    desc_ifs->bNumEndpoints = 3u;

    /* Set upper bmAttributes bits (e.g., usage/sync) to prove USB_ENDPOINT_XFERTYPE_MASK is applied. */
    __write_ep_desc(&ep_buf[0u * USB_DT_ENDPOINT_SIZE], 0x81u, (uint8_t)(USB_ENDPOINT_XFER_INT | 0x10u), 16u, 1u);
    __write_ep_desc(&ep_buf[1u * USB_DT_ENDPOINT_SIZE], 0x82u, (uint8_t)(USB_ENDPOINT_XFER_BULK | 0x20u), 64u, 0u);
    __write_ep_desc(&ep_buf[2u * USB_DT_ENDPOINT_SIZE], 0x02u, (uint8_t)(USB_ENDPOINT_XFER_BULK | 0x20u), 64u, 0u);

    memset(ifs, 0, sizeof(*ifs));
    ifs->no = 0u;
    ifs->num_of_alt = 1u;
    alt->desc_ifs = desc_ifs;
    alt->desc_ep = (struct usb_endpoint_desc_t *)ep_buf;
    alt->num_of_ep = 3u;
    parser_ifs->parser_alt = alt;
    parser_ifs->ifs = ifs;
}

#if VSF_CBMC_BTHCI_MODE == 0
static void __case_probe_and_acl_counts(void)
{
    struct usb_device_desc_t dd = { .idVendor = 0x1234u, .idProduct = 0x5678u };
    vk_usbh_dev_parser_t parser = { .desc_device = &dd };
    vk_usbh_t usbh = { .parser = &parser };
    vk_usbh_dev_t dev = { .devnum = 1u, .ep0 = { .urb = { .urb_hcd = &__ep0_hcd_urb } } };
    struct usb_interface_desc_t desc_ifs;
    uint8_t ep_buf[3u * USB_DT_ENDPOINT_SIZE];
    vk_usbh_ifs_alt_parser_t alt;
    vk_usbh_ifs_t ifs;
    vk_usbh_ifs_parser_t parser_ifs;
    __init_bthci_descriptors(&desc_ifs, ep_buf, &alt, &ifs, &parser_ifs);

    /* Probe failure (missing INT IN ep) must pass non-NULL bthci->usbh to free_urb. */
    ep_buf[2] = 0x01u;
    __CPROVER_assert(vk_usbh_bthci_drv.probe(&usbh, &dev, &parser_ifs) == NULL, "reject missing INT IN");
    __CPROVER_assert(!__bthci_in_use, "bthci freed on probe fail");

    /* Valid probe with upper bmAttributes bits verifies USB_ENDPOINT_XFERTYPE_MASK & ACL counts. */
    ep_buf[2] = 0x81u;
    void *bthci = vk_usbh_bthci_drv.probe(&usbh, &dev, &parser_ifs);
    __CPROVER_assert(bthci != NULL && __bthci_in_use, "masked bmAttributes probe succeeds");
    ifs.param = bthci;

    vsf_eda_t *eda = __last_eda;
    eda->fn.evthandler(eda, VSF_EVT_INIT);
    __ep0_hcd_urb.status = URB_OK;
    eda->fn.evthandler(eda, VSF_EVT_MESSAGE);
    __CPROVER_assert(__ep0_crit_depth == 0, "ep0.crit released after init");
    __CPROVER_assert(__submit_cnt == (1u + VSF_USBH_BTHCI_CFG_ACL_IN_NUM), "ACL_IN_NUM URBs submitted");

    uint8_t pkt[4] = { 1u, 2u, 3u, 4u };
    __CPROVER_assert(vk_usbh_bthci_send(bthci, 2u, pkt, 4u) == VSF_ERR_NONE, "1st ACL out succeeds");
    __CPROVER_assert(vk_usbh_bthci_can_send(bthci, 2u), "2nd ACL out slot available (ACL_OUT_NUM=2)");
    vk_usbh_bthci_drv.disconnect(&usbh, &dev, bthci);
    __CPROVER_assert(!__bthci_in_use, "disconnect frees bthci");
}
#else
static void __case_ep0_crit_and_send_rollback(void)
{
    struct usb_device_desc_t dd = { .idVendor = 0x1234u, .idProduct = 0x5678u };
    vk_usbh_dev_parser_t parser = { .desc_device = &dd };
    vk_usbh_t usbh = { .parser = &parser };
    vk_usbh_dev_t dev = { .devnum = 2u, .ep0 = { .urb = { .urb_hcd = &__ep0_hcd_urb } } };
    struct usb_interface_desc_t desc_ifs;
    uint8_t ep_buf[3u * USB_DT_ENDPOINT_SIZE];
    vk_usbh_ifs_alt_parser_t alt;
    vk_usbh_ifs_t ifs;
    vk_usbh_ifs_parser_t parser_ifs;
    __init_bthci_descriptors(&desc_ifs, ep_buf, &alt, &ifs, &parser_ifs);

    void *bthci = vk_usbh_bthci_drv.probe(&usbh, &dev, &parser_ifs);
    __CPROVER_assert(bthci != NULL, "probe succeeds");
    ifs.param = bthci;

    /* 1. Failed set_interface on VSF_EVT_INIT releases ep0.crit before remove_interface. */
    vsf_eda_t *eda = __last_eda;
    __set_ifs_ret = VSF_ERR_FAIL;
    eda->fn.evthandler(eda, VSF_EVT_INIT);
    __CPROVER_assert((__ep0_crit_depth == 0) && (__remove_ifs_cnt == 1u), "init fail releases ep0.crit");

    /* 2. Failed ACL submit rolls back ocb->is_busy. */
    uint8_t pkt[4] = { 1u, 2u, 3u, 4u };
    __submit_urb_ret = VSF_ERR_FAIL;
    __CPROVER_assert(vk_usbh_bthci_send(bthci, 2u, pkt, 4u) == VSF_ERR_FAIL, "failed ACL submit returns err");
    __submit_urb_ret = VSF_ERR_NONE;
    __CPROVER_assert(vk_usbh_bthci_can_send(bthci, 2u), "failed ACL submit cleared ocb->is_busy");

    /* 3. Failed CMD control_msg_ex releases ep0.crit and clears is_busy/is_ep0_claimed. */
    __ctrl_msg_ret = VSF_ERR_FAIL;
    __CPROVER_assert(vk_usbh_bthci_send(bthci, 1u, pkt, 4u) == VSF_ERR_FAIL, "failed cmd returns err");
    __CPROVER_assert((__ep0_crit_depth == 0) && vk_usbh_bthci_can_send(bthci, 1u), "cmd fail releases crit");

    /* 4. Disconnect while CMD holds ep0.crit releases ep0.crit and unlinks ep0.urb. */
    __ctrl_msg_ret = VSF_ERR_NONE;
    __CPROVER_assert(vk_usbh_bthci_send(bthci, 1u, pkt, 4u) == VSF_ERR_NONE, "cmd claimed ep0");
    __CPROVER_assert(__ep0_crit_depth == 1, "ep0.crit held by pending cmd");
    vk_usbh_bthci_drv.disconnect(&usbh, &dev, bthci);
    __CPROVER_assert((__ep0_crit_depth == 0) && (__unlink_cnt == 1u) && !__bthci_in_use,
                     "disconnect releases ep0.crit and frees bthci");
}
#endif

int main(void)
{
#if VSF_CBMC_BTHCI_MODE == 0
    __case_probe_and_acl_counts();
#else
    __case_ep0_crit_and_send_rollback();
#endif
    return 0;
}
