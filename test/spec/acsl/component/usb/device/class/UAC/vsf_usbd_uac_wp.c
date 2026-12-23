/* @acsl-json {"unit": "component_usbd_uac", "description": "USBD UAC1 control request prepare WP/RTE + unknown-GET negative mutant", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/device/class/UAC"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/class/UAC/vsf_usbd_uac.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vk_usbd_uac_get_value", "__vk_usbd_uac_get_control", "__vk_usbd_uac_ac_request_prepare"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "uac1_unknown_get_assert", "file": "source/component/usb/device/class/UAC/vsf_usbd_UAC.c", "old": "                    value = __vk_usbd_uac_get_value(uac_ac, control, request->bRequest);\n                    if (NULL == value) {\n                        return VSF_ERR_FAIL;\n                    }\n                    buffer = size > sizeof(*value) ? value->buffer : (uint8_t *)value;\n                    // TODO: code below only support little-endian\n\n                    if (!(request->bRequest & USB_UAC_REQ_GET)) {", "new": "                    value = __vk_usbd_uac_get_value(uac_ac, control, request->bRequest);\n                    buffer = size > sizeof(*value) ? value->buffer : (uint8_t *)value;\n                    // TODO: code below only support little-endian\n\n                    if (request->bRequest & USB_UAC_REQ_GET) {\n                        VSF_USB_ASSERT(value != NULL);\n                    } else {"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_UAC_CLASS_IMPLEMENT
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__

#include "./vsf_usr_cfg.h"
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/UAC/vsf_usbd_UAC.h"

/*@ assigns \nothing; */
vk_usbd_desc_t * vk_usbd_get_descriptor(vk_usbd_desc_t *desc,
        uint_fast8_t desc_num, uint_fast8_t type,
        uint_fast8_t index, uint_fast16_t lanid)
{
    (void)desc;
    (void)desc_num;
    (void)type;
    (void)index;
    (void)lanid;
    return NULL;
}

/*@ assigns \nothing; */
vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing; */
vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing; */
vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

/*@ assigns \nothing; */
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

/*@ assigns \nothing; */
uint_fast32_t __vsf_stream_get_rbuf_imp(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    (void)ptr;
    return 0u;
}

/*@ assigns \nothing; */
uint_fast32_t __vsf_stream_get_wbuf_imp(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    (void)ptr;
    return 0u;
}

/*@ assigns \nothing; */
uint_fast32_t __vsf_stream_read_imp(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    (void)size;
    return 0u;
}

/*@ assigns \nothing; */
uint_fast32_t __vsf_stream_write_imp(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    (void)size;
    return 0u;
}

/*@ assigns \nothing; */
vsf_err_t __vsf_stream_connect_rx_imp(vsf_stream_t *stream)
{
    (void)stream;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing; */
vsf_err_t __vsf_stream_connect_tx_imp(vsf_stream_t *stream)
{
    (void)stream;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing; */
void __vsf_stream_disconnect_rx_imp(vsf_stream_t *stream)
{
    (void)stream;
}

/*@ assigns \nothing; */
void __vsf_stream_disconnect_tx_imp(vsf_stream_t *stream)
{
    (void)stream;
}

#include "component/usb/device/class/UAC/vsf_usbd_UAC.c"
