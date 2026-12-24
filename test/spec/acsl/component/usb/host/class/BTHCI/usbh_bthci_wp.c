/* @acsl-json {"unit": "component_usbh_bthci", "description": "USBH BTHCI probe cleanup with non-NULL usbh/dev, bmAttributes mask, and ep0 crit rollback WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_ACSL_COMPONENT_USBH=1", "-DVSF_ACSL_USBH_BTHCI=1"], "wp_args": ["-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/component/usb/host/class/BTHCI/usbh_bthci_contracts.acsl,test/spec/acsl/component/usb/host/class/BTHCI/usbh_bthci_loops.acsl", "-wp-rte", "-wp-par", "8", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["__vk_usbh_bthci_get_ocb", "__vk_usbh_bthci_free_all", "__vk_usbh_bthci_probe", "__vk_usbh_bthci_evthandler", "__vk_usbh_bthci_disconnect", "vk_usbh_bthci_send"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "bthci_probe_late_set_usbh", "file": "source/component/usb/host/class/BTHCI/vsf_usbh_BTHCI.c", "old": "    memset(bthci, 0, sizeof(vk_usbh_bthci_t));\n    bthci->dev = dev;\n    bthci->usbh = usbh;\n    bthci->ifs = ifs;", "new": "    memset(bthci, 0, sizeof(vk_usbh_bthci_t));"}, {"name": "bthci_unmasked_bmAttributes", "file": "source/component/usb/host/class/BTHCI/vsf_usbh_BTHCI.c", "old": "        switch (desc_ep->bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) {", "new": "        switch (desc_ep->bmAttributes) {"}, {"name": "bthci_send_cmd_leak_ep0_crit", "file": "source/component/usb/host/class/BTHCI/vsf_usbh_BTHCI.c", "old": "            vsf_err_t err = vk_usbh_control_msg_ex(usbh, bthci->dev, &req, 0, &bthci->eda);\n            if (err != VSF_ERR_NONE) {\n                ocb->is_ep0_claimed = false;\n                ocb->is_busy = false;\n                __vsf_eda_crit_npb_leave(&bthci->dev->ep0.crit);\n            } else {\n                ocb->urb.urb_hcd = bthci->dev->ep0.urb.urb_hcd;\n            }\n            return err;", "new": "            return vk_usbh_control_msg_ex(usbh, bthci->dev, &req, 0, &bthci->eda);"}]} */
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/BTHCI/vsf_usbh_BTHCI.h"

struct vk_usbh_bthci_t;

/*@ ghost extern struct vk_usbh_bthci_t * const vsf_acsl_bthci_obj; */
/*@ ghost extern vk_usbh_t * const vsf_acsl_bthci_usbh; */
/*@ ghost extern vk_usbh_dev_t * const vsf_acsl_bthci_dev; */
/*@ ghost extern vk_usbh_ifs_t * const vsf_acsl_bthci_ifs; */
/*@ ghost extern vk_usbh_hcd_urb_t * const vsf_acsl_bthci_cur_msg; */
/*@ ghost extern const int_fast16_t vsf_acsl_bthci_urb_status; */
/*@ ghost extern const vsf_err_t vsf_acsl_bthci_setif_ret; */
/*@ ghost extern const vsf_err_t vsf_acsl_bthci_ctrl_ret; */
/*@ ghost extern const vsf_err_t vsf_acsl_bthci_submit_ret; */
/*@ ghost extern int vsf_acsl_bthci_ep0_crit_held; */
/*@ ghost extern unsigned vsf_acsl_bthci_free_urb_cnt; */
/*@ ghost extern unsigned vsf_acsl_bthci_free_cnt; */
/*@ ghost extern unsigned vsf_acsl_bthci_remove_ifs_cnt; */
/*@ ghost extern unsigned vsf_acsl_bthci_unlink_cnt; */
/*@ ghost extern unsigned vsf_acsl_bthci_eda_fini_cnt; */
/*@ ghost extern uint8_t vsf_acsl_bthci_urb_buf[64]; */

/*@ requires \valid(vsf_acsl_bthci_obj);
    requires size <= sizeof(*vsf_acsl_bthci_obj);
    assigns \nothing;
    ensures \result == vsf_acsl_bthci_obj;
*/
extern struct vk_usbh_bthci_t *__vsf_acsl_usbh_malloc_bthci(uint_fast32_t size);

extern void __vsf_acsl_bthci_memset(struct vk_usbh_bthci_t *dst);

/*@ requires vsf_acsl_bthci_free_cnt < 100;
    assigns vsf_acsl_bthci_free_cnt;
    ensures vsf_acsl_bthci_free_cnt == \old(vsf_acsl_bthci_free_cnt) + 1;
*/
extern void __vsf_acsl_usbh_free(void *buffer);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature);

/*@ assigns \nothing;
    ensures \result == (void *)vsf_acsl_bthci_cur_msg;
*/
extern void *vsf_eda_get_cur_msg(void);

/*@ requires vsf_acsl_bthci_eda_fini_cnt < 100;
    assigns vsf_acsl_bthci_eda_fini_cnt;
    ensures vsf_acsl_bthci_eda_fini_cnt == \old(vsf_acsl_bthci_eda_fini_cnt) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr);

/*@ behavior try_success:
      assumes timeout == 0;
      assigns vsf_acsl_bthci_ep0_crit_held;
      ensures vsf_acsl_bthci_ep0_crit_held == \old(vsf_acsl_bthci_ep0_crit_held) + 1;
      ensures \result == VSF_ERR_NONE;
    behavior wait_enter:
      assumes timeout != 0;
      assigns vsf_acsl_bthci_ep0_crit_held;
      ensures vsf_acsl_bthci_ep0_crit_held == \old(vsf_acsl_bthci_ep0_crit_held) + 1;
      ensures \result == VSF_ERR_NONE;
    complete behaviors;
    disjoint behaviors;
*/
extern vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout);

/*@ requires vsf_acsl_bthci_ep0_crit_held > 0;
    assigns vsf_acsl_bthci_ep0_crit_held;
    ensures vsf_acsl_bthci_ep0_crit_held == \old(vsf_acsl_bthci_ep0_crit_held) - 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr);

/*@ assigns \nothing; */
extern void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep);

/*@ assigns \nothing;
    ensures \result == 0;
*/
extern bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb);

/*@ requires usbh != \null;
    requires vsf_acsl_bthci_free_urb_cnt < 100;
    assigns vsf_acsl_bthci_free_urb_cnt;
    ensures vsf_acsl_bthci_free_urb_cnt == \old(vsf_acsl_bthci_free_urb_cnt) + 1;
*/
extern void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb);

/*@ requires usbh != \null;
    requires vsf_acsl_bthci_unlink_cnt < 100;
    assigns vsf_acsl_bthci_unlink_cnt;
    ensures vsf_acsl_bthci_unlink_cnt == \old(vsf_acsl_bthci_unlink_cnt) + 1;
*/
extern void vk_usbh_unlink_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb);

/*@ requires size <= 64u;
    assigns \nothing;
    ensures \result == (void *)vsf_acsl_bthci_urb_buf;
*/
extern void *vk_usbh_urb_alloc_buffer(vk_usbh_urb_t *urb, uint_fast16_t size);

/*@ assigns \nothing;
    ensures \result == (void *)vsf_acsl_bthci_urb_buf;
*/
extern void *vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_bthci_urb_status;
*/
extern int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == 0u;
*/
extern uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb);

/*@ assigns \nothing; */
extern void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vk_usbh_submit_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_bthci_submit_ret;
*/
extern vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t flags, vsf_eda_t *eda);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_bthci_setif_ret;
*/
extern vsf_err_t vk_usbh_set_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t interface, uint_fast8_t alternate);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_bthci_ctrl_ret;
*/
extern vsf_err_t vk_usbh_control_msg_ex(vk_usbh_t *usbh, vk_usbh_dev_t *dev,
                                        struct usb_ctrlrequest_t *req, uint_fast16_t flags, vsf_eda_t *eda);

/*@ requires vsf_acsl_bthci_remove_ifs_cnt < 100;
    assigns vsf_acsl_bthci_remove_ifs_cnt;
    ensures vsf_acsl_bthci_remove_ifs_cnt == \old(vsf_acsl_bthci_remove_ifs_cnt) + 1;
*/
extern void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_bthci_obj;
*/
extern struct vk_usbh_bthci_t *__vsf_acsl_bthci_from_eda(const void *ptr);

#undef vsf_usbh_malloc
#define vsf_usbh_malloc(__size) __vsf_acsl_usbh_malloc_bthci(__size)
#undef memset
#define memset(__dst, __val, __sz) __vsf_acsl_bthci_memset((__dst))
#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member)                               \
    ((__type *)__vsf_acsl_bthci_from_eda((const void *)(__ptr)))

#include "component/usb/host/class/BTHCI/vsf_usbh_BTHCI.c"
