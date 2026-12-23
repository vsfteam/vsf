/* @cbmc-json {"name": "vsf_usbd_ifs_oob", "group": "component", "sources": ["source/component/usb/device/vsf_usbd.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-std=gnu11"], "unwind": 4, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/device/vsf_usbd.c:
 * proves USB_RECIP_INTERFACE standard request bounds checking:
 *   1) GET_STATUS / GET_INTERFACE / SET_INTERFACE with wIndex >= config->num_of_ifs
 *      (including wIndex >= 256 where uint_fast8_t truncation would wrap to < num_of_ifs,
 *      and num_of_ifs == 0 with config->ifs == NULL) returns VSF_ERR_FAIL and STALLs EP0
 *      BEFORE VSF_USB_ASSERT(config->ifs != NULL) and indexing config->ifs[ifs_idx].
 *   2) Valid in-bounds wIndex < config->num_of_ifs dispatches safely without OOB reads.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/vsf_usbd_drv_ifs.h"

uint16_t nondet_u16(void);
bool nondet_bool(void);

static const uint8_t __cbmc_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0200u, 0x00u, 0x00u, 0x00u, 64u, 0x1209u, 0x0001u, 0x0100u, 1u, 2u, 3u, 1u)
};

static const uint8_t __cbmc_cfg_desc[USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE] = {
    USB_DESC_CFG(USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE, 1u, 1u, 0u, USB_CONFIG_ATT_ONE, 50u)
    USB_DESC_IFS(0u, 0u, 0u, 0xFFu, 0x00u, 0x00u, 0u)
};

static vk_usbd_desc_t __cbmc_descs[] = {
    VSF_USBD_DESC_DEVICE(__cbmc_dev_desc, sizeof(__cbmc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __cbmc_cfg_desc, sizeof(__cbmc_cfg_desc)),
};

static struct {
    usb_dc_evthandler_t evthandler;
    void *param;
    struct usb_ctrlrequest_t setup;
    bool stalled_out;
    bool stalled_in;
    bool prep_called;
    bool proc_called;
} __cbmc_dcd;

static vsf_err_t __cbmc_dcd_init(usb_dc_cfg_t *cfg)
{
    __cbmc_dcd.evthandler = cfg->evthandler;
    __cbmc_dcd.param = cfg->param;
    return VSF_ERR_NONE;
}
static void __cbmc_dcd_fini(void) { }
static void __cbmc_dcd_reset(usb_dc_cfg_t *cfg)
{
    __cbmc_dcd.evthandler = cfg->evthandler;
    __cbmc_dcd.param = cfg->param;
}
static void __cbmc_dcd_connect(void) { }
static void __cbmc_dcd_disconnect(void) { }
static void __cbmc_dcd_wakeup(bool set) { (void)set; }
static void __cbmc_dcd_set_address(uint_fast8_t addr) { (void)addr; }
static uint_fast8_t __cbmc_dcd_get_address(void) { return 0u; }
static uint_fast16_t __cbmc_dcd_get_frame_number(void) { return 0u; }
static uint_fast8_t __cbmc_dcd_get_mframe_number(void) { return 0u; }
static void __cbmc_dcd_get_setup(uint8_t *buffer)
{
    memcpy(buffer, &__cbmc_dcd.setup, sizeof(__cbmc_dcd.setup));
}
static void __cbmc_dcd_status_stage(bool is_in) { (void)is_in; }
static uint_fast8_t __cbmc_dcd_ep_get_feature(uint_fast8_t ep, uint_fast8_t feature)
{
    (void)ep;
    (void)feature;
    return USB_DC_FEATURE_TRANSFER;
}
static vsf_err_t __cbmc_dcd_ep_add(uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size)
{
    (void)ep; (void)type; (void)size;
    return VSF_ERR_NONE;
}
static uint_fast16_t __cbmc_dcd_ep_get_size(uint_fast8_t ep) { (void)ep; return 64u; }
static vsf_err_t __cbmc_dcd_ep_set_stall(uint_fast8_t ep)
{
    if ((ep & USB_DIR_MASK) == USB_DIR_IN) {
        __cbmc_dcd.stalled_in = true;
    } else {
        __cbmc_dcd.stalled_out = true;
    }
    return VSF_ERR_NONE;
}
static bool __cbmc_dcd_ep_is_stalled(uint_fast8_t ep)
{
    return ((ep & USB_DIR_MASK) == USB_DIR_IN) ? __cbmc_dcd.stalled_in : __cbmc_dcd.stalled_out;
}
static vsf_err_t __cbmc_dcd_ep_clear_stall(uint_fast8_t ep)
{
    if ((ep & USB_DIR_MASK) == USB_DIR_IN) {
        __cbmc_dcd.stalled_in = false;
    } else {
        __cbmc_dcd.stalled_out = false;
    }
    return VSF_ERR_NONE;
}
static uint_fast32_t __cbmc_dcd_ep_get_data_size(uint_fast8_t ep) { (void)ep; return 0u; }
static vsf_err_t __cbmc_dcd_ep_transaction_read_buffer(uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    (void)ep; (void)buffer; (void)size;
    return VSF_ERR_NONE;
}
static vsf_err_t __cbmc_dcd_ep_transaction_enable_out(uint_fast8_t ep) { (void)ep; return VSF_ERR_NONE; }
static vsf_err_t __cbmc_dcd_ep_transaction_set_data_size(uint_fast8_t ep, uint_fast16_t size)
{
    (void)ep; (void)size;
    return VSF_ERR_NONE;
}
static vsf_err_t __cbmc_dcd_ep_transaction_write_buffer(uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    (void)ep; (void)buffer; (void)size;
    return VSF_ERR_NONE;
}
static vsf_err_t __cbmc_dcd_ep_transfer_recv(uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size)
{
    (void)ep; (void)buffer; (void)size;
    return VSF_ERR_NONE;
}
static vsf_err_t __cbmc_dcd_ep_transfer_send(uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size, bool zlp)
{
    (void)ep; (void)buffer; (void)size; (void)zlp;
    return VSF_ERR_NONE;
}
static void __cbmc_dcd_irq(void) { }

static const i_usb_dc_t __cbmc_usb_dcd = {
    .Init = __cbmc_dcd_init,
    .Fini = __cbmc_dcd_fini,
    .Reset = __cbmc_dcd_reset,
    .Connect = __cbmc_dcd_connect,
    .Disconnect = __cbmc_dcd_disconnect,
    .Wakeup = __cbmc_dcd_wakeup,
    .SetAddress = __cbmc_dcd_set_address,
    .GetAddress = __cbmc_dcd_get_address,
    .GetFrameNo = __cbmc_dcd_get_frame_number,
    .GetMicroFrameNo = __cbmc_dcd_get_mframe_number,
    .GetSetup = __cbmc_dcd_get_setup,
    .StatusStage = __cbmc_dcd_status_stage,
    .Ep = {
        .GetFeature = __cbmc_dcd_ep_get_feature,
        .Add = __cbmc_dcd_ep_add,
        .GetSize = __cbmc_dcd_ep_get_size,
        .SetStall = __cbmc_dcd_ep_set_stall,
        .IsStalled = __cbmc_dcd_ep_is_stalled,
        .ClearStall = __cbmc_dcd_ep_clear_stall,
        .GetDataSize = __cbmc_dcd_ep_get_data_size,
        .Transaction = {
            .ReadBuffer = __cbmc_dcd_ep_transaction_read_buffer,
            .EnableOut = __cbmc_dcd_ep_transaction_enable_out,
            .SetDataSize = __cbmc_dcd_ep_transaction_set_data_size,
            .WriteBuffer = __cbmc_dcd_ep_transaction_write_buffer,
        },
        .Transfer = {
            .Recv = __cbmc_dcd_ep_transfer_recv,
            .Send = __cbmc_dcd_ep_transfer_send,
        },
    },
    .Irq = __cbmc_dcd_irq,
};

static vsf_err_t __cbmc_cls_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    __cbmc_dcd.prep_called = true;
    return VSF_ERR_NONE;
}

static vsf_err_t __cbmc_cls_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    __cbmc_dcd.proc_called = true;
    return VSF_ERR_NONE;
}

static const vk_usbd_class_op_t __cbmc_cls_op = {
    .request_prepare = __cbmc_cls_prepare,
    .request_process = __cbmc_cls_process,
};

static void __verify_ifs_req(uint8_t bRequestType, uint8_t bRequest, uint16_t wValue, uint16_t wLength)
{
    vk_usbd_ifs_t ifs[1] = {
        { .class_op = &__cbmc_cls_op },
    };
    vk_usbd_cfg_t cfg[1] = {
        {
            .configuration_value = 1u,
            .num_of_ifs = 1u,
            .ifs = ifs,
        },
    };
    vk_usbd_dev_t dev = {
        .speed = USB_DC_SPEED_FULL,
        .num_of_config = 1u,
        .num_of_desc = dimof(__cbmc_descs),
        .desc = __cbmc_descs,
        .config = cfg,
        .drv = &__cbmc_usb_dcd,
    };

    memset(&__cbmc_dcd, 0, sizeof(__cbmc_dcd));
    vk_usbd_init(&dev);

    uint16_t wIndex = nondet_u16();
    __cbmc_dcd.setup = (struct usb_ctrlrequest_t){
        .bRequestType = bRequestType,
        .bRequest = bRequest,
        .wValue = wValue,
        .wIndex = wIndex,
        .wLength = wLength,
    };

    __cbmc_dcd.evthandler(__cbmc_dcd.param, USB_ON_SETUP, 0u);
    if (wIndex >= 1u) {
        __CPROVER_assert(__cbmc_dcd.stalled_in && __cbmc_dcd.stalled_out,
                         "OOB wIndex must STALL EP0");
        __CPROVER_assert(!__cbmc_dcd.prep_called,
                         "OOB wIndex must not call request_prepare");
    }

    __cbmc_dcd.proc_called = false;
    __cbmc_dcd.evthandler(__cbmc_dcd.param, USB_ON_STATUS, 0u);
    if (wIndex >= 1u) {
        __CPROVER_assert(!__cbmc_dcd.proc_called,
                         "OOB wIndex must not call request_process");
    }
}

static const uint8_t __cbmc_cfg0_desc[USB_DT_CONFIG_SIZE] = {
    USB_DESC_CFG(USB_DT_CONFIG_SIZE, 0u, 1u, 0u, USB_CONFIG_ATT_ONE, 50u)
};

static vk_usbd_desc_t __cbmc_descs0[] = {
    VSF_USBD_DESC_DEVICE(__cbmc_dev_desc, sizeof(__cbmc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __cbmc_cfg0_desc, sizeof(__cbmc_cfg0_desc)),
};

static void __verify_zero_ifs(void)
{
    vk_usbd_cfg_t cfg[1] = {
        {
            .configuration_value = 1u,
            .num_of_ifs = 0u,
            .ifs = NULL,
        },
    };
    vk_usbd_dev_t dev = {
        .speed = USB_DC_SPEED_FULL,
        .num_of_config = 1u,
        .num_of_desc = dimof(__cbmc_descs0),
        .desc = __cbmc_descs0,
        .config = cfg,
        .drv = &__cbmc_usb_dcd,
    };

    memset(&__cbmc_dcd, 0, sizeof(__cbmc_dcd));
    vk_usbd_init(&dev);

    __cbmc_dcd.setup = (struct usb_ctrlrequest_t){
        .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE,
        .bRequest = USB_REQ_GET_INTERFACE,
        .wValue = 0u,
        .wIndex = nondet_u16(),
        .wLength = 1u,
    };

    __cbmc_dcd.evthandler(__cbmc_dcd.param, USB_ON_SETUP, 0u);
    __CPROVER_assert(__cbmc_dcd.stalled_in && __cbmc_dcd.stalled_out,
                     "num_of_ifs == 0 must STALL EP0 before VSF_USB_ASSERT(config->ifs != NULL)");
    __cbmc_dcd.evthandler(__cbmc_dcd.param, USB_ON_STATUS, 0u);
}

int main(void)
{
    __verify_ifs_req(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_GET_STATUS, 0u, 2u);
    __verify_ifs_req(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_GET_INTERFACE, 0u, 1u);
    __verify_ifs_req(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 0u, 0u);
    __verify_zero_ifs();
    return 0;
}
