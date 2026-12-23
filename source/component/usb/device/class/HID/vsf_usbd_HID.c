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

#if VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_HID == ENABLED && VSF_USBD_CFG_RAW_MODE != ENABLED

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_HID_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "../../vsf_usbd.h"
#include "./vsf_usbd_HID.h"


/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

enum {
    VSF_USBD_HID_EVT_INREPORT = VSF_EVT_USER + 0,
};

/*============================ PROTOTYPES ====================================*/

static vk_usbd_desc_t * __vk_usbd_hid_get_desc(vk_usbd_dev_t *dev,
            uint_fast8_t type, uint_fast8_t index, uint_fast16_t lanid);
static vsf_err_t __vk_usbd_hid_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_hid_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_hid_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_hid_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);

/*============================ GLOBAL VARIABLES ==============================*/

const vk_usbd_class_op_t vk_usbd_hid = {
    .get_desc =         __vk_usbd_hid_get_desc,
    .request_prepare =  __vk_usbd_hid_request_prepare,
    .request_process =  __vk_usbd_hid_request_process,
    .init =             __vk_usbd_hid_init,
    .fini =             __vk_usbd_hid_fini,
};

/*============================ LOCAL VARIABLES ===============================*/
/*============================ IMPLEMENTATION ================================*/

static vk_usbd_hid_report_t * __vk_usbd_hid_find_report(
        vk_usbd_hid_t *hid, uint_fast8_t type, uint_fast8_t id)
{
    VSF_USB_ASSERT(hid != NULL);

    for (uint_fast8_t i = 0; i < hid->num_of_report; i++) {
        if ((hid->reports[i].type == type) && (hid->reports[i].id == id)) {
            return &hid->reports[i];
        }
    }
    return NULL;
}

static void __vk_usbd_hid_on_report(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report)
{
    if (hid->notify_eda) {
        vsf_eda_post_msg(hid->eda, report);
    } else if (hid->on_report) {
        hid->on_report(hid, report);
    }
}

static void __vk_usbd_hid_send_in_report(vk_usbd_hid_t *hid)
{
    if (hid->busy) {
        return;
    }

    uint_fast8_t n = hid->num_of_report;
    uint_fast8_t idx = (hid->cur_report < n) ? hid->cur_report : 0;
    vk_usbd_trans_t *trans = &hid->transact_in;

    for (uint_fast8_t i = 0; i < n; i++, idx = (idx + 1 < n) ? (idx + 1) : 0) {
        vk_usbd_hid_report_t *report = &hid->reports[idx];
        if (    (report->type == USB_HID_REPORT_INPUT)
            &&  (   report->changed
                ||  (   (report->idle != 0)
                    &&  (report->idle_cnt >= report->idle)))) {
            hid->cur_in_id = report->id;

            trans->ep = hid->ep_in;
            trans->use_as__vsf_mem_t = report->mem;
            trans->zlp = false;
            trans->eda = &hid->teda.use_as__vsf_eda_t;
            trans->notify_eda = true;
            hid->busy = true;
            hid->cur_report = (idx + 1 < n) ? (idx + 1) : 0;
            report->changed = false;
            report->idle_cnt = 0;
            vk_usbd_ep_send(hid->dev, trans);
            return;
        }
    }
}

bool vk_usbd_hid_in_report_can_update(vk_usbd_hid_report_t *report)
{
    return !report->changed;
}

void vk_usbd_hid_in_report_changed(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report)
{
    VSF_USB_ASSERT(!report->changed);
    report->changed = true;
    if ((hid->dev != NULL) && !hid->busy) {
        vsf_eda_post_evt(&hid->teda.use_as__vsf_eda_t, VSF_USBD_HID_EVT_INREPORT);
    }
}

void vk_usbd_hid_out_report_processed(vk_usbd_hid_t *hid, vk_usbd_hid_report_t *report)
{
    if (!hid->report_from_control) {
        vk_usbd_trans_t *trans = &hid->transact_out;
        trans->size = hid->rx_buffer.size;
        vk_usbd_ep_recv(hid->dev, trans);
    }
}

VSF_CAL_WEAK(vk_usbd_hid_on_out_report_dropped)
void vk_usbd_hid_on_out_report_dropped(vk_usbd_hid_t *hid, uint8_t *buffer,
        uint_fast16_t size)
{
    vsf_trace_warning("hid: unexpected OUT report dropped, id=%d size=%d" VSF_TRACE_CFG_LINEEND,
            (size > 0) && hid->has_report_id ? buffer[0] : -1, (int)size);
}

/* 控制端点上 GET_REPORT/SET_REPORT 指名了一个报文表里【没有】的 (type, id) 时被调。
 * 这类请求此前只是 return VSF_ERR_FAIL(即 stall), 主机侧看得到失败, 设备侧却一行不打
 * —— "主机到底要什么" 无从得知。本钩子只做可见化, 不改变 stall 这个结果。 */
VSF_CAL_WEAK(vk_usbd_hid_on_feature_report_unsupported)
void vk_usbd_hid_on_feature_report_unsupported(vk_usbd_hid_t *hid, bool is_set,
        uint_fast8_t type, uint_fast8_t id, uint_fast16_t wlength)
{
    VSF_UNUSED_PARAM(hid);
    vsf_trace_warning("hid: unsupported %s report, type=%d id=0x%02X wLength=%d"
            VSF_TRACE_CFG_LINEEND, is_set ? "SET" : "GET",
            (int)type, (unsigned)id, (int)wlength);
}

static void __vk_usbd_hid_timer_update(vk_usbd_hid_t *hid)
{
    bool idle_active = false;

    if (hid->dev == NULL) {
        // class down (pre-init or post-fini): SET_IDLE must not arm the shared timer
        return;
    }

    for (uint_fast8_t i = 0; i < hid->num_of_report; i++) {
        vk_usbd_hid_report_t *report = &hid->reports[i];
        if ((USB_HID_REPORT_INPUT == report->type) && (0 != report->idle)) {
            idle_active = true;
            break;
        }
    }

    if (idle_active) {
        // a running timer keeps its cadence; arm only the idle->non-zero transition
        if (!hid->timer_armed) {
            hid->timer_armed = true;
            vsf_teda_set_timer_ex(&hid->teda, vsf_systimer_ms_to_tick(4));
        }
    } else {
        if (hid->timer_armed) {
            hid->timer_armed = false;
            __vsf_teda_cancel_timer(&hid->teda);
        }
    }
}

static void __vk_usbd_hid_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vk_usbd_hid_t *hid = vsf_container_of(eda, vk_usbd_hid_t, teda);
    vk_usbd_dev_t *dev = hid->dev;
    vk_usbd_hid_report_t *report;
    vk_usbd_trans_t *trans;

    switch (evt) {
    case VSF_EVT_INIT:
        if (hid->ep_out != 0) {
            trans = &hid->transact_out;
            trans->eda = eda;
            trans->notify_eda = true;
            trans->ep = hid->ep_out;
            trans->use_as__vsf_mem_t = hid->rx_buffer;
            vk_usbd_ep_recv(dev, trans);
        }

        hid->busy = false;
        for (uint_fast8_t i = 0; i < hid->num_of_report; i++) {
            report = &hid->reports[i];
            report->changed = false;
            report->idle_cnt = 0;
            if ((USB_HID_REPORT_OUTPUT == report->type) && (NULL == report->mem.buffer)) {
                report->mem.buffer = hid->rx_buffer.buffer;
            }
        }

        __vk_usbd_hid_timer_update(hid);
        break;
    case VSF_EVT_MESSAGE:
        // a transfer completion after fini means the transfer outlived its interface: caller bug
        VSF_USB_ASSERT(dev != NULL);
        trans = vsf_eda_get_cur_msg();
        hid->report_from_control = false;
        if (trans == &hid->transact_in) {
            report = __vk_usbd_hid_find_report(hid, USB_HID_REPORT_INPUT, hid->cur_in_id);
            hid->busy = false;
            __vk_usbd_hid_on_report(hid, report);
            __vk_usbd_hid_send_in_report(hid);
            break;
        } else /* if (trans == &hid->transact_out) */ {
            uint_fast16_t size = hid->rx_buffer.size - trans->size;
            bool consumed = false;
            if (size > 0) {
                uint_fast8_t report_id = 0;
                if (hid->has_report_id) {
                    report_id = hid->rx_buffer.buffer[0];
                }
                report = __vk_usbd_hid_find_report(hid, USB_HID_REPORT_OUTPUT, report_id);
                if ((report != NULL) && (report->mem.size == size)) {
                    if (report->mem.buffer != hid->rx_buffer.buffer) {
                        memcpy(report->mem.buffer, hid->rx_buffer.buffer, size);
                    }
                    __vk_usbd_hid_on_report(hid, report);
                    consumed = true;
                }
            }
            if (!consumed) {
                // unknown report id, size mismatch or ZLP: nothing for the
                //  application to process (vk_usbd_hid_out_report_processed
                //  will never be called for it) -- drop and re-arm here,
                //  never leave the interrupt OUT endpoint without a transfer
                vk_usbd_hid_on_out_report_dropped(hid, hid->rx_buffer.buffer, size);
                trans->size = hid->rx_buffer.size;
                vk_usbd_ep_recv(dev, trans);
            }
        }
        break;
    case VSF_EVT_TIMER:
        // is_timed is cleared by the kernel on real expiry; non-zero means a newer shot is live
        if (!hid->timer_armed || hid->teda.use_as__vsf_eda_t.flag.state.is_timed) {
            break;
        }
        vsf_teda_set_timer_ex(&hid->teda, vsf_systimer_ms_to_tick(4));
        for (uint_fast8_t i = 0; i < hid->num_of_report; i++) {
            report = &hid->reports[i];
            if ((report->type == USB_HID_REPORT_INPUT) && (report->idle != 0)) {
                if (report->idle_cnt < 0xFF) {
                    report->idle_cnt++;
                }
            }
        }
        if (hid->busy) {
            break;
        }
        // fall through
    case VSF_USBD_HID_EVT_INREPORT:
        __vk_usbd_hid_send_in_report(hid);
        break;
    }
}

static vsf_err_t __vk_usbd_hid_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_hid_t *hid = ifs->class_param;

    if (hid->ep_out != 0) {
        VSF_USB_ASSERT((hid->rx_buffer.buffer != NULL) && (hid->rx_buffer.size > 0));
    }
    hid->ifs = ifs;
    hid->dev = dev;
    hid->timer_armed = false;

    hid->teda.fn.evthandler = __vk_usbd_hid_evthandler;
#if VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE == ENABLED
    hid->teda.on_terminate = NULL;
#endif
    return vsf_teda_init(&hid->teda, VSF_USBD_CFG_EDA_PRIORITY);
}

static vsf_err_t __vk_usbd_hid_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_hid_t *hid = ifs->class_param;

    hid->dev = NULL;
    hid->ifs = NULL;
    hid->busy = false;
    hid->cur_report = 0;
    hid->timer_armed = false;
    for (uint_fast8_t i = 0; i < hid->num_of_report; i++) {
        hid->reports[i].idle = 0;
        hid->reports[i].changed = false;
        hid->reports[i].idle_cnt = 0;
    }
    return vsf_eda_fini(&hid->teda.use_as__vsf_eda_t);
}

static vk_usbd_desc_t * __vk_usbd_hid_get_desc(vk_usbd_dev_t *dev,
            uint_fast8_t type, uint_fast8_t index, uint_fast16_t lanid)
{
    struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;
    vk_usbd_ifs_t *ifs = vk_usbd_get_ifs(dev, request->wIndex & 0xFF);
    vk_usbd_hid_t *hid = ifs->class_param;

    if ((NULL == ifs) || (NULL == hid) || (NULL == hid->desc)) {
        return NULL;
    }

    return vk_usbd_get_descriptor(hid->desc, hid->desc_num, type, index, lanid);
}

static vsf_err_t __vk_usbd_hid_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_hid_t *hid = ifs->class_param;
    vk_usbd_ctrl_handler_t *ctrl_handler = &dev->ctrl_handler;
    struct usb_ctrlrequest_t *request = &ctrl_handler->request;
    uint_fast8_t type = request->wValue >> 8, id = request->wValue & 0xFF;
    vk_usbd_hid_report_t *report = __vk_usbd_hid_find_report(hid, type, id);
    uint8_t *buffer = NULL;
    uint_fast32_t size = 0;

    switch (request->bRequest) {
    case USB_HID_REQ_GET_REPORT:
        if ((NULL == report) || (type != report->type) || (NULL == report->mem.buffer)) {
            vk_usbd_hid_on_feature_report_unsupported(hid, false, type, id, request->wLength);
            return VSF_ERR_FAIL;
        }

        buffer = report->mem.buffer;
        size = report->mem.size;
        break;
    case USB_HID_REQ_GET_IDLE:
        // HID 1.11 7.2.3: the wValue high byte is reserved and must be zero
        if ((0 != type) || (request->wLength != 1)) {
            return VSF_ERR_FAIL;
        }

        report = __vk_usbd_hid_find_report(hid, USB_HID_REPORT_INPUT, id);
        if (NULL == report) {
            return VSF_ERR_FAIL;
        }

        size = 1;
        buffer = &report->idle;
        break;
    case USB_HID_REQ_GET_PROTOCOL:
        if ((request->wValue != 0) || (request->wLength != 1)) {
            return VSF_ERR_FAIL;
        }

        size = 1;
        buffer = &hid->protocol;
        break;
    case USB_HID_REQ_SET_REPORT:
        if ((NULL == report) || (type != report->type)) {
            vk_usbd_hid_on_feature_report_unsupported(hid, true, type, id, request->wLength);
            return VSF_ERR_FAIL;
        }

        size = report->mem.size;
        buffer = report->mem.buffer;
        if (    (USB_HID_REPORT_OUTPUT == type) && (hid->ctrl_out_buffer.buffer != NULL)
            &&  (hid->ctrl_out_buffer.size >= size)) {
            buffer = hid->ctrl_out_buffer.buffer;
        }
        break;
    case USB_HID_REQ_SET_IDLE:
        if (request->wLength != 0) {
            return VSF_ERR_FAIL;
        }

        // id 0 addresses all INPUT reports; a named id must exist in the INPUT report table
        if ((0 != id) && (NULL == __vk_usbd_hid_find_report(hid, USB_HID_REPORT_INPUT, id))) {
            return VSF_ERR_FAIL;
        }

        for (uint_fast8_t i = 0; i < hid->num_of_report; i++) {
            if (    (hid->reports[i].type == USB_HID_REPORT_INPUT)
                &&  ((0 == id) || (hid->reports[i].id == id))) {
                hid->reports[i].idle = request->wValue >> 8;
                hid->reports[i].idle_cnt = 0;
            }
        }
        __vk_usbd_hid_timer_update(hid);
        break;
    case USB_HID_REQ_SET_PROTOCOL:
        if (    (request->wLength != 1)
            ||  (   (request->wValue != USB_HID_PROTOCOL_BOOT)
                 && (request->wValue != USB_HID_PROTOCOL_REPORT))) {
            return VSF_ERR_FAIL;
        }
        hid->protocol = request->wValue;
        break;
    default:
        return VSF_ERR_FAIL;
    }
    ctrl_handler->trans.buffer = buffer;
    ctrl_handler->trans.size = size;
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_hid_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_hid_t *hid = ifs->class_param;
    vk_usbd_ctrl_handler_t *ctrl_handler = &dev->ctrl_handler;
    struct usb_ctrlrequest_t *request = &ctrl_handler->request;

    if (    (USB_HID_REQ_SET_REPORT == request->bRequest)
        ||  (USB_HID_REQ_GET_REPORT == request->bRequest)) {

        uint_fast8_t type = request->wValue >> 8, id = request->wValue & 0xFF;
        vk_usbd_hid_report_t *report = __vk_usbd_hid_find_report(hid, type, id);

        if ((NULL == report) || (type != report->type)) {
            return VSF_ERR_FAIL;
        }
        if (    (USB_HID_REQ_SET_REPORT == request->bRequest) && (USB_HID_REPORT_OUTPUT == type)
            &&  (hid->ctrl_out_buffer.buffer != NULL) && (hid->ctrl_out_buffer.size >= report->mem.size)) {
            // data stage not fully received (aborted by a new SETUP, or short): drop it, so neither
            //  stale nor partial staging content reaches the report buffer
            if (ctrl_handler->trans.use_as__vsf_mem_t.size != 0) {
                return VSF_ERR_NONE;
            }
            memcpy(report->mem.buffer, hid->ctrl_out_buffer.buffer, vsf_min(request->wLength, report->mem.size));
        }
        hid->report_from_control = true;
        __vk_usbd_hid_on_report(hid, report);
    }
    return VSF_ERR_NONE;
}

#endif      // VSF_USE_USB_DEVICE && VSF_USBD_USE_HID
