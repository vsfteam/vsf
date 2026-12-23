/* @cbmc-json {"name": "vsf_usbd_msos20", "group": "component", "sources": ["source/component/usb/device/extension/winusb/vsf_usbd_winusb.c", "source/component/usb/device/vsf_usbd.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-std=gnu11"], "unwind": 4, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/device/extension/winusb/vsf_usbd_winusb.c & vsf_usbd.c:
 * proves Microsoft OS 2.0 / WinUSB BOS + Vendor control request handling:
 *   1) vk_usbd_msos20_prepare_request wLength clamping & 0-OOB reads
 *   2) STALL (VSF_ERR_FAIL / EP0 stall) on invalid wIndex != 0x0007, invalid
 *      bmRequestType, non-matching bMS_VendorCode, non-zero wValue, or NULL args
 *   3) End-to-end USB_ON_SETUP dispatch on vk_usbd_dev_t for GET_DESCRIPTOR(BOS)
 *      and Vendor MS OS 2.0 Descriptor Set requests (clamped transfer + ZLP + STALL).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/vsf_usbd_drv_ifs.h"

#define CBMC_MSOS20_VENDOR_CODE 0x20u
#define CBMC_BOS_BUF_SIZE       (USB_DT_BOS_SIZE + USB_BOS_CAP_WINUSB_LEN)
#define CBMC_MSOS20_BUF_SIZE    USB_MSOS20_WINUSB_GUID_DESC_LEN

uint8_t nondet_u8(void);
uint16_t nondet_u16(void);
bool nondet_bool(void);

static const uint8_t __cbmc_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0210u, USB_CLASS_VENDOR_SPEC, 0x00u, 0x00u, 64u, 0x1209u, 0x0005u, 0x0100u, 1u, 2u, 3u, 1u)
};

static const uint8_t __cbmc_cfg_desc[USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE] = {
    USB_DESC_CFG(USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE, 1u, 1u, 0u, USB_CONFIG_ATT_ONE, 50u)
    USB_DESC_IFS(0u, 0u, 0u, USB_CLASS_VENDOR_SPEC, 0x00u, 0x00u, 0u)
};

static const uint8_t __cbmc_msos20_desc[CBMC_MSOS20_BUF_SIZE] = {
    USB_DESC_MSOS20_WINUSB_GUID(
        '{',0,'1',0,'2',0,'3',0,'4',0,'5',0,'6',0,'7',0,'8',0,'-',0,
        '1',0,'2',0,'3',0,'4',0,'-',0,'5',0,'6',0,'7',0,'8',0,'-',0,
        '9',0,'A',0,'B',0,'C',0,'-',0,'1',0,'2',0,'3',0,'4',0,'5',0,
        '6',0,'7',0,'8',0,'9',0,'A',0,'B',0,'C',0,'}',0
    )
};

static const uint8_t __cbmc_bos_desc[CBMC_BOS_BUF_SIZE] = {
    USB_DT_BOS_SIZE,
    USB_DT_BOS,
    USB_DESC_WORD(CBMC_BOS_BUF_SIZE),
    1u,
    bos_desc_winusb(CBMC_MSOS20_VENDOR_CODE, 0u, CBMC_MSOS20_BUF_SIZE)
};

static const vk_usbd_msos20_desc_t __cbmc_msos20_cfg =
    VSF_USBD_MSOS20_DESC(CBMC_MSOS20_VENDOR_CODE, __cbmc_msos20_desc, sizeof(__cbmc_msos20_desc));

static vk_usbd_desc_t __cbmc_descs[] = {
    VSF_USBD_DESC_DEVICE(__cbmc_dev_desc, sizeof(__cbmc_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __cbmc_cfg_desc, sizeof(__cbmc_cfg_desc)),
    VSF_USBD_DESC_BOS(__cbmc_bos_desc, sizeof(__cbmc_bos_desc)),
};

static struct {
    usb_dc_evthandler_t evthandler;
    void *param;
    struct usb_ctrlrequest_t setup;
    bool stalled_out;
    bool stalled_in;
    const uint8_t *last_send_buf;
    uint32_t last_send_size;
    bool last_send_zlp;
    bool send_called;
    bool status_called;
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
static void __cbmc_dcd_status_stage(bool is_in)
{
    (void)is_in;
    __cbmc_dcd.status_called = true;
}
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
    (void)ep;
    __cbmc_dcd.send_called = true;
    __cbmc_dcd.last_send_buf = buffer;
    __cbmc_dcd.last_send_size = size;
    __cbmc_dcd.last_send_zlp = zlp;
    return VSF_ERR_NONE;
}
static void __cbmc_dcd_irq(void) { }

static const i_usb_dc_t __cbmc_usbd_drv = {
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

static void __reset_dcd(void)
{
    __cbmc_dcd.stalled_out = false;
    __cbmc_dcd.stalled_in = false;
    __cbmc_dcd.last_send_buf = NULL;
    __cbmc_dcd.last_send_size = 0u;
    __cbmc_dcd.last_send_zlp = false;
    __cbmc_dcd.send_called = false;
    __cbmc_dcd.status_called = false;
}

static void __verify_prepare_request_contract(void)
{
    uint16_t desc_len = nondet_u16();
    __CPROVER_assume((desc_len >= 1u) && (desc_len <= CBMC_MSOS20_BUF_SIZE));

    vk_usbd_msos20_desc_t msos20 = {
        .vendor_code = CBMC_MSOS20_VENDOR_CODE,
        .desc        = __cbmc_msos20_desc,
        .desc_len    = desc_len,
    };

    struct usb_ctrlrequest_t req;
    req.bRequestType = nondet_u8();
    req.bRequest = nondet_u8();
    req.wValue = nondet_u16();
    req.wIndex = nondet_u16();
    req.wLength = nondet_u16();

    uint8_t *buf = NULL;
    uint16_t sz = 0xFFFFu;
    vsf_err_t err = vk_usbd_msos20_prepare_request(&msos20, &req, &buf, &sz);

    bool expected_ok = (req.bRequestType == (USB_DIR_IN | USB_TYPE_VENDOR | USB_RECIP_DEVICE))
                    && (req.bRequest == CBMC_MSOS20_VENDOR_CODE)
                    && (req.wValue == 0u)
                    && (req.wIndex == MSOS20_REQ_DESCRIPTOR_INDEX);

    if (expected_ok) {
        uint16_t expected_len = (desc_len > req.wLength) ? req.wLength : desc_len;
        __CPROVER_assert(err == VSF_ERR_NONE, "valid MS OS 2.0 request returns VSF_ERR_NONE");
        __CPROVER_assert(sz == expected_len, "response size clamped to min(desc_len, wLength)");
        __CPROVER_assert(sz <= desc_len, "response size never exceeds descriptor size");
        __CPROVER_assert(sz <= req.wLength, "response size never exceeds wLength");
        if (sz > 0u) {
            __CPROVER_assert(buf == __cbmc_msos20_desc, "non-empty response points to msos20 desc");
            uint8_t first = buf[0];
            uint8_t last = buf[sz - 1u];
            (void)first;
            (void)last;
        } else {
            __CPROVER_assert(buf == NULL, "zero-length response sets NULL buffer");
        }
    } else {
        __CPROVER_assert(err == VSF_ERR_FAIL, "invalid wIndex/reqType/vendorCode/wValue must STALL");
    }

    __CPROVER_assert(vk_usbd_msos20_prepare_request(NULL, &req, &buf, &sz) == VSF_ERR_FAIL,
                     "NULL msos20 rejected");
    __CPROVER_assert(vk_usbd_msos20_prepare_request(&msos20, NULL, &buf, &sz) == VSF_ERR_FAIL,
                     "NULL request rejected");
}

static vsf_err_t __cbmc_vendor_prepare(vk_usbd_dev_t *dev)
{
    return vk_usbd_msos20_vendor_prepare(dev, &__cbmc_msos20_cfg);
}

static void __verify_usbd_setup_dispatch(void)
{
    vk_usbd_ifs_t ifs[1] = {0};
    vk_usbd_cfg_t cfg[1] = {
        {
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
        .drv = &__cbmc_usbd_drv,
        .vendor = {
            .prepare = __cbmc_vendor_prepare,
        },
    };

    memset(&__cbmc_dcd, 0, sizeof(__cbmc_dcd));
    vk_usbd_init(&dev);
    __CPROVER_assert(__cbmc_dcd.evthandler != NULL, "dcd init installs evthandler");

    /* 1. Standard GET_DESCRIPTOR(USB_DT_BOS) with symbolic wLength */
    __reset_dcd();
    uint16_t bos_wlen = nondet_u16();
    __cbmc_dcd.setup = (struct usb_ctrlrequest_t){
        .bRequestType = USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = (uint16_t)(USB_DT_BOS << 8),
        .wIndex = 0u,
        .wLength = bos_wlen,
    };
    __cbmc_dcd.evthandler(__cbmc_dcd.param, USB_ON_SETUP, 0u);
    uint16_t exp_bos = (sizeof(__cbmc_bos_desc) > bos_wlen) ? bos_wlen : (uint16_t)sizeof(__cbmc_bos_desc);
    __CPROVER_assert(!__cbmc_dcd.stalled_in && !__cbmc_dcd.stalled_out, "GET_DESCRIPTOR(BOS) does not stall");
    __CPROVER_assert(__cbmc_dcd.send_called && (__cbmc_dcd.last_send_size == exp_bos),
                     "GET_DESCRIPTOR(BOS) sends clamped length");

    /* 2. Vendor MS OS 2.0 valid wIndex == 0x0007 with symbolic wLength */
    __reset_dcd();
    uint16_t ms_wlen = nondet_u16();
    __cbmc_dcd.setup = (struct usb_ctrlrequest_t){
        .bRequestType = USB_DIR_IN | USB_TYPE_VENDOR | USB_RECIP_DEVICE,
        .bRequest = CBMC_MSOS20_VENDOR_CODE,
        .wValue = 0u,
        .wIndex = MSOS20_REQ_DESCRIPTOR_INDEX,
        .wLength = ms_wlen,
    };
    __cbmc_dcd.evthandler(__cbmc_dcd.param, USB_ON_SETUP, 0u);
    uint16_t exp_ms = (sizeof(__cbmc_msos20_desc) > ms_wlen) ? ms_wlen : (uint16_t)sizeof(__cbmc_msos20_desc);
    __CPROVER_assert(!__cbmc_dcd.stalled_in && !__cbmc_dcd.stalled_out, "MS OS 2.0 wIndex=7 does not stall");
    __CPROVER_assert(__cbmc_dcd.send_called && (__cbmc_dcd.last_send_size == exp_ms),
                     "MS OS 2.0 wIndex=7 sends clamped length");

    /* 3. Vendor MS OS 2.0 invalid wIndex != 0x0007 must STALL EP0 */
    __reset_dcd();
    uint16_t bad_widx = nondet_u16();
    __CPROVER_assume(bad_widx != MSOS20_REQ_DESCRIPTOR_INDEX);
    __cbmc_dcd.setup = (struct usb_ctrlrequest_t){
        .bRequestType = USB_DIR_IN | USB_TYPE_VENDOR | USB_RECIP_DEVICE,
        .bRequest = CBMC_MSOS20_VENDOR_CODE,
        .wValue = 0u,
        .wIndex = bad_widx,
        .wLength = sizeof(__cbmc_msos20_desc),
    };
    __cbmc_dcd.evthandler(__cbmc_dcd.param, USB_ON_SETUP, 0u);
    __CPROVER_assert(__cbmc_dcd.stalled_in && __cbmc_dcd.stalled_out && !__cbmc_dcd.send_called,
                     "invalid wIndex stalls EP0 without sending data");
}

int main(void)
{
    __verify_prepare_request_contract();
    __verify_usbd_setup_dispatch();
    return 0;
}
