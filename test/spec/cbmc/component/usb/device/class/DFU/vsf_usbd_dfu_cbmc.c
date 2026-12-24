/* @cbmc cfg=usb_ext unwind=4 lower_plooc=true extra_args=-DVSF_CBMC_USE_USBD=1,-DVSF_CBMC_USE_USBD_DFU=1,-std=gnu11 sources=source/component/usb/device/class/DFU/vsf_usbd_DFU.c */
/* Direct-link CBMC proof for real VSF component/usb/device/class/DFU/vsf_usbd_DFU.c:
 * 1. Symbolic DNLOAD wLength > transfer_size is always rejected in both
 *    request_prepare and request_process (without calling vsf_usbd_dfu_download
 *    or mutating DFU state/cur_size).
 * 2. Valid wLength <= transfer_size DNLOAD, block_idx mismatch rejection, 0-length
 *    manifest ladder, error/CLRSTATUS recovery, GETSTATE/ABORT/UPLOAD/fini. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_DFU_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/DFU/vsf_usbd_DFU.h"

static uint32_t __dfu_cbmc_dl_cnt = 0u;
static uint16_t __dfu_cbmc_last_size = 0u;
static uint8_t *__dfu_cbmc_last_buf = NULL;

vsf_err_t vsf_usbd_dfu_download(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t size)
{
    (void)dfu;
    (void)addr;
    __CPROVER_assert(size <= dfu->transfer_size, "download size never exceeds transfer_size");
    __dfu_cbmc_dl_cnt++;
    __dfu_cbmc_last_buf = buffer;
    __dfu_cbmc_last_size = size;
    return VSF_ERR_NONE;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint16_t __nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __verify_dnload_wlength_bounds(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_dfu_t *dfu)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    uint16_t wlen = __nondet_u16();
    uint16_t wval = __nondet_u16();

    req->bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_DNLOAD;
    req->wValue = wval;
    req->wLength = wlen;

    vsf_err_t prep_err = vk_usbd_dfu.request_prepare(dev, ifs);
    if (wlen > dfu->transfer_size) {
        __CPROVER_assert(prep_err == VSF_ERR_FAIL, "oversized wLength rejected in prepare");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == NULL, "rejected prepare clears buffer");
        __CPROVER_assert(dev->ctrl_handler.trans.size == 0u, "rejected prepare clears size");

        uint8_t state_before = dfu->status.bState;
        uint16_t cur_before = dfu->cur_size;
        uint16_t blk_before = dfu->block_idx;
        vsf_err_t proc_err = vk_usbd_dfu.request_process(dev, ifs);
        __CPROVER_assert(proc_err == VSF_ERR_FAIL, "oversized wLength rejected in process");
        __CPROVER_assert(__dfu_cbmc_dl_cnt == 0u, "oversized wLength never calls dfu_download");
        __CPROVER_assert(dfu->status.bState == state_before, "rejected process preserves bState");
        __CPROVER_assert(dfu->cur_size == cur_before, "rejected process preserves cur_size");
        __CPROVER_assert(dfu->block_idx == blk_before, "rejected process preserves block_idx");
    } else if (wval != dfu->block_idx) {
        __CPROVER_assert(prep_err == VSF_ERR_FAIL, "mismatched block_idx rejected in prepare");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == NULL, "mismatched block clears buffer");
        __CPROVER_assert(dev->ctrl_handler.trans.size == 0u, "mismatched block clears size");
    } else {
        __CPROVER_assert(prep_err == VSF_ERR_NONE, "valid DNLOAD prepare succeeds");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == dfu->transfer_buffer,
                         "valid DNLOAD uses transfer_buffer");
        __CPROVER_assert(dev->ctrl_handler.trans.size == dfu->transfer_size,
                         "valid DNLOAD sets trans.size == transfer_size");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE,
                         "valid DNLOAD process succeeds");
        __CPROVER_assert(__dfu_cbmc_dl_cnt == 1u, "valid DNLOAD invokes dfu_download once");
        __CPROVER_assert(__dfu_cbmc_last_size == wlen, "download receives exact wLength");
        __CPROVER_assert(dfu->cur_size == wlen, "cur_size tracks wLength");
        __CPROVER_assert(dfu->status.bState == ((wlen > 0u) ? DFU_dfuDNLOAD_SYNC : DFU_dfuMANIFEST_SYNC),
                         "valid DNLOAD transitions to expected sync state");
    }
}

static void __verify_dnload_complete_and_manifest(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_dfu_t *dfu)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    req->bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_DNLOAD;
    req->wValue = 0u;
    req->wLength = 0u;

    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE, "0-len DNLOAD prepare OK");
    __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "0-len DNLOAD process OK");
    vk_usbd_dfu_downloaded(dfu, VSF_ERR_NONE);
    __CPROVER_assert(dfu->status.bState == DFU_dfuMANIFEST_SYNC, "0-len stays MANIFEST_SYNC");
    __CPROVER_assert(dfu->block_idx == 1u, "block_idx increments");

    req->bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_GETSTATUS;
    req->wLength = sizeof(usb_dfu_status_t);
    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE, "GETSTATUS prepare OK");
    __CPROVER_assert(dfu->status.bState == DFU_dfuMANIFEST_SYNC, "GETSTATUS prepare keeps MANIFEST_SYNC");
    __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "GETSTATUS process OK");
    __CPROVER_assert(dfu->status.bState == DFU_dfuMANIFEST, "GETSTATUS process transitions to MANIFEST");
}

static void __verify_error_and_misc(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_dfu_t *dfu)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    req->bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_DNLOAD;
    req->wValue = 0u;
    req->wLength = 16u;
    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE, "DNLOAD prepare OK");
    __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "DNLOAD process OK");

    vk_usbd_dfu_downloaded(dfu, VSF_ERR_FAIL);
    __CPROVER_assert(dfu->status.bState == DFU_dfuERROR, "failed download enters dfuERROR");
    __CPROVER_assert(dfu->status.bStatus == DFU_errPROG, "failed download sets errPROG");

    req->bRequest = USB_DFUREQ_CLRSTATUS;
    req->wLength = 0u;
    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE, "CLRSTATUS prepare OK");
    __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "CLRSTATUS process OK");
    __CPROVER_assert(dfu->status.bState == DFU_dfuIDLE, "CLRSTATUS restores dfuIDLE");

    req->bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_UPLOAD;
    req->wLength = 16u;
    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_FAIL, "UPLOAD rejected");
    __CPROVER_assert(vk_usbd_dfu.fini(dev, ifs) == VSF_ERR_NONE, "DFU fini succeeds");
}

int main(void)
{
    uint8_t xfer_buf[64] = { 0 };
    vk_usbd_dfu_t dfu = {
        .protocol = 2u,
        .attribute = 0x0Du,
        .transfer_size = sizeof(xfer_buf),
        .transfer_buffer = xfer_buf,
    };
    memset(&dfu.status, 0xA5, sizeof(dfu.status));

    vk_usbd_ifs_t ifs = { .class_op = &vk_usbd_dfu, .class_param = &dfu };
    vk_usbd_cfg_t cfg = { .num_of_ifs = 1u, .ifs = &ifs };
    vk_usbd_dev_t dev = { .num_of_config = 1u, .config = &cfg };

    __CPROVER_assert(vk_usbd_dfu.init(&dev, &ifs) == VSF_ERR_NONE, "DFU init succeeds");
    __CPROVER_assert(dfu.status.bState == DFU_dfuIDLE, "DFU starts in dfuIDLE");
    __CPROVER_assert(dfu.status.iString == 0u, "DFU init clears status");

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 2u);
    if (scenario == 0u) {
        __verify_dnload_wlength_bounds(&dev, &ifs, &dfu);
    } else if (scenario == 1u) {
        __verify_dnload_complete_and_manifest(&dev, &ifs, &dfu);
    } else {
        __verify_error_and_misc(&dev, &ifs, &dfu);
    }
    return 0;
}
