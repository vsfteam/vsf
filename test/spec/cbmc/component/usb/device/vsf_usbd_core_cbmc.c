/* @cbmc-json {"sources": ["source/component/usb/device/vsf_usbd.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-std=gnu11"], "unwind": 6, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/device/vsf_usbd.c:
 * 1. __vk_usbd_ep_send_imp write-buffer error propagation: failure leaves
 *    trans->cur/size intact, skips SetDataSize, and removes trans from list.
 * 2. SET_CONFIGURATION partial-init rollback: if interface k init fails,
 *    interfaces < k are rolled back via class_op->fini and is_inited cleared.
 * 3. vk_usbd_stdreq_data_stage error stall: ep_recv/ep_send failure stalls
 *    both EP0 OUT and EP0 IN and cleans up dev->trans_list. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_USBD_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"

static usb_dc_evthandler_t __usbd_cbmc_evthandler = NULL;
static void *__usbd_cbmc_param = NULL;
static usb_ctrlrequest_t __usbd_cbmc_setup;
static uint32_t __usbd_cbmc_stall_mask = 0u;
static uint8_t __usbd_cbmc_ep_feature = 0u;
static uint16_t __usbd_cbmc_ep_size = 64u;
static vsf_err_t __usbd_cbmc_write_ret = VSF_ERR_NONE;
static vsf_err_t __usbd_cbmc_enable_out_ret = VSF_ERR_NONE;
static vsf_err_t __usbd_cbmc_xfer_send_ret = VSF_ERR_NONE;
static vsf_err_t __usbd_cbmc_xfer_recv_ret = VSF_ERR_NONE;
static uint32_t __usbd_cbmc_write_cnt = 0u;
static uint32_t __usbd_cbmc_set_data_size_cnt = 0u;
static uint16_t __usbd_cbmc_last_data_size = 0u;
static uint32_t __usbd_cbmc_status_stage_cnt = 0u;

static uint8_t __ep_slot(uint_fast8_t ep)
{
    return (uint8_t)((ep & 0x0Fu) | ((ep & 0x80u) >> 3u));
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }

static vsf_err_t __dc_init(usb_dc_cfg_t *cfg)
{
    __usbd_cbmc_evthandler = cfg->evthandler;
    __usbd_cbmc_param = cfg->param;
    return VSF_ERR_NONE;
}
static void __dc_fini(void) {}
static void __dc_reset(usb_dc_cfg_t *cfg)
{
    __usbd_cbmc_evthandler = cfg->evthandler;
    __usbd_cbmc_param = cfg->param;
    __usbd_cbmc_stall_mask = 0u;
}
static void __dc_connect(void) {}
static void __dc_disconnect(void) {}
static void __dc_wakeup(bool set) { (void)set; }
static void __dc_set_address(uint_fast8_t addr) { (void)addr; }
static uint_fast8_t __dc_get_address(void) { return 0u; }
static uint_fast16_t __dc_get_frame_no(void) { return 0u; }
static uint_fast8_t __dc_get_mframe_no(void) { return 0u; }
static void __dc_get_setup(uint8_t *buffer)
{
    memcpy(buffer, &__usbd_cbmc_setup, sizeof(__usbd_cbmc_setup));
}
static void __dc_status_stage(bool is_in)
{
    (void)is_in;
    __usbd_cbmc_status_stage_cnt++;
}
static uint_fast8_t __dc_ep_get_feature(uint_fast8_t ep, uint_fast8_t feature)
{
    (void)ep;
    (void)feature;
    return __usbd_cbmc_ep_feature;
}
static vsf_err_t __dc_ep_add(uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size)
{
    (void)ep;
    (void)type;
    (void)size;
    return VSF_ERR_NONE;
}
static uint_fast16_t __dc_ep_get_size(uint_fast8_t ep)
{
    (void)ep;
    return __usbd_cbmc_ep_size;
}
static vsf_err_t __dc_ep_set_stall(uint_fast8_t ep)
{
    __usbd_cbmc_stall_mask |= (1u << __ep_slot(ep));
    return VSF_ERR_NONE;
}
static bool __dc_ep_is_stalled(uint_fast8_t ep)
{
    return (__usbd_cbmc_stall_mask & (1u << __ep_slot(ep))) != 0u;
}
static vsf_err_t __dc_ep_clear_stall(uint_fast8_t ep)
{
    __usbd_cbmc_stall_mask &= ~(1u << __ep_slot(ep));
    return VSF_ERR_NONE;
}
static uint_fast32_t __dc_ep_get_data_size(uint_fast8_t ep) { (void)ep; return 0u; }
static vsf_err_t __dc_ep_tx_read(uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    (void)ep;
    (void)buffer;
    (void)size;
    return VSF_ERR_NONE;
}
static vsf_err_t __dc_ep_tx_write(uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    (void)ep;
    (void)buffer;
    (void)size;
    __usbd_cbmc_write_cnt++;
    return __usbd_cbmc_write_ret;
}
static vsf_err_t __dc_ep_tx_set_size(uint_fast8_t ep, uint_fast16_t size)
{
    (void)ep;
    __usbd_cbmc_set_data_size_cnt++;
    __usbd_cbmc_last_data_size = (uint16_t)size;
    return VSF_ERR_NONE;
}
static vsf_err_t __dc_ep_tx_enable_out(uint_fast8_t ep)
{
    (void)ep;
    return __usbd_cbmc_enable_out_ret;
}
static vsf_err_t __dc_ep_xfer_send(uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size, bool zlp)
{
    (void)ep;
    (void)buffer;
    (void)size;
    (void)zlp;
    return __usbd_cbmc_xfer_send_ret;
}
static vsf_err_t __dc_ep_xfer_recv(uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size)
{
    (void)ep;
    (void)buffer;
    (void)size;
    return __usbd_cbmc_xfer_recv_ret;
}

static const i_usb_dc_t __usbd_cbmc_dc_drv = {
    .Init = __dc_init,
    .Fini = __dc_fini,
    .Reset = __dc_reset,
    .Connect = __dc_connect,
    .Disconnect = __dc_disconnect,
    .Wakeup = __dc_wakeup,
    .SetAddress = __dc_set_address,
    .GetAddress = __dc_get_address,
    .GetFrameNo = __dc_get_frame_no,
    .GetMicroFrameNo = __dc_get_mframe_no,
    .GetSetup = __dc_get_setup,
    .StatusStage = __dc_status_stage,
    .Ep = {
        .GetFeature = __dc_ep_get_feature,
        .Add = __dc_ep_add,
        .GetSize = __dc_ep_get_size,
        .SetStall = __dc_ep_set_stall,
        .IsStalled = __dc_ep_is_stalled,
        .ClearStall = __dc_ep_clear_stall,
        .GetDataSize = __dc_ep_get_data_size,
        .Transaction = {
            .ReadBuffer = __dc_ep_tx_read,
            .WriteBuffer = __dc_ep_tx_write,
            .SetDataSize = __dc_ep_tx_set_size,
            .EnableOut = __dc_ep_tx_enable_out,
        },
        .Transfer = {
            .Send = __dc_ep_xfer_send,
            .Recv = __dc_ep_xfer_recv,
        },
    },
};

typedef struct __ifs_tracker_t {
    uint32_t init_cnt;
    uint32_t fini_cnt;
    vsf_err_t init_ret;
} __ifs_tracker_t;

static vsf_err_t __tracker_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    __ifs_tracker_t *t = ifs->class_param;
    (void)dev;
    t->init_cnt++;
    return t->init_ret;
}

static vsf_err_t __tracker_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    __ifs_tracker_t *t = ifs->class_param;
    (void)dev;
    t->fini_cnt++;
    return VSF_ERR_NONE;
}

static const vk_usbd_class_op_t __tracker_class_op = {
    .init = __tracker_init,
    .fini = __tracker_fini,
};

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint16_t __nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint8_t __dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00u, 0x02u,
    0x00u, 0x00u, 0x00u, 64u,
    0x34u, 0x12u, 0x78u, 0x56u,
    0x00u, 0x01u, 0x00u, 0x00u, 0x00u, 1u,
};

static uint8_t __cfg_desc[USB_DT_CONFIG_SIZE + 3u * USB_DT_INTERFACE_SIZE] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DT_CONFIG_SIZE + 3u * USB_DT_INTERFACE_SIZE, 0u,
    3u, 1u, 0u, 0x80u, 50u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0u, 0u, 0u, 0xFFu, 0x00u, 0x00u, 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1u, 0u, 0u, 0xFFu, 0x00u, 0x00u, 0u,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 2u, 0u, 0u, 0xFFu, 0x00u, 0x00u, 0u,
};

static vk_usbd_desc_t __descs[2] = {
    VSF_USBD_DESC_DEVICE(__dev_desc, sizeof(__dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __cfg_desc, sizeof(__cfg_desc)),
};

static void __init_dev(vk_usbd_dev_t *dev, vk_usbd_cfg_t *cfg, vk_usbd_ifs_t *ifs, __ifs_tracker_t *tr)
{
    memset(tr, 0, 3u * sizeof(*tr));
    memset(ifs, 0, 3u * sizeof(*ifs));
    for (uint8_t i = 0u; i < 3u; i++) {
        ifs[i].class_op = &__tracker_class_op;
        ifs[i].class_param = &tr[i];
    }
    memset(cfg, 0, sizeof(*cfg));
    cfg->configuration_value = 1u;
    cfg->num_of_ifs = 3u;
    cfg->ifs = ifs;

    memset(dev, 0, sizeof(*dev));
    dev->speed = USB_DC_SPEED_FULL;
    dev->num_of_config = 1u;
    dev->config = cfg;
    dev->num_of_desc = 2u;
    dev->desc = __descs;
    dev->drv = &__usbd_cbmc_dc_drv;

    vk_usbd_init(dev);
    __usbd_cbmc_evthandler(__usbd_cbmc_param, USB_ON_RESET, 0u);
}

static void __verify_ep_send_write_err(vk_usbd_dev_t *dev)
{
    uint8_t buf[64] = { 0 };
    uint16_t sz = __nondet_u16();
    __CPROVER_assume((sz >= 1u) && (sz <= sizeof(buf)));
    uint8_t ep_sel = __nondet_u8();
    __CPROVER_assume(ep_sel <= 1u);
    __usbd_cbmc_ep_size = (ep_sel == 0u) ? 8u : 64u;
    __usbd_cbmc_ep_feature = 0u;

    bool inject_fail = (__nondet_u8() & 1u) != 0u;
    __usbd_cbmc_write_ret = inject_fail ? VSF_ERR_FAIL : VSF_ERR_NONE;

    vk_usbd_trans_t trans = {
        .ep = 0x81u,
        .use_as__vsf_mem_t = { .buffer = buf, .size = sz },
        .zlp = true,
    };

    vsf_err_t err = vk_usbd_ep_send(dev, &trans);
    __CPROVER_assert(__usbd_cbmc_write_cnt == 1u, "write_buffer invoked once");
    if (inject_fail) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "write_buffer failure propagated");
        __CPROVER_assert(__usbd_cbmc_set_data_size_cnt == 0u, "SetDataSize skipped on error");
        __CPROVER_assert(trans.cur == buf, "trans->cur preserved on error");
        __CPROVER_assert(trans.use_as__vsf_mem_t.size == sz, "trans->size preserved on error");
        __CPROVER_assert(trans.zlp, "trans->zlp preserved on error");
        __CPROVER_assert(dev->trans_list.head == NULL, "failed trans removed from trans_list");
    } else {
        uint16_t expected_pkg = (sz < __usbd_cbmc_ep_size) ? sz : __usbd_cbmc_ep_size;
        __CPROVER_assert(err == VSF_ERR_NONE, "send succeeds when write_buffer succeeds");
        __CPROVER_assert(__usbd_cbmc_set_data_size_cnt == 1u, "SetDataSize called on success");
        __CPROVER_assert(__usbd_cbmc_last_data_size == expected_pkg, "SetDataSize matches pkg_size");
        __CPROVER_assert(trans.cur == buf + expected_pkg, "trans->cur advances by pkg_size");
        __CPROVER_assert(trans.use_as__vsf_mem_t.size == (uint32_t)(sz - expected_pkg),
                         "trans->size decrements by pkg_size");
    }
}

static void __verify_set_cfg_rollback(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, __ifs_tracker_t *tr)
{
    uint8_t fail_idx = __nondet_u8();
    __CPROVER_assume(fail_idx <= 3u);
    for (uint8_t i = 0u; i < 3u; i++) {
        tr[i].init_ret = (i == fail_idx) ? VSF_ERR_FAIL : VSF_ERR_NONE;
    }

    __usbd_cbmc_setup = (usb_ctrlrequest_t){
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_SET_CONFIGURATION,
        .wValue = 1u,
        .wIndex = 0u,
        .wLength = 0u,
    };
    __usbd_cbmc_stall_mask = 0u;
    __usbd_cbmc_evthandler(__usbd_cbmc_param, USB_ON_SETUP, 0u);

    if (fail_idx < 3u) {
        __CPROVER_assert(__usbd_cbmc_stall_mask != 0u, "failed SET_CONFIGURATION stalls EP0");
        __CPROVER_assert(!dev->configured, "device remains unconfigured after rollback");
        for (uint8_t i = 0u; i < 3u; i++) {
            __CPROVER_assert(!ifs[i].is_inited, "no interface stays marked inited after rollback");
            if (i < fail_idx) {
                __CPROVER_assert(tr[i].init_cnt == 1u, "prior interface was initialized");
                __CPROVER_assert(tr[i].fini_cnt == 1u, "prior interface was rolled back via fini");
            } else if (i == fail_idx) {
                __CPROVER_assert(tr[i].init_cnt == 1u, "failing interface init was attempted");
                __CPROVER_assert(tr[i].fini_cnt == 0u, "failing interface not finalized");
            } else {
                __CPROVER_assert(tr[i].init_cnt == 0u, "subsequent interface not initialized");
                __CPROVER_assert(tr[i].fini_cnt == 0u, "subsequent interface not finalized");
            }
        }
    } else {
        __CPROVER_assert(__usbd_cbmc_stall_mask == 0u, "all-OK SET_CONFIGURATION succeeds");
        for (uint8_t i = 0u; i < 3u; i++) {
            __CPROVER_assert(ifs[i].is_inited, "all interfaces marked inited");
            __CPROVER_assert(tr[i].fini_cnt == 0u, "no rollback fini when all succeed");
        }
    }
}

static void __verify_ep0_data_stage_stall(vk_usbd_dev_t *dev)
{
    uint8_t payload[16] = { 0 };
    bool is_out = (__nondet_u8() & 1u) != 0u;
    bool use_xfer = (__nondet_u8() & 1u) != 0u;
    bool inject_fail = (__nondet_u8() & 1u) != 0u;

    __usbd_cbmc_ep_feature = use_xfer ? USB_DC_FEATURE_TRANSFER : 0u;
    __usbd_cbmc_write_ret = inject_fail ? VSF_ERR_FAIL : VSF_ERR_NONE;
    __usbd_cbmc_enable_out_ret = inject_fail ? VSF_ERR_FAIL : VSF_ERR_NONE;
    __usbd_cbmc_xfer_send_ret = inject_fail ? VSF_ERR_FAIL : VSF_ERR_NONE;
    __usbd_cbmc_xfer_recv_ret = inject_fail ? VSF_ERR_FAIL : VSF_ERR_NONE;
    __usbd_cbmc_stall_mask = 0u;

    dev->ctrl_handler.request = (usb_ctrlrequest_t){
        .bRequestType = (uint8_t)((is_out ? USB_DIR_OUT : USB_DIR_IN) | USB_TYPE_STANDARD | USB_RECIP_DEVICE),
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = 0u,
        .wIndex = 0u,
        .wLength = 8u,
    };
    dev->ctrl_handler.trans.use_as__vsf_mem_t.buffer = payload;
    dev->ctrl_handler.trans.use_as__vsf_mem_t.size = 8u;

    vk_usbd_stdreq_data_stage(dev);

    uint32_t both_ep0 = (1u << __ep_slot(0u | USB_DIR_OUT)) | (1u << __ep_slot(0u | USB_DIR_IN));
    if (inject_fail) {
        __CPROVER_assert((__usbd_cbmc_stall_mask & both_ep0) == both_ep0,
                         "data stage error stalls both EP0 OUT and EP0 IN");
        __CPROVER_assert(dev->trans_list.head == NULL, "failed EP0 trans removed from trans_list");
        __CPROVER_assert(__usbd_cbmc_status_stage_cnt == 0u, "status stage not invoked on error");
    } else {
        __CPROVER_assert(__usbd_cbmc_stall_mask == 0u, "successful data stage does not stall EP0");
    }
}

int main(void)
{
    vk_usbd_dev_t dev;
    vk_usbd_cfg_t cfg;
    vk_usbd_ifs_t ifs[3];
    __ifs_tracker_t tr[3];
    __init_dev(&dev, &cfg, ifs, tr);

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 2u);

    if (scenario == 0u) {
        __verify_ep_send_write_err(&dev);
    } else if (scenario == 1u) {
        __verify_set_cfg_rollback(&dev, ifs, tr);
    } else {
        __verify_ep0_data_stage_stall(&dev);
    }
    return 0;
}
