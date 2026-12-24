/* @acsl-json {"unit": "usbd_clear_halt", "description": "USBD CLEAR_FEATURE(ENDPOINT_HALT) unmapped/unconfigured STALL instead of VSF_USB_ASSERT WP/RTE + mutant", "mode": "wp", "cpp_args": ["-Itest/spec/cbmc/cfg/usb", "-DVSF_ACSL_USBD=1"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/usbd_clear_halt/usbd_clear_halt_contracts.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-par", "4", "-wp-model", "Typed+cast"], "functions": ["__vk_usbd_get_ifs_byep", "__vk_usbd_stdctrl_prepare"], "provers": "qed,alt-ergo", "timeout": 3, "mutants": [{"name": "clear_halt_assert_unmapped", "file": "source/component/usb/device/vsf_usbd.c", "old": "                    VSF_USB_ASSERT(config != NULL);\n                    vk_usbd_ifs_t *ifs = dev->configured\n                                       ? __vk_usbd_get_ifs_byep(config, ep)\n                                       : NULL;\n                    if (NULL == ifs) {\n                        return VSF_ERR_FAIL;\n                    }", "new": "                    vk_usbd_ifs_t *ifs = __vk_usbd_get_ifs_byep(config, ep);\n                    VSF_USB_ASSERT(ifs != NULL);"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define VSF_CBMC_USE_USBD 1

#include "component/usb/device/vsf_usbd.c"

/*@ axiomatic BitwiseSlotBounds {
      axiom land_nonneg_le:
        \forall integer x, y; 0 <= x && 0 <= y ==> 0 <= (x & y) <= x && (x & y) <= y;
      axiom ep_slot_range:
        \forall integer x; 0 <= x ==>
          0 <= ((x & 0x0F) | ((x & 0x80) >> 3)) < 32;
    }
*/

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_cfg_init(vk_usbd_dev_t *dev)
{
    (void)dev;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_cls_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing;
    ensures \result == \null || \valid_read(\result);
*/
vk_usbd_desc_t *acsl_stub_cls_get_desc(vk_usbd_dev_t *dev, uint_fast8_t type,
        uint_fast8_t index, uint_fast16_t langid)
{
    (void)dev;
    (void)type;
    (void)index;
    (void)langid;
    return NULL;
}

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
vsf_err_t acsl_stub_cls_req_prep(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    return VSF_ERR_NONE;
}

/*@ assigns \nothing; */
bool acsl_stub_drv_ep_is_stalled(uint_fast8_t ep)
{
    (void)ep;
    return false;
}

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
vsf_err_t acsl_stub_drv_ep_clear_stall(uint_fast8_t ep)
{
    (void)ep;
    return VSF_ERR_NONE;
}
