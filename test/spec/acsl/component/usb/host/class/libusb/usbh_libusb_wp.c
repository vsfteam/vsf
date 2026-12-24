/* @acsl-json {"unit": "component_usbh_libusb", "description": "USBH libusb opened-disconnect ldev->dev NULL clearing and deferred close WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_ACSL_COMPONENT_USBH=1", "-DVSF_ACSL_USBH_LIBUSB=1"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/host/class/libusb/usbh_libusb_contracts.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["__vk_usbh_libusb_free", "__vk_usbh_libusb_disconnect", "vk_usbh_libusb_open", "vk_usbh_libusb_close"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "libusb_omit_clear_dev_on_opened_disconnect", "file": "source/component/usb/host/class/libusb/vsf_usbh_libusb.c", "old": "        if (ldev->is_opened) {\n            ldev->dev = NULL;\n            ldev->is_to_remove = true;", "new": "        if (ldev->is_opened) {\n            ldev->is_to_remove = true;"}]} */
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__

#include "component/usb/vsf_usb_cfg.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/libusb/vsf_usbh_libusb.h"

/*@ ghost extern unsigned vsf_acsl_libusb_free_cnt; */
/*@ ghost extern void * vsf_acsl_libusb_freed_ptr; */
/*@ ghost extern vk_usbh_libusb_dev_t * vsf_acsl_libusb_alloc_ptr; */

/*@ requires size == sizeof(vk_usbh_libusb_dev_t);
    assigns \nothing;
    ensures \result == \null || \result == vsf_acsl_libusb_alloc_ptr;
*/
extern void *__vsf_acsl_usbh_malloc(uint_fast32_t size);

/*@ requires size == sizeof(vk_usbh_libusb_dev_t);
    assigns \nothing;
    ensures \result == \null || \result == vsf_acsl_libusb_alloc_ptr;
*/
extern void *__vsf_acsl_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment);

/*@ requires vsf_acsl_libusb_free_cnt < 100;
    assigns vsf_acsl_libusb_free_cnt, vsf_acsl_libusb_freed_ptr;
    ensures vsf_acsl_libusb_free_cnt == \old(vsf_acsl_libusb_free_cnt) + 1;
    ensures vsf_acsl_libusb_freed_ptr == buffer;
*/
extern void __vsf_acsl_usbh_free(void *buffer);

#include "component/usb/host/class/libusb/vsf_usbh_libusb.c"
