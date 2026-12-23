/* @cbmc-json {"name": "vsf_usbd_cdcacm_unconfig", "group": "component", "sources": ["source/component/usb/device/class/CDC/vsf_usbd_CDCACM.c", "source/component/usb/device/class/CDC/vsf_usbd_CDC.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_USBD_CDCACM=1", "-std=gnu11"], "unwind": 2, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF CDCACM + CDC:
 * proves SET_CONTROL_LINE_STATE with untrusted wValue before SET_CONFIGURATION
 * or after USB reset/deconfiguration via real vk_usbd_cdcacm_control.request_prepare
 * (vsf_usbd_CDCACM.c) and real vk_usbd_cdc_data_connect (vsf_usbd_CDC.c):
 *   1) Unconfigured (dev->configured == false, tx.dev == NULL):
 *      must return VSF_ERR_FAIL without updating control_line, calling
 *      set_control_line, or invoking vk_usbd_cdc_data_connect on tx.dev == NULL.
 *   2) Deconfigured after reset (dev->configured == false, tx.dev != NULL):
 *      must still return VSF_ERR_FAIL without updating control_line or calling callback.
 *   3) Configured (dev->configured == true, tx.dev != NULL):
 *      invalid wValue (> 0x03) must return VSF_ERR_FAIL; valid wValue (0..3)
 *      returns VSF_ERR_NONE and connects stream safely without null dereference.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_CDC_CLASS_INHERIT__
#define __VSF_USBD_CDCACM_CLASS_INHERIT__
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/vsf_usbd_drv_ifs.h"
#include "service/simple_stream/vsf_simple_stream.h"

bool nondet_bool(void);
uint16_t nondet_u16(void);

static bool __cbmc_set_ctrl_line_called;
static vk_usbd_cdcacm_t *__cbmc_active_acm = NULL;
static const i_usb_dc_t __cbmc_usb_dcd = { 0 };

void cpu_to_le32s(uint32_t *p)
{
    (void)p;
}

void le32_to_cpus(uint32_t *p)
{
    (void)p;
}

vsf_err_t vsf_stream_init(vsf_stream_t *stream)
{
    (void)stream;
    return VSF_ERR_NONE;
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    stream->rx.ready = true;
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    stream->tx.ready = true;
}

bool vsf_stream_is_rx_connected(vsf_stream_t *stream)
{
    return stream->rx.ready;
}

bool vsf_stream_is_tx_connected(vsf_stream_t *stream)
{
    return stream->tx.ready;
}

/* Model the real stream_ep->dev->drv dereference in vk_usbd_ep_{send,recv}_stream */
vsf_err_t vk_usbd_ep_send_stream(vk_usbd_ep_stream_t *stream_ep, uint_fast32_t size)
{
    (void)size;
    const i_usb_dc_t *drv = stream_ep->dev->drv;
    (void)drv;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv_stream(vk_usbd_ep_stream_t *stream_ep, uint_fast32_t size)
{
    (void)size;
    const i_usb_dc_t *drv = stream_ep->dev->drv;
    (void)drv;
    return VSF_ERR_NONE;
}

static vsf_err_t __cbmc_set_control_line(uint8_t control_line)
{
    if ((__cbmc_active_acm != NULL) && ((control_line & USB_CDCACM_CONTROLLINE_DTR) != 0u)) {
        vk_usbd_cdc_data_connect(&__cbmc_active_acm->use_as__vk_usbd_cdc_t);
    }
    __cbmc_set_ctrl_line_called = true;
    return VSF_ERR_NONE;
}

int main(void)
{
    bool configured = nondet_bool();
    bool tx_dev_bound = nondet_bool();
    if (configured) {
        __CPROVER_assume(tx_dev_bound);
    }

    vsf_stream_t rx_stream = { 0 };
    vsf_stream_t tx_stream = { 0 };
    (void)vsf_stream_init(&rx_stream);
    (void)vsf_stream_init(&tx_stream);

    vk_usbd_cdcacm_t acm = {
        USB_CDC_ACM_PARAM(1u, 2u, 2u, &rx_stream, &tx_stream,
                          USB_CDC_ACM_LINECODE_115200_8N1)
        .callback.set_control_line = __cbmc_set_control_line,
    };
    vk_usbd_ifs_t ifs[2] = {
        { .class_op = &vk_usbd_cdcacm_control, .class_param = &acm },
        { .class_op = &vk_usbd_cdcacm_data,    .class_param = &acm },
    };
    vk_usbd_cfg_t cfg[1] = {
        {
            .configuration_value = 1u,
            .num_of_ifs = 2u,
            .ifs = ifs,
        },
    };
    vk_usbd_dev_t dev = {
        .speed = USB_DC_SPEED_FULL,
        .num_of_config = 1u,
        .config = cfg,
        .drv = &__cbmc_usb_dcd,
        .configured = configured,
    };

    __cbmc_set_ctrl_line_called = false;
    __cbmc_active_acm = &acm;
    if (tx_dev_bound) {
        acm.stream.tx.dev = &dev;
        acm.stream.tx.ep = 2u;
        acm.stream.tx.zlp = true;
        acm.stream.rx.dev = &dev;
        acm.stream.rx.ep = 2u;
        acm.stream.rx.zlp = false;
    }

    uint16_t wValue = nondet_u16();
    dev.ctrl_handler.request = (struct usb_ctrlrequest_t){
        .bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = USB_CDCACM_REQ_SET_CONTROL_LINE_STATE,
        .wValue = wValue,
        .wIndex = 0u,
        .wLength = 0u,
    };

    vsf_err_t err = vk_usbd_cdcacm_control.request_prepare(&dev, &ifs[0]);

    if (!configured || !tx_dev_bound || ((wValue & ~USB_CDCACM_CONTROLLINE_MASK) != 0u)) {
        __CPROVER_assert(err == VSF_ERR_FAIL,
                         "unconfigured, unbound, or invalid wValue must STALL EP0");
        __CPROVER_assert(!__cbmc_set_ctrl_line_called,
                         "unconfigured or invalid SET_CONTROL_LINE_STATE must not invoke callback");
        __CPROVER_assert(acm.control_line == 0u,
                         "rejected SET_CONTROL_LINE_STATE must not mutate control_line");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE,
                         "configured valid SET_CONTROL_LINE_STATE must succeed");
        __CPROVER_assert(__cbmc_set_ctrl_line_called,
                         "configured valid SET_CONTROL_LINE_STATE invokes callback");
        __CPROVER_assert(acm.control_line == (uint8_t)wValue,
                         "configured valid SET_CONTROL_LINE_STATE records control_line");
    }
    __cbmc_active_acm = NULL;
    return 0;
}
