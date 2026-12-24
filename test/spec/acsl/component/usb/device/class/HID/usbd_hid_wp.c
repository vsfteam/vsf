/* @acsl-json {"unit": "component_usbd_hid", "description": "USBD HID ep_send failure preserve & out_rearm_pending tracking/retry Plan-2 WP/RTE + revert-source mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/cfg"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/class/HID/usbd_hid_contracts.acsl,test/spec/acsl/component/usb/device/class/HID/usbd_hid_loops.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["vsf_systimer_ms_to_tick", "vsf_teda_set_timer", "vsf_eda_post_evt", "vsf_eda_fini", "vk_usbd_ep_send", "vk_usbd_ep_recv", "vk_usbd_hid_in_report_can_update", "vk_usbd_hid_in_report_changed", "vk_usbd_hid_out_report_processed", "__vk_usbd_hid_fini", "__vk_usbd_hid_evthandler"], "provers": "qed,alt-ergo,z3", "timeout": 5, "mutants": [{"name": "hid_revert_out_rearm_processed", "file": "source/component/usb/device/class/HID/vsf_usbd_HID.c", "old": "        hid->out_rearm_pending = (VSF_ERR_NONE != vk_usbd_ep_recv(hid->dev, trans));", "new": "        vk_usbd_ep_recv(hid->dev, trans);"}, {"name": "hid_revert_init_out_rearm", "file": "source/component/usb/device/class/HID/vsf_usbd_HID.c", "old": "            hid->out_rearm_pending = (VSF_ERR_NONE != vk_usbd_ep_recv(dev, trans));", "new": "            vk_usbd_ep_recv(dev, trans);"}, {"name": "hid_revert_timer_out_rearm", "file": "source/component/usb/device/class/HID/vsf_usbd_HID.c", "old": "        if (hid->out_rearm_pending && (hid->ep_out != 0)) {\n            trans = &hid->transact_out;\n            trans->size = hid->rx_buffer.size;\n            if (VSF_ERR_NONE == vk_usbd_ep_recv(dev, trans)) {\n                hid->out_rearm_pending = false;\n            }\n        }", "new": ""}, {"name": "hid_revert_in_send_preserve", "file": "source/component/usb/device/class/HID/vsf_usbd_HID.c", "old": "                if (VSF_ERR_NONE == vk_usbd_ep_send(dev, trans)) {\n                    hid->cur_in_id = report->id;\n                    report->changed = false;\n                    report->idle_cnt = 0;\n                    hid->cur_report++;\n                    hid->busy = true;\n                }", "new": "                vk_usbd_ep_send(dev, trans);\n                hid->cur_in_id = report->id;\n                report->changed = false;\n                report->idle_cnt = 0;\n                hid->cur_report++;\n                hid->busy = true;"}]} */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_CFG_RAW_MODE               DISABLED
#define VSF_USBD_CFG_AUTOSETUP              ENABLED
#define VSF_USBD_CFG_STREAM_EN              DISABLED
#define VSF_USBD_CFG_USE_EDA                DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL          none
#define VSF_USBD_CFG_TRACE                  DISABLED
#define VSF_USBD_CFG_TRACE_SETUP            DISABLED
#define VSF_USBD_CFG_TRACE_EVT              DISABLED
#define VSF_USBD_USE_HID                    ENABLED
#define VSF_USBD_CFG_EDA_PRIORITY           vsf_prio_0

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

#include "vsf_acsl_usb_cfg.h"
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_HID_CLASS_IMPLEMENT
#include "kernel/vsf_kernel.h"
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/HID/vsf_usbd_HID.h"

vk_usbd_hid_t *acsl_hid_ctx = NULL;
vk_usbd_hid_report_t *acsl_hid_reports = NULL;
static vk_usbd_hid_t *acsl_hid_from_eda(vsf_eda_t *eda)
{
    (void)eda;
    return acsl_hid_ctx;
}

#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member) acsl_hid_from_eda((__ptr))

#include "component/usb/device/class/HID/vsf_usbd_HID.c"

static vsf_err_t acsl_hid_ep_send_ret = VSF_ERR_NONE;
static vsf_err_t acsl_hid_ep_recv_ret = VSF_ERR_NONE;
static uint32_t acsl_hid_ep_send_cnt = 0u;
static uint32_t acsl_hid_ep_recv_cnt = 0u;
static uint32_t acsl_hid_timer_set_cnt = 0u;
static uint32_t acsl_hid_evt_post_cnt = 0u;
static vsf_evt_t acsl_hid_last_evt = 0;

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)pthis;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    acsl_hid_timer_set_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *pthis, vsf_systimer_tick_t tick)
{
    (void)pthis;
    (void)tick;
    acsl_hid_timer_set_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    (void)pthis;
    acsl_hid_last_evt = evt;
    acsl_hid_evt_post_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *pthis, void *msg)
{
    (void)pthis;
    (void)msg;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return NULL;
}

vk_usbd_ifs_t *vk_usbd_get_ifs(vk_usbd_dev_t *dev, uint_fast8_t ifs_no)
{
    (void)dev;
    (void)ifs_no;
    return NULL;
}

vk_usbd_desc_t *vk_usbd_get_descriptor(
    vk_usbd_desc_t *desc, uint_fast8_t desc_num, uint_fast8_t type, uint_fast8_t index, uint_fast16_t lanid)
{
    (void)desc;
    (void)desc_num;
    (void)type;
    (void)index;
    (void)lanid;
    return NULL;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    acsl_hid_ep_send_cnt++;
    return acsl_hid_ep_send_ret;
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    acsl_hid_ep_recv_cnt++;
    return acsl_hid_ep_recv_ret;
}

/* acsl_hid_ctx holds the enclosing vk_usbd_hid_t for vsf_container_of in Typed+cast */
