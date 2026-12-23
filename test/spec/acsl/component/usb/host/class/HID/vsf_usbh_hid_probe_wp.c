/* @acsl-json {"unit": "component_usbh_hid_probe", "description": "USBH HID zero wDescriptorLength guard WP/RTE + mutant", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/host/class/HID"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/host/class/HID/vsf_usbh_hid_probe.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vk_usbh_hid_probe", "__vk_usbh_hid_probe_evthandler"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "hid_zero_desc_len_accept", "file": "source/component/usb/host/class/HID/vsf_usbh_HID.c", "old": "    case VSF_EVT_SYNC:\n        if (hid->desc_len > 0) {\n            if (VSF_ERR_NONE != vk_usbh_get_class_descriptor(hid->usbh, hid->dev,\n                    hid->ifs->no, USB_DT_REPORT, 0, hid->desc_len)) {\n\n                __vsf_eda_crit_npb_leave(&dev->ep0.crit);\n                vk_usbh_remove_interface(hid->usbh, dev, hid->ifs);\n                return;\n            }\n            break;\n        } else if (hid->user_evthandler == __vk_usbh_hid_evthandler) {\n            __vsf_eda_crit_npb_leave(&dev->ep0.crit);\n            vk_usbh_remove_interface(hid->usbh, dev, hid->ifs);\n            return;\n        }", "new": "    case VSF_EVT_SYNC:\n        if (hid->desc_len > 0) {\n            if (VSF_ERR_NONE != vk_usbh_get_class_descriptor(hid->usbh, hid->dev,\n                    hid->ifs->no, USB_DT_REPORT, 0, hid->desc_len)) {\n\n                vk_usbh_remove_interface(hid->usbh, dev, hid->ifs);\n                return;\n            }\n            break;\n        }"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_HID_CLASS_IMPLEMENT

#include "./vsf_usr_cfg.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HID/vsf_usbh_HID.h"

/*@ ghost int vsf_acsl_hid_live = 0; */
/*@ ghost int vsf_acsl_post_evt_cnt = 0; */
/*@ ghost int vsf_acsl_remove_ifs_cnt = 0; */
/*@ ghost int vsf_acsl_ep0_crit_left = 0; */
/*@ ghost int vsf_acsl_get_class_desc_cnt = 0; */

static uint8_t __acsl_hid_buf[512];

/*@ assigns \nothing; */
static void *__vsf_acsl_memset(void *dst, int c, size_t n)
{
    (void)c;
    (void)n;
    return dst;
}
#define memset __vsf_acsl_memset

/*@ assigns vsf_acsl_hid_live;
    ensures \result == \null || \result == (void *)__acsl_hid_buf;
    ensures \result == \null || \valid((char *)\result + (0 .. size - 1));
    ensures \result == \null ==> vsf_acsl_hid_live == \old(vsf_acsl_hid_live);
    ensures \result != \null ==> vsf_acsl_hid_live == 1;
*/
void *__vsf_acsl_usbh_malloc(uint_fast32_t size)
{
    if (size > sizeof(__acsl_hid_buf)) {
        return NULL;
    }
    /*@ ghost vsf_acsl_hid_live = 1; */
    return __acsl_hid_buf;
}

/*@ assigns vsf_acsl_hid_live;
    ensures \result == \null || \result == (void *)__acsl_hid_buf;
    ensures \result == \null || \valid((char *)\result + (0 .. size - 1));
    ensures \result == \null ==> vsf_acsl_hid_live == \old(vsf_acsl_hid_live);
    ensures \result != \null ==> vsf_acsl_hid_live == 1;
*/
void *__vsf_acsl_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_acsl_usbh_malloc(size);
}

/*@ assigns vsf_acsl_hid_live;
    ensures vsf_acsl_hid_live == 0;
*/
void __vsf_acsl_usbh_free(void *buffer)
{
    (void)buffer;
    /*@ ghost vsf_acsl_hid_live = 0; */
}

/*@ assigns \nothing; */
vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
/*@ assigns \nothing; */
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
/*@ assigns \nothing; */
vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t prio, vsf_eda_feature_t feat) { (void)this_ptr; (void)prio; (void)feat; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }

/*@ assigns vsf_acsl_post_evt_cnt;
    ensures vsf_acsl_post_evt_cnt == \old(vsf_acsl_post_evt_cnt) + 1;
*/
vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    /*@ ghost vsf_acsl_post_evt_cnt++; */
    return VSF_ERR_NONE;
}

/*@ assigns \nothing; */
vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_eda_t *vsf_eda_get_cur(void) { return NULL; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max) { (void)this_ptr; (void)cur; (void)max; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t to) { (void)this_ptr; (void)to; return VSF_ERR_NONE; }

/*@ assigns vsf_acsl_ep0_crit_left;
    ensures vsf_acsl_ep0_crit_left == \old(vsf_acsl_ep0_crit_left) + 1;
*/
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    /*@ ghost vsf_acsl_ep0_crit_left++; */
    return VSF_ERR_NONE;
}

/*@ requires \valid_read(buf + (0 .. size - 1));
    requires \valid(ptr);
    assigns *ptr;
    ensures \result < 0 || \valid_read((uint8_t *)(*ptr) + (0 .. 8));
*/
int16_t vk_usbh_get_extra_descriptor(uint8_t *buf, uint_fast16_t size, uint_fast8_t type, void **ptr)
{
    (void)buf;
    (void)size;
    (void)type;
    *ptr = NULL;
    return -1;
}

/*@ requires \valid(urb);
    assigns urb->pipe;
*/
void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    (void)dev;
    (void)desc_ep;
    urb->pipe.is_pipe = 1;
}

/*@ requires \valid_read(urb);
    assigns \nothing;
*/
bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb) { return !urb->pipe.is_pipe && (urb->urb_hcd != NULL); }
/*@ assigns \nothing; */
vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb) { (void)usbh; (void)dev; (void)urb; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb) { (void)usbh; (void)urb; }
/*@ assigns \nothing; */
void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size) { (void)urb; (void)buffer; (void)size; }
/*@ assigns \nothing; */
void vk_usbh_urb_set_complete(vk_usbh_urb_t *urb, vsf_usbh_urb_complete_t complete, void *param) { (void)urb; (void)complete; (void)param; }
/*@ assigns \nothing; */
void *vk_usbh_urb_alloc_buffer(vk_usbh_urb_t *urb, uint_fast16_t size) { (void)urb; (void)size; return NULL; }
/*@ assigns \nothing; */
void *vk_usbh_urb_peek_buffer(vk_usbh_urb_t *urb) { (void)urb; return NULL; }
/*@ assigns \nothing; */
void *vk_usbh_urb_take_buffer(vk_usbh_urb_t *urb) { (void)urb; return NULL; }
/*@ assigns \nothing; */
int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb) { (void)urb; return URB_FAIL; }
/*@ assigns \nothing; */
uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb) { (void)urb; return 0u; }
/*@ assigns \nothing; */
vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t flags, vsf_eda_t *eda) { (void)usbh; (void)urb; (void)flags; (void)eda; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req) { (void)usbh; (void)dev; (void)req; return VSF_ERR_NONE; }

/*@ assigns vsf_acsl_get_class_desc_cnt;
    ensures vsf_acsl_get_class_desc_cnt == \old(vsf_acsl_get_class_desc_cnt) + 1;
*/
vsf_err_t vk_usbh_get_class_descriptor(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast16_t ifs, uint_fast8_t type, uint_fast8_t id, uint_fast16_t size)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    (void)type;
    (void)id;
    (void)size;
    /*@ ghost vsf_acsl_get_class_desc_cnt++; */
    return VSF_ERR_NONE;
}

/*@ assigns vsf_acsl_remove_ifs_cnt;
    ensures vsf_acsl_remove_ifs_cnt == \old(vsf_acsl_remove_ifs_cnt) + 1;
*/
void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    /*@ ghost vsf_acsl_remove_ifs_cnt++; */
}

/*@ requires \valid((vk_usbh_hid_teda_t *)__acsl_hid_buf);
    requires ptr == &((vk_usbh_hid_teda_t *)__acsl_hid_buf)->use_as__vsf_teda_t.use_as__vsf_eda_t;
    assigns \nothing;
    ensures \result == (void *)__acsl_hid_buf;
*/
static void *__vsf_acsl_container_of(const void *ptr)
{
    (void)ptr;
    return __acsl_hid_buf;
}

#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member)   ((__type *)__vsf_acsl_container_of((const void *)(__ptr)))

#include "component/usb/host/class/HID/vsf_usbh_HID.c"
