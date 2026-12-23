/* @acsl-json {"unit": "usbd_cdcacm_unconfig", "description": "USBD CDCACM SET_CONTROL_LINE_STATE rejects unconfigured or unbound stream before callback WP/RTE + mutant", "mode": "wp", "cpp_args": ["-Itest/spec/cbmc/cfg/usb", "-DVSF_ACSL_USBD=1", "-DVSF_ACSL_USBD_CDCACM=1"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/class/CDC/usbd_cdcacm_unconfig_contracts.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-par", "4", "-wp-model", "Typed+cast"], "functions": ["__vk_usbd_cdcacm_control_request_prepare"], "provers": "qed,alt-ergo", "timeout": 5, "mutants": [{"name": "cdcacm_set_ctrl_line_unconfig", "file": "source/component/usb/device/class/CDC/vsf_usbd_CDCACM.c", "old": "    case USB_CDCACM_REQ_SET_CONTROL_LINE_STATE:\n        if (    !dev->configured\n#if VSF_USE_SIMPLE_STREAM == ENABLED\n            ||  (NULL == acm->stream.tx.dev)\n#endif\n            ||  (request->wLength != 0)\n            ||  (request->wValue & ~USB_CDCACM_CONTROLLINE_MASK)) {\n            return VSF_ERR_FAIL;\n        }", "new": "    case USB_CDCACM_REQ_SET_CONTROL_LINE_STATE:\n        if (    (request->wLength != 0)\n            ||  (request->wValue & ~USB_CDCACM_CONTROLLINE_MASK)) {\n            return VSF_ERR_FAIL;\n        }"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/CDC/vsf_usbd_CDCACM.h"

/*@ axiomatic CtrlLineMaskBounds {
      axiom ctrl_line_mask_zero:
        \forall integer x; 0 <= x <= 3 ==> ((x & ~3) == 0 && (65532 & x) == 0);
      axiom ctrl_line_mask_nonzero:
        \forall integer x; 4 <= x <= 65535 ==> ((x & ~3) != 0 && (65532 & x) != 0);
    }
*/

/*@ requires \valid(p);
    assigns *p;
*/
void cpu_to_le32s(uint32_t *p)
{
    (void)p;
}

/*@ requires \valid(p);
    assigns *p;
*/
void le32_to_cpus(uint32_t *p)
{
    (void)p;
}

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_cdc_data_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_cdc_ctrl_req_prep(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_cdc_ctrl_req_proc(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing; */
void vk_usbd_cdc_data_connect(vk_usbd_cdc_t *cdc)
{
    (void)cdc;
}

const vk_usbd_class_op_t vk_usbd_cdc_control = {
    .request_prepare = acsl_stub_cdc_ctrl_req_prep,
    .request_process = acsl_stub_cdc_ctrl_req_proc,
};

const vk_usbd_class_op_t vk_usbd_cdc_data = {
    .init = acsl_stub_cdc_data_init,
};

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_set_line_coding(usb_cdcacm_line_coding_t *line_coding)
{
    (void)line_coding;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_set_control_line(uint8_t control_line)
{
    (void)control_line;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_send_break(void)
{
    return VSF_ERR_NONE;
}

#include "component/usb/device/class/CDC/vsf_usbd_CDCACM.c"
