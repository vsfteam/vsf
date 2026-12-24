/* @acsl-json {"unit": "component_usbd_core", "description": "USBD core ep_send write_buffer err, set_cfg partial-init rollback, and ep0 data stage stall Plan-2 WP/RTE + revert-source mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/cfg"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/usbd_core_calls.acsl,test/spec/acsl/component/usb/device/usbd_core_contracts.acsl,test/spec/acsl/component/usb/device/usbd_core_loops.acsl", "-acsl-import-keep-unused-symbols", "-wp-rte", "-rte-no-pointer-call", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["acsl_usbd_cfg_init", "acsl_usbd_ifs_init", "acsl_usbd_ifs_fini", "acsl_usbd_class_get_desc", "acsl_usbd_class_req_prepare", "acsl_usbd_drv_ep_get_size", "acsl_usbd_drv_ep_transaction_write_buffer", "acsl_usbd_drv_ep_transaction_set_data_size", "acsl_usbd_drv_ep_set_stall", "vk_usbd_get_cur_cfg", "__vk_usbd_get_config", "__vk_usbd_cfg_fini", "__vk_usbd_ep_send_imp", "vk_usbd_stdreq_data_stage", "__vk_usbd_stdctrl_prepare"], "provers": "qed,alt-ergo,z3", "timeout": 5, "mutants": [{"name": "core_revert_write_buffer_err", "file": "source/component/usb/device/vsf_usbd.c", "old": "    vsf_err_t err = vk_usbd_drv_ep_transaction_write_buffer(ep, trans->cur, pkg_size);\n    if (VSF_ERR_NONE != err) {\n        return err;\n    }", "new": "    vk_usbd_drv_ep_transaction_write_buffer(ep, trans->cur, pkg_size);"}, {"name": "core_revert_set_cfg_rollback", "file": "source/component/usb/device/vsf_usbd.c", "old": "                    &&  (VSF_ERR_NONE != ifs->class_op->init(dev, ifs))) {\n                    __vk_usbd_cfg_fini(dev);\n                    return VSF_ERR_FAIL;\n                }", "new": "                    &&  (VSF_ERR_NONE != ifs->class_op->init(dev, ifs))) {\n                    return VSF_ERR_FAIL;\n                }"}, {"name": "core_revert_ep0_stall", "file": "source/component/usb/device/vsf_usbd.c", "old": "    if (VSF_ERR_NONE != err) {\n        vk_usbd_drv_ep_set_stall(0 | USB_DIR_OUT);\n        vk_usbd_drv_ep_set_stall(0 | USB_DIR_IN);\n    }", "new": "    (void)err;"}]} */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_CFG_RAW_MODE               DISABLED
#define VSF_USBD_CFG_AUTOSETUP              DISABLED
#define VSF_USBD_CFG_STREAM_EN              DISABLED
#define VSF_USBD_CFG_USE_EDA                DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL          none
#define VSF_USBD_CFG_TRACE                  DISABLED
#define VSF_USBD_CFG_TRACE_SETUP            DISABLED
#define VSF_USBD_CFG_TRACE_EVT              DISABLED
#define VSF_USBD_CFG_DRV_LV0_OO
#define VSF_USBD_CFG_DRV_LV0_OO_PREFIX      acsl_usbd_drv
#define VSF_USBD_CFG_DRV_LV0_OO_OBJ         acsl_usbd_drv_obj

#include "vsf_acsl_usb_cfg.h"
#define __VSF_USBD_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"

typedef struct acsl_usbd_drv_t {
    uint8_t dummy;
} acsl_usbd_drv_t;

static acsl_usbd_drv_t acsl_usbd_drv_obj;

static uint16_t acsl_usbd_ep_size = 64u;
static vsf_err_t acsl_usbd_write_buf_ret = VSF_ERR_NONE;
static vsf_err_t acsl_usbd_set_data_size_ret = VSF_ERR_NONE;
static vsf_err_t acsl_usbd_ep_send_ret = VSF_ERR_NONE;
static vsf_err_t acsl_usbd_ep_recv_ret = VSF_ERR_NONE;
static uint32_t acsl_usbd_write_buf_cnt = 0u;
static uint32_t acsl_usbd_set_data_size_cnt = 0u;
static uint_fast16_t acsl_usbd_last_data_size = 0u;
static uint32_t acsl_usbd_stall_out_cnt = 0u;
static uint32_t acsl_usbd_stall_in_cnt = 0u;
static uint8_t acsl_usbd_ifs_fail_idx = 1u;
static uint32_t acsl_usbd_ifs_init_cnt = 0u;
static uint32_t acsl_usbd_ifs_fini_cnt = 0u;
static vk_usbd_desc_t *acsl_usbd_desc_ret = NULL;

static vsf_err_t acsl_usbd_cfg_init(vk_usbd_dev_t *dev)
{
    (void)dev;
    return VSF_ERR_NONE;
}

static vsf_err_t acsl_usbd_ifs_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    uint32_t idx = acsl_usbd_ifs_init_cnt;
    acsl_usbd_ifs_init_cnt = idx + 1u;
    if (idx == (uint32_t)acsl_usbd_ifs_fail_idx) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t acsl_usbd_ifs_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    acsl_usbd_ifs_fini_cnt++;
    return VSF_ERR_NONE;
}

static vk_usbd_desc_t *acsl_usbd_class_get_desc(
    vk_usbd_dev_t *dev, uint_fast8_t type, uint_fast8_t index, uint_fast16_t langid)
{
    (void)dev;
    (void)type;
    (void)index;
    (void)langid;
    return acsl_usbd_desc_ret;
}

static vsf_err_t acsl_usbd_class_req_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    return VSF_ERR_NONE;
}

static vsf_err_t acsl_usbd_drv_init(acsl_usbd_drv_t *drv, usb_dc_cfg_t *cfg)
{
    (void)drv;
    (void)cfg;
    return VSF_ERR_NONE;
}

static void acsl_usbd_drv_fini(acsl_usbd_drv_t *drv) { (void)drv; }

static void acsl_usbd_drv_reset(acsl_usbd_drv_t *drv, usb_dc_cfg_t *cfg)
{
    (void)drv;
    (void)cfg;
}

static void acsl_usbd_drv_connect(acsl_usbd_drv_t *drv) { (void)drv; }
static void acsl_usbd_drv_disconnect(acsl_usbd_drv_t *drv) { (void)drv; }
static void acsl_usbd_drv_wakeup(acsl_usbd_drv_t *drv, bool set) { (void)drv; (void)set; }
static void acsl_usbd_drv_set_address(acsl_usbd_drv_t *drv, uint_fast8_t addr) { (void)drv; (void)addr; }
static void acsl_usbd_drv_get_setup(acsl_usbd_drv_t *drv, uint8_t *req) { (void)drv; (void)req; }
static void acsl_usbd_drv_status_stage(acsl_usbd_drv_t *drv, bool is_in) { (void)drv; (void)is_in; }

static vsf_err_t acsl_usbd_drv_ep_add(acsl_usbd_drv_t *drv, uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size)
{
    (void)drv; (void)ep; (void)type; (void)size;
    return VSF_ERR_NONE;
}

static uint_fast8_t acsl_usbd_drv_ep_get_feature(acsl_usbd_drv_t *drv, uint_fast8_t ep, uint_fast8_t feature)
{
    (void)drv; (void)ep; (void)feature;
    return 0u;
}

static uint_fast16_t acsl_usbd_drv_ep_get_size(acsl_usbd_drv_t *drv, uint_fast8_t ep)
{
    (void)drv; (void)ep;
    return acsl_usbd_ep_size;
}

static bool acsl_usbd_drv_ep_is_stalled(acsl_usbd_drv_t *drv, uint_fast8_t ep)
{
    (void)drv; (void)ep;
    return false;
}

static vsf_err_t acsl_usbd_drv_ep_set_stall(acsl_usbd_drv_t *drv, uint_fast8_t ep)
{
    (void)drv;
    if ((ep & USB_DIR_MASK) == USB_DIR_IN) {
        acsl_usbd_stall_in_cnt++;
    } else {
        acsl_usbd_stall_out_cnt++;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t acsl_usbd_drv_ep_clear_stall(acsl_usbd_drv_t *drv, uint_fast8_t ep)
{
    (void)drv; (void)ep;
    return VSF_ERR_NONE;
}

static uint_fast32_t acsl_usbd_drv_ep_get_data_size(acsl_usbd_drv_t *drv, uint_fast8_t ep)
{
    (void)drv; (void)ep;
    return 0u;
}

static vsf_err_t acsl_usbd_drv_ep_transaction_read_buffer(
    acsl_usbd_drv_t *drv, uint_fast8_t ep, uint8_t *buf, uint_fast16_t size)
{
    (void)drv; (void)ep; (void)buf; (void)size;
    return VSF_ERR_NONE;
}

static vsf_err_t acsl_usbd_drv_ep_transaction_write_buffer(
    acsl_usbd_drv_t *drv, uint_fast8_t ep, uint8_t *buf, uint_fast16_t size)
{
    (void)drv; (void)ep; (void)buf; (void)size;
    acsl_usbd_write_buf_cnt++;
    return acsl_usbd_write_buf_ret;
}

static vsf_err_t acsl_usbd_drv_ep_transaction_set_data_size(
    acsl_usbd_drv_t *drv, uint_fast8_t ep, uint_fast16_t size)
{
    (void)drv; (void)ep;
    acsl_usbd_set_data_size_cnt++;
    acsl_usbd_last_data_size = size;
    return acsl_usbd_set_data_size_ret;
}

static vsf_err_t acsl_usbd_drv_ep_transaction_enable_out(acsl_usbd_drv_t *drv, uint_fast8_t ep)
{
    (void)drv; (void)ep;
    return VSF_ERR_NONE;
}

static vsf_err_t acsl_usbd_drv_ep_transfer_send(
    acsl_usbd_drv_t *drv, uint_fast8_t ep, uint8_t *buf, uint_fast32_t size, bool zlp)
{
    (void)drv; (void)ep; (void)buf; (void)size; (void)zlp;
    return VSF_ERR_NONE;
}

static vsf_err_t acsl_usbd_drv_ep_transfer_recv(
    acsl_usbd_drv_t *drv, uint_fast8_t ep, uint8_t *buf, uint_fast32_t size)
{
    (void)drv; (void)ep; (void)buf; (void)size;
    return VSF_ERR_NONE;
}

static vk_usbd_cfg_t *acsl_usbd_cur_cfg = NULL;
static vk_usbd_ifs_t *acsl_usbd_ifs_arr = NULL;

#include "component/usb/device/vsf_usbd.c"

/* VSF_USBD_CFG_DRV_LV0_OO eliminates drv function pointers; indirect_call targets handle class callbacks */
