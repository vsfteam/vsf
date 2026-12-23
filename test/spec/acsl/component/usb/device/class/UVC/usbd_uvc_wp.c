/* @acsl-json {"unit": "component_usbd_uvc", "description": "USBD UVC vs_init/fini lifecycle, send_packet guards, <=4B inline control buffer, and unknown GET rejection", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/cfg"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/class/UVC/usbd_uvc_contracts.acsl,test/spec/acsl/component/usb/device/class/UVC/usbd_uvc_loops.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["vsf_eda_get_cur", "vk_usbd_ep_send", "acsl_uvc_has_fini_ops", "vk_usbd_uvc_send_packet", "__vk_usbd_uvc_vc_class_init", "__vk_usbd_uvc_vs_class_init", "__vk_usbd_uvc_class_fini", "__vk_usbd_uvc_get_control", "__vk_usbd_uvc_get_value", "__vk_usbd_uvc_request_prepare"], "provers": "qed,alt-ergo,z3", "timeout": 3, "mutants": [{"name": "uvc_revert_fini_ops", "file": "source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "old": "const vk_usbd_class_op_t vk_usbd_uvc_control_class = {\n    .request_prepare =      __vk_usbd_uvc_request_prepare,\n    .request_process =      __vk_usbd_uvc_request_process,\n    .init =                 __vk_usbd_uvc_vc_class_init,\n    .fini =                 __vk_usbd_uvc_class_fini,\n};", "new": "const vk_usbd_class_op_t vk_usbd_uvc_control_class = {\n    .request_prepare =      __vk_usbd_uvc_request_prepare,\n    .request_process =      __vk_usbd_uvc_request_process,\n    .init =                 __vk_usbd_uvc_vc_class_init,\n};"}, {"name": "uvc_revert_send_packet_guards", "file": "source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "old": "    if (uvc->dev == NULL) {\n        return VSF_ERR_NOT_READY;\n    }\n    if (trans->use_as__vsf_mem_t.size != 0) {\n        return VSF_ERR_BUSY;\n    }", "new": ""}, {"name": "uvc_revert_send_err_wedge", "file": "source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "old": "    vsf_err_t err = vk_usbd_ep_send(uvc->dev, trans);\n    if (err != VSF_ERR_NONE) {\n        trans->use_as__vsf_mem_t.size = 0;\n    }\n    return err;", "new": "    return vk_usbd_ep_send(uvc->dev, trans);"}, {"name": "uvc_revert_vs_init_fini", "file": "source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "old": "    uvc->trans_in.use_as__vsf_mem_t.size = 0;\n    uvc->dev = NULL;\n    uvc->ifs = NULL;", "new": ""}, {"name": "uvc_revert_size4_le", "file": "source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "old": "                size = cinfo->size;\n                buffer = size <= 4 ? &control->cur.uval8 : control->cur.buffer;", "new": "                size = cinfo->size;\n                buffer = size < 4 ? &control->cur.uval8 : control->cur.buffer;"}, {"name": "uvc_revert_unknown_get_default", "file": "source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "old": "                    case USB_UVC_REQ_RES:\n                    case USB_UVC_REQ_INFO:\n                    default:\n                        return VSF_ERR_FAIL;", "new": "                    case USB_UVC_REQ_RES:\n                    case USB_UVC_REQ_INFO:\n                        return VSF_ERR_FAIL;"}]} */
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
#define VSF_USBD_USE_UVC                    ENABLED
#define VSF_USBD_UVC_CFG_TRACE_EN           DISABLED
#define VSF_USE_VIDEO                       ENABLED
#define VSF_USE_KERNEL                      ENABLED
#define VSF_OS_CFG_PRIORITY_NUM             1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE         ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC         ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE    DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE  DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER    ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD       DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE  ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_TRACE                DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE        DISABLED
#define VSF_KERNEL_OPT_AVOID_UNNECESSARY_YIELD_EVT DISABLED
#define VSF_OS_CFG_EVTQ_BITSIZE             3

#include "vsf_acsl_usb_cfg.h"
#include "component/usb/device/class/UVC/vsf_usbd_UVC.c"

static vsf_eda_t acsl_uvc_dummy_eda;
static vsf_err_t acsl_uvc_ep_send_ret = VSF_ERR_NONE;
static uint32_t acsl_uvc_ep_send_cnt = 0u;

vsf_eda_t *vsf_eda_get_cur(void)
{
    return &acsl_uvc_dummy_eda;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    acsl_uvc_ep_send_cnt++;
    return acsl_uvc_ep_send_ret;
}

int acsl_uvc_has_fini_ops(void)
{
    return ((vk_usbd_uvc_control_class.fini == __vk_usbd_uvc_class_fini) &&
            (vk_usbd_uvc_stream_class.fini == __vk_usbd_uvc_class_fini)) ? 1 : 0;
}
