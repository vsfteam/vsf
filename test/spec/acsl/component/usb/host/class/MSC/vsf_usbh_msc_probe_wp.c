/* @acsl-json {"unit": "component_usbh_msc_probe", "description": "USBH MSC probe duplicate Bulk-IN/OUT endpoint guard WP/RTE + mutant", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/host/class/MSC"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/host/class/MSC/vsf_usbh_msc_probe.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vk_usbh_msc_free_urb", "__vk_usbh_msc_probe"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "msc_dup_bulk_ep_accept", "file": "source/component/usb/host/class/MSC/vsf_usbh_msc.c", "old": "        if ((epaddr & USB_DIR_MASK) == USB_DIR_IN) {\n            if (vk_usbh_urb_is_alloced(&msc->urb_in)) {\n                goto free_all;\n            }\n            vk_usbh_urb_prepare(&msc->urb_in, dev, desc_ep);\n            if (VSF_ERR_NONE != vk_usbh_alloc_urb(usbh, dev, &msc->urb_in)) {\n                goto free_all;\n            }\n        } else {\n            if (vk_usbh_urb_is_alloced(&msc->urb_out)) {\n                goto free_all;\n            }\n            vk_usbh_urb_prepare(&msc->urb_out, dev, desc_ep);\n            if (VSF_ERR_NONE != vk_usbh_alloc_urb(usbh, dev, &msc->urb_out)) {\n                goto free_all;\n            }\n        }", "new": "        if ((epaddr & USB_DIR_MASK) == USB_DIR_IN) {\n            vk_usbh_urb_prepare(&msc->urb_in, dev, desc_ep);\n            vk_usbh_alloc_urb(usbh, dev, &msc->urb_in);\n        } else {\n            vk_usbh_urb_prepare(&msc->urb_out, dev, desc_ep);\n            vk_usbh_alloc_urb(usbh, dev, &msc->urb_out);\n        }"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT

#include "./vsf_usr_cfg.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/MSC/vsf_usbh_msc.h"

/*@ ghost int vsf_acsl_msc_live = 0; */
/*@ ghost vk_usbh_urb_t *vsf_acsl_alloc_urb_0 = NULL; */
/*@ ghost vk_usbh_urb_t *vsf_acsl_alloc_urb_1 = NULL; */

static uint8_t __acsl_msc_buf[512];

/*@ assigns \nothing; */
static void *__vsf_acsl_memset(void *dst, int c, size_t n)
{
    (void)c;
    (void)n;
    return dst;
}
#define memset __vsf_acsl_memset

/*@ assigns vsf_acsl_msc_live, vsf_acsl_alloc_urb_0, vsf_acsl_alloc_urb_1;
    ensures \result == \null || \result == (void *)__acsl_msc_buf;
    ensures \result == \null || \valid((char *)\result + (0 .. size - 1));
    ensures \result == \null ==>
        (vsf_acsl_msc_live == \old(vsf_acsl_msc_live) &&
         vsf_acsl_alloc_urb_0 == \old(vsf_acsl_alloc_urb_0) &&
         vsf_acsl_alloc_urb_1 == \old(vsf_acsl_alloc_urb_1));
    ensures \result != \null ==>
        (vsf_acsl_msc_live == 1 &&
         vsf_acsl_alloc_urb_0 == \null &&
         vsf_acsl_alloc_urb_1 == \null);
*/
void *__vsf_acsl_usbh_malloc(uint_fast32_t size)
{
    if (size > sizeof(__acsl_msc_buf)) {
        return NULL;
    }
    /*@ ghost vsf_acsl_msc_live = 1; */
    /*@ ghost vsf_acsl_alloc_urb_0 = NULL; */
    /*@ ghost vsf_acsl_alloc_urb_1 = NULL; */
    return __acsl_msc_buf;
}

/*@ assigns vsf_acsl_msc_live, vsf_acsl_alloc_urb_0, vsf_acsl_alloc_urb_1;
    ensures \result == \null || \result == (void *)__acsl_msc_buf;
    ensures \result == \null || \valid((char *)\result + (0 .. size - 1));
    ensures \result == \null ==>
        (vsf_acsl_msc_live == \old(vsf_acsl_msc_live) &&
         vsf_acsl_alloc_urb_0 == \old(vsf_acsl_alloc_urb_0) &&
         vsf_acsl_alloc_urb_1 == \old(vsf_acsl_alloc_urb_1));
    ensures \result != \null ==>
        (vsf_acsl_msc_live == 1 &&
         vsf_acsl_alloc_urb_0 == \null &&
         vsf_acsl_alloc_urb_1 == \null);
*/
void *__vsf_acsl_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_acsl_usbh_malloc(size);
}

/*@ assigns vsf_acsl_msc_live;
    ensures vsf_acsl_msc_live == 0;
*/
void __vsf_acsl_usbh_free(void *buffer)
{
    (void)buffer;
    /*@ ghost vsf_acsl_msc_live = 0; */
}

/*@ assigns \nothing; */
vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
/*@ assigns \nothing; */
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
/*@ assigns \nothing; */
vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t prio, vsf_eda_feature_t feat) { (void)this_ptr; (void)prio; (void)feat; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_eda_t *vsf_eda_get_cur(void) { return NULL; }
/*@ assigns \nothing; */
void *vsf_eda_get_cur_msg(void) { return NULL; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max) { (void)this_ptr; (void)cur; (void)max; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t to) { (void)this_ptr; (void)to; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_SYNC_GET; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_return_ex(uintptr_t param) { (void)param; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req) { (void)usbh; (void)dev; (void)req; return VSF_ERR_NONE; }

/*@ requires \valid_read(urb);
    assigns \nothing;
    ensures \result <==> (urb == vsf_acsl_alloc_urb_0 || urb == vsf_acsl_alloc_urb_1);
*/
bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return !urb->pipe.is_pipe && (urb->urb_hcd != NULL);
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

static vk_usbh_hcd_urb_t __acsl_hcd_urbs[2];

/*@ requires \valid(urb);
    requires urb != vsf_acsl_alloc_urb_0 && urb != vsf_acsl_alloc_urb_1;
    requires vsf_acsl_alloc_urb_0 == \null || vsf_acsl_alloc_urb_1 == \null;
    assigns urb->urb_hcd, vsf_acsl_alloc_urb_0, vsf_acsl_alloc_urb_1;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_NOT_ENOUGH_RESOURCES;
    ensures \result == VSF_ERR_NONE && \old(vsf_acsl_alloc_urb_0) == \null ==>
        (vsf_acsl_alloc_urb_0 == urb && vsf_acsl_alloc_urb_1 == \old(vsf_acsl_alloc_urb_1));
    ensures \result == VSF_ERR_NONE && \old(vsf_acsl_alloc_urb_0) != \null ==>
        (vsf_acsl_alloc_urb_0 == \old(vsf_acsl_alloc_urb_0) && vsf_acsl_alloc_urb_1 == urb);
    ensures \result != VSF_ERR_NONE ==>
        (vsf_acsl_alloc_urb_0 == \old(vsf_acsl_alloc_urb_0) &&
         vsf_acsl_alloc_urb_1 == \old(vsf_acsl_alloc_urb_1));
*/
vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    urb->urb_hcd = &__acsl_hcd_urbs[0];
    return VSF_ERR_NONE;
}

/*@ requires \valid(urb);
    assigns urb->urb_hcd, vsf_acsl_alloc_urb_0, vsf_acsl_alloc_urb_1;
    ensures \old(vsf_acsl_alloc_urb_0) == urb ==> vsf_acsl_alloc_urb_0 == \null;
    ensures \old(vsf_acsl_alloc_urb_0) != urb ==> vsf_acsl_alloc_urb_0 == \old(vsf_acsl_alloc_urb_0);
    ensures \old(vsf_acsl_alloc_urb_1) == urb ==> vsf_acsl_alloc_urb_1 == \null;
    ensures \old(vsf_acsl_alloc_urb_1) != urb ==> vsf_acsl_alloc_urb_1 == \old(vsf_acsl_alloc_urb_1);
*/
void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    urb->urb_hcd = NULL;
}

/*@ assigns \nothing;
    ensures \result == \null || \valid_read(\result);
*/
struct usb_endpoint_desc_t * vk_usbh_get_next_ep_descriptor(struct usb_endpoint_desc_t *desc_ep, uint_fast16_t size)
{
    if ((NULL == desc_ep) || (size <= desc_ep->bLength)) {
        return NULL;
    }
    return (struct usb_endpoint_desc_t *)((uintptr_t)desc_ep + desc_ep->bLength);
}

#include "component/usb/host/class/MSC/vsf_usbh_msc.c"
