/* @acsl-json {"unit": "component_usbd_msc", "description": "USBD MSC init, fini stream/EDA cleanup, request_prepare, and scsi_config Plan-2 WP/RTE + revert-source mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/cfg"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/class/MSC/usbd_msc_contracts.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["vsf_stream_disconnect_tx", "vsf_stream_disconnect_rx", "vsf_eda_fini", "acsl_msc_has_fini_op", "__vk_usbd_msc_fini", "__vk_usbd_msc_request_prepare"], "provers": "qed,alt-ergo,z3", "timeout": 3, "mutants": [{"name": "msc_revert_fini_registration", "file": "source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "old": "const vk_usbd_class_op_t vk_usbd_msc = {\n    .request_prepare = __vk_usbd_msc_request_prepare,\n    .init = __vk_usbd_msc_init,\n    .fini = __vk_usbd_msc_fini,\n};", "new": "const vk_usbd_class_op_t vk_usbd_msc = {\n    .request_prepare = __vk_usbd_msc_request_prepare,\n    .init = __vk_usbd_msc_init,\n};"}, {"name": "msc_revert_fini_stream_eda", "file": "source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "old": "    if (msc->stream != NULL) {\n        vsf_stream_disconnect_tx(msc->stream);\n        vsf_stream_disconnect_rx(msc->stream);\n    }\n    vsf_eda_fini(&msc->eda);", "new": ""}, {"name": "msc_revert_fini_state_clear", "file": "source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "old": "    msc->dev = NULL;\n    msc->is_stream = false;\n    msc->is_scsi_done = false;\n    msc->is_data_done = false;", "new": ""}]} */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_CFG_RAW_MODE               DISABLED
#define VSF_USBD_CFG_AUTOSETUP              ENABLED
#define VSF_USBD_CFG_STREAM_EN              ENABLED
#define VSF_USBD_CFG_USE_EDA                DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL          none
#define VSF_USBD_CFG_TRACE                  DISABLED
#define VSF_USBD_CFG_TRACE_SETUP            DISABLED
#define VSF_USBD_CFG_TRACE_EVT              DISABLED
#define VSF_USE_SIMPLE_STREAM               ENABLED
#define VSF_USBD_USE_MSC                    ENABLED
#define VSF_USE_SCSI                        ENABLED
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
#include "service/vsf_service.h"
#include "component/usb/device/class/MSC/vsf_usbd_MSC.c"

static uint32_t acsl_msc_tx_disconn_cnt = 0u;
static uint32_t acsl_msc_rx_disconn_cnt = 0u;
static uint32_t acsl_msc_eda_fini_cnt = 0u;
static vsf_stream_t *acsl_msc_last_tx_stream = NULL;
static vsf_stream_t *acsl_msc_last_rx_stream = NULL;
static vsf_eda_t *acsl_msc_last_eda_fini = NULL;
static vsf_eda_t *acsl_msc_last_eda_init = NULL;

void vsf_stream_disconnect_tx(vsf_stream_t *stream)
{
    acsl_msc_last_tx_stream = stream;
    acsl_msc_tx_disconn_cnt++;
}

void vsf_stream_disconnect_rx(vsf_stream_t *stream)
{
    acsl_msc_last_rx_stream = stream;
    acsl_msc_rx_disconn_cnt++;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    acsl_msc_last_eda_init = pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    acsl_msc_last_eda_fini = pthis;
    acsl_msc_eda_fini_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    (void)pthis;
    (void)evt;
    return VSF_ERR_NONE;
}

uintptr_t vsf_eda_get_return_value(void) { return 0; }
vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans) { (void)dev; (void)trans; return VSF_ERR_NONE; }
vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans) { (void)dev; (void)trans; return VSF_ERR_NONE; }
vsf_err_t vk_usbd_ep_stall(vk_usbd_dev_t *dev, uint_fast8_t ep) { (void)dev; (void)ep; return VSF_ERR_NONE; }
vsf_err_t vk_usbd_ep_send_stream(vk_usbd_ep_stream_t *ep_stream, uint_fast32_t size)
{
    (void)ep_stream;
    (void)size;
    return VSF_ERR_NONE;
}
vsf_err_t vk_usbd_ep_recv_stream(vk_usbd_ep_stream_t *ep_stream, uint_fast32_t size)
{
    (void)ep_stream;
    (void)size;
    return VSF_ERR_NONE;
}
vsf_err_t vk_scsi_init(vk_scsi_t *scsi) { (void)scsi; return VSF_ERR_NONE; }
bool vk_scsi_prepare_buffer(vk_scsi_t *scsi, uint8_t *cbd, vsf_mem_t *mem)
{
    (void)scsi;
    (void)cbd;
    (void)mem;
    return false;
}
vsf_err_t vk_scsi_execute(vk_scsi_t *scsi, uint8_t *cbd, vsf_mem_t *mem)
{
    (void)scsi;
    (void)cbd;
    (void)mem;
    return VSF_ERR_NONE;
}
vsf_err_t vk_scsi_execute_stream(vk_scsi_t *scsi, uint8_t *cbd, vsf_stream_t *stream)
{
    (void)scsi;
    (void)cbd;
    (void)stream;
    return VSF_ERR_NONE;
}

int acsl_msc_has_fini_op(void)
{
    return (vk_usbd_msc.fini == __vk_usbd_msc_fini) ? 1 : 0;
}
