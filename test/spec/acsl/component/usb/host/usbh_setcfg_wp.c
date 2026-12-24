/* @acsl-json {"unit": "component_usbh_setcfg", "description": "USBH config descriptor parser bounds and SET_CONFIGURATION/probe failure rollback WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_ACSL_COMPONENT_USBH=1", "-DVSF_ACSL_USBH_SETCFG=1"], "wp_args": ["-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/component/usb/host/usbh_setcfg_contracts.acsl,test/spec/acsl/component/usb/host/usbh_setcfg_loops.acsl", "-wp-rte", "-wp-par", "8", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["vk_usbh_urb_is_alloced", "vk_usbh_remove_interface", "vk_usbh_update_address", "vk_usbh_reset_dev", "vk_usbh_urb_get_status", "__vk_usbh_clean_interfaces", "__vk_usbh_reset_parser", "__vk_usbh_parse_config", "__vk_usbh_probe_evthandler"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "usbh_probe_err_leak_ifs_desc", "file": "source/component/usb/host/vsf_usbh.c", "old": "        if (vk_usbh_urb_get_status(urb) != URB_OK) {\n            __vk_usbh_clean_interfaces(usbh, dev);\n            __vk_usbh_reset_parser(parser);\n            if (parser->desc_device != NULL) {\n                vsf_usbh_free(parser->desc_device);\n                parser->desc_device = NULL;\n            }", "new": "        if (vk_usbh_urb_get_status(urb) != URB_OK) {"}, {"name": "usbh_parse_zero_ifs_unchecked", "file": "source/component/usb/host/vsf_usbh.c", "old": "    if ((0 == desc_config->bNumInterfaces) || (size < desc_header->bLength)) {\n        return VSF_ERR_FAIL;\n    }", "new": "    if (size < desc_header->bLength) {\n        return VSF_ERR_FAIL;\n    }"}, {"name": "usbh_parse_blen_lt2_unchecked", "file": "source/component/usb/host/vsf_usbh.c", "old": "    while ((size > 0) && (desc_header->bLength >= 2) && (size >= desc_header->bLength)) {", "new": "    while ((size > 0) && (size >= desc_header->bLength)) {"}, {"name": "usbh_parse_zero_alt_unchecked", "file": "source/component/usb/host/vsf_usbh.c", "old": "                    len = parser_ifs->ifs->num_of_alt * sizeof(*parser_ifs->parser_alt);\n                    if (0 == len) {\n                        return VSF_ERR_FAIL;\n                    }", "new": "                    len = parser_ifs->ifs->num_of_alt * sizeof(*parser_ifs->parser_alt);"}]} */
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT

#include "component/usb/vsf_usb_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "hal/vsf_hal.h"

/*@ ghost extern vk_usbh_t * const vsf_acsl_setcfg_usbh; */
/*@ ghost extern vk_usbh_dev_t * const vsf_acsl_setcfg_dev; */
/*@ ghost extern vk_usbh_dev_parser_t * const vsf_acsl_setcfg_parser; */
/*@ ghost extern vk_usbh_ifs_t * const vsf_acsl_setcfg_ifs; */
/*@ ghost extern vk_usbh_ifs_parser_t * const vsf_acsl_setcfg_parser_ifs; */
/*@ ghost extern uint8_t vsf_acsl_setcfg_desc_buf[32]; */
/*@ ghost extern unsigned vsf_acsl_usbh_malloc_cnt; */
/*@ ghost extern unsigned vsf_acsl_usbh_free_cnt; */
/*@ ghost extern int_fast16_t vsf_acsl_setcfg_urb_status; */

/*@ requires vsf_acsl_usbh_malloc_cnt < 90;
    assigns vsf_acsl_usbh_malloc_cnt;
    ensures vsf_acsl_usbh_malloc_cnt == \old(vsf_acsl_usbh_malloc_cnt) + 1;
    ensures \old(vsf_acsl_usbh_malloc_cnt) == 0 ==> \result == (void *)vsf_acsl_setcfg_ifs;
    ensures \old(vsf_acsl_usbh_malloc_cnt) == 1 ==> \result == (void *)vsf_acsl_setcfg_parser_ifs;
    ensures \old(vsf_acsl_usbh_malloc_cnt) >= 2 ==> \result == \null;
*/
extern void *__vsf_acsl_usbh_malloc(uint_fast32_t size);

/*@ requires vsf_acsl_usbh_free_cnt < 90;
    assigns vsf_acsl_usbh_free_cnt;
    ensures vsf_acsl_usbh_free_cnt == \old(vsf_acsl_usbh_free_cnt) + 1;
*/
extern void __vsf_acsl_usbh_free(void *buffer);

/*@ requires \valid(ifs);
    assigns ifs[0].drv, ifs[0].param, ifs[0].no, ifs[0].num_of_alt, ifs[0].cur_alt;
    ensures ifs[0].drv == \null;
    ensures ifs[0].param == \null;
    ensures ifs[0].no == 0;
    ensures ifs[0].num_of_alt == 0;
    ensures ifs[0].cur_alt == 0;
*/
extern void __vsf_acsl_zero_ifs(vk_usbh_ifs_t *ifs);

/*@ requires \valid(pifs);
    assigns pifs[0].parser_alt, pifs[0].ifs, pifs[0].id;
    ensures pifs[0].parser_alt == \null;
    ensures pifs[0].ifs == \null;
    ensures pifs[0].id == \null;
*/
extern void __vsf_acsl_zero_pifs(vk_usbh_ifs_parser_t *pifs);

/*@ assigns \nothing; */
extern void __vsf_acsl_zero_other(void *dst);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_setcfg_usbh;
*/
extern vk_usbh_t *__vsf_acsl_usbh_from_teda(const void *ptr);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_acsl_teda_set_timer_ms(uint_fast32_t ms);

/*@ assigns \nothing; */
extern void __vsf_acsl_teda_cancel_timer(void);

#undef vsf_usbh_malloc
#define vsf_usbh_malloc(__size) __vsf_acsl_usbh_malloc(__size)
#undef vsf_usbh_free
#define vsf_usbh_free(__ptr) __vsf_acsl_usbh_free(__ptr)
#undef memset
#define memset(__dst, __val, __sz)                                              \
    _Generic((__dst),                                                           \
        vk_usbh_ifs_t *: __vsf_acsl_zero_ifs,                                   \
        vk_usbh_ifs_parser_t *: __vsf_acsl_zero_pifs,                           \
        default: __vsf_acsl_zero_other)(__dst)
#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member)                               \
    ((__type *)__vsf_acsl_usbh_from_teda((const void *)(__ptr)))
#define vsf_teda_set_timer_ms(__ms) __vsf_acsl_teda_set_timer_ms(__ms)
#define vsf_teda_cancel_timer() __vsf_acsl_teda_cancel_timer()

#include "component/usb/host/vsf_usbh.c"
