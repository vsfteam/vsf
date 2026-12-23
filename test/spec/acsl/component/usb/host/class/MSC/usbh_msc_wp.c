/* @acsl-json {"unit": "component_usbh_msc", "description": "USBH MSC CSW length/signature/tag validation, GET_MAX_LUN ep0 crit unlock on stall, and disconnect LUN tracking WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_ACSL_COMPONENT_USBH=1", "-DVSF_ACSL_USBH_MSC=1"], "wp_args": ["-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/component/usb/host/class/MSC/usbh_msc_contracts.acsl,test/spec/acsl/component/usb/host/class/MSC/usbh_msc_loops.acsl", "-wp-rte", "-wp-split", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["vsf_scsi_on_new", "vsf_scsi_on_delete", "__vk_usbh_msc_free_urb", "__vk_usbh_msc_get_max_lun", "__vk_usbh_msc_scsi_execute_do", "__vk_usbh_msc_evthandler", "__vk_usbh_msc_disconnect"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "msc_skip_csw_validation", "file": "source/component/usb/host/class/MSC/vsf_usbh_msc.c", "old": "                if (    (vk_usbh_urb_get_actual_length(&urb) >= sizeof(msc->buffer.csw))\n                    &&  (msc->buffer.csw.dCSWSignature == cpu_to_le32(USB_MSC_CSW_SIGNATURE))\n                    &&  (msc->buffer.csw.dCSWTag == cpu_to_le32(0x5A5A5A5A))\n                    &&  (0 == msc->buffer.csw.dCSWStatus)) {\n                    vsf_eda_return(msc->total_size - msc->remain_size);\n                } else {\n                    vsf_eda_return(VSF_ERR_FAIL);\n                }", "new": "                vsf_eda_return(msc->buffer.csw.dCSWStatus == 0 ? msc->total_size - msc->remain_size : VSF_ERR_FAIL);"}, {"name": "msc_stall_leak_ep0_crit", "file": "source/component/usb/host/class/MSC/vsf_usbh_msc.c", "old": "            msc->max_lun = 0;\n            msc->is_ep0_locked = false;\n            __vsf_eda_crit_npb_leave(&dev->ep0.crit);", "new": "            msc->max_lun = 0;"}]} */
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_SCSI_CLASS_INHERIT__

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/MSC/vsf_usbh_msc.h"
#include "component/scsi/vsf_scsi.h"

/*@ ghost extern void * const vsf_acsl_msc_obj_ptr; */
/*@ ghost extern vk_usbh_t * const vsf_acsl_msc_usbh; */
/*@ ghost extern vk_usbh_dev_t * const vsf_acsl_msc_dev; */
/*@ ghost extern vk_usbh_ifs_t * const vsf_acsl_msc_ifs; */
/*@ ghost extern vk_usbh_hcd_urb_t * const vsf_acsl_msc_cur_msg; */
/*@ ghost extern const vk_usbh_pipe_t vsf_acsl_msc_pipe; */
/*@ ghost extern const int_fast16_t vsf_acsl_msc_urb_status; */
/*@ ghost extern const uint_fast32_t vsf_acsl_msc_urb_len; */
/*@ ghost extern const vsf_err_t vsf_acsl_msc_ctrl_ret; */
/*@ ghost extern int vsf_acsl_msc_ep0_crit_held; */
/*@ ghost extern int vsf_acsl_msc_crit_held; */
/*@ ghost extern unsigned vsf_acsl_msc_returned; */
/*@ ghost extern uintptr_t vsf_acsl_msc_last_ret; */
/*@ ghost extern unsigned vsf_acsl_msc_free_urb_cnt; */
/*@ ghost extern unsigned vsf_acsl_msc_eda_fini_cnt; */

/*@ assigns \nothing;
    ensures \result == (void *)vsf_acsl_msc_cur_msg;
*/
extern void *vsf_eda_get_cur_msg(void);

/*@ requires vsf_acsl_msc_returned < 100;
    assigns vsf_acsl_msc_returned, vsf_acsl_msc_last_ret;
    ensures vsf_acsl_msc_returned == \old(vsf_acsl_msc_returned) + 1;
    ensures vsf_acsl_msc_last_ret == return_value;
    ensures \result == 1;
*/
extern bool __vsf_eda_return(uintptr_t return_value);

/*@ requires vsf_acsl_msc_eda_fini_cnt < 100;
    assigns vsf_acsl_msc_eda_fini_cnt;
    ensures vsf_acsl_msc_eda_fini_cnt == \old(vsf_acsl_msc_eda_fini_cnt) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr);

/*@ assigns vsf_acsl_msc_ep0_crit_held, vsf_acsl_msc_crit_held;
    ensures \result == VSF_ERR_NONE;
    behavior ep0_crit:
      assumes this_ptr == &vsf_acsl_msc_dev->ep0.crit;
      ensures vsf_acsl_msc_ep0_crit_held == 1;
      ensures vsf_acsl_msc_crit_held == \old(vsf_acsl_msc_crit_held);
    behavior msc_crit:
      assumes this_ptr != &vsf_acsl_msc_dev->ep0.crit;
      ensures vsf_acsl_msc_crit_held == 1;
      ensures vsf_acsl_msc_ep0_crit_held == \old(vsf_acsl_msc_ep0_crit_held);
    complete behaviors;
    disjoint behaviors;
*/
extern vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout);

/*@ assigns vsf_acsl_msc_ep0_crit_held, vsf_acsl_msc_crit_held;
    ensures \result == VSF_ERR_NONE;
    behavior ep0_crit:
      assumes this_ptr == &vsf_acsl_msc_dev->ep0.crit;
      ensures vsf_acsl_msc_ep0_crit_held == 0;
      ensures vsf_acsl_msc_crit_held == \old(vsf_acsl_msc_crit_held);
    behavior msc_crit:
      assumes this_ptr != &vsf_acsl_msc_dev->ep0.crit;
      ensures vsf_acsl_msc_crit_held == 0;
      ensures vsf_acsl_msc_ep0_crit_held == \old(vsf_acsl_msc_ep0_crit_held);
    complete behaviors;
    disjoint behaviors;
*/
extern vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr);

/*@ assigns \nothing;
    ensures \result == VSF_SYNC_GET;
*/
extern vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt);

/*@ assigns \nothing; */
extern void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_msc_pipe;
*/
extern vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_msc_urb_status;
*/
extern int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_msc_urb_len;
*/
extern uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_msc_ctrl_ret;
*/
extern vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vk_usbh_submit_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vk_usbh_clear_endpoint_halt(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ep);

/*@ requires vsf_acsl_msc_free_urb_cnt < 100;
    assigns vsf_acsl_msc_free_urb_cnt;
    ensures vsf_acsl_msc_free_urb_cnt == \old(vsf_acsl_msc_free_urb_cnt) + 1;
*/
extern void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == 6;
*/
extern uint_fast8_t vk_scsi_get_command_len(uint8_t *cbd);

/*@ assigns *addr, *size;
    ensures \result == 1;
*/
extern bool vk_scsi_get_rw_param(uint8_t *cbd, uint64_t *addr, uint32_t *size);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_msc_obj_ptr;
*/
extern void *__vsf_acsl_msc_from_eda(vsf_eda_t *eda);

#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member)                               \
    ((__type *)__vsf_acsl_msc_from_eda((vsf_eda_t *)(__ptr)))

#include "component/usb/host/class/MSC/vsf_usbh_msc.c"
