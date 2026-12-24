/* @acsl-json {"unit": "component_usbip_dcd", "description": "Component USB/IP DCD EP mapping, div-by-zero, slice bounds, EP>=16 guard, and UNLINK/status NULL guards WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_ACSL_USBIP_DCD=1"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/driver/dcd/usbip_dcd/usbip_dcd_axioms.acsl,test/spec/acsl/component/usb/driver/dcd/usbip_dcd/usbip_dcd_contracts.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-split", "-wp-model", "Typed+cast"], "functions": ["__vk_usbip_usbd_notify", "__vk_usbip_usbd_get_ep", "__vk_usbip_usbd_get_ep_by_urb", "__vk_usbip_usbd_is_short", "__vk_usbip_usbd_transfer_done", "__vk_usbip_server_finish_urb", "__vk_usbip_usbd_transfer_send", "__vk_usbip_usbd_transfer_recv", "vk_usbip_usbd_status_stage", "vk_usbip_usbd_ep_add", "vk_usbip_usbd_ep_get_size", "vk_usbip_usbd_ep_set_stall"], "provers": "qed,alt-ergo", "timeout": 5, "mutants": [{"name": "ep_by_urb_collapse_ep0", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "old": "    uint_fast8_t ep = (urb->req.ep & USB_ENDPOINT_NUMBER_MASK) | (urb->req.direction ? USB_DIR_IN : USB_DIR_OUT);", "new": "    uint_fast8_t ep = urb->req.ep & (urb->req.direction ? 0 : USB_DIR_MASK);"}, {"name": "is_short_omit_zero_guard", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "old": "    if (0 == dcd_ep->size) {\n        return true;\n    }\n    uint_fast32_t short_size = transfer_size % dcd_ep->size;", "new": "    uint_fast32_t short_size = transfer_size % dcd_ep->size;"}]} */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"

/*@ ghost extern unsigned int vsf_acsl_usbip_notify_cnt; */
/*@ ghost extern unsigned int vsf_acsl_usbip_post_cnt; */

/*@ requires \valid(this_ptr);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns vsf_acsl_usbip_post_cnt;
    ensures vsf_acsl_usbip_post_cnt == \old(vsf_acsl_usbip_post_cnt) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg);

/*@ requires \valid(this_ptr);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature);

/*@ assigns \nothing; */
extern void *vsf_eda_get_cur_msg(void);

/*@ assigns \nothing; */
extern void *__vsf_acsl_usbip_malloc(uint_fast32_t size);

/*@ assigns \nothing; */
extern void __vsf_acsl_usbip_free(void *buffer);

/*@ requires \valid(server);
    assigns \nothing;
*/
extern void __vk_usbip_server_backend_init(vk_usbip_server_t *server);

/*@ assigns \nothing; */
extern void __vk_usbip_server_backend_close(void);

/*@ assigns \nothing; */
extern void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size);

/*@ assigns \nothing; */
extern void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size);

/*@ requires \valid(urb);
    assigns \nothing;
*/
extern void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb);

/*@ assigns \nothing; */
extern uint_fast16_t bswap_16(uint_fast16_t value16);

/*@ assigns \nothing; */
extern uint_fast32_t bswap_32(uint_fast32_t value32);

/*@ assigns vsf_acsl_usbip_notify_cnt;
    ensures vsf_acsl_usbip_notify_cnt == \old(vsf_acsl_usbip_notify_cnt) + 1;
*/
extern void __vsf_acsl_usbip_evthandler(void *param, usb_evt_t evt, uint_fast8_t value);

#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c"
