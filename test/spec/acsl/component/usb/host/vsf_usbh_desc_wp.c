/* @acsl-json {"unit": "component_usbh_desc", "description": "USBH descriptor TLV and next-endpoint bounds WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_USBH=1"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/host/vsf_usbh_desc_proof.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vk_usbh_get_extra_descriptor", "vk_usbh_get_next_ep_descriptor"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "usbh_next_ep_drop_min_blen", "file": "source/component/usb/host/vsf_usbh.c", "old": "    if ((NULL == desc_ep) || (size < 2) || (desc_ep->bLength < 2) || (size <= desc_ep->bLength)) {\n        return NULL;\n    }", "new": "    if ((NULL == desc_ep) || (size < 2) || (size <= desc_ep->bLength)) {\n        return NULL;\n    }"}, {"name": "usbh_next_ep_drop_ss_comp_bounds", "file": "source/component/usb/host/vsf_usbh.c", "old": "        if (size > desc_ep->bLength) {\n            size -= desc_ep->bLength;\n            desc_ep = (struct usb_endpoint_desc_t *)((uint8_t *)desc_ep + desc_ep->bLength);\n            if ((size < 2) || (desc_ep->bLength < 2) || (size < desc_ep->bLength)) {\n                desc_ep = NULL;\n            }\n        } else {", "new": "        if (size > desc_ep->bLength) {\n            size -= desc_ep->bLength;\n            desc_ep = (struct usb_endpoint_desc_t *)((uint8_t *)desc_ep + desc_ep->bLength);\n        } else {"}]} */
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#include "component/usb/host/vsf_usbh.h"

void *__vsf_acsl_usbh_malloc(uint_fast32_t size)
{
    (void)size;
    return NULL;
}

void *__vsf_acsl_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)size;
    (void)alignment;
    return NULL;
}

void __vsf_acsl_usbh_free(void *buffer)
{
    (void)buffer;
}

#include "component/usb/host/vsf_usbh.c"
