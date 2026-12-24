/* @acsl-json {"unit": "component_usb_cdcncm", "description": "USB CDC-NCM 1.0 NTB16/NTB32 safe validator, builder, and NTB parameters WP/RTE + bounds mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_USBD_CDCNCM=1", "-Itest/spec/acsl/component/usb/device/class/CDC"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/class/CDC/cdcncm_contracts.acsl,test/spec/acsl/component/usb/device/class/CDC/cdcncm_loops.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vk_usbd_cdcncm_is_ntb32_enabled", "__vk_usbd_cdcncm_parse_nth", "__vk_usbd_cdcncm_parse_ndp_hdr", "__vk_usbd_cdcncm_read_dpe", "__vk_usbd_cdcncm_validate_datagram", "__vk_usbd_cdcncm_write_ntb_hdr", "__vk_usbd_cdcncm_scan_ntb", "__vk_usbd_cdcncm_build_ntb", "vk_usbd_cdcncm_get_ntb_parameters", "vk_usbd_cdcncm_validate_ntb16", "vk_usbd_cdcncm_build_ntb16", "vk_usbd_cdcncm_build_ntb32"], "provers": "qed,alt-ergo,z3", "timeout": 8, "mutants": [{"name": "ntb16_drop_block_len_bound", "file": "source/component/usb/device/class/CDC/vsf_usbd_CDCNCM.c", "old": "    if ((block_len < nth_len) || (block_len > rx_len)) {", "new": "    if ((block_len < nth_len) || (0)) {"}, {"name": "ntb16_allow_backward_ndp_loop", "file": "source/component/usb/device/class/CDC/vsf_usbd_CDCNCM.c", "old": "    if ((ndp_idx < min_ndp_idx) || ((ndp_idx & 3u) != 0u)) {", "new": "    if ((0) || ((ndp_idx & 3u) != 0u)) {"}, {"name": "ntb32_drop_cap_bound", "file": "source/component/usb/device/class/CDC/vsf_usbd_CDCNCM.c", "old": "    if ((buf_cap < dg_offset) || ((uint32_t)frame_len > (buf_cap - dg_offset))) {", "new": "    if ((buf_cap < dg_offset) || (0)) {"}]} */
#include "component/usb/vsf_usb_cfg.h"
#include "hal/arch/vsf_arch_abstraction.h"

#include "component/usb/device/class/CDC/vsf_usbd_CDCNCM.c"

const vk_usbd_class_op_t vk_usbd_cdc_control = { 0 };
const vk_usbd_class_op_t vk_usbd_cdc_data = { 0 };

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

uint_fast8_t vk_usbd_get_ifs_no(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    return 0u;
}
