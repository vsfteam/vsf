/* @cbmc-json {"sources": ["source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_LIBUSB_HCD=1", "-DVSF_CBMC_USE_KERNEL=1", "-Itest/spec/cbmc/component/usb/driver/hcd/libusb_hcd", "-std=gnu11"], "unwind": 4, "cfg": "usb_ext", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.c:
 * 1. __vk_libusb_hcd_free_urb frees an unqueued URB (state != QUEUED) immediately
 *    via __vk_libusb_hcd_free_urb_do when !libusb_urb->is_irq_enabled (either freeing
 *    allocations when __URB_NEED_FREE is set or completing with URB_CANCELED), and
 *    signals irq_request without leaking or double-freeing when is_irq_enabled.
 * 2. __vk_libusb_hcd_submit_urb (and relink_urb) rejects any URB in
 *    VSF_LIBUSB_HCD_URB_STATE_TO_FREE with VSF_ERR_FAIL without adding it to
 *    __vk_libusb_hcd.urb_list or overwriting state. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#define __VSF_EDA_CLASS_INHERIT__

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.h"

static uint32_t __libusb_live_allocs = 0u;
static uint32_t __libusb_free_buf_cnt = 0u;
static uint32_t __libusb_complete_cnt = 0u;
static int16_t __libusb_last_status = 0;
static uint32_t __libusb_irq_req_send_cnt = 0u;
static uint32_t __libusb_sem_post_cnt = 0u;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }

void *__vsf_cbmc_libusb_malloc(uint_fast32_t size)
{
    void *p = malloc((size_t)size);
    if (p != NULL) {
        __libusb_live_allocs++;
    }
    return p;
}

void __vsf_cbmc_libusb_free(void *buffer)
{
    if (buffer != NULL) {
        __CPROVER_assert(__libusb_live_allocs > 0u, "no double-free or underflow");
        __libusb_live_allocs--;
        free(buffer);
    }
}

void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb)
{
    (void)urb;
    __libusb_free_buf_cnt++;
}

void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *urb)
{
    __libusb_complete_cnt++;
    __libusb_last_status = urb->status;
}

vk_usbh_dev_t *vk_usbh_new_device(
    vk_usbh_t *usbh, enum usb_device_speed_t speed, vk_usbh_dev_t *dev_parent, uint_fast8_t idx)
{
    (void)usbh; (void)speed; (void)dev_parent; (void)idx;
    return NULL;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh; (void)dev;
}

int_fast8_t vsf_ffz32(uint_fast32_t a)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((a & (1u << i)) == 0u) {
            return i;
        }
    }
    return -1;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_err_t __vsf_eda_init(vsf_eda_t *p, vsf_prio_t prio, vsf_eda_feature_t feat)
{
    (void)p; (void)prio; (void)feat;
    return VSF_ERR_NONE;
}
vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick) { (void)tick; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *p, uint_fast16_t cur, uint_fast16_t max)
{
    (void)p; (void)cur; (void)max;
    return VSF_ERR_NONE;
}
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *p, vsf_timeout_tick_t to)
{
    (void)p; (void)to;
    return VSF_ERR_NOT_READY;
}
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *p)
{
    (void)p;
    __libusb_sem_post_cnt++;
    return VSF_ERR_NONE;
}
vsf_err_t vsf_eda_post_evt(vsf_eda_t *p, vsf_evt_t e) { (void)p; (void)e; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *p, void *m) { (void)p; (void)m; return VSF_ERR_NONE; }
void *vsf_eda_get_cur_msg(void) { return NULL; }

void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *r) { (void)r; }
void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *r) { (void)r; }
void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *r) { (void)r; }
void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *r) { (void)r; __libusb_irq_req_send_cnt++; }
void __vsf_arch_irq_init(vsf_arch_irq_thread_t *t, char *n, vsf_arch_irq_entry_t e, vsf_arch_prio_t p)
{
    (void)t; (void)n; (void)e; (void)p;
}
void __vsf_arch_irq_fini(vsf_arch_irq_thread_t *t) { (void)t; }
void __vsf_arch_irq_start(vsf_arch_irq_thread_t *t) { (void)t; }
void __vsf_arch_irq_end(vsf_arch_irq_thread_t *t, bool f) { (void)t; (void)f; }
void __vsf_arch_irq_exit(vsf_arch_irq_thread_t *t) { (void)t; }
void __vsf_arch_irq_sleep(uint32_t ms) { (void)ms; }

#include "component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.c"

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __verify_free_urb_unqueued(vk_usbh_hcd_t *hcd)
{
    vk_usbh_hcd_urb_t *urb = vk_libusb_hcd_drv.alloc_urb(hcd);
    __CPROVER_assume(urb != NULL);
    __CPROVER_assert(__libusb_live_allocs == 1u, "alloc_urb allocates 1 URB");

    vk_libusb_hcd_urb_t *lurb = (vk_libusb_hcd_urb_t *)urb->priv;
    uint8_t st_sel = __nondet_u8();
    __CPROVER_assume(st_sel <= 2u);
    lurb->state = (st_sel == 0u) ? VSF_LIBUSB_HCD_URB_STATE_IDLE
                : ((st_sel == 1u) ? VSF_LIBUSB_HCD_URB_STATE_SUBMITTING
                                  : VSF_LIBUSB_HCD_URB_STATE_WAIT_TO_FREE);

    bool irq_en = (__nondet_u8() & 1u) != 0u;
    bool need_free = (__nondet_u8() & 1u) != 0u;
    lurb->is_irq_enabled = irq_en;
    urb->transfer_flags = need_free ? __URB_NEED_FREE : 0u;

    vk_libusb_hcd_drv.free_urb(hcd, urb);

    if (!irq_en) {
        if (need_free) {
            __CPROVER_assert(__libusb_free_buf_cnt == 1u, "!is_irq_enabled frees URB buffer");
            __CPROVER_assert(__libusb_live_allocs == 0u, "!is_irq_enabled frees unqueued URB");
        } else {
            __CPROVER_assert(__libusb_complete_cnt == 1u, "!is_irq_enabled completes non-free URB");
            __CPROVER_assert(__libusb_last_status == URB_CANCELED, "status set to URB_CANCELED");
            __vsf_cbmc_libusb_free(urb);
        }
    } else {
        __CPROVER_assert(lurb->state == VSF_LIBUSB_HCD_URB_STATE_TO_FREE,
                         "irq_enabled transitions to TO_FREE");
        __CPROVER_assert(__libusb_irq_req_send_cnt == 1u, "irq_enabled wakes irq_request");
        __CPROVER_assert(__libusb_live_allocs == 1u, "irq_enabled defers free until thread exits");
        __vsf_cbmc_libusb_free(urb);
    }
}

static void __verify_submit_rejects_to_free(vk_usbh_hcd_t *hcd)
{
    vk_usbh_hcd_urb_t *urb = vk_libusb_hcd_drv.alloc_urb(hcd);
    __CPROVER_assume(urb != NULL);
    vk_libusb_hcd_urb_t *lurb = (vk_libusb_hcd_urb_t *)urb->priv;

    bool is_to_free = (__nondet_u8() & 1u) != 0u;
    bool use_relink = (__nondet_u8() & 1u) != 0u;
    lurb->state = is_to_free ? VSF_LIBUSB_HCD_URB_STATE_TO_FREE : VSF_LIBUSB_HCD_URB_STATE_IDLE;
    vsf_dlist_init(&__vk_libusb_hcd.urb_list);

    vsf_err_t err = use_relink ? vk_libusb_hcd_drv.relink_urb(hcd, urb)
                               : vk_libusb_hcd_drv.submit_urb(hcd, urb);

    if (is_to_free) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "submit/relink rejects TO_FREE URB with FAIL");
        __CPROVER_assert(lurb->state == VSF_LIBUSB_HCD_URB_STATE_TO_FREE,
                         "rejected URB keeps TO_FREE state");
        __CPROVER_assert(vsf_dlist_is_empty(&__vk_libusb_hcd.urb_list),
                         "rejected TO_FREE URB not enqueued in urb_list");
        __CPROVER_assert(__libusb_sem_post_cnt == 0u, "rejected TO_FREE URB does not post sem");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "valid URB submit succeeds");
        __CPROVER_assert(lurb->state == VSF_LIBUSB_HCD_URB_STATE_QUEUED,
                         "valid URB enters QUEUED state");
        __CPROVER_assert(!vsf_dlist_is_empty(&__vk_libusb_hcd.urb_list),
                         "valid URB enqueued in urb_list");
        __CPROVER_assert(__libusb_sem_post_cnt == 1u, "valid URB posts sem");
    }
    __vsf_cbmc_libusb_free(urb);
}

int main(void)
{
    vk_libusb_hcd_param_t param = { .priority = vsf_arch_prio_0 };
    vk_usbh_hcd_t hcd = { .param = &param };
    __vk_libusb_hcd.hcd = &hcd;
    vsf_dlist_init(&__vk_libusb_hcd.urb_list);

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 1u);
    if (scenario == 0u) {
        __verify_free_urb_unqueued(&hcd);
    } else {
        __verify_submit_rejects_to_free(&hcd);
    }
    return 0;
}
