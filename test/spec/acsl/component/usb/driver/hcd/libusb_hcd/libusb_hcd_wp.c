/* @acsl-json {"unit": "component_libusb_hcd", "description": "libusb HCD free_urb immediate reclamation when !is_irq_enabled and submit/relink TO_FREE rejection Plan-2 WP/RTE + revert-source mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/cfg", "-Itest/spec/acsl/component/usb/driver/hcd/libusb_hcd"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/driver/hcd/libusb_hcd/libusb_hcd_contracts.acsl", "-acsl-import-keep-unused-symbols", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["__vsf_arch_irq_request_send", "vk_usbh_hcd_urb_free_buffer", "acsl_libusb_free", "vk_usbh_hcd_urb_complete", "__vsf_dlist_add_to_tail_imp", "vsf_eda_sync_increase", "__vk_libusb_hcd_free_urb_do", "__vk_libusb_hcd_free_urb", "__vk_libusb_hcd_submit_urb", "__vk_libusb_hcd_relink_urb", "acsl_libusb_has_ops"], "provers": "qed,alt-ergo,z3", "timeout": 5, "mutants": [{"name": "libusb_revert_free_urb_do", "file": "source/component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.c", "old": "        vsf_unprotect_int(orig);\n\n        __vk_libusb_hcd_free_urb_do(urb);", "new": "        vsf_unprotect_int(orig);"}, {"name": "libusb_revert_submit_to_free_guard", "file": "source/component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.c", "old": "    vsf_protect_t orig = vsf_protect_sched();\n        if (VSF_LIBUSB_HCD_URB_STATE_TO_FREE == libusb_urb->state) {\n            vsf_unprotect_sched(orig);\n            return VSF_ERR_FAIL;\n        }", "new": "    vsf_protect_t orig = vsf_protect_sched();"}]} */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __LINUX__                       1
#define VSF_HAL_USE_USBD                DISABLED
#define VSF_HAL_USE_USBH                ENABLED
#define VSF_USE_USB_HOST                ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB    DISABLED
#define VSF_USBH_USE_HUB                DISABLED
#define VSF_USBH_USE_HCD_LIBUSB         ENABLED
#define VSF_LIBUSB_HCD_CFG_DEV_NUM      1
#define VSF_LIBUSB_HCD_DEV0_VID         0x1234
#define VSF_LIBUSB_HCD_DEV0_PID         0x5678
#define VSF_LIBUSB_CFG_INSTALL_DRIVER   DISABLED
#define VSF_LIBUSB_HCD_CFG_TRACE_URB_EN DISABLED
#define VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN DISABLED
#define VSF_LIBUSB_CFG_INCLUDE          "vsf_acsl_libusb.h"

#define VSF_USE_KERNEL                              ENABLED
#define VSF_OS_CFG_PRIORITY_NUM                     1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                    DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE          DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD               DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_TRACE                        DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT  DISABLED
#define VSF_OS_CFG_EVTQ_BITSIZE                     3

typedef struct vsf_arch_irq_thread_t {
    int dummy;
} vsf_arch_irq_thread_t;

typedef struct vsf_arch_irq_request_t {
    int dummy;
} vsf_arch_irq_request_t;

typedef void (*vsf_arch_irq_entry_t)(void *);

#include "vsf_acsl_usb_cfg.h"
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#define __VSF_EDA_CLASS_INHERIT__

extern void *acsl_libusb_malloc(uint_fast32_t size);
extern void acsl_libusb_free(void *buffer);
#define vsf_usbh_malloc                 acsl_libusb_malloc
#define vsf_usbh_free                   acsl_libusb_free

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.h"

static uint32_t acsl_libusb_irq_send_cnt = 0u;
static uint32_t acsl_libusb_sem_post_cnt = 0u;
static uint32_t acsl_libusb_free_buf_cnt = 0u;
static uint32_t acsl_libusb_free_urb_mem_cnt = 0u;
static uint32_t acsl_libusb_complete_cnt = 0u;
static uint32_t acsl_libusb_dlist_add_cnt = 0u;

void *acsl_libusb_malloc(uint_fast32_t size)
{
    (void)size;
    return NULL;
}

void acsl_libusb_free(void *buffer)
{
    (void)buffer;
    acsl_libusb_free_urb_mem_cnt++;
}

void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb)
{
    (void)urb;
    acsl_libusb_free_buf_cnt++;
}

void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *urb)
{
    (void)urb;
    acsl_libusb_complete_cnt++;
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
    (void)a;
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
    acsl_libusb_sem_post_cnt++;
    return VSF_ERR_NONE;
}
vsf_err_t vsf_eda_post_evt(vsf_eda_t *p, vsf_evt_t e) { (void)p; (void)e; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *p, void *m) { (void)p; (void)m; return VSF_ERR_NONE; }
void *vsf_eda_get_cur_msg(void) { return NULL; }

void __vsf_dlist_add_to_tail_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node)
{
    (void)this_ptr;
    (void)node;
    acsl_libusb_dlist_add_cnt++;
}

void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *r) { (void)r; }
void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *r) { (void)r; }
void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *r) { (void)r; }
void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *r)
{
    (void)r;
    acsl_libusb_irq_send_cnt++;
}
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

static vk_libusb_hcd_urb_t *acsl_libusb_lurb = NULL;

bool acsl_libusb_has_ops(void)
{
    return (vk_libusb_hcd_drv.free_urb == __vk_libusb_hcd_free_urb)
        && (vk_libusb_hcd_drv.submit_urb == __vk_libusb_hcd_submit_urb)
        && (vk_libusb_hcd_drv.relink_urb == __vk_libusb_hcd_relink_urb);
}
