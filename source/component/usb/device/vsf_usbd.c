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

#if VSF_USE_USB_DEVICE == ENABLED

#define __VSF_EDA_CLASS_INHERIT__
#if VSF_USBD_CFG_STREAM_EN == ENABLED
#   if VSF_USE_SIMPLE_STREAM == ENABLED
#       define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#   elif VSF_USE_STREAM == ENABLED
#       define __VSF_STREAM_BASE_CLASS_INHERIT__
#   endif
#endif
#define __VSF_USBD_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "./vsf_usbd.h"
#include "./vsf_usbd_drv_ifs.h"


/*============================ MACROS ========================================*/

#if VSF_USBD_CFG_STREAM_EN == ENABLED && VSF_USE_SIMPLE_STREAM == ENABLED && defined(VSF_USBD_CFG_PROTECT_LEVEL)
#   warning ******** ep_stream of usb device is enabled, and VSF_USBD_CFG_PROTECT_LEVEL is re-defined.\
VSF_USBD_CFG_PROTECT_LEVEL MUST be set to the level suitable for stream evthandler(maybe called in interrupt) ********
#endif

#if VSF_USBD_CFG_USE_EDA != ENABLED || VSF_KERNEL_CFG_EDA_SUPPORT_TIMER != ENABLED
#   warning usbd wakeup will not be supported if VSF_USBD_CFG_USE_EDA and VSF_KERNEL_CFG_EDA_SUPPORT_TIMER are disabled
#endif

#ifndef VSF_USBD_CFG_PROTECT_LEVEL
/*! \note     If ep_stream is enabled, default protect level will be interrupt,
 *!         because vk_usbd_ep_recv and vk_usbd_ep_send will be called in
 *!         evthandler of stream, which is maybe called in interrupt.
 *!           If ep_stream is not enabled, default protect level will be none.
 *!
 *!         in the case when you want to disable it,
 *!         please use following macro:
 *!         #define VSF_USBD_CFG_PROTECT_LEVEL  none
 *!
 *!         in the case when you want to use scheduler-safe,
 *!         please use following macro:
 *!         #define VSF_USBD_CFG_PROTECT_LEVEL  scheduler
 *!
 *!         NOTE: This macro should be defined in vsf_usr_cfg.h
 */
#   if VSF_USBD_CFG_STREAM_EN == ENABLED && VSF_USE_SIMPLE_STREAM == ENABLED
#       define VSF_USBD_CFG_PROTECT_LEVEL           interrupt
#   else
#       define VSF_USBD_CFG_PROTECT_LEVEL           none
#   endif
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/

#define __vsf_usbd_protect                          vsf_protect(VSF_USBD_CFG_PROTECT_LEVEL)
#define __vsf_usbd_unprotect                        vsf_unprotect(VSF_USBD_CFG_PROTECT_LEVEL)

#if VSF_USBD_CFG_TRACE == ENABLED
#   define __vsf_usbd_trace(...)                    vsf_trace_debug(__VA_ARGS__)
#   define __vsf_usbd_trace_buffer(__ptr, __size)   vsf_trace_buffer(VSF_TRACE_DEBUG, (__ptr), (__size), VSF_TRACE_DF_NEWLINE)
#else
#   define __vsf_usbd_trace(...)
#   define __vsf_usbd_trace_buffer(__ptr, __size)
#endif

#if VSF_USBD_CFG_TRACE_SETUP == ENABLED
#   define __vsf_usbd_trace_setup(__req)                                        \
        do {                                                                    \
            __vsf_usbd_trace("%lld: usbd_setup: ", vsf_systimer_get_ms());      \
            __vsf_usbd_trace_buffer((__req), 8);                                \
        } while (0)
#else
#   define __vsf_usbd_trace_setup(__req)
#endif

#if VSF_USBD_CFG_TRACE_EVT == ENABLED
#   define __vsf_usbd_trace_evt(__evt, __value)                                 \
        do {                                                                    \
            __vsf_usbd_trace("%lld: usbd_evt: %s %d" VSF_TRACE_CFG_LINEEND,     \
                vsf_systimer_get_ms(), __vsf_usbd_trace_evts[(__evt)], (__value));\
        } while (0)
#else
#   define __vsf_usbd_trace_evt(__evt, __value)
#endif

/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/

#if VSF_USBD_CFG_TRACE == ENABLED && VSF_USBD_CFG_TRACE_EVT == ENABLED
static const char * __vsf_usbd_trace_evts[] = {
    "USB_ON_ATTACH",
    "USB_ON_DETACH",
    "USB_ON_RESET",
    "USB_ON_SETUP",
    "USB_ON_ERROR",
    "USB_ON_SUSPEND",
    "USB_ON_RESUME",
    "USB_ON_SOF",
    "USB_ON_IN",
    "USB_ON_NAK",
    "USB_ON_OUT",
    "USB_ON_STATUS",
    "USB_ON_UNDERFLOW",
    "USB_ON_OVERFLOW",
    "USB_USR_EVT",
};
#endif

/*============================ PROTOTYPES ====================================*/

static void __vk_usbd_hal_evthandler(void *, usb_evt_t, uint_fast8_t);

/*============================ IMPLEMENTATION ================================*/

VSF_CAL_WEAK(vk_usbd_get_descriptor)
vk_usbd_desc_t * vk_usbd_get_descriptor(vk_usbd_desc_t *desc,
        uint_fast8_t desc_num, uint_fast8_t type,
        uint_fast8_t index, uint_fast16_t langid)
{
    VSF_USB_ASSERT(desc != NULL);
    for (uint_fast8_t i = 0; i < desc_num; i++) {
        if (    (desc->type == type)
            &&  (desc->index == index)
            &&  (desc->langid == langid)) {
            return desc;
        }
        desc++;
    }
    return NULL;
}

#if VSF_USBD_CFG_RAW_MODE != ENABLED
static vk_usbd_ifs_t * __vk_usbd_get_ifs_byep(vk_usbd_cfg_t *config, uint_fast8_t ep)
{
    int_fast8_t ifs;

    ep = (ep & 0x0F) | ((ep & 0x80) >> 3);
    ifs = config->ep_ifs_map[ep];
    return ifs >= 0 ? &config->ifs[ifs] : NULL;
}

vsf_err_t vk_usbd_ifs_add_ep(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, uint_fast8_t ep,
        usb_ep_type_t type, uint_fast16_t size)
{
    VSF_USBD_DRV_PREPARE(dev);
    if (VSF_ERR_NONE != vk_usbd_drv_ep_add(ep, type, size)) {
        return VSF_ERR_FAIL;
    }

    vk_usbd_cfg_t *config = vk_usbd_get_cur_cfg(dev);
    ep = (ep & 0x0F) | ((ep & 0x80) >> 3);
    config->ep_ifs_map[ep] = vk_usbd_get_ifs_no(dev, ifs);
    return VSF_ERR_NONE;
}

static void __vk_usbd_cfg_fini(vk_usbd_dev_t *dev)
{
    vk_usbd_cfg_t *config = vk_usbd_get_cur_cfg(dev);

    vk_usbd_ifs_t *ifs = config->ifs;
    for (uint_fast8_t i = 0; i < config->num_of_ifs; i++, ifs++) {
        if (ifs->is_inited) {
            ifs->is_inited = false;
            if ((ifs->class_op != NULL) && (ifs->class_op->fini != NULL)) {
                ifs->class_op->fini(dev, ifs);
            }
        }
        ifs->alternate_setting = 0;
    }

    // non-ep0 transfers and the ep->ifs map belong to this configuration, release them with it
    vk_usbd_trans_t *trans;
    vsf_protect_t orig = __vsf_usbd_protect();
    vsf_slist_peek_next(vk_usbd_trans_t, node, &dev->trans_list, trans);
    while (trans != NULL) {
        vk_usbd_trans_t *next;
        vsf_slist_peek_next(vk_usbd_trans_t, node, &trans->node, next);
        if (trans->ep & 0x0F) {
            vsf_slist_remove(vk_usbd_trans_t, node, &dev->trans_list, trans);
        }
        trans = next;
    }
    __vsf_usbd_unprotect(orig);
    memset(config->ep_ifs_map, -1, sizeof(config->ep_ifs_map));
}
#endif

static vk_usbd_trans_t * __vk_usbd_get_trans(vk_usbd_dev_t *dev, uint_fast8_t ep)
{
    vk_usbd_trans_t *trans;
    vsf_protect_t orig = __vsf_usbd_protect();

    vsf_slist_peek_next(vk_usbd_trans_t, node, &dev->trans_list, trans);
    while (trans != NULL) {
        if (trans->ep == ep) {
            break;
        }
        vsf_slist_peek_next(vk_usbd_trans_t, node, &trans->node, trans);
    }
    __vsf_usbd_unprotect(orig);
    return trans;
}

static void __vk_usbd_trans_finish(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    vsf_usbd_notify_user(dev,
        (usb_evt_t)(trans->ep & USB_DIR_MASK ? USB_ON_IN : USB_ON_OUT), trans);

    vsf_protect_t orig = __vsf_usbd_protect();
    vsf_slist_remove(vk_usbd_trans_t, node, &dev->trans_list, trans);
    __vsf_usbd_unprotect(orig);
#if VSF_USE_KERNEL == ENABLED
    if (trans->notify_eda) {
        vsf_eda_post_msg(trans->eda, trans);
    } else
#endif
    if (trans->on_finish != NULL) {
        trans->on_finish(trans->param);
    }
}

vsf_err_t vk_usbd_ep_stall(vk_usbd_dev_t *dev, uint_fast8_t ep)
{
    VSF_USB_ASSERT(dev != NULL);
    VSF_USBD_DRV_PREPARE(dev);

    return vk_usbd_drv_ep_set_stall(ep);
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    VSF_USB_ASSERT((dev != NULL) && (trans != NULL));
    VSF_USBD_DRV_PREPARE(dev);
    vsf_err_t err;
    vsf_protect_t orig;

    trans->ep &= ~USB_DIR_MASK;
    vsf_slist_init_node(vk_usbd_trans_t, node, trans);
    orig = __vsf_usbd_protect();
    vsf_slist_add_to_head(vk_usbd_trans_t, node, &dev->trans_list, trans);
    __vsf_usbd_unprotect(orig);

    if (vk_usbd_drv_ep_get_feature(trans->ep, trans->feature) & USB_DC_FEATURE_TRANSFER) {
        err = vk_usbd_drv_ep_transfer_recv(trans->ep, trans->use_as__vsf_mem_t.buffer,
                trans->use_as__vsf_mem_t.size);
    } else {
        trans->cur = trans->use_as__vsf_mem_t.buffer;
        err = vk_usbd_drv_ep_transaction_enable_out(trans->ep);
    }
    if (VSF_ERR_NONE != err) {
        orig = __vsf_usbd_protect();
        vsf_slist_remove(vk_usbd_trans_t, node, &dev->trans_list, trans);
        __vsf_usbd_unprotect(orig);
    }
    return err;
}

static vsf_err_t __vk_usbd_ep_send_imp(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    uint_fast8_t ep = trans->ep;
    VSF_USBD_DRV_PREPARE(dev);
    uint_fast16_t ep_size = vk_usbd_drv_ep_get_size(ep);
    uint_fast16_t pkg_size = vsf_min(ep_size, trans->use_as__vsf_mem_t.size);

    vk_usbd_drv_ep_transaction_write_buffer(ep, trans->cur, pkg_size);
    trans->cur += pkg_size;
    trans->use_as__vsf_mem_t.size -= pkg_size;
    if (!trans->use_as__vsf_mem_t.size && (pkg_size < ep_size)) {
        trans->zlp = false;
    }

    return vk_usbd_drv_ep_transaction_set_data_size(ep, pkg_size);
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    VSF_USB_ASSERT((dev != NULL) && (trans != NULL));
    VSF_USBD_DRV_PREPARE(dev);
    vsf_err_t err;
    vsf_protect_t orig;

    trans->ep |= USB_DIR_MASK;
    vsf_slist_init_node(vk_usbd_trans_t, node, trans);
    orig = __vsf_usbd_protect();
    vsf_slist_add_to_head(vk_usbd_trans_t, node, &dev->trans_list, trans);
    __vsf_usbd_unprotect(orig);

    if (vk_usbd_drv_ep_get_feature(trans->ep, trans->feature) & USB_DC_FEATURE_TRANSFER) {
        uint_fast32_t size = trans->use_as__vsf_mem_t.size;
        bool zlp = trans->zlp;
        trans->use_as__vsf_mem_t.size = 0;
        trans->zlp = false;
        err = vk_usbd_drv_ep_transfer_send(trans->ep, trans->use_as__vsf_mem_t.buffer, size, zlp);
    } else {
        trans->cur = trans->use_as__vsf_mem_t.buffer;
        err = __vk_usbd_ep_send_imp(dev, trans);
    }
    if (VSF_ERR_NONE != err) {
        orig = __vsf_usbd_protect();
        vsf_slist_remove(vk_usbd_trans_t, node, &dev->trans_list, trans);
        __vsf_usbd_unprotect(orig);
    }
    return err;
}

#if VSF_USBD_CFG_RAW_MODE != ENABLED
// standard request handlers
static int16_t __vk_usbd_get_config(vk_usbd_dev_t *dev, uint_fast8_t value)
{
    for (uint_fast8_t i = 0; i < dev->num_of_config; i++) {
        if (value == dev->config[i].configuration_value) {
            return i;
        }
    }
    return -1;
}

#if VSF_USBD_CFG_AUTOSETUP == ENABLED
static vsf_err_t __vk_usbd_auto_init(vk_usbd_dev_t *dev)
{
    VSF_USB_ASSERT(dev != NULL);
    vk_usbd_desc_t *desc;
    struct usb_config_desc_t *desc_config;

    uint_fast16_t pos, cur_ifs;
    uint_fast8_t attr, feature;

    // config other eps according to descriptors
    desc = vk_usbd_get_descriptor(dev->desc, dev->num_of_desc, USB_DT_CONFIG, dev->configuration, 0);
    VSF_USB_ASSERT(desc != NULL);
    desc_config = (struct usb_config_desc_t *)desc->buffer;
    VSF_USB_ASSERT(     (desc->size == desc_config->wTotalLength)
           &&   (desc_config->bLength == USB_DT_CONFIG_SIZE)
           &&   (desc_config->bDescriptorType == USB_DT_CONFIG)
           &&   (desc_config->bNumInterfaces == dev->config[dev->configuration].num_of_ifs));

    // initialize device feature according to
    // bmAttributes field in configuration descriptor
    attr = desc_config->bmAttributes;
    feature = 0;
    if (attr & USB_CONFIG_ATT_SELFPOWER) {
        feature |= 1 << USB_DEVICE_SELF_POWERED;
    }
    if (attr & USB_CONFIG_ATT_WAKEUP) {
        feature |= 1 << USB_DEVICE_REMOTE_WAKEUP;
    }
    VSF_UNUSED_PARAM(feature);

    cur_ifs = -1;
    pos = USB_DT_CONFIG_SIZE;
    while (desc->size > pos) {
        struct usb_endpoint_desc_t *desc_header =
            (struct usb_endpoint_desc_t *)((uint8_t *)desc_config + pos);
        VSF_USB_ASSERT((desc_header->bLength > 2) && (desc->size >= (pos + desc_header->bLength)));

        switch (desc_header->bDescriptorType) {
        case USB_DT_INTERFACE: {
                struct usb_interface_desc_t *desc_ifs =
                        (struct usb_interface_desc_t *)desc_header;
                cur_ifs = desc_ifs->bInterfaceNumber;
                break;
            }
        case USB_DT_ENDPOINT: {
                struct usb_endpoint_desc_t *desc_ep =
                        (struct usb_endpoint_desc_t *)desc_header;
                uint_fast8_t ep_addr = desc_ep->bEndpointAddress;
                uint_fast8_t ep_attr = desc_ep->bmAttributes;
                uint_fast16_t ep_size = desc_ep->wMaxPacketSize;

                VSF_USB_ASSERT((ep_attr & 0x03) <= 3);
                if (VSF_ERR_NONE != vk_usbd_ifs_add_ep(dev, vk_usbd_get_ifs(dev, cur_ifs),
                                ep_addr, ep_attr & 0x03, ep_size)) {
                    return VSF_ERR_FAIL;
                }
                break;
            }
        }
        pos += desc_header->bLength;
    }
    return VSF_ERR_NONE;
}

static bool __vk_usbd_has_alternate(vk_usbd_dev_t *dev, uint8_t index, uint8_t alternate)
{
    vk_usbd_desc_t *desc = vk_usbd_get_descriptor(dev->desc, dev->num_of_desc,
                                                  USB_DT_CONFIG, dev->configuration, 0);
    if (desc == NULL) {
        return false;
    }
    const uint8_t *data = desc->buffer;
    uint_fast32_t left = desc->size;
    while ((left >= 2) && (data[0] >= 2) && (data[0] <= left)) {
        if ((data[1] == USB_DT_INTERFACE) && (data[0] >= 9)
        &&  (data[2] == index) && (data[3] == alternate)) {
            return true;
        }
        left -= data[0];
        data += data[0];
    }
    return false;
}
#endif    // VSF_USBD_CFG_AUTOSETUP

static vsf_err_t __vk_usbd_stdctrl_prepare(vk_usbd_dev_t *dev)
{
    VSF_USBD_DRV_PREPARE(dev);
    vk_usbd_cfg_t *config = &dev->config[dev->configuration];
    vk_usbd_ctrl_handler_t *ctrl_handler = &dev->ctrl_handler;
    struct usb_ctrlrequest_t *request = &ctrl_handler->request;
    uint8_t *buffer = ctrl_handler->reply_buffer;
    uint_fast8_t recip = request->bRequestType & USB_RECIP_MASK;
    uint_fast16_t size = 0;

    if (USB_RECIP_DEVICE == recip) {
        switch (request->bRequest) {
        case USB_REQ_GET_STATUS:
            if ((request->wValue != 0) || (request->wIndex != 0)) {
                return VSF_ERR_FAIL;
            }
            buffer[0] = dev->feature;
            buffer[1] = 0;
            size = 2;
            break;
        case USB_REQ_CLEAR_FEATURE:
            if (    (request->wIndex != 0)
                ||  (request->wValue != USB_DEVICE_REMOTE_WAKEUP)) {
                return VSF_ERR_FAIL;
            }
            dev->feature &= ~USB_CONFIG_ATT_WAKEUP;
            break;
        case USB_REQ_SET_FEATURE:
            if (    (request->wIndex != 0)
                ||  (request->wValue != USB_DEVICE_REMOTE_WAKEUP)) {
                return VSF_ERR_FAIL;
            }
            dev->feature |= USB_CONFIG_ATT_WAKEUP;
            break;
        case USB_REQ_SET_ADDRESS:
            if (    (request->bRequestType != (USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE))
                ||  (request->wValue > 127) || (request->wLength != 0)
                ||  (request->wIndex != 0) || dev->configured) {
                return VSF_ERR_FAIL;
            }
            break;
        case USB_REQ_GET_DESCRIPTOR: {
                uint_fast8_t type = (request->wValue >> 8) & 0xFF;
                uint_fast8_t index = request->wValue & 0xFF;
                uint_fast16_t langid = request->wIndex;
                vk_usbd_desc_t *desc = vk_usbd_get_descriptor(dev->desc,
                        dev->num_of_desc, type, index, langid);

                if (NULL == desc) {
                    return VSF_ERR_FAIL;
                }
                buffer = desc->buffer;
                size = desc->size;
            }
            break;
        case USB_REQ_GET_CONFIGURATION:
            if (    (request->bRequestType != (USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE))
                ||  (request->wLength != 1) || (request->wValue != 0) || (request->wIndex != 0)) {
                return VSF_ERR_FAIL;
            }
            buffer[0] = vk_usbd_get_configuration(dev);
            size = 1;
            break;
        case USB_REQ_SET_CONFIGURATION:
            if (    (request->bRequestType != (USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE))
                ||  (request->wIndex != 0) || (request->wLength != 0) || (request->wValue > 255)) {
                return VSF_ERR_FAIL;
            }
            int_fast16_t config_idx = __vk_usbd_get_config(dev, request->wValue);
            if ((request->wValue != 0) && (config_idx < 0)) {
                return VSF_ERR_FAIL;
            }
            dev->configured = false;
            __vk_usbd_cfg_fini(dev);
            dev->configuration = 0;
            dev->feature = 0;
            if (request->wValue == 0) {
                break;
            }
            dev->configuration = (uint8_t)config_idx;
            config = &dev->config[dev->configuration];

#if VSF_USBD_CFG_AUTOSETUP == ENABLED
            if (VSF_ERR_NONE != __vk_usbd_auto_init(dev)) {
                goto rollback_cfg;
            }
#endif

            // call user initialization
            if ((config->init != NULL) && (VSF_ERR_NONE != config->init(dev))) {
                goto rollback_cfg;
            }

            vk_usbd_ifs_t *ifs = config->ifs;
            for (uint_fast8_t i = 0; i < config->num_of_ifs; i++, ifs++) {
                ifs->alternate_setting = 0;

                if (    (ifs->class_op != NULL)
                    &&  (ifs->class_op->init != NULL)
                    &&  (VSF_ERR_NONE != ifs->class_op->init(dev, ifs))) {
                    goto rollback_cfg;
                }
                ifs->is_inited = true;
            }
            break;
        rollback_cfg:
            __vk_usbd_cfg_fini(dev);
            dev->configuration = 0;
            dev->feature = 0;
            return VSF_ERR_FAIL;
        default:
            return VSF_ERR_FAIL;
        }
    } else if (USB_RECIP_INTERFACE == recip) {
        if (request->wIndex >= config->num_of_ifs) {
            return VSF_ERR_FAIL;
        }
        uint_fast8_t ifs_idx = request->wIndex;
        vk_usbd_ifs_t *ifs = &config->ifs[ifs_idx];
        const vk_usbd_class_op_t *class_op = ifs->class_op;

        switch (request->bRequest) {
        case USB_REQ_GET_STATUS:
            if ((request->wValue != 0) || (request->wIndex >= config->num_of_ifs)) {
                return VSF_ERR_FAIL;
            }
            buffer[0] = 0;
            buffer[1] = 0;
            size = 2;
            break;
        case USB_REQ_CLEAR_FEATURE:
            break;
        case USB_REQ_SET_FEATURE:
            break;
        case USB_REQ_GET_DESCRIPTOR: {
                uint_fast8_t type = (request->wValue >> 8) & 0xFF;
                uint_fast8_t index = request->wValue & 0xFF;
                vk_usbd_desc_t *desc = NULL;

                if ((class_op != NULL) && (class_op->get_desc != NULL)) {
                    desc = class_op->get_desc(dev, type, index, 0);
                }
                if (NULL == desc) {
                    return VSF_ERR_FAIL;
                }
                buffer = desc->buffer;
                size = desc->size;
            }
            break;
        case USB_REQ_GET_INTERFACE:
            if (    !dev->configured || (request->wValue != 0) || (request->wLength != 1)
                ||  (request->bRequestType != (USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE))) {
                return VSF_ERR_FAIL;
            }
            buffer[0] = ifs->alternate_setting;
            size = 1;
            break;
        case USB_REQ_SET_INTERFACE: {
                if (    !dev->configured || (request->wValue > 255) || (request->wLength != 0)
                    ||  (request->bRequestType != (USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE))) {
                    return VSF_ERR_FAIL;
                }
#if VSF_USBD_CFG_AUTOSETUP == ENABLED
                if (!__vk_usbd_has_alternate(dev, ifs_idx, request->wValue)) {
                    return VSF_ERR_FAIL;
                }
#else
                if ((request->wValue != 0) && ((class_op == NULL) || (class_op->request_prepare == NULL))) {
                    return VSF_ERR_FAIL;
                }
#endif
                uint8_t previous = ifs->alternate_setting;
                ifs->alternate_setting = request->wValue;
                if ((class_op != NULL) && (class_op->request_prepare != NULL)
                &&  (class_op->request_prepare(dev, ifs) < 0)) {
                    ifs->alternate_setting = previous;
                    return VSF_ERR_FAIL;
                }
                dev->alt_ifs = ifs;
                dev->alt_previous = previous;
            }
            break;
        default:
            return VSF_ERR_FAIL;
        }
    } else if (USB_RECIP_ENDPOINT == recip) {
        uint_fast8_t ep = request->wIndex & 0xFF;
        bool is_dir_in = (request->bRequestType & USB_DIR_MASK) == USB_DIR_IN;

        switch (request->bRequest) {
        case USB_REQ_GET_STATUS:
            /* 端点状态是 device->host 方向的必选标准请求(USB 2.0 9.4.5), 对等时端点同样
             * 必须应答: 主机拿不到端点状态就转去走错误恢复(CLEAR_FEATURE(ENDPOINT_HALT)),
             * 并放弃在该端点上开流。 */
            if (!is_dir_in || (request->wValue != 0)) {
                return VSF_ERR_FAIL;
            }
            if (vk_usbd_drv_ep_is_stalled(ep)) {
                buffer[0] = 1;
            } else {
                buffer[0] = 0;
            }
            buffer[1] = 0;
            size = 2;
            break;
        case USB_REQ_CLEAR_FEATURE: {
                if (is_dir_in || (request->wValue != USB_ENDPOINT_HALT)) {
                    return VSF_ERR_FAIL;
                }

                if (0 == ep) {
                    break;
                } else {
                    vk_usbd_ifs_t *ifs = __vk_usbd_get_ifs_byep(config, ep);
                    if (NULL == ifs) {
                        return VSF_ERR_FAIL;
                    }
                    const vk_usbd_class_op_t *class_op = ifs->class_op;

                    vk_usbd_drv_ep_clear_stall(ep);
                    if ((class_op != NULL) && (class_op->request_prepare != NULL)) {
                        class_op->request_prepare(dev, ifs);
                    }
                }
            }
            break;
        case USB_REQ_SET_FEATURE:
        default:
            return VSF_ERR_FAIL;
        }
    } else {
        return VSF_ERR_FAIL;
    }

    if (!size) {
        buffer = NULL;
    }
    ctrl_handler->trans.use_as__vsf_mem_t.buffer = buffer;
    ctrl_handler->trans.use_as__vsf_mem_t.size = size;
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_stdctrl_process(vk_usbd_dev_t *dev)
{
    struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;
    uint8_t recip = request->bRequestType & USB_RECIP_MASK;
    vk_usbd_cfg_t *config;
    vk_usbd_ifs_t *ifs;
    VSF_USBD_DRV_PREPARE(dev);

    if (USB_RECIP_DEVICE == recip) {
        switch (request->bRequest) {
        case USB_REQ_SET_ADDRESS:
            dev->address = (uint8_t)request->wValue;
            vk_usbd_drv_set_address(dev->address);
            break;
        case USB_REQ_SET_CONFIGURATION:
            if (request->wValue != 0) {
                dev->configured = true;
            }
            break;
        }
    } else if (USB_RECIP_INTERFACE == recip) {
        config = &dev->config[dev->configuration];
        if (request->wIndex >= config->num_of_ifs) {
            return VSF_ERR_FAIL;
        }
        uint_fast8_t ifs_idx = request->wIndex;
        ifs = &config->ifs[ifs_idx];
        const vk_usbd_class_op_t *class_op = ifs->class_op;

        switch (request->bRequest) {
        case USB_REQ_SET_INTERFACE:
            dev->alt_ifs = NULL;
            if ((class_op != NULL) && (class_op->request_process != NULL)) {
                class_op->request_process(dev, ifs);
            }
            break;
        }
    }
    return VSF_ERR_NONE;
}

#if __IS_COMPILER_IAR__
//! statement is unreachable
#   pragma diag_suppress=pe111
#endif

static vsf_err_t __vk_usbd_ctrl_prepare(vk_usbd_dev_t *dev)
{
    struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;
    uint_fast8_t type = request->bRequestType & USB_TYPE_MASK;
    if (USB_TYPE_STANDARD == type) {
        return __vk_usbd_stdctrl_prepare(dev);
    }

    vk_usbd_cfg_t *config = &dev->config[dev->configuration];
    uint_fast8_t recip = request->bRequestType & USB_RECIP_MASK;
    uint_fast8_t index = request->wIndex & 0xFF;
    vk_usbd_ifs_t *ifs = NULL;

    if (USB_RECIP_INTERFACE == recip) {
        if (index < config->num_of_ifs) {
            ifs = &config->ifs[index];
        }
    } else if (USB_RECIP_ENDPOINT == recip) {
        ifs = __vk_usbd_get_ifs_byep(config, index);
    } else if (USB_TYPE_VENDOR != type) {
        VSF_USB_ASSERT(false);
        return VSF_ERR_FAIL;
    }

    vsf_err_t err = VSF_ERR_FAIL;
    if (ifs != NULL && ifs->class_op != NULL && ifs->class_op->request_prepare != NULL) {
        err = ifs->class_op->request_prepare(dev, ifs);
        if (err >= 0) {
            dev->ctrl_ifs = ifs;
            return err;
        }
    }
    if ((USB_TYPE_VENDOR == type) && ((USB_RECIP_DEVICE == recip) || (USB_RECIP_INTERFACE == recip))
    &&  (dev->vendor.prepare != NULL)) {
        err = dev->vendor.prepare(dev);
        dev->ctrl_vendor = err >= 0;
    }
    return err;
}

static void __vk_usbd_ctrl_process(vk_usbd_dev_t *dev)
{
    if ((dev->ctrl_handler.request.bRequestType & USB_TYPE_MASK) == USB_TYPE_STANDARD) {
        __vk_usbd_stdctrl_process(dev);
    } else if (dev->ctrl_ifs != NULL) {
        vk_usbd_ifs_t *ifs = dev->ctrl_ifs;
        if (ifs->class_op != NULL && ifs->class_op->request_process != NULL) {
            ifs->class_op->request_process(dev, ifs);
        }
    } else if (dev->ctrl_vendor && dev->vendor.process != NULL) {
        dev->vendor.process(dev);
    }
}

#if __IS_COMPILER_IAR__
//! statement is unreachable
#   pragma diag_warning=pe111
#endif

#endif      // !VSF_USBD_CFG_RAW_MODE

void vk_usbd_stdreq_status_stage(vk_usbd_dev_t *dev)
{
    VSF_USBD_DRV_PREPARE(dev);
    vk_usbd_ctrl_handler_t *ctrl_handler = &dev->ctrl_handler;
    struct usb_ctrlrequest_t *request = &ctrl_handler->request;
    bool out = (request->bRequestType & USB_DIR_MASK) == USB_DIR_OUT;
    vk_usbd_drv_status_stage(out);
}

static void __vk_usbd_setup_status_callback(void *param)
{
    vk_usbd_dev_t *dev = (vk_usbd_dev_t *)param;
    VSF_USBD_DRV_PREPARE(dev);
    vsf_err_t err = vsf_usbd_notify_user(dev, (usb_evt_t)USB_ON_STATUS_QUERY, NULL);
    if (err > 0) { return; } else if (err < 0) {
#if VSF_USBD_CFG_RAW_MODE != ENABLED
        dev->ctrl_pending = false;
        if (dev->alt_ifs != NULL) {
            dev->alt_ifs->alternate_setting = dev->alt_previous;
            dev->alt_ifs = NULL;
        }
#endif
        vk_usbd_drv_ep_set_stall(0 | USB_DIR_OUT);
        vk_usbd_drv_ep_set_stall(0 | USB_DIR_IN);
        return;
    }

    vk_usbd_stdreq_status_stage(dev);
}

void vk_usbd_stdreq_data_stage(vk_usbd_dev_t *dev)
{
    struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;
    vk_usbd_trans_t *trans = &dev->ctrl_handler.trans;

    if (trans->use_as__vsf_mem_t.size > request->wLength) {
        trans->use_as__vsf_mem_t.size = request->wLength;
    }

    if ((request->bRequestType & USB_DIR_MASK) == USB_DIR_OUT) {
        if (0 == request->wLength) {
            __vk_usbd_setup_status_callback((void *)dev);
        } else {
            trans->on_finish = __vk_usbd_setup_status_callback;
            vk_usbd_ep_recv(dev, trans);
        }
    } else {
        trans->on_finish = __vk_usbd_setup_status_callback;
        trans->zlp =    (trans->use_as__vsf_mem_t.size > 0)
                    &&  (trans->use_as__vsf_mem_t.size < request->wLength);
        vk_usbd_ep_send(dev, trans);
    }
}

VSF_CAL_WEAK(vsf_usbd_notify_user)
vsf_err_t vsf_usbd_notify_user(vk_usbd_dev_t *dev, usb_evt_t evt, void *param)
{
    return VSF_ERR_NONE;
}

static void __vk_usbd_hw_init_reset(vk_usbd_dev_t *dev, bool reset)
{
    VSF_USB_ASSERT(dev != NULL);
    VSF_USBD_DRV_PREPARE(dev);
    usb_dc_cfg_t cfg = {
        .speed          = dev->speed,
        .priority       = VSF_USBD_CFG_HW_PRIORITY,
        .evthandler     = __vk_usbd_hal_evthandler,
        .param          = dev,
    };
    if (reset) {
        vk_usbd_drv_reset(&cfg);
    } else {
        vk_usbd_drv_init(&cfg);
    }
}

// state machines
static void __vk_usbd_hal_evthandler(void *p, usb_evt_t evt, uint_fast8_t value)
#if VSF_USBD_CFG_USE_EDA == ENABLED
{
    vk_usbd_dev_t *dev = p;
    __vsf_usbd_trace_evt(evt, value);
    vsf_eda_post_evt((vsf_eda_t *)&dev->eda, (vsf_evt_t)(VSF_EVT_USER + (evt | (value << 8))));
}

static void __vk_usbd_evthandler(vsf_eda_t *eda, vsf_evt_t evt_eda)
{
    vk_usbd_dev_t *dev;
    uint_fast8_t value;
    usb_evt_t evt;

    dev = vsf_container_of(eda, vk_usbd_dev_t, eda);
    VSF_USBD_DRV_PREPARE(dev);
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
    if (VSF_EVT_TIMER == evt_eda) {
        if (dev->wakeup_pending) {
            dev->wakeup_pending = false;
            vk_usbd_drv_wakeup(false);
        }
        return;
    }
#endif
    if (evt_eda < VSF_EVT_USER) {
        return;
    }
    evt_eda -= VSF_EVT_USER;

    value = evt_eda >> 8;
    evt = (usb_evt_t)(evt_eda & 0xFF);
#else
{
    vk_usbd_dev_t *dev = p;
    VSF_USBD_DRV_PREPARE(dev);
    __vsf_usbd_trace_evt(evt, value);
#endif

    switch (evt) {
    case USB_ON_SOF:
    case USB_ON_ATTACH:
    case USB_ON_UNDERFLOW:
    case USB_ON_OVERFLOW:
    case USB_ON_ERROR:
    case USB_ON_NAK:
        vsf_usbd_notify_user(dev, evt, (void *)(uintptr_t)value);
        break;
    case USB_ON_SUSPEND:
    case USB_ON_RESUME:
#if VSF_USBD_CFG_RAW_MODE != ENABLED
        dev->suspended = evt == USB_ON_SUSPEND;
#endif
        vsf_usbd_notify_user(dev, evt, (void *)(uintptr_t)value);
        break;
    case USB_ON_DETACH:
    case USB_ON_RESET: {
#if VSF_USBD_CFG_RAW_MODE != ENABLED
            vk_usbd_cfg_t *config;

            dev->ctrl_pending = false;
            dev->suspended = false;
            dev->configured = false;
            __vk_usbd_cfg_fini(dev);
            while (dev->trans_list.head != NULL) {
                vk_usbd_trans_t *trans;
                vsf_slist_remove_from_head(vk_usbd_trans_t, node, &dev->trans_list, trans);
            }
            config = dev->config;
            for (uint_fast8_t i = 0; i < dev->num_of_config; i++, config++) {
                memset(config->ep_ifs_map, -1, sizeof(config->ep_ifs_map));
            }

            dev->address = 0;
            dev->configuration = 0;
            dev->feature = 0;
            dev->ctrl_ifs = NULL;
            dev->alt_ifs = NULL;
            dev->ctrl_vendor = false;
#endif

            if (USB_ON_RESET == evt) {
                // reset usb hw
                __vk_usbd_hw_init_reset(dev, true);

#if VSF_USBD_CFG_AUTOSETUP == ENABLED
                uint_fast16_t ep_size;
                struct usb_device_desc_t *desc_dev;
                vk_usbd_desc_t *desc = vk_usbd_get_descriptor(dev->desc, dev->num_of_desc, USB_DT_DEVICE, 0, 0);
                VSF_USB_ASSERT(desc != NULL);
                desc_dev = (struct usb_device_desc_t *)desc->buffer;
                VSF_USB_ASSERT(     (desc->size == USB_DT_DEVICE_SIZE)
                        &&   (desc_dev->bLength == USB_DT_DEVICE_SIZE)
                        &&   (desc_dev->bDescriptorType == USB_DT_DEVICE)
                        &&   (desc_dev->bNumConfigurations == dev->num_of_config));

                // config ep0
                ep_size = desc_dev->bMaxPacketSize0;
                if (    vk_usbd_drv_ep_add(0 | USB_DIR_OUT, USB_EP_TYPE_CONTROL, ep_size)
                    ||  vk_usbd_drv_ep_add(0 | USB_DIR_IN, USB_EP_TYPE_CONTROL, ep_size)) {
                    // TODO:
                    return;
                }
#endif
            }

            vsf_usbd_notify_user(dev, evt, NULL);
            vk_usbd_drv_set_address(0);
            break;
        }
    case USB_ON_SETUP: {
            struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;
            vsf_protect_t orig = __vsf_usbd_protect();
            vsf_slist_remove(vk_usbd_trans_t, node, &dev->trans_list, &dev->ctrl_handler.trans);
            __vsf_usbd_unprotect(orig);
            vk_usbd_drv_get_setup(request);
            __vsf_usbd_trace_setup(request);

#if VSF_USBD_CFG_RAW_MODE != ENABLED
            dev->ctrl_ifs = NULL;
            dev->ctrl_vendor = false;
            dev->ctrl_pending = false;
            if (dev->alt_ifs != NULL) {
                dev->alt_ifs->alternate_setting = dev->alt_previous;
                dev->alt_ifs = NULL;
            }
#endif
            vsf_err_t err = vsf_usbd_notify_user(dev, evt, request);
#if VSF_USBD_CFG_RAW_MODE != ENABLED
            if (err == VSF_ERR_NONE) {
                err = __vk_usbd_ctrl_prepare(dev);
                dev->ctrl_pending = err >= 0;
            }
#endif
            if (err < 0) {
                vk_usbd_drv_ep_set_stall(0 | USB_DIR_OUT);
                vk_usbd_drv_ep_set_stall(0 | USB_DIR_IN);
            } else if (err == VSF_ERR_NONE) {
                vk_usbd_stdreq_data_stage(dev);
            }
            break;
        }
    case USB_ON_STATUS:
        vsf_usbd_notify_user(dev, evt, &dev->ctrl_handler.request);
#if VSF_USBD_CFG_RAW_MODE != ENABLED
        if (dev->ctrl_pending) {
            dev->ctrl_pending = false;
            __vk_usbd_ctrl_process(dev);
        }
#endif
        break;
    case USB_ON_IN: {
            uint_fast8_t ep = value | USB_DIR_IN;
            vk_usbd_trans_t *trans = __vk_usbd_get_trans(dev, ep);
            if (NULL == trans) {
                vsf_trace_warning("usbd: completion for unarmed ep%u after reset" VSF_TRACE_CFG_LINEEND, ep);
                vk_usbd_ep_stall(dev, ep);
                break;
            }

            if (trans->use_as__vsf_mem_t.size) {
                __vk_usbd_ep_send_imp(dev, trans);
            } else if (trans->zlp) {
                trans->zlp = false;
                vk_usbd_drv_ep_transaction_set_data_size(ep, 0);
            } else {
                __vk_usbd_trans_finish(dev, trans);
            }
            break;
        }
    case USB_ON_OUT: {
            uint_fast8_t ep = value | USB_DIR_OUT;
            vk_usbd_trans_t *trans = __vk_usbd_get_trans(dev, ep);
            if (NULL == trans) {
                vsf_trace_warning("usbd: completion for unarmed ep%u after reset" VSF_TRACE_CFG_LINEEND, ep);
                vk_usbd_ep_stall(dev, ep);
                break;
            }

            if (!trans->use_as__vsf_mem_t.buffer) {
                __vk_usbd_trans_finish(dev, trans);
            } else {
                uint_fast32_t pkg_size = vk_usbd_drv_ep_get_data_size(ep);

                if (vk_usbd_drv_ep_get_feature(trans->ep, trans->feature) & USB_DC_FEATURE_TRANSFER) {
                    VSF_USB_ASSERT(trans->use_as__vsf_mem_t.size >= pkg_size);
                    trans->use_as__vsf_mem_t.size -= pkg_size;
                    __vk_usbd_trans_finish(dev, trans);
                } else {
                    uint_fast16_t ep_size = vk_usbd_drv_ep_get_size(ep);
                    // ignore the over-run data
                    pkg_size = vsf_min(pkg_size, trans->use_as__vsf_mem_t.size);
                    vk_usbd_drv_ep_transaction_read_buffer(ep, trans->cur, pkg_size);
                    trans->cur += pkg_size;
                    trans->use_as__vsf_mem_t.size -= pkg_size;

                    // TODO: check trans->zlp
                    if ((trans->use_as__vsf_mem_t.size > 0) && (pkg_size == ep_size)) {
                        vk_usbd_drv_ep_transaction_enable_out(ep);
                    } else {
                        __vk_usbd_trans_finish(dev, trans);
                    }
                }
            }
            break;
        }
    default:
        break;
    }
}

void vk_usbd_connect(vk_usbd_dev_t *dev)
{
    VSF_USB_ASSERT(dev != NULL);
    VSF_USBD_DRV_PREPARE(dev);
    vk_usbd_drv_connect();
}

void vk_usbd_disconnect(vk_usbd_dev_t *dev)
{
    VSF_USB_ASSERT(dev != NULL);
    VSF_USBD_DRV_PREPARE(dev);

#if VSF_USBD_CFG_RAW_MODE != ENABLED
    dev->suspended = false;
    dev->ctrl_pending = false;
    dev->configured = false;
    __vk_usbd_cfg_fini(dev);
    dev->address = 0;
    dev->configuration = 0;
    dev->feature = 0;
    dev->ctrl_ifs = NULL;
    dev->alt_ifs = NULL;
    dev->ctrl_vendor = false;
#endif
    vk_usbd_drv_disconnect();
}

void vk_usbd_wakeup(vk_usbd_dev_t *dev)
{
    VSF_USB_ASSERT(dev != NULL);
    VSF_USBD_DRV_PREPARE(dev);

#if VSF_USBD_CFG_RAW_MODE != ENABLED
    if (!(dev->feature & USB_CONFIG_ATT_WAKEUP)) {
        return;
    }
#endif

#if VSF_USBD_CFG_USE_EDA == ENABLED && VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
    dev->wakeup_pending = true;
    vk_usbd_drv_wakeup(true);
    vsf_teda_set_timer_ex(&dev->eda, vsf_systimer_ms_to_tick(5));
#else
    vsf_trace_warning("usbd wakeup need VSF_USBD_CFG_USE_EDA and VSF_KERNEL_CFG_EDA_SUPPORT_TIMER\n");
#endif
}

#if VSF_USBD_CFG_RAW_MODE != ENABLED
bool vk_usbd_is_configured(const vk_usbd_dev_t *dev)
{
    return dev->configured;
}

bool vk_usbd_is_suspended(const vk_usbd_dev_t *dev)
{
    return dev->suspended;
}

uint8_t vk_usbd_get_alternate_setting(const vk_usbd_ifs_t *ifs)
{
    return ifs->alternate_setting;
}

uint8_t vk_usbd_get_configuration(const vk_usbd_dev_t *dev)
{
    return dev->configured ? dev->config[dev->configuration].configuration_value : 0;
}

vk_usbd_cfg_t * vk_usbd_get_cur_cfg(vk_usbd_dev_t *dev)
{
    return &dev->config[dev->configuration];
}

vk_usbd_ifs_t * vk_usbd_get_ifs(vk_usbd_dev_t *dev, uint_fast8_t ifs_no)
{
    vk_usbd_cfg_t *config = vk_usbd_get_cur_cfg(dev);
    if (ifs_no < config->num_of_ifs) {
        return &config->ifs[ifs_no];
    }
    return NULL;
}

uint_fast8_t vk_usbd_get_ifs_no(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_cfg_t *config = vk_usbd_get_cur_cfg(dev);
    uint_fast8_t ifs_no = ifs - config->ifs;
    VSF_USB_ASSERT(ifs_no < config->num_of_ifs);
    return ifs_no;
}
#endif

void vk_usbd_init(vk_usbd_dev_t *dev)
{
    VSF_USB_ASSERT(dev != NULL);

#if VSF_USBD_CFG_RAW_MODE != ENABLED
    VSF_USB_ASSERT(dev->config != NULL);

    dev->address = 0;
    dev->suspended = false;
    dev->ctrl_pending = false;
    dev->ctrl_ifs = NULL;
    dev->alt_ifs = NULL;
    dev->ctrl_vendor = false;
    dev->configured = false;
    dev->configuration = 0;
    dev->feature = 0;
#endif

    dev->ctrl_handler.trans.ep = 0;
    dev->ctrl_handler.trans.param = dev;
    vsf_protect_t orig = __vsf_usbd_protect();
    vsf_slist_init_node(vk_usbd_trans_t, node, &dev->ctrl_handler.trans);
    dev->trans_list.head = NULL;
    __vsf_usbd_unprotect(orig);

#if VSF_USBD_CFG_RAW_MODE != ENABLED
    vk_usbd_cfg_t *config = dev->config;
    vk_usbd_ifs_t *ifs;
#   if VSF_USBD_CFG_AUTOSETUP == ENABLED
    vk_usbd_desc_t *desc;
    struct usb_config_desc_t *desc_config;
#   endif

    for (uint_fast8_t i = 0; i < dev->num_of_config; i++, config++) {
#   if VSF_USBD_CFG_AUTOSETUP == ENABLED
        desc = vk_usbd_get_descriptor(dev->desc, dev->num_of_desc, USB_DT_CONFIG, i, 0);
        VSF_USB_ASSERT(desc != NULL);
        desc_config = (struct usb_config_desc_t *)desc->buffer;
        VSF_USB_ASSERT(     (desc->size == le16_to_cpu(desc_config->wTotalLength))
                        &&  (desc_config->bLength == USB_DT_CONFIG_SIZE)
                        &&  (desc_config->bDescriptorType == USB_DT_CONFIG)
                        &&  (desc_config->bNumInterfaces == config->num_of_ifs));
        config->configuration_value = desc_config->bConfigurationValue;
#   endif

        ifs = config->ifs;
        for (uint_fast8_t i = 0; i < config->num_of_ifs; i++, ifs++) {
            ifs->is_inited = false;
        }
    }
#endif

#if VSF_USBD_CFG_USE_EDA == ENABLED
#   if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
    dev->eda.use_as__vsf_eda_t.fn.evthandler = __vk_usbd_evthandler;
#       if VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE == ENABLED
    dev->eda.use_as__vsf_eda_t.on_terminate = NULL;
#       endif
    dev->wakeup_pending = false;
    vsf_teda_init(&dev->eda, VSF_USBD_CFG_EDA_PRIORITY);
#   else
    dev->eda.fn.evthandler = __vk_usbd_evthandler;
#       if VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE == ENABLED
    dev->eda.on_terminate = NULL;
#       endif
    vsf_eda_init(&dev->eda, VSF_USBD_CFG_EDA_PRIORITY);
    dev->wakeup_pending = false;
#   endif
#   if VSF_KERNEL_CFG_TRACE == ENABLED
    vsf_kernel_trace_eda_info((vsf_eda_t *)&dev->eda, "usbd_task", NULL, 0);
#   endif
#endif

    __vk_usbd_hw_init_reset(dev, false);
    vsf_usbd_notify_user(dev, (usb_evt_t)USB_ON_INIT, NULL);
}

// TODO: check fini and re-init
void vk_usbd_fini(vk_usbd_dev_t *dev)
{
    VSF_USB_ASSERT(dev != NULL);
#if VSF_USBD_CFG_USE_EDA == ENABLED
    VSF_USB_ASSERT(vsf_eda_get_cur() != (vsf_eda_t *)&dev->eda);
#endif
    VSF_USBD_DRV_PREPARE(dev);

    vk_usbd_disconnect(dev);
    vk_usbd_drv_fini();
#if VSF_USBD_CFG_USE_EDA == ENABLED
    // the usbd task owns its event queue: events queued for the controller just shut down die with it
    vsf_eda_fini((vsf_eda_t *)&dev->eda);
#endif
    vsf_protect_t orig = __vsf_usbd_protect();
    vsf_slist_init_node(vk_usbd_trans_t, node, &dev->ctrl_handler.trans);
    dev->trans_list.head = NULL;
    __vsf_usbd_unprotect(orig);
    vsf_usbd_notify_user(dev, (usb_evt_t)USB_ON_FINI, NULL);
}

// TODO: move stream related code into vk_usbd_stream.c
#if VSF_USBD_CFG_STREAM_EN == ENABLED
#if VSF_USE_SIMPLE_STREAM == ENABLED

static void __vk_usbd_stream_tx_recv(vk_usbd_ep_stream_t *stream_ep, uint_fast16_t ep_size)
{
    uint8_t *buffer;
    uint_fast32_t size, wbuf_size = vsf_stream_get_wbuf(stream_ep->stream, &buffer);

    if (stream_ep->total_size > 0) {
        uint_fast32_t remain_size = stream_ep->total_size - stream_ep->transferred_size;
        size = vsf_min(wbuf_size, remain_size);
    } else {
        size = wbuf_size;
    }

    if (size >= ep_size) {
        stream_ep->use_as__vk_usbd_trans_t.use_as__vsf_mem_t.size = size;
        stream_ep->use_as__vk_usbd_trans_t.use_as__vsf_mem_t.buffer = buffer;
    } else {
        stream_ep->use_as__vk_usbd_trans_t.use_as__vsf_mem_t.size = 0;
        stream_ep->use_as__vk_usbd_trans_t.use_as__vsf_mem_t.buffer = NULL;
    }
    stream_ep->cur_size = stream_ep->size;
    vk_usbd_ep_recv(stream_ep->dev, &stream_ep->use_as__vk_usbd_trans_t);
}

static void __vk_usbd_stream_tx_on_trans_finish(void *param)
{
    vk_usbd_ep_stream_t *stream_ep = (vk_usbd_ep_stream_t *)param;
    VSF_USBD_DRV_PREPARE(stream_ep->dev);
    uint_fast16_t ep_size = vk_usbd_drv_ep_get_size(stream_ep->ep);
    vsf_stream_t *stream = stream_ep->stream;
    uint_fast8_t ep = stream_ep->use_as__vk_usbd_trans_t.ep;
    uint_fast32_t pkg_size;

    if (0 == stream_ep->cur_size) {
        uint8_t *buffer;
        uint_fast32_t size;
        pkg_size = vk_usbd_drv_ep_get_data_size(ep);
        for (uint_fast16_t size_read = pkg_size; size_read > 0;) {
            size = vsf_stream_get_wbuf(stream, &buffer);
            size = vsf_min(size, size_read);
            vk_usbd_drv_ep_transaction_read_buffer(ep, buffer, size);
            size_read -= size;
        }
    } else {
        pkg_size = stream_ep->cur_size - stream_ep->size;
        stream_ep->cur_size = 0;
    }

    vsf_stream_write(stream, NULL, pkg_size);
    stream_ep->transferred_size += pkg_size;

    if (!stream_ep->total_size || (stream_ep->transferred_size < stream_ep->total_size)) {
        if (vsf_stream_get_free_size(stream) >= ep_size) {
            __vk_usbd_stream_tx_recv(stream_ep, ep_size);
        } else {
            stream_ep->use_as__vk_usbd_trans_t.on_finish = NULL;
        }
    } else if (stream_ep->callback.on_finish != NULL) {
        vsf_stream_disconnect_tx(stream);
        stream_ep->callback.on_finish(stream_ep->callback.param);
    }
}

static void __vk_usbd_stream_tx_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    vk_usbd_ep_stream_t *stream_ep = (vk_usbd_ep_stream_t *)param;
    VSF_USBD_DRV_PREPARE(stream_ep->dev);
    uint_fast16_t ep_size = vk_usbd_drv_ep_get_size(stream_ep->use_as__vk_usbd_trans_t.ep);

    switch (evt) {
    case VSF_STREAM_ON_CONNECT:
    case VSF_STREAM_ON_OUT:
        if (    (NULL == stream_ep->on_finish)
            &&  (   !stream_ep->total_size
                ||  (stream_ep->transferred_size < stream_ep->total_size))) {
            if (vsf_stream_get_free_size(stream) >= ep_size) {
                stream_ep->use_as__vk_usbd_trans_t.on_finish = __vk_usbd_stream_tx_on_trans_finish;
                __vk_usbd_stream_tx_recv(stream_ep, ep_size);
            }
        }
        break;
    }
}

vsf_err_t vk_usbd_ep_recv_stream(vk_usbd_ep_stream_t *stream_ep, uint_fast32_t size)
{
    vk_usbd_trans_t *trans = &stream_ep->use_as__vk_usbd_trans_t;
    vsf_stream_t *stream = stream_ep->stream;

    stream_ep->total_size = size;
    stream_ep->transferred_size = 0;
    stream->tx.param = stream_ep;
    stream->tx.evthandler = __vk_usbd_stream_tx_evthandler;
    trans->param = stream_ep;
    trans->on_finish = NULL;
    trans->buffer = NULL;
    vsf_stream_connect_tx(stream);

    __vk_usbd_stream_tx_evthandler(stream_ep->stream, stream_ep, VSF_STREAM_ON_OUT);
    return VSF_ERR_NONE;
}

static void __vk_usbd_stream_rx_on_trans_finish(void *param)
{
    vk_usbd_ep_stream_t *stream_ep = (vk_usbd_ep_stream_t *)param;
    vsf_stream_t *stream = stream_ep->stream;

    if (stream_ep->cur_size > 0) {
        stream_ep->transferred_size += stream_ep->cur_size;
        vsf_stream_read(stream_ep->stream, NULL, stream_ep->cur_size);
        stream_ep->cur_size = 0;
    }

    if (!stream_ep->total_size || (stream_ep->transferred_size < stream_ep->total_size)) {
        stream_ep->size = vsf_stream_get_rbuf(stream, &stream_ep->buffer);
        if (stream_ep->size > 0) {
            stream_ep->cur_size = stream_ep->size;
            vk_usbd_ep_send(stream_ep->dev, &stream_ep->use_as__vk_usbd_trans_t);
        } else {
            stream_ep->on_finish = NULL;
        }
    } else if (stream_ep->callback.on_finish != NULL) {
        vsf_stream_disconnect_rx(stream);
        stream_ep->callback.on_finish(stream_ep->callback.param);
    }
}

static void __vk_usbd_stream_rx_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    vk_usbd_ep_stream_t *stream_ep = (vk_usbd_ep_stream_t *)param;
    vk_usbd_dev_t *dev = stream_ep->dev;

    switch (evt) {
    case VSF_STREAM_ON_RX:
        if (    (NULL == stream_ep->on_finish)
            &&  (   !stream_ep->total_size
                ||  (stream_ep->transferred_size < stream_ep->total_size))) {
            stream_ep->size = vsf_stream_get_rbuf(stream, &stream_ep->buffer);
            if (stream_ep->size > 0) {
                stream_ep->cur_size = stream_ep->size;
                stream_ep->on_finish = __vk_usbd_stream_rx_on_trans_finish;
                stream_ep->use_as__vk_usbd_trans_t.zlp = stream_ep->zlp_save;
                vk_usbd_ep_send(dev, &stream_ep->use_as__vk_usbd_trans_t);
            }
        }
        break;
    }
}

vsf_err_t vk_usbd_ep_send_stream(vk_usbd_ep_stream_t *stream_ep, uint_fast32_t size)
{
    vk_usbd_trans_t *trans = &stream_ep->use_as__vk_usbd_trans_t;
    vsf_stream_t *stream = stream_ep->stream;

    stream_ep->zlp_save = trans->zlp;
    stream_ep->total_size = size;
    stream_ep->transferred_size = 0;
    stream->rx.param = stream_ep;
    stream->rx.evthandler = __vk_usbd_stream_rx_evthandler;
    trans->param = stream_ep;
    trans->on_finish = NULL;
    vsf_stream_connect_rx(stream);

    __vk_usbd_stream_rx_evthandler(stream_ep->stream, stream_ep, VSF_STREAM_ON_IN);
    return VSF_ERR_NONE;
}

#elif VSF_USE_STREAM == ENABLED

static vsf_err_t __vk_usbd_ep_rcv_pbuf(vk_usbd_ep_stream_t *this_ptr)
{
    vsf_err_t result = VSF_ERR_NOT_READY;
    VSF_USBD_DRV_PREPARE(this_ptr->dev);

    do {
        if (NULL == this_ptr->dev) {
            break ;
        }

        this_ptr->rx_current = vsf_stream_src_new_pbuf(
            &this_ptr->use_as__vsf_stream_src_t,
            //!//! require a big enough pbuf
            vk_usbd_drv_ep_get_size(this_ptr->rx_trans.ep),
            -1);

        if (NULL == this_ptr->rx_current) {
            VSF_USB_ASSERT(false);
            result = VSF_ERR_NOT_ENOUGH_RESOURCES;
            break;
        }

        vk_usbd_trans_t *trans = &this_ptr->rx_trans;
        trans->param = this_ptr;

        trans->use_as__vsf_mem_t.src_ptr = vsf_pbuf_buffer_get(this_ptr->rx_current);
        trans->use_as__vsf_mem_t.size = vsf_pbuf_size_get(this_ptr->rx_current);
        vk_usbd_ep_recv(this_ptr->dev, trans);
        result = VSF_ERR_NONE;
    } while(0);
    return result;
}



static vsf_err_t __vk_usbd_on_ep_rcv(vk_usbd_ep_stream_t *this_ptr)
{
    vsf_err_t result;// = VSF_ERR_NOT_READY;
    vsf_pbuf_t *pbuf;
    uint_fast16_t ep_left_size;
    VSF_USBD_DRV_PREPARE(this_ptr->dev);

    __vsf_interrupt_safe(                               //! this protection might not be necessary
        pbuf = this_ptr->rx_current;
        this_ptr->rx_current = NULL;
        if (pbuf != NULL) {
            ep_left_size = this_ptr->rx_trans.use_as__vsf_mem_t.size;
        }
        result = __vk_usbd_ep_rcv_pbuf(this_ptr);       //! start next rcv
    )
    if (NULL != pbuf) {
        vsf_pbuf_size_set(  pbuf,
                            vk_usbd_drv_ep_get_size(this_ptr->rx_trans.ep) - ep_left_size);
        vsf_stream_src_send_pbuf(&this_ptr->use_as__vsf_stream_src_t, pbuf);
    }

    return result;
}

vsf_err_t vk_usbd_ep_recv_stream(vk_usbd_ep_stream_t *this_ptr)
{
    vsf_err_t result = VSF_ERR_NOT_READY;
    __vsf_interrupt_safe(
        if (NULL == this_ptr->rx_current) {
            result = __vk_usbd_on_ep_rcv(this_ptr);
        }
    )

    return result;
}

static void __vk_usbd_ep_on_stream_rx_finish(void *param)
{
    vk_usbd_ep_stream_t *this_ptr = (vk_usbd_ep_stream_t *)param;

    __vk_usbd_on_ep_rcv(this_ptr);
}

static vsf_err_t __vk_usbd_ep_send_pbuf(vk_usbd_ep_stream_t *this_ptr)
{
    vsf_err_t result = VSF_ERR_NOT_READY;
    do {
        if (NULL == this_ptr->dev) {
            break ;
        }
        this_ptr->tx_current = vsf_stream_usr_fetch_pbuf(&this_ptr->use_as__vsf_stream_usr_t);
        if (NULL == this_ptr->tx_current) {
            result = VSF_ERR_NONE;
            break;
        }

        vk_usbd_trans_t *trans = &this_ptr->tx_trans;
        trans->param = this_ptr;

        trans->use_as__vsf_mem_t.src_ptr = vsf_pbuf_buffer_get(this_ptr->tx_current);
        trans->use_as__vsf_mem_t.size = vsf_pbuf_size_get(this_ptr->tx_current);

        vk_usbd_ep_send(this_ptr->dev, trans);
        result = VSF_ERR_NONE;
    } while(0);
    return result;
}

static void __vk_usbd_ep_on_stream_tx_finish(void *param)
{
    vk_usbd_ep_stream_t *this_ptr = (vk_usbd_ep_stream_t *)param;

    vsf_pbuf_t *ptBuff;

    __vsf_interrupt_safe(
        ptBuff = this_ptr->tx_current;
        this_ptr->tx_current = NULL;
        __vk_usbd_ep_send_pbuf(this_ptr);
    )

    vsf_pbuf_free(ptBuff);       //! free old pbuf
}



vsf_err_t vk_usbd_ep_send_stream(vk_usbd_ep_stream_t *this_ptr)
{
    vsf_err_t result = VSF_ERR_NOT_READY;
    VSF_USB_ASSERT(NULL != this_ptr);

    __vsf_interrupt_safe(
        if (NULL == this_ptr->tx_current) {
            result = __vk_usbd_ep_send_pbuf(this_ptr);
        }
    )
    return result;
}

static void __vk_usbd_on_data_ready_event( void *target_ptr,
                                            vsf_stream_rx_t *ptRX,
                                            vsf_stream_status_t Status)
{
    vk_usbd_ep_stream_t *this_ptr = (vk_usbd_ep_stream_t *)target_ptr;
    vk_usbd_ep_send_stream(this_ptr);
}

void vk_usbd_ep_stream_init(   vk_usbd_ep_stream_t *this_ptr,
                                vk_usbd_ep_stream_cfg_t *cfg)
{
    VSF_USB_ASSERT(NULL != this_ptr);
    this_ptr->tx_trans.on_finish = __vk_usbd_ep_on_stream_tx_finish;
    this_ptr->rx_trans.on_finish = __vk_usbd_ep_on_stream_rx_finish;
    this_ptr->tx_current = NULL;
    this_ptr->rx_current = NULL;

    this_ptr->rx_trans.ep = cfg->rx_ep;
    this_ptr->rx_trans.zlp = false;
    this_ptr->tx_trans.ep = cfg->tx_ep;
    this_ptr->tx_trans.zlp = true;
    this_ptr->dev = NULL;

    //! access protected member of vsf_stream_usr_t
    with_protected(vsf_stream_usr_t, &this_ptr->use_as__vsf_stream_usr_t, {
        if (NULL != _->ptRX) {
            //! register data rdy event handler
            _->ptRX->piMethod->DataReadyEvent.Register(
                _->ptRX,
                (vsf_stream_dat_rdy_evt_t){__vk_usbd_on_data_ready_event, this_ptr});
        }
    });


#if VSF_STREAM_CFG_SUPPORT_OPEN_CLOSE == ENABLED
    vsf_stream_usr_open(&(this_ptr->use_as__vsf_stream_usr_t));
#endif
}

void vk_usbd_ep_stream_connect_dev(vk_usbd_ep_stream_t *this_ptr, vk_usbd_dev_t *dev)
{
    VSF_USB_ASSERT(NULL != this_ptr);
    this_ptr->dev = dev;
    vk_usbd_ep_send_stream(this_ptr);
}

#endif      // VSF_USE_STREAM || VSF_USE_SIMPLE_STREAM
#endif      // VSF_USBD_CFG_STREAM_EN
#endif      // VSF_USE_USB_DEVICE
