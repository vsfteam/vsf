/* @cbmc-json {"name": "vsf_usbd_dfu", "group": "component", "sources": ["source/component/usb/device/class/DFU/vsf_usbd_DFU.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_USBD_DFU=1", "-std=gnu11"], "unwind": 4, "cfg": "usb_ext", "lower_plooc": true, "mutants": [{"name": "allow_zero_dnload_in_dfuidle", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    if (request->wLength > 0) {\n        return (NULL != dfu->transfer_buffer)\n            && ((DFU_dfuIDLE == dfu->status.bState) || (DFU_dfuDNLOAD_IDLE == dfu->status.bState));\n    }\n    return DFU_dfuDNLOAD_IDLE == dfu->status.bState;", "replace": "    if (request->wLength > 0) {\n        return (NULL != dfu->transfer_buffer)\n            && ((DFU_dfuIDLE == dfu->status.bState) || (DFU_dfuDNLOAD_IDLE == dfu->status.bState));\n    }\n    return (DFU_dfuIDLE == dfu->status.bState) || (DFU_dfuDNLOAD_IDLE == dfu->status.bState);"}, {"name": "allow_clrstatus_any_state", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    case USB_DFUREQ_CLRSTATUS:\n        if (    (0 == request->wValue)\n            &&  (0 == request->wLength)\n            &&  (DFU_dfuERROR == dfu->status.bState)) {\n            result = VSF_ERR_NONE;\n        }\n        break;", "replace": "    case USB_DFUREQ_CLRSTATUS:\n        if ((0 == request->wValue) && (0 == request->wLength)) {\n            result = VSF_ERR_NONE;\n        }\n        break;"}, {"name": "allow_abort_in_dfuerror", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    case DFU_dfuMANIFEST_SYNC:\n    case DFU_dfuUPLOAD_IDLE:\n        return true;", "replace": "    case DFU_dfuMANIFEST_SYNC:\n    case DFU_dfuUPLOAD_IDLE:\n    case DFU_dfuERROR:\n        return true;"}, {"name": "stall_without_dfuerror", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    if (dfu->status.bState >= DFU_dfuIDLE) {\n        dfu->status.bState = DFU_dfuERROR;\n        dfu->status.bStatus = DFU_errSTALLEDPKT;", "replace": "    if (false && (dfu->status.bState >= DFU_dfuIDLE)) {\n        dfu->status.bState = DFU_dfuERROR;\n        dfu->status.bStatus = DFU_errSTALLEDPKT;"}, {"name": "ignore_getstatus_wvalue_wlength", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    case USB_DFUREQ_GETSTATUS:\n        if (    (0 == request->wValue)\n            &&  (sizeof(dfu->status) == request->wLength)\n            &&  __vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {", "replace": "    case USB_DFUREQ_GETSTATUS:\n        if (__vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {"}, {"name": "ignore_getstate_wvalue_wlength", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    case USB_DFUREQ_GETSTATE:\n        if (    (0 == request->wValue)\n            &&  (sizeof(dfu->status.bState) == request->wLength)\n            &&  __vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {", "replace": "    case USB_DFUREQ_GETSTATE:\n        if (__vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {"}, {"name": "getstate_allow_busy", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    case USB_DFUREQ_GETSTATE:\n        if (    (0 == request->wValue)\n            &&  (sizeof(dfu->status.bState) == request->wLength)\n            &&  __vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {", "replace": "    case USB_DFUREQ_GETSTATE:\n        if (    (0 == request->wValue)\n            &&  (sizeof(dfu->status.bState) == request->wLength)) {"}, {"name": "getstate_process_allow_busy", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    case USB_DFUREQ_GETSTATE:\n        if (    (0 != request->wValue)\n            ||  (sizeof(dfu->status.bState) != request->wLength)\n            ||  !__vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {", "replace": "    case USB_DFUREQ_GETSTATE:\n        if (    (0 != request->wValue)\n            ||  (sizeof(dfu->status.bState) != request->wLength)) {"}, {"name": "upload_ignore_can_upload", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "    return  ((dfu->attribute & 0x02) != 0)\n        &&  ((DFU_dfuIDLE == dfu->status.bState) || (DFU_dfuUPLOAD_IDLE == dfu->status.bState))", "replace": "    return  true\n        &&  ((DFU_dfuIDLE == dfu->status.bState) || (DFU_dfuUPLOAD_IDLE == dfu->status.bState))"}, {"name": "upload_ignore_wlen_bound", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "find": "        &&  (request->wLength > 0)\n        &&  (request->wLength <= dfu->transfer_size)", "replace": "        &&  (request->wLength > 0)"}]} */
/* Direct-link CBMC proof for real VSF component/usb/device/class/DFU/vsf_usbd_DFU.c:
 * 1. Symbolic DNLOAD wLength > transfer_size, wLength == 0 in dfuIDLE, and stall transitions.
 * 2. Symbolic wValue/wLength validation for GETSTATE, GETSTATUS, CLRSTATUS, ABORT.
 * 3. Symbolic DFU_UPLOAD compliance: bitCanUpload, bState, wValue, wLength <= transfer_size,
 *    unsupported callback rejection, and dfuIDLE <-> dfuUPLOAD_IDLE transitions.
 * 4. Completed manifest cycle + CLRSTATUS/ABORT/DNLOAD/GETSTATE state-machine guards. */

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
static uint32_t __dfu_cbmc_up_cnt = 0u;
static bool __dfu_cbmc_up_en = false;
static uint16_t __dfu_cbmc_up_reply = 0u;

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

vsf_err_t vsf_usbd_dfu_upload(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t *size)
{
    (void)addr;
    __dfu_cbmc_up_cnt++;
    __CPROVER_assert((dfu->attribute & 0x02u) != 0u, "upload callback requires bitCanUpload");
    __CPROVER_assert(*size > 0u && *size <= dfu->transfer_size, "upload size bounded by transfer_size");
    if (!__dfu_cbmc_up_en) {
        return VSF_ERR_NOT_SUPPORT;
    }
    uint16_t ret_sz = __dfu_cbmc_up_reply;
    if (ret_sz <= *size && ret_sz > 0u) {
        buffer[0] = 0x5Au;
    }
    *size = ret_sz;
    return VSF_ERR_NONE;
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
    if ((wlen > dfu->transfer_size) || (wlen == 0u) || (wval != dfu->block_idx)) {
        __CPROVER_assert(prep_err == VSF_ERR_FAIL, "invalid DNLOAD in dfuIDLE rejected in prepare");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == NULL, "rejected prepare clears buffer");
        __CPROVER_assert(dev->ctrl_handler.trans.size == 0u, "rejected prepare clears size");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR, "stalled DNLOAD enters dfuERROR");
        __CPROVER_assert(dfu->status.bStatus == DFU_errSTALLEDPKT, "stalled DNLOAD sets errSTALLEDPKT");

        uint8_t state_before = dfu->status.bState;
        uint16_t cur_before = dfu->cur_size;
        uint16_t blk_before = dfu->block_idx;
        vsf_err_t proc_err = vk_usbd_dfu.request_process(dev, ifs);
        __CPROVER_assert(proc_err == VSF_ERR_FAIL, "invalid DNLOAD rejected in process");
        __CPROVER_assert(__dfu_cbmc_dl_cnt == 0u, "invalid DNLOAD never calls dfu_download");
        __CPROVER_assert(dfu->status.bState == state_before, "rejected process preserves bState");
        __CPROVER_assert(dfu->cur_size == cur_before, "rejected process preserves cur_size");
        __CPROVER_assert(dfu->block_idx == blk_before, "rejected process preserves block_idx");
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
        __CPROVER_assert(dfu->status.bState == DFU_dfuDNLOAD_SYNC,
                         "valid non-zero DNLOAD enters dfuDNLOAD_SYNC");
    }
}

static void __verify_req_wvalue_wlength(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_dfu_t *dfu)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    uint16_t wval = __nondet_u16();
    uint16_t wlen = __nondet_u16();

    /* GETSTATE: wValue == 0 && wLength == 1 */
    req->bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_GETSTATE;
    req->wValue = wval;
    req->wLength = wlen;
    vsf_err_t err = vk_usbd_dfu.request_prepare(dev, ifs);
    if ((wval == 0u) && (wlen == 1u)) {
        __CPROVER_assert(err == VSF_ERR_NONE, "valid GETSTATE prepare succeeds");
        __CPROVER_assert(dev->ctrl_handler.trans.size == 1u, "GETSTATE size is 1");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "valid GETSTATE process succeeds");
    } else {
        __CPROVER_assert(err == VSF_ERR_FAIL, "invalid GETSTATE wValue/wLength rejected");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == NULL, "invalid GETSTATE clears buffer");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR, "stalled GETSTATE enters dfuERROR");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_FAIL, "invalid GETSTATE process rejected");
        dfu->status.bState = DFU_dfuIDLE;
        dfu->status.bStatus = DFU_OK;
    }

    /* GETSTATUS: wValue == 0 && wLength == 6 */
    req->bRequest = USB_DFUREQ_GETSTATUS;
    req->wValue = wval;
    req->wLength = wlen;
    err = vk_usbd_dfu.request_prepare(dev, ifs);
    if ((wval == 0u) && (wlen == sizeof(usb_dfu_status_t))) {
        __CPROVER_assert(err == VSF_ERR_NONE, "valid GETSTATUS prepare succeeds");
        __CPROVER_assert(dev->ctrl_handler.trans.size == 6u, "GETSTATUS size is 6");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "valid GETSTATUS process succeeds");
    } else {
        __CPROVER_assert(err == VSF_ERR_FAIL, "invalid GETSTATUS wValue/wLength rejected");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == NULL, "invalid GETSTATUS clears buffer");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR, "stalled GETSTATUS enters dfuERROR");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_FAIL, "invalid GETSTATUS process rejected");
    }

    /* CLRSTATUS: wValue == 0 && wLength == 0 */
    dfu->status.bState = DFU_dfuERROR;
    dfu->status.bStatus = DFU_errPROG;
    req->bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_CLRSTATUS;
    req->wValue = wval;
    req->wLength = wlen;
    err = vk_usbd_dfu.request_prepare(dev, ifs);
    if ((wval == 0u) && (wlen == 0u)) {
        __CPROVER_assert(err == VSF_ERR_NONE, "valid CLRSTATUS prepare succeeds");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "valid CLRSTATUS process succeeds");
        __CPROVER_assert(dfu->status.bState == DFU_dfuIDLE, "valid CLRSTATUS restores dfuIDLE");
    } else {
        __CPROVER_assert(err == VSF_ERR_FAIL, "invalid CLRSTATUS wValue/wLength rejected");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_FAIL, "invalid CLRSTATUS process rejected");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR, "invalid CLRSTATUS preserves dfuERROR");
    }

    /* ABORT: wValue == 0 && wLength == 0 */
    dfu->status.bState = DFU_dfuUPLOAD_IDLE;
    dfu->block_idx = 2u;
    req->bRequest = USB_DFUREQ_ABORT;
    req->wValue = wval;
    req->wLength = wlen;
    err = vk_usbd_dfu.request_prepare(dev, ifs);
    if ((wval == 0u) && (wlen == 0u)) {
        __CPROVER_assert(err == VSF_ERR_NONE, "valid ABORT prepare succeeds");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "valid ABORT process succeeds");
        __CPROVER_assert(dfu->status.bState == DFU_dfuIDLE && dfu->block_idx == 0u, "valid ABORT resets to dfuIDLE");
    } else {
        __CPROVER_assert(err == VSF_ERR_FAIL, "invalid ABORT wValue/wLength rejected");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR, "stalled ABORT enters dfuERROR");
        dfu->status.bState = DFU_dfuUPLOAD_IDLE;
        dfu->status.bStatus = DFU_OK;
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_FAIL, "invalid ABORT process rejected");
        __CPROVER_assert(dfu->status.bState == DFU_dfuUPLOAD_IDLE, "invalid ABORT preserves state");
    }
}

static void __verify_upload_compliance(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_dfu_t *dfu)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    uint8_t attr = __nondet_u8();
    uint8_t st = __nondet_u8();
    uint16_t wval = __nondet_u16();
    uint16_t wlen = __nondet_u16();
    bool up_en = (__nondet_u8() & 1u) != 0u;
    uint16_t reply = __nondet_u16();
    __CPROVER_assume((st >= DFU_dfuIDLE) && (st <= DFU_dfuERROR));

    dfu->attribute = attr;
    dfu->status.bState = st;
    dfu->block_idx = 0u;
    dfu->addr = 0u;
    __dfu_cbmc_up_en = up_en;
    __dfu_cbmc_up_reply = reply;

    req->bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_UPLOAD;
    req->wValue = wval;
    req->wLength = wlen;

    bool req_valid = ((attr & 0x02u) != 0u)
                  && ((st == DFU_dfuIDLE) || (st == DFU_dfuUPLOAD_IDLE))
                  && (wlen > 0u) && (wlen <= dfu->transfer_size)
                  && (wval == dfu->block_idx);

    vsf_err_t prep_err = vk_usbd_dfu.request_prepare(dev, ifs);
    if (!req_valid) {
        __CPROVER_assert(prep_err == VSF_ERR_FAIL, "invalid UPLOAD request rejected");
        __CPROVER_assert(__dfu_cbmc_up_cnt == 0u, "invalid UPLOAD never invokes callback");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == NULL, "rejected UPLOAD clears buffer");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_FAIL, "invalid UPLOAD process fails");
    } else if (!up_en || (reply > wlen)) {
        __CPROVER_assert(prep_err == VSF_ERR_FAIL, "unsupported or oversized UPLOAD reply rejected");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == NULL, "failed UPLOAD clears buffer");
    } else {
        __CPROVER_assert(prep_err == VSF_ERR_NONE, "valid UPLOAD prepare succeeds");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == dfu->transfer_buffer, "UPLOAD uses transfer_buffer");
        __CPROVER_assert(dev->ctrl_handler.trans.size == reply, "UPLOAD sets trans.size to actual reply");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "valid UPLOAD process succeeds");
        if (reply < wlen) {
            __CPROVER_assert(dfu->status.bState == DFU_dfuIDLE, "short UPLOAD packet returns to dfuIDLE");
            __CPROVER_assert(dfu->block_idx == 0u && dfu->addr == 0u, "short UPLOAD resets block_idx/addr");
        } else {
            __CPROVER_assert(dfu->status.bState == DFU_dfuUPLOAD_IDLE, "full UPLOAD packet enters dfuUPLOAD_IDLE");
            __CPROVER_assert(dfu->block_idx == 1u && dfu->addr == wlen, "full UPLOAD advances block_idx/addr");
        }
    }
}

static void __verify_dnload_complete_and_manifest(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_dfu_t *dfu)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    req->bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_DNLOAD;
    req->wValue = 0u;
    req->wLength = 16u;

    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE, "data DNLOAD prepare OK");
    __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "data DNLOAD process OK");
    vk_usbd_dfu_downloaded(dfu, VSF_ERR_NONE);
    __CPROVER_assert(dfu->status.bState == DFU_dfuDNLOAD_IDLE, "completed data block enters dfuDNLOAD_IDLE");
    __CPROVER_assert(dfu->block_idx == 1u, "block_idx increments to 1");

    req->wValue = 1u;
    req->wLength = 0u;
    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE, "0-len DNLOAD in DNLOAD_IDLE OK");
    __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "0-len DNLOAD process OK");
    __CPROVER_assert(dfu->status.bState == DFU_dfuMANIFEST_SYNC, "0-len enters MANIFEST_SYNC");

    req->bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_GETSTATUS;
    req->wValue = 0u;
    req->wLength = sizeof(usb_dfu_status_t);
    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE, "pending GETSTATUS prepare OK");
    __CPROVER_assert(dfu->status.bState == DFU_dfuMANIFEST, "pending GETSTATUS transitions to MANIFEST before send");
    __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "GETSTATUS process OK");

    vk_usbd_dfu_downloaded(dfu, VSF_ERR_NONE);
    __CPROVER_assert(dfu->status.bState == DFU_dfuMANIFEST_SYNC, "tolerant manifest returns to MANIFEST_SYNC");
    __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE, "done GETSTATUS prepare OK");
    __CPROVER_assert(dfu->status.bState == DFU_dfuIDLE, "done GETSTATUS transitions to dfuIDLE before send");
    __CPROVER_assert(dfu->block_idx == 0u && dfu->addr == 0u, "manifest completion resets block_idx and addr");
}

static void __verify_getstate_legality(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_dfu_t *dfu)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    uint8_t all_st = __nondet_u8();
    __CPROVER_assume((all_st >= DFU_appIDLE) && (all_st <= DFU_dfuERROR));
    dfu->status.bState = all_st;
    dfu->status.bStatus = (all_st == DFU_dfuERROR) ? DFU_errPROG : DFU_OK;
    req->bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_GETSTATE;
    req->wValue = 0u;
    req->wLength = 1u;
    bool gst_legal = (all_st != DFU_dfuDNBUSY)
                  && (all_st != DFU_dfuMANIFEST)
                  && (all_st != DFU_dfuMANIFEST_WAIT_RESET);
    if (gst_legal) {
        __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_NONE,
                         "GETSTATE legal in 8 DFU states");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == (uint8_t *)&dfu->status.bState,
                         "GETSTATE returns pointer to bState");
        __CPROVER_assert(dev->ctrl_handler.trans.size == sizeof(dfu->status.bState),
                         "GETSTATE returns 1 byte");
        __CPROVER_assert(dfu->status.bState == all_st,
                         "GETSTATE does not mutate bState");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE,
                         "GETSTATE process succeeds in 8 legal DFU states");
        __CPROVER_assert(dfu->status.bState == all_st,
                         "GETSTATE process does not mutate bState");
    } else {
        __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_FAIL,
                         "GETSTATE rejected in busy/manifest/wait-reset states");
        __CPROVER_assert(dev->ctrl_handler.trans.buffer == NULL,
                         "rejected GETSTATE clears buffer");
        __CPROVER_assert(dev->ctrl_handler.trans.size == 0u,
                         "rejected GETSTATE clears size");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR && dfu->status.bStatus == DFU_errSTALLEDPKT,
                         "invalid GETSTATE enters dfuERROR/errSTALLEDPKT");
        dfu->status.bState = all_st;
        dfu->status.bStatus = DFU_OK;
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_FAIL,
                         "GETSTATE process rejected in busy/manifest/wait-reset states");
        __CPROVER_assert(dfu->status.bState == all_st,
                         "rejected GETSTATE process preserves state");
    }
}

static void __verify_state_machine_guards(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_dfu_t *dfu)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    uint8_t st = __nondet_u8();
    __CPROVER_assume((st >= DFU_dfuIDLE) && (st <= DFU_dfuERROR));

    /* Symbolic CLRSTATUS guard: legal ONLY in DFU_dfuERROR */
    dfu->status.bState = st;
    dfu->status.bStatus = (st == DFU_dfuERROR) ? DFU_errPROG : DFU_OK;
    dfu->block_idx = 2u;
    dfu->addr = 32u;
    req->bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_CLRSTATUS;
    req->wValue = 0u;
    req->wLength = 0u;
    vsf_err_t clr_err = vk_usbd_dfu.request_prepare(dev, ifs);
    if (st == DFU_dfuERROR) {
        __CPROVER_assert(clr_err == VSF_ERR_NONE, "CLRSTATUS allowed in dfuERROR");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "CLRSTATUS process OK");
        __CPROVER_assert(dfu->status.bState == DFU_dfuIDLE && dfu->status.bStatus == DFU_OK, "CLRSTATUS clears error");
        __CPROVER_assert(dfu->block_idx == 0u && dfu->addr == 0u, "CLRSTATUS resets transfer counters");
    } else {
        __CPROVER_assert(clr_err == VSF_ERR_FAIL, "CLRSTATUS rejected outside dfuERROR");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR && dfu->status.bStatus == DFU_errSTALLEDPKT,
                         "invalid CLRSTATUS enters dfuERROR/errSTALLEDPKT");
    }

    /* Symbolic ABORT guard: rejected in dfuERROR, dfuDNBUSY, dfuMANIFEST, dfuMANIFEST_WAIT_RESET */
    dfu->status.bState = st;
    dfu->status.bStatus = (st == DFU_dfuERROR) ? DFU_errPROG : DFU_OK;
    dfu->block_idx = 2u;
    dfu->addr = 32u;
    req->bRequest = USB_DFUREQ_ABORT;
    vsf_err_t abt_err = vk_usbd_dfu.request_prepare(dev, ifs);
    bool abort_legal = (st == DFU_dfuIDLE) || (st == DFU_dfuDNLOAD_SYNC) || (st == DFU_dfuDNLOAD_IDLE)
                    || (st == DFU_dfuMANIFEST_SYNC) || (st == DFU_dfuUPLOAD_IDLE);
    if (abort_legal) {
        __CPROVER_assert(abt_err == VSF_ERR_NONE, "ABORT allowed in legal states");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_NONE, "ABORT process OK");
        __CPROVER_assert(dfu->status.bState == DFU_dfuIDLE && dfu->status.bStatus == DFU_OK, "ABORT enters dfuIDLE");
        __CPROVER_assert(dfu->block_idx == 0u && dfu->addr == 0u, "ABORT resets transfer counters");
    } else {
        __CPROVER_assert(abt_err == VSF_ERR_FAIL, "ABORT rejected in illegal states");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR && dfu->status.bStatus == DFU_errSTALLEDPKT,
                         "invalid ABORT enters dfuERROR/errSTALLEDPKT");
    }

    /* Symbolic DNLOAD state guard */
    dfu->status.bState = st;
    dfu->status.bStatus = (st == DFU_dfuERROR) ? DFU_errPROG : DFU_OK;
    dfu->block_idx = 0u;
    req->bRequest = USB_DFUREQ_DNLOAD;
    req->wValue = 0u;
    req->wLength = 16u;
    if ((st != DFU_dfuIDLE) && (st != DFU_dfuDNLOAD_IDLE)) {
        __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_FAIL,
                         "DNLOAD rejected in non-IDLE/non-DNLOAD_IDLE states");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR && dfu->status.bStatus == DFU_errSTALLEDPKT,
                         "invalid DNLOAD enters dfuERROR/errSTALLEDPKT");
        __CPROVER_assert(vk_usbd_dfu.request_process(dev, ifs) == VSF_ERR_FAIL,
                         "DNLOAD process rejects invalid state");
    }

    /* Symbolic GETSTATE legality across all 11 DFU states */
    __verify_getstate_legality(dev, ifs, dfu);

    /* Symbolic GETSTATUS guard in busy/manifest states */
    dfu->status.bState = st;
    dfu->status.bStatus = (st == DFU_dfuERROR) ? DFU_errPROG : DFU_OK;
    req->bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    req->bRequest = USB_DFUREQ_GETSTATUS;
    req->wValue = 0u;
    req->wLength = sizeof(usb_dfu_status_t);
    if ((st == DFU_dfuDNBUSY) || (st == DFU_dfuMANIFEST) || (st == DFU_dfuMANIFEST_WAIT_RESET)) {
        __CPROVER_assert(vk_usbd_dfu.request_prepare(dev, ifs) == VSF_ERR_FAIL,
                         "GETSTATUS rejected in busy/manifest states");
        __CPROVER_assert(dfu->status.bState == DFU_dfuERROR && dfu->status.bStatus == DFU_errSTALLEDPKT,
                         "invalid GETSTATUS enters dfuERROR/errSTALLEDPKT");
    }
    __CPROVER_assert(vk_usbd_dfu.fini(dev, ifs) == VSF_ERR_NONE, "DFU fini succeeds");
}

int main(void)
{
    uint8_t xfer_buf[64] = { 0 };
    vk_usbd_dfu_t dfu = {
        .protocol = 2u,
        .attribute = 0x0Fu,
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
    __CPROVER_assume(scenario <= 4u);
    if (scenario == 0u) {
        __verify_dnload_wlength_bounds(&dev, &ifs, &dfu);
    } else if (scenario == 1u) {
        __verify_req_wvalue_wlength(&dev, &ifs, &dfu);
    } else if (scenario == 2u) {
        __verify_upload_compliance(&dev, &ifs, &dfu);
    } else if (scenario == 3u) {
        __verify_state_machine_guards(&dev, &ifs, &dfu);
    } else {
        __verify_dnload_complete_and_manifest(&dev, &ifs, &dfu);
    }
    return 0;
}
