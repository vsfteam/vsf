/* @acsl-json {"unit": "component_usbh_uac", "description": "USBH UAC ac_header bounds, urb_mask bit-width, ctrl req failure callback, and ep0 crit unlock WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_ACSL_COMPONENT_USBH=1", "-DVSF_ACSL_USBH_UAC=1"], "wp_args": ["-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/component/usb/host/class/UAC/usbh_uac_contracts.acsl,test/spec/acsl/component/usb/host/class/UAC/usbh_uac_calls.acsl,test/spec/acsl/component/usb/host/class/UAC/usbh_uac_loops.acsl", "-wp-rte", "-wp-par", "8", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["vsf_usbh_uac_get_stream_info", "__vk_usbh_uac_free_urb", "__vk_usbh_uac_submit_urb_iso", "__vk_usbh_uac_evthandler", "__vk_usbh_uac_probe", "__vk_usbh_uac_disconnect"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "uac_urb_mask_sizeof_bug", "file": "source/component/usb/host/class/UAC/vsf_usbh_uac.c", "old": "urb_idx = vsf_ffz32(uac_stream->urb_mask | ~((1UL << (sizeof(uac_stream->urb_mask) * 8)) - 1));", "new": "urb_idx = vsf_ffz32(uac_stream->urb_mask | ~((1 << sizeof(uac_stream->urb_mask)) - 1));"}, {"name": "uac_ctrl_fail_skip_notify", "file": "source/component/usb/host/class/UAC/vsf_usbh_uac.c", "old": "                uac->is_req_pending = false;\n                uac->is_cur_req = false;\n                uac->req_status = (int16_t)err;\n                if (uac->req_callback.on_finish != NULL) {\n                    uac->req_callback.on_finish((void *)uac, uac->req_callback.param);\n                }", "new": "                // TODO: notify user"}, {"name": "uac_ac_header_unchecked", "file": "source/component/usb/host/class/UAC/vsf_usbh_uac.c", "old": "            ||  (total_len < sizeof(usb_uac_ac_interface_header_desc_t))\n            ||  (total_len > max_len)) {", "new": "            ) {"}]} */
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_UAC_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/UAC/vsf_usbh_uac.h"
#include "hal/vsf_hal.h"

struct vk_usbh_uac_t;
/*@ ghost extern struct vk_usbh_uac_t * const vsf_acsl_uac_obj; */
/*@ ghost extern vk_usbh_t * const vsf_acsl_uac_usbh; */
/*@ ghost extern vk_usbh_dev_t * const vsf_acsl_uac_dev; */
/*@ ghost extern vk_usbh_ifs_t * const vsf_acsl_uac_ifs; */
/*@ ghost extern vk_usbh_hcd_urb_t * const vsf_acsl_uac_cur_msg; */
/*@ ghost extern uint8_t * const vsf_acsl_uac_urb_buf; */
/*@ ghost extern const vk_usbh_pipe_t vsf_acsl_uac_pipe; */
/*@ ghost extern const int_fast16_t vsf_acsl_uac_urb_status; */
/*@ ghost extern const uint_fast32_t vsf_acsl_uac_stream_size; */
/*@ ghost extern const vsf_err_t vsf_acsl_uac_ctrl_ret; */
/*@ ghost extern const uint_fast16_t vsf_acsl_uac_frame; */
/*@ ghost extern int vsf_acsl_uac_ep0_crit_held; */
/*@ ghost extern unsigned vsf_acsl_uac_on_finish_cnt; */
/*@ ghost extern unsigned vsf_acsl_uac_iso_submit_cnt; */
/*@ ghost extern unsigned vsf_acsl_uac_malloc_cnt; */
/*@ ghost extern unsigned vsf_acsl_uac_free_urb_cnt; */
/*@ ghost extern unsigned vsf_acsl_uac_eda_fini_cnt; */

/*@ requires vsf_acsl_uac_malloc_cnt < 100;
    assigns vsf_acsl_uac_malloc_cnt;
    ensures vsf_acsl_uac_malloc_cnt == \old(vsf_acsl_uac_malloc_cnt) + 1;
    ensures \result == \null;
*/
extern void *__vsf_acsl_usbh_malloc(uint_fast32_t size);

/*@ assigns \nothing; */
extern void __vsf_acsl_usbh_free(void *buffer);

/*@ assigns \nothing;
    ensures \result == (void *)vsf_acsl_uac_cur_msg;
*/
extern void *vsf_eda_get_cur_msg(void);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt);

/*@ requires vsf_acsl_uac_eda_fini_cnt < 100;
    assigns vsf_acsl_uac_eda_fini_cnt;
    ensures vsf_acsl_uac_eda_fini_cnt == \old(vsf_acsl_uac_eda_fini_cnt) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr);

/*@ assigns vsf_acsl_uac_ep0_crit_held;
    ensures vsf_acsl_uac_ep0_crit_held == 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout);

/*@ assigns vsf_acsl_uac_ep0_crit_held;
    ensures vsf_acsl_uac_ep0_crit_held == 0;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr);

/*@ assigns \nothing;
    behavior none:
      assumes (a & 0xFFu) == 0xFFu;
      ensures \result == -1;
    behavior bit0:
      assumes (a & 0x01u) == 0u;
      ensures \result == 0;
    behavior bit1:
      assumes (a & 0x03u) == 0x01u;
      ensures \result == 1;
    behavior other:
      assumes (a & 0xFFu) != 0xFFu && (a & 0x03u) == 0x03u;
      ensures 2 <= \result <= 7;
    complete behaviors;
    disjoint behaviors;
*/
extern int_fast8_t vsf_ffz32(uint_fast32_t a);

/*@ assigns \nothing; */
extern void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_uac_pipe;
*/
extern vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_uac_urb_status;
*/
extern int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == 0u;
*/
extern uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == (void *)vsf_acsl_uac_urb_buf;
*/
extern void *vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb);

/*@ assigns \nothing; */
extern void *vk_usbh_urb_alloc_buffer(vk_usbh_urb_t *urb, uint_fast16_t size);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_FAIL;
*/
extern vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb);

/*@ requires vsf_acsl_uac_free_urb_cnt < 100;
    assigns vsf_acsl_uac_free_urb_cnt;
    ensures vsf_acsl_uac_free_urb_cnt == \old(vsf_acsl_uac_free_urb_cnt) + 1;
*/
extern void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == 0;
*/
extern bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb);

/*@ assigns \nothing; */
extern void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size);

/*@ assigns \nothing; */
extern void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_uac_ctrl_ret;
*/
extern vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vk_usbh_set_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ifnum, uint_fast8_t alternate);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_uac_frame;
*/
extern uint_fast16_t vk_usbh_get_frame(vk_usbh_t *usbh);

/*@ requires vsf_acsl_uac_iso_submit_cnt < 100;
    assigns vsf_acsl_uac_iso_submit_cnt;
    ensures vsf_acsl_uac_iso_submit_cnt == \old(vsf_acsl_uac_iso_submit_cnt) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vk_usbh_submit_urb_iso(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t start_frame);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_uac_stream_size;
*/
extern uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *stream);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_uac_stream_size;
*/
extern uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream);

/*@ assigns \nothing;
    ensures \result == 0u;
*/
extern uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size);

/*@ assigns \nothing;
    ensures \result == 0u;
*/
extern uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size);

/*@ assigns \nothing; */
extern void vsf_stream_connect_tx(vsf_stream_t *stream);

/*@ assigns \nothing; */
extern void vsf_stream_connect_rx(vsf_stream_t *stream);

/*@ assigns \nothing; */
extern void vsf_stream_disconnect_tx(vsf_stream_t *stream);

/*@ assigns \nothing; */
extern void vsf_stream_disconnect_rx(vsf_stream_t *stream);

/*@ requires vsf_acsl_uac_on_finish_cnt < 100;
    assigns vsf_acsl_uac_on_finish_cnt;
    ensures vsf_acsl_uac_on_finish_cnt == \old(vsf_acsl_uac_on_finish_cnt) + 1;
*/
extern void __vsf_acsl_uac_on_finish(void *uac_ptr, void *param);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_uac_obj;
*/
extern struct vk_usbh_uac_t *__vsf_acsl_uac_container(const void *ptr);

#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member)                               \
    ((__type *)__vsf_acsl_uac_container((const void *)(__ptr)))

#include "component/usb/host/class/UAC/vsf_usbh_uac.c"
