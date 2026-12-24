/* @acsl-json {"unit": "component_usbh_xb1", "description": "USBH XB1 short IN report bounds, out_idle Home deferral, and disconnect non-rearm WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_ACSL_COMPONENT_USBH=1", "-DVSF_ACSL_USBH_XB1=1"], "wp_args": ["-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/component/usb/host/class/XB1/usbh_xb1_contracts.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["__vk_usbh_xb1_output", "__vk_usbh_xb1_submit_cmd", "__vk_usbh_xb1_ack_home", "__vk_usbh_xb1_start", "__vk_usbh_xb1_evthandler", "__vk_usbh_xb1_disconnect"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "xb1_short_report_oob", "file": "source/component/usb/host/class/XB1/vsf_usbh_xb1.c", "old": "                    if (len < 2) {", "new": "                    if (0 == len) {"}, {"name": "xb1_home_got_not_cleared", "file": "source/component/usb/host/class/XB1/vsf_usbh_xb1.c", "old": "                if (xb1->home_got) {\n                    xb1->home_got = false;\n                    __vk_usbh_xb1_ack_home(xb1);", "new": "                if (xb1->home_got) {\n                    __vk_usbh_xb1_ack_home(xb1);"}, {"name": "xb1_always_rearm_in", "file": "source/component/usb/host/class/XB1/vsf_usbh_xb1.c", "old": "                if ((status != URB_CANCELED) && !xb1->is_disconnected) {\n                    vk_usbh_hid_recv_report(&xb1->use_as__vk_usbh_hid_teda_t, NULL, 64);\n                }", "new": "                vk_usbh_hid_recv_report(&xb1->use_as__vk_usbh_hid_teda_t, NULL, 64);"}]} */
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_HID_CLASS_INHERIT__
#define __VSF_USBH_XB1_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/XB1/vsf_usbh_xb1.h"

/*@ ghost extern vk_usbh_xb1_t * const vsf_acsl_xb1_obj; */
/*@ ghost extern vk_usbh_hcd_urb_t * const vsf_acsl_xb1_cur_msg; */
/*@ ghost extern const vk_usbh_pipe_t vsf_acsl_xb1_pipe; */
/*@ ghost extern const int_fast16_t vsf_acsl_xb1_urb_status; */
/*@ ghost extern const uint_fast32_t vsf_acsl_xb1_urb_len; */
/*@ ghost extern uint8_t * const vsf_acsl_xb1_urb_buf; */
/*@ ghost extern unsigned vsf_acsl_xb1_recv_cnt; */
/*@ ghost extern unsigned vsf_acsl_xb1_send_cnt; */
/*@ ghost extern unsigned vsf_acsl_xb1_ep0_unlocked; */
/*@ ghost extern unsigned vsf_acsl_xb1_hid_disconnected; */

/*@ assigns \nothing;
    ensures \result == (void *)vsf_acsl_xb1_cur_msg;
*/
extern void *vsf_eda_get_cur_msg(void);

/*@ requires vsf_acsl_xb1_ep0_unlocked < 100;
    assigns vsf_acsl_xb1_ep0_unlocked;
    ensures vsf_acsl_xb1_ep0_unlocked == \old(vsf_acsl_xb1_ep0_unlocked) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_xb1_pipe;
*/
extern vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_xb1_urb_status;
*/
extern int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_xb1_urb_len;
*/
extern uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == (void *)vsf_acsl_xb1_urb_buf;
*/
extern void *vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb);

/*@ requires vsf_acsl_xb1_recv_cnt < 100;
    assigns vsf_acsl_xb1_recv_cnt;
    ensures vsf_acsl_xb1_recv_cnt == \old(vsf_acsl_xb1_recv_cnt) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vk_usbh_hid_recv_report_imp(vk_usbh_hid_teda_t *hid,
                                               uint8_t *buffer,
                                               int_fast32_t size,
                                               vsf_usbh_urb_complete_t complete);

/*@ requires vsf_acsl_xb1_send_cnt < 100;
    assigns vsf_acsl_xb1_send_cnt;
    ensures vsf_acsl_xb1_send_cnt == \old(vsf_acsl_xb1_send_cnt) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vk_usbh_hid_send_report_imp(vk_usbh_hid_teda_t *hid,
                                               uint8_t *buffer,
                                               int_fast32_t size,
                                               vsf_usbh_urb_complete_t complete);

/*@ requires vsf_acsl_xb1_hid_disconnected < 100;
    assigns vsf_acsl_xb1_hid_disconnected;
    ensures vsf_acsl_xb1_hid_disconnected == \old(vsf_acsl_xb1_hid_disconnected) + 1;
*/
extern void vk_usbh_hid_disconnect(vk_usbh_hid_teda_t *hid);

/*@ requires eda == &vsf_acsl_xb1_obj->use_as__vk_usbh_hid_teda_t.use_as__vsf_teda_t.use_as__vsf_eda_t;
    assigns \nothing;
    ensures \result == (void *)vsf_acsl_xb1_obj;
*/
extern void *__vsf_acsl_xb1_from_eda(vsf_eda_t *eda);

#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member)                               \
    ((__type *)__vsf_acsl_xb1_from_eda((vsf_eda_t *)(__ptr)))

#include "component/usb/host/class/XB1/vsf_usbh_xb1.c"
