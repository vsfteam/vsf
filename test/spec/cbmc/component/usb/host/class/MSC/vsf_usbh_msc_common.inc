/* Direct-link CBMC proof for real VSF component/usb/host/class/MSC/vsf_usbh_msc.c:
 * verifies CSW length/signature/tag/status validation in execute Reply stage,
 * GET_MAX_LUN stall/failure fallback (unlocks ep0.crit and exposes 1 LUN),
 * max_lun clamping and disconnect cleanup (unlocks ep0.crit if locked, deletes
 * exact scsi_dev_num instances, and terminates/frees msc EDA). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_SCSI_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/MSC/vsf_usbh_msc.h"
#include "component/scsi/vsf_scsi.h"

#ifndef VSF_CBMC_MSC_MODE
#   define VSF_CBMC_MSC_MODE 0
#endif

static uint64_t __msc_cbmc_slot[32];
static bool __msc_cbmc_in_use = false;

static vsf_eda_t *__msc_cbmc_eda = NULL;
static vsf_sync_t *__msc_cbmc_ep0_crit = NULL;
static int __msc_cbmc_ep0_crit_held = 0;
static int __msc_cbmc_msc_crit_held = 0;
static uint32_t __msc_cbmc_scsi_new_cnt = 0u;
static uint32_t __msc_cbmc_scsi_del_cnt = 0u;
static vk_scsi_t *__msc_cbmc_scsi0 = NULL;
static vsf_err_t __msc_cbmc_ctrl_ret = VSF_ERR_NONE;
static void *__msc_cbmc_cur_msg = NULL;
static uintptr_t __msc_cbmc_last_return = 0u;
static bool __msc_cbmc_returned = false;

static vk_usbh_hcd_urb_t __msc_cbmc_urbs[4];
static uint8_t __msc_cbmc_urb_idx = 0u;
static vk_usbh_hcd_urb_t *__msc_cbmc_last_urb = NULL;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size <= sizeof(__msc_cbmc_slot), "msc allocation fits static slot");
    __CPROVER_assert(!__msc_cbmc_in_use, "single-slot allocator not double-allocated");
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
    if (buffer == (void *)__msc_cbmc_slot) {
        __msc_cbmc_in_use = false;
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

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __msc_cbmc_eda = this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    if ((this_ptr != NULL) && (this_ptr->on_terminate != NULL)) {
        this_ptr->on_terminate(this_ptr);
    }
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return __msc_cbmc_cur_msg;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    __msc_cbmc_returned = true;
    __msc_cbmc_last_return = return_value;
    return true;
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
    (void)timeout;
    if (this_ptr == __msc_cbmc_ep0_crit) {
        __msc_cbmc_ep0_crit_held++;
    } else {
        __msc_cbmc_msc_crit_held++;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    if (this_ptr == __msc_cbmc_ep0_crit) {
        __msc_cbmc_ep0_crit_held--;
    } else {
        __msc_cbmc_msc_crit_held--;
    }
    return VSF_ERR_NONE;
}

vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_SYNC_GET;
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    (void)urb;
    (void)dev;
    (void)desc_ep;
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    __CPROVER_assert(__msc_cbmc_urb_idx < 4u, "urb slot capacity sufficient");
    vk_usbh_hcd_urb_t *hcd_urb = &__msc_cbmc_urbs[__msc_cbmc_urb_idx++];
    hcd_urb->pipe.size = 64u;
    hcd_urb->pipe.endpoint = 1u;
    hcd_urb->pipe.dir_in1out0 = 1u;
    urb->urb_hcd = hcd_urb;
    return VSF_ERR_NONE;
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    if (urb != NULL) {
        urb->urb_hcd = NULL;
    }
}

vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb)
{
    (void)urb;
    vk_usbh_pipe_t pipe = { 0 };
    pipe.size = 64u;
    pipe.endpoint = 1u;
    pipe.dir_in1out0 = 1u;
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

vsf_err_t vk_usbh_submit_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    __msc_cbmc_last_urb = urb->urb_hcd;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh;
    (void)dev;
    (void)req;
    return __msc_cbmc_ctrl_ret;
}

vsf_err_t vk_usbh_clear_endpoint_halt(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t endpoint)
{
    (void)usbh;
    (void)dev;
    (void)endpoint;
    return VSF_ERR_NONE;
}

usb_endpoint_desc_t *vk_usbh_get_next_ep_descriptor(usb_endpoint_desc_t *desc_ep, uint_fast16_t size)
{
    if ((desc_ep == NULL) || (size <= desc_ep->bLength)) {
        return NULL;
    }
    return (usb_endpoint_desc_t *)((uintptr_t)desc_ep + desc_ep->bLength);
}

uint_fast8_t vk_scsi_get_command_len(uint8_t *cbd)
{
    (void)cbd;
    return 6u;
}

bool vk_scsi_get_rw_param(uint8_t *scsi_cmd, uint64_t *addr, uint32_t *size)
{
    (void)scsi_cmd;
    (void)addr;
    (void)size;
    return false;
}

void vsf_scsi_on_new(vk_scsi_t *scsi)
{
    if (0u == __msc_cbmc_scsi_new_cnt) {
        __msc_cbmc_scsi0 = scsi;
    }
    __msc_cbmc_scsi_new_cnt++;
}

void vsf_scsi_on_delete(vk_scsi_t *scsi)
{
    (void)scsi;
    __msc_cbmc_scsi_del_cnt++;
}

static uint8_t __msc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void *__msc_probe_fixture(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
                                 vk_usbh_ifs_t *ifs, vk_usbh_hcd_urb_t *ep0_urb)
{
    memset(usbh, 0, sizeof(*usbh));
    memset(dev, 0, sizeof(*dev));
    memset(ifs, 0, sizeof(*ifs));
    memset(ep0_urb, 0, sizeof(*ep0_urb));
    dev->ep0.urb.urb_hcd = ep0_urb;
    dev->ifs = ifs;
    dev->num_of_ifs = 1u;
    ifs->drv = &vk_usbh_msc_drv;
    __msc_cbmc_ep0_crit = &dev->ep0.crit;

    static uint8_t desc_buf[USB_DT_INTERFACE_SIZE + 2u * USB_DT_ENDPOINT_SIZE] = {
        USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 2u, USB_CLASS_MASS_STORAGE, 6u, 0x50u, 0u,
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_BULK, 64u, 0u, 0u,
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x01u, USB_ENDPOINT_XFER_BULK, 64u, 0u, 0u,
    };
    vk_usbh_ifs_alt_parser_t alt = {
        .desc_ifs = (struct usb_interface_desc_t *)desc_buf,
        .desc_ep = (struct usb_endpoint_desc_t *)(desc_buf + USB_DT_INTERFACE_SIZE),
        .desc_size = sizeof(desc_buf),
        .num_of_ep = 2u,
    };
    vk_usbh_ifs_parser_t parser_ifs = { .parser_alt = &alt, .ifs = ifs };
    return vk_usbh_msc_drv.probe(usbh, dev, &parser_ifs);
}

#if VSF_CBMC_MSC_MODE == 0
int main(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs;
    vk_usbh_hcd_urb_t ep0_urb;
    uint8_t scenario = __msc_nondet_u8();
    __CPROVER_assume(scenario <= 2u);

    __msc_cbmc_ctrl_ret = (scenario == 0u) ? VSF_ERR_FAIL : VSF_ERR_NONE;
    void *msc = __msc_probe_fixture(&usbh, &dev, &ifs, &ep0_urb);
    __CPROVER_assert((msc != NULL) && (__msc_cbmc_eda != NULL), "msc probe succeeds");

    __msc_cbmc_eda->fn.evthandler(__msc_cbmc_eda, VSF_EVT_INIT);

    if (scenario == 0u) {
        /* 1. GET_MAX_LUN stall/failure unlocks ep0.crit and exposes 1 LUN. */
        __CPROVER_assert(__msc_cbmc_ep0_crit_held == 0, "ep0.crit unlocked after GET_MAX_LUN fail");
        __CPROVER_assert(__msc_cbmc_scsi_new_cnt == 1u, "GET_MAX_LUN stall creates 1 scsi device");
        vk_usbh_msc_drv.disconnect(&usbh, &dev, msc);
        __CPROVER_assert(__msc_cbmc_scsi_del_cnt == 1u, "disconnect deletes exact 1 scsi device");
        __CPROVER_assert(!__msc_cbmc_in_use, "disconnect terminates eda and frees msc");
    } else if (scenario == 1u) {
        /* 2. Disconnect before GET_MAX_LUN completion unlocks ep0.crit and deletes 0 devices. */
        __CPROVER_assert(__msc_cbmc_ep0_crit_held == 1, "ep0.crit held while waiting for GET_MAX_LUN");
        vk_usbh_msc_drv.disconnect(&usbh, &dev, msc);
        __CPROVER_assert(__msc_cbmc_ep0_crit_held == 0, "disconnect unlocks ep0.crit");
        __CPROVER_assert(__msc_cbmc_scsi_del_cnt == 0u, "disconnect deletes 0 scsi devs when none created");
        __CPROVER_assert(!__msc_cbmc_in_use, "disconnect terminates eda and frees msc");
    } else {
        /* 3. GET_MAX_LUN message clamps max_lun and exposes matching scsi_dev_num. */
        uint8_t raw_lun = __msc_nondet_u8();
        __CPROVER_assume(raw_lun <= 3u);
        uint8_t *lun_buf = (uint8_t *)ep0_urb.buffer;
        *lun_buf = raw_lun;
        __msc_cbmc_eda->fn.evthandler(__msc_cbmc_eda, VSF_EVT_MESSAGE);
        uint32_t expected_num = (raw_lun >= VSF_USBH_MSC_CFG_MAX_LUN)
                                ? (uint32_t)VSF_USBH_MSC_CFG_MAX_LUN
                                : ((uint32_t)raw_lun + 1u);
        __CPROVER_assert(__msc_cbmc_ep0_crit_held == 0, "ep0.crit unlocked on GET_MAX_LUN reply");
        __CPROVER_assert(__msc_cbmc_scsi_new_cnt == expected_num, "exact scsi_dev_num created");
        vk_usbh_msc_drv.disconnect(&usbh, &dev, msc);
        __CPROVER_assert(__msc_cbmc_scsi_del_cnt == expected_num, "disconnect deletes exact scsi_dev_num");
        __CPROVER_assert(!__msc_cbmc_in_use, "disconnect frees msc");
    }

    return 0;
}
#else
typedef struct __msc_peda_frame_t {
    uintptr_t pthis;
    vsf_peda_arg(vk_scsi_execute) local;
} __msc_peda_frame_t;

int main(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs;
    vk_usbh_hcd_urb_t ep0_urb;

    __msc_cbmc_ctrl_ret = VSF_ERR_NONE;
    void *msc = __msc_probe_fixture(&usbh, &dev, &ifs, &ep0_urb);
    __CPROVER_assert((msc != NULL) && (__msc_cbmc_eda != NULL), "msc probe succeeds");
    __msc_cbmc_eda->fn.evthandler(__msc_cbmc_eda, VSF_EVT_INIT);
    *(uint8_t *)ep0_urb.buffer = 0u;
    __msc_cbmc_eda->fn.evthandler(__msc_cbmc_eda, VSF_EVT_MESSAGE);
    __CPROVER_assert(__msc_cbmc_scsi0 != NULL, "scsi device 0 registered");

    uint8_t cdb[6] = { 0x12u, 0u, 0u, 0u, 4u, 0u };
    uint8_t data_buf[4] = { 0 };
    __msc_peda_frame_t frame = { 0 };
    frame.pthis = (uintptr_t)__msc_cbmc_scsi0;
    frame.local.cbd = cdb;
    frame.local.mem.buffer = data_buf;
    frame.local.mem.size = sizeof(data_buf);

    vsf_param_eda_evthandler_t exec_fn = (vsf_param_eda_evthandler_t)__msc_cbmc_scsi0->drv->execute;

    /* Stage 1: CBW submission & completion */
    exec_fn((uintptr_t)&frame.local, VSF_EVT_INIT);
    __CPROVER_assert(__msc_cbmc_msc_crit_held == 1, "msc crit held during execute");
    __msc_cbmc_last_urb->status = URB_OK;
    __msc_cbmc_last_urb->actual_length = sizeof(usb_msc_cbw_t);
    __msc_cbmc_cur_msg = __msc_cbmc_last_urb;
    exec_fn((uintptr_t)&frame.local, VSF_EVT_MESSAGE);

    /* Stage 2: DATA submission & completion */
    __msc_cbmc_last_urb->status = URB_OK;
    __msc_cbmc_last_urb->actual_length = 4u;
    __msc_cbmc_cur_msg = __msc_cbmc_last_urb;
    exec_fn((uintptr_t)&frame.local, VSF_EVT_MESSAGE);

    /* Stage 3: CSW reply validation across truncated, bad sig, bad tag, bad status, valid */
    usb_msc_csw_t *csw = (usb_msc_csw_t *)__msc_cbmc_last_urb->buffer;
    __msc_cbmc_last_urb->status = URB_OK;
    __msc_cbmc_last_urb->actual_length = sizeof(usb_msc_csw_t);
    csw->dCSWSignature = cpu_to_le32(USB_MSC_CSW_SIGNATURE);
    csw->dCSWTag = cpu_to_le32(0x5A5A5A5Au);
    csw->dCSWStatus = 0u;

    uint8_t csw_case = __msc_nondet_u8();
    __CPROVER_assume(csw_case <= 4u);
    if (csw_case == 0u) {
        __msc_cbmc_last_urb->actual_length = sizeof(usb_msc_csw_t) - 1u;
    } else if (csw_case == 1u) {
        csw->dCSWSignature = cpu_to_le32(0xDEADBEEFu);
    } else if (csw_case == 2u) {
        csw->dCSWTag = cpu_to_le32(0x12345678u);
    } else if (csw_case == 3u) {
        csw->dCSWStatus = 1u;
    }

    __msc_cbmc_cur_msg = __msc_cbmc_last_urb;
    exec_fn((uintptr_t)&frame.local, VSF_EVT_MESSAGE);
    __CPROVER_assert(__msc_cbmc_returned && (__msc_cbmc_msc_crit_held == 0), "execute returned and released crit");
    if (csw_case == 4u) {
        __CPROVER_assert(__msc_cbmc_last_return == 4u, "valid CSW returns transferred length");
    } else {
        __CPROVER_assert(__msc_cbmc_last_return == (uintptr_t)VSF_ERR_FAIL, "invalid CSW rejected with VSF_ERR_FAIL");
    }

    vk_usbh_msc_drv.disconnect(&usbh, &dev, msc);
    __CPROVER_assert(!__msc_cbmc_in_use, "disconnect cleans up msc instance");
    return 0;
}
#endif
