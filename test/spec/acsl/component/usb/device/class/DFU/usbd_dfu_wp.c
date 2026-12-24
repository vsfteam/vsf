/* @acsl-json {"unit": "component_usbd_dfu", "description": "USBD DFU init, DNLOAD wLength bounds, request_prepare/process, and downloaded WP/RTE + revert mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/cfg"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/class/DFU/usbd_dfu_contracts.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["__vk_usbd_dfu_reset_transfer", "__vk_usbd_dfu_stall", "__vk_usbd_dfu_is_status_legal_state", "__vk_usbd_dfu_is_abort_legal_state", "__vk_usbd_dfu_is_dnload_valid", "vsf_usbd_dfu_download", "vk_usbd_dfu_downloaded", "__vk_usbd_dfu_init", "__vk_usbd_dfu_request_prepare", "__vk_usbd_dfu_request_process"], "provers": "qed,alt-ergo,z3", "timeout": 5, "mutants": [{"name": "dfu_prepare_revert_wlength", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "old": "    if ((request->wValue != dfu->block_idx) || (request->wLength > dfu->transfer_size)) {", "new": "    if (request->wValue != dfu->block_idx) {"}, {"name": "dfu_allow_zero_dnload_idle", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "old": "    return DFU_dfuDNLOAD_IDLE == dfu->status.bState;", "new": "    return (DFU_dfuIDLE == dfu->status.bState) || (DFU_dfuDNLOAD_IDLE == dfu->status.bState);"}, {"name": "dfu_allow_clrstatus_any_state", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "old": "    case USB_DFUREQ_CLRSTATUS:\n        if (DFU_dfuERROR == dfu->status.bState) {\n            result = VSF_ERR_NONE;\n        }\n        break;", "new": "    case USB_DFUREQ_CLRSTATUS:\n        result = VSF_ERR_NONE;\n        break;"}, {"name": "dfu_stall_no_error", "file": "source/component/usb/device/class/DFU/vsf_usbd_DFU.c", "old": "    if (dfu->status.bState >= DFU_dfuIDLE) {\n        dfu->status.bState = DFU_dfuERROR;", "new": "    if (0 && (dfu->status.bState >= DFU_dfuIDLE)) {\n        dfu->status.bState = DFU_dfuERROR;"}]} */
#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_CFG_RAW_MODE               DISABLED
#define VSF_USBD_CFG_AUTOSETUP              ENABLED
#define VSF_USBD_CFG_STREAM_EN              DISABLED
#define VSF_USBD_CFG_USE_EDA                DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL          none
#define VSF_USBD_CFG_TRACE                  DISABLED
#define VSF_USBD_CFG_TRACE_SETUP            DISABLED
#define VSF_USBD_CFG_TRACE_EVT              DISABLED
#define VSF_USBD_USE_DFU                    ENABLED

#include "vsf_acsl_usb_cfg.h"
#include "component/usb/device/class/DFU/vsf_usbd_DFU.c"
