/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "component/usb/vsf_usb_cfg.h"

#if VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DFU == ENABLED && VSF_USBD_CFG_RAW_MODE != ENABLED

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_DFU_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "../../vsf_usbd.h"
#include "./vsf_usbd_DFU.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static vsf_err_t __vk_usbd_dfu_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_dfu_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_dfu_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_dfu_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);

/*============================ GLOBAL VARIABLES ==============================*/

const vk_usbd_class_op_t vk_usbd_dfu = {
    .request_prepare =  __vk_usbd_dfu_request_prepare,
    .request_process =  __vk_usbd_dfu_request_process,
    .init =             __vk_usbd_dfu_init,
    .fini =             __vk_usbd_dfu_fini,
};

/*============================ LOCAL VARIABLES ===============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vk_usbd_dfu_reset_transfer(vk_usbd_dfu_t *dfu)
{
    dfu->block_idx = 0;
    dfu->addr = 0;
    dfu->cur_size = 0;
    dfu->manifest_done = 0;
}

static vsf_err_t __vk_usbd_dfu_stall(vk_usbd_dfu_t *dfu)
{
    if (dfu->status.bState >= DFU_dfuIDLE) {
        dfu->status.bState = DFU_dfuERROR;
        dfu->status.bStatus = DFU_errSTALLEDPKT;
        dfu->cur_size = 0;
        dfu->manifest_done = 0;
    }
    return VSF_ERR_FAIL;
}

static bool __vk_usbd_dfu_is_status_legal_state(uint8_t state)
{
    switch (state) {
    case DFU_appIDLE:
    case DFU_appDETACH:
    case DFU_dfuIDLE:
    case DFU_dfuDNLOAD_SYNC:
    case DFU_dfuDNLOAD_IDLE:
    case DFU_dfuMANIFEST_SYNC:
    case DFU_dfuUPLOAD_IDLE:
    case DFU_dfuERROR:
        return true;
    default:
        return false;
    }
}

static bool __vk_usbd_dfu_is_abort_legal_state(uint8_t state)
{
    switch (state) {
    case DFU_dfuIDLE:
    case DFU_dfuDNLOAD_SYNC:
    case DFU_dfuDNLOAD_IDLE:
    case DFU_dfuMANIFEST_SYNC:
    case DFU_dfuUPLOAD_IDLE:
        return true;
    default:
        return false;
    }
}

static bool __vk_usbd_dfu_is_dnload_valid(const vk_usbd_dfu_t *dfu, const struct usb_ctrlrequest_t *request)
{
    if ((request->wValue != dfu->block_idx) || (request->wLength > dfu->transfer_size)) {
        return false;
    }
    if (request->wLength > 0) {
        return (NULL != dfu->transfer_buffer)
            && ((DFU_dfuIDLE == dfu->status.bState) || (DFU_dfuDNLOAD_IDLE == dfu->status.bState));
    }
    return DFU_dfuDNLOAD_IDLE == dfu->status.bState;
}

static bool __vk_usbd_dfu_is_upload_valid(const vk_usbd_dfu_t *dfu, const struct usb_ctrlrequest_t *request)
{
    return  ((dfu->attribute & 0x02) != 0)
        &&  ((DFU_dfuIDLE == dfu->status.bState) || (DFU_dfuUPLOAD_IDLE == dfu->status.bState))
        &&  (request->wLength > 0)
        &&  (request->wLength <= dfu->transfer_size)
        &&  (request->wValue == dfu->block_idx)
        &&  (NULL != dfu->transfer_buffer);
}

// Last call to vsf_usbd_dfu_download() with parameter size 0.
// DFU 1.1 P26:
// After the zero length DFU_DNLOAD request terminates the Transfer phase, 
// the device is ready to manifest the new firmware.
VSF_CAL_WEAK(vsf_usbd_dfu_download)
vsf_err_t vsf_usbd_dfu_download(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t size)
{
    vk_usbd_dfu_downloaded(dfu, VSF_ERR_NONE);
    return VSF_ERR_NONE;
}

VSF_CAL_WEAK(vsf_usbd_dfu_upload)
vsf_err_t vsf_usbd_dfu_upload(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t *size)
{
    return VSF_ERR_NOT_SUPPORT;
}

void vk_usbd_dfu_downloaded(vk_usbd_dfu_t *dfu, vsf_err_t result)
{
    switch (dfu->status.bState) {
    case DFU_dfuDNLOAD_SYNC:
    case DFU_dfuDNBUSY:
        if (VSF_ERR_NONE == result) {
            if (0 == dfu->cur_size) {
                break;
            }
            dfu->addr += dfu->cur_size;
            dfu->block_idx++;
            dfu->status.bState = DFU_dfuDNLOAD_IDLE;
            dfu->status.bStatus = DFU_OK;
        } else {
            dfu->status.bState = DFU_dfuERROR;
            dfu->status.bStatus = DFU_errPROG;
        }
        dfu->cur_size = 0;
        dfu->manifest_done = 0;
        break;
    case DFU_dfuMANIFEST_SYNC:
    case DFU_dfuMANIFEST:
        if (VSF_ERR_NONE == result) {
            if (dfu->cur_size > 0) {
                break;
            }
            if ((DFU_dfuMANIFEST == dfu->status.bState) && !(dfu->attribute & 0x04)) {
                __vk_usbd_dfu_reset_transfer(dfu);
                dfu->status.bState = DFU_dfuMANIFEST_WAIT_RESET;
            } else {
                dfu->block_idx++;
                dfu->manifest_done = 1;
                dfu->status.bState = DFU_dfuMANIFEST_SYNC;
            }
            dfu->status.bStatus = DFU_OK;
        } else {
            dfu->status.bState = DFU_dfuERROR;
            dfu->status.bStatus = DFU_errFIRMWARE;
            dfu->cur_size = 0;
            dfu->manifest_done = 0;
        }
        break;
    }
}

static vsf_err_t __vk_usbd_dfu_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_dfu_t *dfu = ifs->class_param;

    dfu->ifs = ifs;
    dfu->dev = dev;
    __vk_usbd_dfu_reset_transfer(dfu);
    memset(&dfu->status, 0, sizeof(dfu->status));
    dfu->status.bState = DFU_dfuIDLE;
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_dfu_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_dfu_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_dfu_t *dfu = ifs->class_param;
    vk_usbd_ctrl_handler_t *ctrl_handler = &dev->ctrl_handler;
    struct usb_ctrlrequest_t *request = &ctrl_handler->request;
    uint8_t *buffer = NULL;
    uint_fast32_t size = 0;
    vsf_err_t result = VSF_ERR_FAIL;

    switch (request->bRequest) {
    case USB_DFUREQ_DNLOAD:
        if (__vk_usbd_dfu_is_dnload_valid(dfu, request)) {
            buffer = dfu->transfer_buffer;
            size = dfu->transfer_size;
            result = VSF_ERR_NONE;
        }
        break;
    case USB_DFUREQ_UPLOAD:
        if (__vk_usbd_dfu_is_upload_valid(dfu, request)) {
            uint16_t upload_size = request->wLength;
            if (    (VSF_ERR_NONE == vsf_usbd_dfu_upload(dfu, dfu->addr, dfu->transfer_buffer, &upload_size))
                &&  (upload_size <= request->wLength)) {
                dfu->cur_size = upload_size;
                buffer = dfu->transfer_buffer;
                size = upload_size;
                result = VSF_ERR_NONE;
            }
        }
        break;
    case USB_DFUREQ_GETSTATUS:
        if (    (0 == request->wValue)
            &&  (sizeof(dfu->status) == request->wLength)
            &&  __vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {
            if (DFU_dfuDNLOAD_SYNC == dfu->status.bState) {
                dfu->status.bState = DFU_dfuDNBUSY;
            } else if (DFU_dfuMANIFEST_SYNC == dfu->status.bState) {
                if (!dfu->manifest_done) {
                    dfu->status.bState = DFU_dfuMANIFEST;
                } else {
                    dfu->status.bState = (dfu->attribute & 0x04)
                        ? DFU_dfuIDLE
                        : DFU_dfuMANIFEST_WAIT_RESET;
                    __vk_usbd_dfu_reset_transfer(dfu);
                }
            }
            buffer = (uint8_t *)&dfu->status;
            size = sizeof(dfu->status);
            result = VSF_ERR_NONE;
        }
        break;
    case USB_DFUREQ_ABORT:
        if (    (0 == request->wValue)
            &&  (0 == request->wLength)
            &&  __vk_usbd_dfu_is_abort_legal_state(dfu->status.bState)) {
            result = VSF_ERR_NONE;
        }
        break;
    case USB_DFUREQ_CLRSTATUS:
        if (    (0 == request->wValue)
            &&  (0 == request->wLength)
            &&  (DFU_dfuERROR == dfu->status.bState)) {
            result = VSF_ERR_NONE;
        }
        break;
    case USB_DFUREQ_GETSTATE:
        if (    (0 == request->wValue)
            &&  (sizeof(dfu->status.bState) == request->wLength)
            &&  __vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {
            buffer = (uint8_t *)&dfu->status.bState;
            size = sizeof(dfu->status.bState);
            result = VSF_ERR_NONE;
        }
        break;
    }

    if (VSF_ERR_NONE != result) {
        __vk_usbd_dfu_stall(dfu);
    }

    ctrl_handler->trans.buffer = buffer;
    ctrl_handler->trans.size = size;
    return result;
}

static vsf_err_t __vk_usbd_dfu_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_dfu_t *dfu = ifs->class_param;
    vk_usbd_ctrl_handler_t *ctrl_handler = &dev->ctrl_handler;
    struct usb_ctrlrequest_t *request = &ctrl_handler->request;

    switch (request->bRequest) {
    case USB_DFUREQ_DNLOAD:
        if (!__vk_usbd_dfu_is_dnload_valid(dfu, request)) {
            return VSF_ERR_FAIL;
        }
        dfu->cur_size = request->wLength;
        dfu->manifest_done = 0;
        dfu->status.bState = (dfu->cur_size > 0) ? DFU_dfuDNLOAD_SYNC : DFU_dfuMANIFEST_SYNC;
        vsf_usbd_dfu_download(dfu, dfu->addr, dfu->transfer_buffer, dfu->cur_size);
        break;
    case USB_DFUREQ_UPLOAD:
        if (    !__vk_usbd_dfu_is_upload_valid(dfu, request)
            ||  (dfu->cur_size > request->wLength)) {
            return VSF_ERR_FAIL;
        }
        if (dfu->cur_size < request->wLength) {
            dfu->status.bState = DFU_dfuIDLE;
            __vk_usbd_dfu_reset_transfer(dfu);
        } else {
            dfu->status.bState = DFU_dfuUPLOAD_IDLE;
            dfu->addr += dfu->cur_size;
            dfu->block_idx++;
            dfu->cur_size = 0;
        }
        break;
    case USB_DFUREQ_GETSTATUS:
        if (    (0 != request->wValue)
            ||  (sizeof(dfu->status) != request->wLength)
            ||  (   !__vk_usbd_dfu_is_status_legal_state(dfu->status.bState)
                &&  (DFU_dfuDNBUSY != dfu->status.bState)
                &&  (DFU_dfuMANIFEST != dfu->status.bState)
                &&  (DFU_dfuMANIFEST_WAIT_RESET != dfu->status.bState))) {
            return VSF_ERR_FAIL;
        }
        break;
    case USB_DFUREQ_CLRSTATUS:
        if (    (0 != request->wValue)
            ||  (0 != request->wLength)
            ||  (DFU_dfuERROR != dfu->status.bState)) {
            return VSF_ERR_FAIL;
        }
        dfu->status.bStatus = DFU_OK;
        dfu->status.bState = DFU_dfuIDLE;
        __vk_usbd_dfu_reset_transfer(dfu);
        break;
    case USB_DFUREQ_ABORT:
        if (    (0 != request->wValue)
            ||  (0 != request->wLength)
            ||  !__vk_usbd_dfu_is_abort_legal_state(dfu->status.bState)) {
            return VSF_ERR_FAIL;
        }
        dfu->status.bStatus = DFU_OK;
        dfu->status.bState = DFU_dfuIDLE;
        __vk_usbd_dfu_reset_transfer(dfu);
        break;
    case USB_DFUREQ_GETSTATE:
        if (    (0 != request->wValue)
            ||  (sizeof(dfu->status.bState) != request->wLength)
            ||  !__vk_usbd_dfu_is_status_legal_state(dfu->status.bState)) {
            return VSF_ERR_FAIL;
        }
        break;
    default:
        return VSF_ERR_FAIL;
    }

    return VSF_ERR_NONE;
}

#endif      // VSF_USE_USB_DEVICE && VSF_USBD_USE_DFU
