/* @cbmc-json {"name": "vsf_usbd_uac", "group": "component", "sources": ["source/component/usb/device/class/UAC/vsf_usbd_UAC.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_USBD_UAC=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 4, "cfg": "usb_ext", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/device/class/UAC/vsf_usbd_UAC.c:
 * verifies symbolic UAC1 bRequest handling in __vk_usbd_uac_ac_request_prepare:
 * 1. Unsupported UAC1 GET requests (e.g. GET_MEM 0x85, 0x8F) return VSF_ERR_FAIL
 *    without triggering VSF_USB_ASSERT or NULL-pointer dereference, for both
 *    inline value sizes and buffer-backed value sizes (> sizeof(vk_av_control_value_t)).
 * 2. Supported UAC1 GET requests (CUR/MIN/MAX/RES) return VSF_ERR_NONE with
 *    trans.buffer and trans.size populated.
 * 3. Unsupported UAC1 SET requests (including SET_MEM and SET_MIN/MAX/RES)
 *    return VSF_ERR_FAIL cleanly. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_UAC_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/UAC/vsf_usbd_UAC.h"

static uint8_t __uac_cbmc_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64u,
    0x34u, 0x12u, 0x02u, 0xACu,
    0x00, 0x01u, 0x00, 0x00, 0x00, 1u,
};

static vk_usbd_desc_t __uac_cbmc_descs[] = {
    VSF_USBD_DESC_DEVICE(__uac_cbmc_dev_desc, sizeof(__uac_cbmc_dev_desc)),
};

vk_usbd_desc_t * vk_usbd_get_descriptor(vk_usbd_desc_t *desc,
        uint_fast8_t desc_num, uint_fast8_t type,
        uint_fast8_t index, uint_fast16_t lanid)
{
    (void)index;
    (void)lanid;
    for (uint_fast8_t i = 0; i < desc_num; i++) {
        if (desc[i].type == type) {
            return &desc[i];
        }
    }
    return NULL;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    return VSF_ERR_NONE;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

uint_fast32_t __vsf_stream_get_rbuf_imp(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    *ptr = NULL;
    return 0u;
}

uint_fast32_t __vsf_stream_get_wbuf_imp(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    *ptr = NULL;
    return 0u;
}

uint_fast32_t __vsf_stream_read_imp(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    (void)size;
    return 0u;
}

uint_fast32_t __vsf_stream_write_imp(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    (void)size;
    return 0u;
}

vsf_err_t __vsf_stream_connect_rx_imp(vsf_stream_t *stream)
{
    (void)stream;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_stream_connect_tx_imp(vsf_stream_t *stream)
{
    (void)stream;
    return VSF_ERR_NONE;
}

void __vsf_stream_disconnect_rx_imp(vsf_stream_t *stream)
{
    (void)stream;
}

void __vsf_stream_disconnect_tx_imp(vsf_stream_t *stream)
{
    (void)stream;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static bool __is_valid_uac1_req_code(uint8_t req)
{
    uint8_t base = (uint8_t)(req & ~USB_UAC_REQ_GET);
    return (base == USB_UAC_REQ_CUR) || (base == USB_UAC_REQ_MIN)
        || (base == USB_UAC_REQ_MAX) || (base == USB_UAC_REQ_RES);
}

int main(void)
{
    uint8_t large_cur[8] = { 0 };
    uint8_t large_min[8] = { 0 };
    uint8_t large_max[8] = { 0 };
    uint8_t large_res[8] = { 0 };

    uint8_t use_large = __nondet_u8();
    uint16_t ctrl_size = (use_large & 1u) ? 8u : 2u;

    vk_usbd_uac_control_info_t info = {
        .selector = 1u,
        .channel = 0u,
        .size = ctrl_size,
    };
    vk_usbd_uac_control_t ctrl = {
        .info = &info,
    };
    if (ctrl_size > sizeof(vk_av_control_value_t)) {
        ctrl.cur.buffer = large_cur;
        info.min.buffer = large_min;
        info.max.buffer = large_max;
        info.res.buffer = large_res;
    }

    vk_usbd_uac_entity_t entity = {
        .id = 1u,
        .control_num = 1u,
        .control = &ctrl,
    };
    vk_usbd_uac_ac_t uac_ac = {
        .entity_num = 1u,
        .entity = &entity,
    };
    vk_usbd_ifs_t ifs = {
        .class_op = &vk_usbd_uac_control_class,
        .class_param = &uac_ac,
    };
    vk_usbd_cfg_t cfg = {
        .num_of_ifs = 1u,
        .ifs = &ifs,
    };
    vk_usbd_dev_t dev = {
        .num_of_config = 1u,
        .num_of_desc = 1u,
        .desc = __uac_cbmc_descs,
        .config = &cfg,
    };

    __CPROVER_assert(vk_usbd_uac_control_class.init(&dev, &ifs) == VSF_ERR_NONE, "UAC1 init succeeds");
    __CPROVER_assert(uac_ac.version == VK_USB_UAC1, "UAC1 version detected");

    uint8_t breq = __nondet_u8();
    struct usb_ctrlrequest_t *req = &dev.ctrl_handler.request;
    req->bRequestType = USB_TYPE_CLASS | USB_RECIP_INTERFACE | ((breq & USB_UAC_REQ_GET) ? USB_DIR_IN : USB_DIR_OUT);
    req->bRequest = breq;
    req->wValue = (uint16_t)(1u << 8);
    req->wIndex = (uint16_t)(1u << 8);
    req->wLength = ctrl_size;

    vsf_err_t err = vk_usbd_uac_control_class.request_prepare(&dev, &ifs);
    if ((breq & USB_UAC_REQ_GET) != 0u) {
        if (__is_valid_uac1_req_code(breq)) {
            __CPROVER_assert(err == VSF_ERR_NONE, "valid UAC1 GET request succeeds");
            __CPROVER_assert(dev.ctrl_handler.trans.buffer != NULL, "valid UAC1 GET sets buffer");
            __CPROVER_assert(dev.ctrl_handler.trans.size == ctrl_size, "valid UAC1 GET sets size");
        } else {
            __CPROVER_assert(err == VSF_ERR_FAIL, "unsupported UAC1 GET request rejected cleanly");
        }
    } else {
        if (breq == (USB_UAC_REQ_SET | USB_UAC_REQ_CUR)) {
            __CPROVER_assert(err == VSF_ERR_NONE, "UAC1 SET_CUR succeeds");
        } else {
            __CPROVER_assert(err == VSF_ERR_FAIL, "unsupported UAC1 SET request rejected cleanly");
        }
    }
    return 0;
}
