/* @acsl-json {"unit": "component_usbh_hub", "description": "USB Host HUB empty children_list NULL safety, overcurrent mask clear, reset retry > 3 exhaustion, dev_child no-shadow, and ep0 crit release WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_USBH_HUB=1", "-Itest/spec/acsl/component/usb/host/class/HUB"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/host/class/HUB/usbh_hub_contracts.acsl", "-acsl-import-keep-unused-symbols", "-wp-no-volatile", "-wp-rte", "-wp-par", "4", "-wp-model", "Typed+cast"], "functions": ["__vk_usbh_hub_getdev", "__vk_usbh_hub_disconnect"], "mutants": [{"name": "hub_getdev_do_while", "file": "source/component/usb/host/class/HUB/vsf_usbh_HUB.c", "old": "    vk_usbh_dev_t *dev = hub->dev->children_list.head;\n    while (dev != NULL) {\n        if (dev->index == index) {\n            return dev;\n        }\n        vsf_slist_peek_next(vk_usbh_dev_t, child_node, &dev->child_node, dev);\n    }", "new": "    vk_usbh_dev_t *dev = hub->dev->children_list.head;\n    do {\n        if (dev->index == index) {\n            return dev;\n        }\n        vsf_slist_peek_next(vk_usbh_dev_t, child_node, &dev->child_node, dev);\n    } while (dev != NULL);"}, {"name": "hub_disconnect_leak_ep0", "file": "source/component/usb/host/class/HUB/vsf_usbh_HUB.c", "old": "    if (hub->is_ep0_locked) {\n        hub->is_ep0_locked = false;\n        __vsf_eda_crit_npb_leave(&dev->ep0.crit);\n    }\n    vsf_eda_fini(&hub->teda.use_as__vsf_eda_t);", "new": "    vsf_eda_fini(&hub->teda.use_as__vsf_eda_t);"}]} */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HUB/vsf_usbh_HUB.h"

/*@ ghost unsigned int vsf_acsl_ep0_crit_leave_calls = 0; */
/*@ ghost unsigned int vsf_acsl_eda_fini_calls = 0; */
/*@ ghost unsigned int vsf_acsl_remove_ifs_calls = 0; */
/*@ ghost unsigned int vsf_acsl_timer_set_calls = 0; */
/*@ ghost unsigned int vsf_acsl_ctrl_calls = 0; */
/*@ ghost unsigned int vsf_acsl_disconnect_dev_calls = 0; */
/*@ ghost vk_usbh_dev_t *vsf_acsl_ctrl_dev = 0; */
/*@ ghost vk_usbh_dev_t *vsf_acsl_disconnect_dev_arg = 0; */
/*@ ghost uint16_t vsf_acsl_ctrl_feature = 0; */
/*@ ghost int16_t vsf_acsl_urb_status = URB_OK; */

/*@ assigns \nothing;
    ensures \result == \null;
*/
extern void *vsf_usbh_malloc(uint_fast32_t size);

/*@ assigns \nothing; */
extern void vsf_usbh_free(void *buffer);

/*@ assigns \nothing;
    ensures \result == (vsf_systimer_tick_t)time_ms;
*/
extern vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature);

/*@ requires vsf_acsl_timer_set_calls < 0xFFFFFFFFU;
    assigns vsf_acsl_timer_set_calls;
    ensures vsf_acsl_timer_set_calls == \old(vsf_acsl_timer_set_calls) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr);

/*@ requires \valid(this_ptr);
    requires vsf_acsl_eda_fini_calls < 0xFFFFFFFFU;
    assigns vsf_acsl_eda_fini_calls;
    ensures vsf_acsl_eda_fini_calls == \old(vsf_acsl_eda_fini_calls) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout);

/*@ requires \valid(this_ptr);
    requires vsf_acsl_ep0_crit_leave_calls < 0xFFFFFFFFU;
    assigns vsf_acsl_ep0_crit_leave_calls;
    ensures vsf_acsl_ep0_crit_leave_calls == \old(vsf_acsl_ep0_crit_leave_calls) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr);

/*@ requires \valid_read(req);
    requires vsf_acsl_ctrl_calls < 0xFFFFFFFFU;
    assigns vsf_acsl_ctrl_calls, vsf_acsl_ctrl_dev, vsf_acsl_ctrl_feature;
    ensures vsf_acsl_ctrl_calls == \old(vsf_acsl_ctrl_calls) + 1;
    ensures vsf_acsl_ctrl_dev == dev;
    ensures vsf_acsl_ctrl_feature == req->wValue;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req);

/*@ assigns \nothing; */
extern void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size);

/*@ assigns \nothing; */
extern void vk_usbh_urb_free_buffer(vk_usbh_urb_t *urb);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_urb_status;
*/
extern int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb);

/*@ requires vsf_acsl_remove_ifs_calls < 0xFFFFFFFFU;
    assigns vsf_acsl_remove_ifs_calls;
    ensures vsf_acsl_remove_ifs_calls == \old(vsf_acsl_remove_ifs_calls) + 1;
*/
extern void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs);

/*@ assigns \nothing;
    ensures \result == \null;
*/
extern vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
                                         vk_usbh_dev_t *dev_parent, uint_fast8_t idx);

/*@ requires vsf_acsl_disconnect_dev_calls < 0xFFFFFFFFU;
    assigns vsf_acsl_disconnect_dev_calls, vsf_acsl_disconnect_dev_arg;
    ensures vsf_acsl_disconnect_dev_calls == \old(vsf_acsl_disconnect_dev_calls) + 1;
    ensures vsf_acsl_disconnect_dev_arg == dev;
*/
extern void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev);

#ifdef __vsf_slist_ref_next
#   undef __vsf_slist_ref_next
#endif
#define __vsf_slist_ref_next(__node_ptr, __item_ref_ptr)                        \
    do {                                                                        \
        (__item_ref_ptr) =                                                      \
            (__typeof__(__item_ref_ptr))(((vsf_slist_node_t *)(__node_ptr))->next); \
    } while (0)

#include "component/usb/host/class/HUB/vsf_usbh_HUB.c"
