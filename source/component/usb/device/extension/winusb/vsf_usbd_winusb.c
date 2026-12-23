/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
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

#if VSF_USE_USB_DEVICE == ENABLED

#define __VSF_USBD_CLASS_INHERIT__

#include "../../vsf_usbd.h"
#include "./vsf_usbd_winusb.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

vsf_err_t vk_usbd_msos20_prepare_request(
    const vk_usbd_msos20_desc_t *msos20,
    const struct usb_ctrlrequest_t *request,
    uint8_t **buffer_out,
    uint16_t *size_out)
{
    uint16_t len;

    if (    (NULL == msos20)
        ||  (NULL == request)
        ||  (NULL == buffer_out)
        ||  (NULL == size_out)
        ||  (NULL == msos20->desc)
        ||  (0u == msos20->desc_len)) {
        return VSF_ERR_FAIL;
    }

    if (    ((USB_DIR_IN | USB_TYPE_VENDOR | USB_RECIP_DEVICE) != request->bRequestType)
        ||  (request->bRequest != msos20->vendor_code)
        ||  (0u != request->wValue)
        ||  (MSOS20_REQ_DESCRIPTOR_INDEX != request->wIndex)) {
        return VSF_ERR_FAIL;
    }

    len = msos20->desc_len;
    if (len > request->wLength) {
        len = request->wLength;
    }

    *buffer_out = (0u == len) ? NULL : (uint8_t *)msos20->desc;
    *size_out = len;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_msos20_vendor_prepare(vk_usbd_dev_t *dev, const vk_usbd_msos20_desc_t *msos20)
{
    uint8_t *buffer = NULL;
    uint16_t size = 0u;
    vsf_err_t err;

    if (NULL == dev) {
        return VSF_ERR_FAIL;
    }

    err = vk_usbd_msos20_prepare_request(msos20, &dev->ctrl_handler.request, &buffer, &size);
    if (VSF_ERR_NONE != err) {
        return err;
    }

    dev->ctrl_handler.trans.use_as__vsf_mem_t.buffer = buffer;
    dev->ctrl_handler.trans.use_as__vsf_mem_t.size = size;
    return VSF_ERR_NONE;
}

#endif    // VSF_USE_USB_DEVICE
