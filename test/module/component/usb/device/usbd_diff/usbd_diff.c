#define __VSF_USBD_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/common/usb_desc.h"
#include <assert.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern const char *g_vsf_test_last_assert_file;
extern int g_vsf_test_last_assert_line;
extern jmp_buf g_vsf_test_assert_jmp;

#define EP_MAP_IDX(ep)      (((ep) & 0x0Fu) | (((ep) & 0x80u) >> 3))
#define MOCK_MAX_PKTS       16
#define MOCK_MAX_BUF        256
#define EP0_MPS             8
#define DATA_MPS            8

typedef struct {
    bool added;
    usb_ep_type_t type;
    uint16_t size;
    bool stalled;
    bool tx_armed;
    bool tx_transfer_mode;
    bool tx_zlp_req;
    uint8_t tx_pending[MOCK_MAX_BUF];
    uint32_t tx_pending_len;
    uint8_t tx_captured[MOCK_MAX_BUF];
    uint32_t tx_captured_len;
    uint32_t tx_pkt_count;
    uint16_t tx_pkt_lens[MOCK_MAX_PKTS];
    bool rx_armed;
    bool rx_transfer_mode;
    uint8_t *rx_transfer_buf;
    uint32_t rx_transfer_cap;
    uint8_t rx_hw_buf[MOCK_MAX_BUF];
    uint32_t rx_hw_len;
} mock_ep_t;

typedef struct {
    usb_dc_evthandler_t evthandler;
    void *param;
    bool transfer_mode;
    bool connected;
    uint8_t address;
    int init_count;
    int fini_count;
    int reset_count;
    int status_stage_count;
    bool last_status_is_in;
    bool fail_next_ep0_in;
    bool fail_next_ep0_out;
    struct usb_ctrlrequest_t setup_pkt;
    mock_ep_t eps[32];
} mock_dcd_t;

static mock_dcd_t s_dcd;

static void mock_reset_eps(void)
{
    memset(s_dcd.eps, 0, sizeof(s_dcd.eps));
}

static vsf_err_t mock_init(usb_dc_cfg_t *cfg)
{
    s_dcd.evthandler = cfg->evthandler;
    s_dcd.param = cfg->param;
    s_dcd.init_count++;
    mock_reset_eps();
    return VSF_ERR_NONE;
}

static void mock_fini(void)
{
    s_dcd.fini_count++;
    mock_reset_eps();
}

static void mock_reset(usb_dc_cfg_t *cfg)
{
    s_dcd.evthandler = cfg->evthandler;
    s_dcd.param = cfg->param;
    s_dcd.reset_count++;
    mock_reset_eps();
}

static void mock_connect(void) { s_dcd.connected = true; }
static void mock_disconnect(void) { s_dcd.connected = false; }
static void mock_wakeup(bool set) { (void)set; }
static void mock_set_address(uint_fast8_t addr) { s_dcd.address = (uint8_t)addr; }
static uint_fast8_t mock_get_address(void) { return s_dcd.address; }
static uint_fast16_t mock_get_frame_no(void) { return 0; }
static uint_fast8_t mock_get_mframe_no(void) { return 0; }

static void mock_get_setup(uint8_t *buffer)
{
    memcpy(buffer, &s_dcd.setup_pkt, sizeof(s_dcd.setup_pkt));
}

static void mock_status_stage(bool is_in)
{
    s_dcd.status_stage_count++;
    s_dcd.last_status_is_in = is_in;
}

static uint_fast8_t mock_ep_get_feature(uint_fast8_t ep, uint_fast8_t feature)
{
    (void)ep;
    (void)feature;
    return s_dcd.transfer_mode ? USB_DC_FEATURE_TRANSFER : 0;
}

static vsf_err_t mock_ep_add(uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size)
{
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep)];
    memset(e, 0, sizeof(*e));
    e->added = true;
    e->type = type;
    e->size = (uint16_t)size;
    return VSF_ERR_NONE;
}

static uint_fast16_t mock_ep_get_size(uint_fast8_t ep)
{
    return s_dcd.eps[EP_MAP_IDX(ep)].size;
}

static vsf_err_t mock_ep_set_stall(uint_fast8_t ep)
{
    s_dcd.eps[EP_MAP_IDX(ep)].stalled = true;
    return VSF_ERR_NONE;
}

static bool mock_ep_is_stalled(uint_fast8_t ep)
{
    return s_dcd.eps[EP_MAP_IDX(ep)].stalled;
}

static vsf_err_t mock_ep_clear_stall(uint_fast8_t ep)
{
    s_dcd.eps[EP_MAP_IDX(ep)].stalled = false;
    return VSF_ERR_NONE;
}

static uint_fast32_t mock_ep_get_data_size(uint_fast8_t ep)
{
    return s_dcd.eps[EP_MAP_IDX(ep)].rx_hw_len;
}

static vsf_err_t mock_ep_read_buf(uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep)];
    if (size > 0 && buffer != NULL) {
        memcpy(buffer, e->rx_hw_buf, size);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_ep_enable_out(uint_fast8_t ep)
{
    if ((ep == 0x00) && s_dcd.fail_next_ep0_out) {
        s_dcd.fail_next_ep0_out = false;
        return VSF_ERR_FAIL;
    }
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep)];
    e->rx_armed = true;
    e->rx_transfer_mode = false;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_ep_write_buf(uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep)];
    if (size > 0 && buffer != NULL) {
        memcpy(e->tx_pending, buffer, size);
    }
    e->tx_pending_len = (uint32_t)size;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_ep_set_data_size(uint_fast8_t ep, uint_fast16_t size)
{
    if ((ep == 0x80) && s_dcd.fail_next_ep0_in) {
        s_dcd.fail_next_ep0_in = false;
        return VSF_ERR_FAIL;
    }
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep)];
    e->tx_pending_len = (uint32_t)size;
    e->tx_armed = true;
    e->tx_transfer_mode = false;
    if (e->tx_pkt_count < MOCK_MAX_PKTS) {
        e->tx_pkt_lens[e->tx_pkt_count++] = (uint16_t)size;
    }
    if (size > 0 && e->tx_captured_len + size <= MOCK_MAX_BUF) {
        memcpy(e->tx_captured + e->tx_captured_len, e->tx_pending, size);
        e->tx_captured_len += size;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_ep_transfer_recv(uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size)
{
    if ((ep == 0x00) && s_dcd.fail_next_ep0_out) {
        s_dcd.fail_next_ep0_out = false;
        return VSF_ERR_FAIL;
    }
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep)];
    e->rx_armed = true;
    e->rx_transfer_mode = true;
    e->rx_transfer_buf = buffer;
    e->rx_transfer_cap = (uint32_t)size;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_ep_transfer_send(uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size, bool zlp)
{
    if ((ep == 0x80) && s_dcd.fail_next_ep0_in) {
        s_dcd.fail_next_ep0_in = false;
        return VSF_ERR_FAIL;
    }
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep)];
    e->tx_armed = true;
    e->tx_transfer_mode = true;
    e->tx_zlp_req = zlp;
    e->tx_pending_len = (uint32_t)size;
    if (size > 0 && buffer != NULL && e->tx_captured_len + size <= MOCK_MAX_BUF) {
        memcpy(e->tx_captured + e->tx_captured_len, buffer, size);
        e->tx_captured_len += size;
    }
    if (e->tx_pkt_count < MOCK_MAX_PKTS) {
        e->tx_pkt_lens[e->tx_pkt_count++] = (uint16_t)size;
    }
    return VSF_ERR_NONE;
}

static void mock_irq(void) {}

static const i_usb_dc_t s_mock_drv = {
    .Init = mock_init,
    .Fini = mock_fini,
    .Reset = mock_reset,
    .Connect = mock_connect,
    .Disconnect = mock_disconnect,
    .Wakeup = mock_wakeup,
    .SetAddress = mock_set_address,
    .GetAddress = mock_get_address,
    .GetFrameNo = mock_get_frame_no,
    .GetMicroFrameNo = mock_get_mframe_no,
    .GetSetup = mock_get_setup,
    .StatusStage = mock_status_stage,
    .Ep = {
        .GetFeature = mock_ep_get_feature,
        .Add = mock_ep_add,
        .GetSize = mock_ep_get_size,
        .SetStall = mock_ep_set_stall,
        .IsStalled = mock_ep_is_stalled,
        .ClearStall = mock_ep_clear_stall,
        .GetDataSize = mock_ep_get_data_size,
        .Transaction = {
            .ReadBuffer = mock_ep_read_buf,
            .EnableOut = mock_ep_enable_out,
            .SetDataSize = mock_ep_set_data_size,
            .WriteBuffer = mock_ep_write_buf,
        },
        .Transfer = {
            .Recv = mock_ep_transfer_recv,
            .Send = mock_ep_transfer_send,
        },
    },
    .Irq = mock_irq,
};

static const uint8_t s_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0200, 0x00, 0x00, 0x00, EP0_MPS, 0x1234, 0x5678, 0x0100, 1, 2, 0, 2)
};

static const uint8_t s_cfg1_desc[USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE + 2 * USB_DT_ENDPOINT_SIZE] = {
    USB_DESC_CFG(sizeof(s_cfg1_desc), 1, 1, 0, USB_CONFIG_ATT_ONE | USB_CONFIG_ATT_SELFPOWER | USB_CONFIG_ATT_WAKEUP, 50)
    USB_DESC_IFS(0, 0, 2, 0xFF, 0x00, 0x00, 0)
    USB_DESC_EP(0x81, USB_ENDPOINT_XFER_BULK, DATA_MPS, 0)
    USB_DESC_EP(0x01, USB_ENDPOINT_XFER_BULK, DATA_MPS, 0)
};

static const uint8_t s_cfg2_desc[USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE + 2 * USB_DT_ENDPOINT_SIZE] = {
    USB_DESC_CFG(sizeof(s_cfg2_desc), 1, 2, 0, USB_CONFIG_ATT_ONE, 50)
    USB_DESC_IFS(0, 0, 2, 0xFF, 0x00, 0x00, 0)
    USB_DESC_EP(0x82, USB_ENDPOINT_XFER_BULK, DATA_MPS, 0)
    USB_DESC_EP(0x02, USB_ENDPOINT_XFER_BULK, DATA_MPS, 0)
};

static const uint8_t s_str_langid[4] = { 4, USB_DT_STRING, 0x09, 0x04 };
static const uint8_t s_str_16[16] = {
    16, USB_DT_STRING, 'A', 0, 'B', 0, 'C', 0, 'D', 0, 'E', 0, 'F', 0, 'G', 0
};

static vk_usbd_desc_t s_descs[] = {
    VSF_USBD_DESC_DEVICE(s_dev_desc, sizeof(s_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, s_cfg1_desc, sizeof(s_cfg1_desc)),
    VSF_USBD_DESC_CONFIG(1, s_cfg2_desc, sizeof(s_cfg2_desc)),
    VSF_USBD_DESC_STRING(0, 0, s_str_langid, sizeof(s_str_langid)),
    VSF_USBD_DESC_STRING(0x0409, 2, s_str_16, sizeof(s_str_16)),
};

static int s_cls_init_count = 0;
static int s_cls_fini_count = 0;
static int s_cls_prep_count = 0;
static int s_cls_proc_count = 0;
static vsf_err_t s_cls_prep_ret = VSF_ERR_NONE;
static uint8_t s_vendor_out_buf[64];
static int s_vendor_proc_count = 0;
static uint32_t s_user_evt_counts[32];

static vsf_err_t cls_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    s_cls_init_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t cls_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    s_cls_fini_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t cls_req_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    s_cls_prep_count++;
    return s_cls_prep_ret;
}

static vsf_err_t cls_req_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    (void)dev;
    (void)ifs;
    s_cls_proc_count++;
    return VSF_ERR_NONE;
}

static const vk_usbd_class_op_t s_cls_op = {
    .init = cls_init,
    .fini = cls_fini,
    .request_prepare = cls_req_prepare,
    .request_process = cls_req_process,
};

static vsf_err_t vendor_prepare(vk_usbd_dev_t *dev)
{
    struct usb_ctrlrequest_t *req = &dev->ctrl_handler.request;
    if ((req->bRequestType & USB_DIR_MASK) == USB_DIR_OUT) {
        if (req->wLength > sizeof(s_vendor_out_buf)) {
            return VSF_ERR_FAIL;
        }
        dev->ctrl_handler.trans.use_as__vsf_mem_t.buffer = (req->wLength > 0) ? s_vendor_out_buf : NULL;
        dev->ctrl_handler.trans.use_as__vsf_mem_t.size = req->wLength;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_FAIL;
}

static void vendor_process(vk_usbd_dev_t *dev)
{
    (void)dev;
    s_vendor_proc_count++;
}

vsf_err_t vsf_usbd_notify_user(vk_usbd_dev_t *dev, usb_evt_t evt, void *param)
{
    (void)dev;
    (void)param;
    if ((uint32_t)evt < 32u) {
        s_user_evt_counts[(uint32_t)evt]++;
    }
    return VSF_ERR_NONE;
}

static vk_usbd_ifs_t s_ifs_cfg1[1];
static vk_usbd_ifs_t s_ifs_cfg2[1];
static vk_usbd_cfg_t s_cfgs[2];
static vk_usbd_dev_t s_dev;

static void harness_init(bool transfer_mode)
{
    memset(&s_dcd, 0, sizeof(s_dcd));
    s_dcd.transfer_mode = transfer_mode;
    memset(&s_dev, 0, sizeof(s_dev));
    memset(s_ifs_cfg1, 0, sizeof(s_ifs_cfg1));
    memset(s_ifs_cfg2, 0, sizeof(s_ifs_cfg2));
    memset(s_cfgs, 0, sizeof(s_cfgs));
    memset(s_user_evt_counts, 0, sizeof(s_user_evt_counts));
    memset(s_vendor_out_buf, 0, sizeof(s_vendor_out_buf));
    s_cls_init_count = 0;
    s_cls_fini_count = 0;
    s_cls_prep_count = 0;
    s_cls_proc_count = 0;
    s_cls_prep_ret = VSF_ERR_NONE;
    s_vendor_proc_count = 0;

    s_ifs_cfg1[0].class_op = &s_cls_op;
    s_ifs_cfg2[0].class_op = &s_cls_op;
    s_cfgs[0].num_of_ifs = 1;
    s_cfgs[0].ifs = s_ifs_cfg1;
    s_cfgs[1].num_of_ifs = 1;
    s_cfgs[1].ifs = s_ifs_cfg2;

    s_dev.speed = 1;
    s_dev.num_of_config = 2;
    s_dev.config = s_cfgs;
    s_dev.num_of_desc = (uint8_t)(sizeof(s_descs) / sizeof(s_descs[0]));
    s_dev.desc = s_descs;
    s_dev.drv = &s_mock_drv;
    s_dev.vendor.prepare = vendor_prepare;
    s_dev.vendor.process = vendor_process;

    vk_usbd_init(&s_dev);
    vk_usbd_connect(&s_dev);
}

static void emit_evt(usb_evt_t evt, uint_fast8_t val)
{
    s_dcd.evthandler(s_dcd.param, evt, val);
}

static void clear_ep0_capture(void)
{
    mock_ep_t *e0_in = &s_dcd.eps[EP_MAP_IDX(0x80)];
    mock_ep_t *e0_out = &s_dcd.eps[EP_MAP_IDX(0x00)];
    e0_in->stalled = false;
    e0_out->stalled = false;
    e0_in->tx_captured_len = 0;
    e0_in->tx_pkt_count = 0;
    e0_in->tx_armed = false;
    e0_in->tx_zlp_req = false;
    e0_out->rx_armed = false;
    s_dcd.status_stage_count = 0;
}

static void send_setup(uint8_t bmRequestType, uint8_t bRequest, uint16_t wValue, uint16_t wIndex, uint16_t wLength)
{
    clear_ep0_capture();
    s_dcd.setup_pkt.bRequestType = bmRequestType;
    s_dcd.setup_pkt.bRequest = bRequest;
    s_dcd.setup_pkt.wValue = wValue;
    s_dcd.setup_pkt.wIndex = wIndex;
    s_dcd.setup_pkt.wLength = wLength;
    emit_evt(USB_ON_SETUP, 0);
}

static void drive_ep_in_to_completion(uint8_t ep_num)
{
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep_num | USB_DIR_IN)];
    int guard = 0;
    while (e->tx_armed) {
        assert(++guard < 64);
        e->tx_armed = false;
        emit_evt(USB_ON_IN, ep_num);
    }
}

static void drive_ep_out_packets(uint8_t ep_num, const uint8_t *data, uint32_t len)
{
    mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep_num)];
    if (e->rx_transfer_mode) {
        assert(e->rx_armed);
        uint32_t copy = len < e->rx_transfer_cap ? len : e->rx_transfer_cap;
        if (copy > 0 && e->rx_transfer_buf != NULL) {
            memcpy(e->rx_transfer_buf, data, copy);
        }
        e->rx_hw_len = copy;
        e->rx_armed = false;
        emit_evt(USB_ON_OUT, ep_num);
        return;
    }
    uint32_t off = 0;
    int guard = 0;
    while (e->rx_armed) {
        assert(++guard < 64);
        uint32_t rem = len - off;
        uint32_t pkt = rem > e->size ? e->size : rem;
        if (pkt > 0) {
            memcpy(e->rx_hw_buf, data + off, pkt);
        }
        e->rx_hw_len = pkt;
        off += pkt;
        e->rx_armed = false;
        emit_evt(USB_ON_OUT, ep_num);
        if (pkt < e->size) {
            break;
        }
    }
}

static int s_ep_cb_count = 0;
static void on_ep_finish(void *param)
{
    int *p = (int *)param;
    (*p)++;
}

static void test_targeted_conformance(bool transfer_mode)
{
    harness_init(transfer_mode);
    assert(s_dcd.init_count == 1);
    assert(s_dcd.connected);

    emit_evt(USB_ON_RESET, 0);
    assert(s_dcd.reset_count == 1);
    assert(s_dcd.address == 0);
    assert(s_dcd.eps[EP_MAP_IDX(0x00)].added && s_dcd.eps[EP_MAP_IDX(0x00)].size == EP0_MPS);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].added && s_dcd.eps[EP_MAP_IDX(0x80)].size == EP0_MPS);

    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_DEVICE << 8) | 0, 0, USB_DT_DEVICE_SIZE);
    drive_ep_in_to_completion(0);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == USB_DT_DEVICE_SIZE);
    assert(memcmp(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured, s_dev_desc, USB_DT_DEVICE_SIZE) == 0);
    assert(s_dcd.status_stage_count == 1 && !s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);

    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_STRING << 8) | 2, 0x0409, 24);
    drive_ep_in_to_completion(0);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == 16);
    if (!transfer_mode) {
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_count == 3);
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[0] == 8);
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[1] == 8);
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[2] == 0);
    } else {
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_zlp_req);
    }
    assert(s_dcd.status_stage_count == 1 && !s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_ADDRESS, 7, 0, 0);
    assert(s_dcd.address == 0);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_dcd.address == 7);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_ADDRESS, 128, 0, 0);
    assert(s_dcd.eps[EP_MAP_IDX(0x00)].stalled && s_dcd.eps[EP_MAP_IDX(0x80)].stalled);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    assert(s_cls_init_count == 1);
    assert(s_dcd.eps[EP_MAP_IDX(0x81)].added && s_dcd.eps[EP_MAP_IDX(0x01)].added);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_dev.configured);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 1, 0, 0);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_GET_INTERFACE, 0, 0, 1);
    drive_ep_in_to_completion(0);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == 1);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured[0] == 1);
    emit_evt(USB_ON_STATUS, 0);

    assert(vk_usbd_ep_stall(&s_dev, 0x81) == VSF_ERR_NONE);
    assert(s_dcd.eps[EP_MAP_IDX(0x81)].stalled);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT, USB_REQ_CLEAR_FEATURE,
               USB_ENDPOINT_HALT, 0x81, 0);
    assert(!s_dcd.eps[EP_MAP_IDX(0x81)].stalled);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);

    uint8_t vpayload[12];
    for (int i = 0; i < 12; i++) vpayload[i] = (uint8_t)(0xA0 + i);
    send_setup(USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE, 0x42, 0, 0, sizeof(vpayload));
    drive_ep_out_packets(0, vpayload, sizeof(vpayload));
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_vendor_proc_count == 1);
    assert(memcmp(s_vendor_out_buf, vpayload, sizeof(vpayload)) == 0);

    uint8_t tx_data[16];
    for (int i = 0; i < 16; i++) tx_data[i] = (uint8_t)(0x30 + i);
    s_ep_cb_count = 0;
    vk_usbd_trans_t tx_tr;
    memset(&tx_tr, 0, sizeof(tx_tr));
    tx_tr.ep = 0x81;
    tx_tr.use_as__vsf_mem_t.buffer = tx_data;
    tx_tr.use_as__vsf_mem_t.size = sizeof(tx_data);
    tx_tr.zlp = true;
    tx_tr.on_finish = on_ep_finish;
    tx_tr.param = &s_ep_cb_count;
    assert(vk_usbd_ep_send(&s_dev, &tx_tr) == VSF_ERR_NONE);
    drive_ep_in_to_completion(1);
    assert(s_ep_cb_count == 1);
    assert(s_dcd.eps[EP_MAP_IDX(0x81)].tx_captured_len == 16);
    assert(memcmp(s_dcd.eps[EP_MAP_IDX(0x81)].tx_captured, tx_data, 16) == 0);
    if (!transfer_mode) {
        assert(s_dcd.eps[EP_MAP_IDX(0x81)].tx_pkt_count == 3);
        assert(s_dcd.eps[EP_MAP_IDX(0x81)].tx_pkt_lens[2] == 0);
    }

    uint8_t rx_src[11];
    uint8_t rx_dst[16];
    for (int i = 0; i < 11; i++) rx_src[i] = (uint8_t)(0x70 + i);
    memset(rx_dst, 0, sizeof(rx_dst));
    s_ep_cb_count = 0;
    vk_usbd_trans_t rx_tr;
    memset(&rx_tr, 0, sizeof(rx_tr));
    rx_tr.ep = 0x01;
    rx_tr.use_as__vsf_mem_t.buffer = rx_dst;
    rx_tr.use_as__vsf_mem_t.size = sizeof(rx_dst);
    rx_tr.on_finish = on_ep_finish;
    rx_tr.param = &s_ep_cb_count;
    assert(vk_usbd_ep_recv(&s_dev, &rx_tr) == VSF_ERR_NONE);
    drive_ep_out_packets(1, rx_src, sizeof(rx_src));
    assert(s_ep_cb_count == 1);
    assert(memcmp(rx_dst, rx_src, sizeof(rx_src)) == 0);
    assert(rx_tr.use_as__vsf_mem_t.size == sizeof(rx_dst) - sizeof(rx_src));

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 2, 0, 0);
    assert(s_cls_fini_count == 1);
    assert(s_cls_init_count == 2);
    assert(s_dcd.eps[EP_MAP_IDX(0x82)].added && s_dcd.eps[EP_MAP_IDX(0x02)].added);
    emit_evt(USB_ON_STATUS, 0);

    emit_evt(USB_ON_SUSPEND, 0);
    emit_evt(USB_ON_RESUME, 0);
    assert(s_user_evt_counts[USB_ON_SUSPEND] == 1);
    assert(s_user_evt_counts[USB_ON_RESUME] == 1);

    vk_usbd_fini(&s_dev);
    assert(s_dcd.fini_count == 1);
    assert(!s_dcd.connected);
    printf("[PASS] targeted_conformance (transfer_mode=%d)\n", (int)transfer_mode);
}

static void probe_confirmed_defects(void)
{
    int confirmed = 0;

    harness_init(false);
    emit_evt(USB_ON_RESET, 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_ADDRESS, 5, 0, 0);
    emit_evt(USB_ON_STATUS, 0);
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_DEVICE << 8) | 0, 0, USB_DT_DEVICE_SIZE);
    assert((void *)s_dev.trans_list.head == (void *)&s_dev.ctrl_handler.trans);
    emit_evt(USB_ON_RESET, 0);
    bool d1_list_not_cleared = ((void *)s_dev.trans_list.head == (void *)&s_dev.ctrl_handler.trans);
    bool d1_addr_stale = (s_dev.address == 5);
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_DEVICE << 8) | 0, 0, USB_DT_DEVICE_SIZE);
    bool d1_self_cycle = ((void *)s_dev.ctrl_handler.trans.node.next == (void *)&s_dev.ctrl_handler.trans);
    assert(d1_list_not_cleared && d1_addr_stale && d1_self_cycle);
    printf("[DEFECT D1] vsf_usbd.c:850-894 USB_ON_RESET leaves trans_list non-empty and dev->address=%u; next SETUP creates self-cycle (next==self)\n",
           (unsigned)s_dev.address);
    confirmed++;

    harness_init(false);
    emit_evt(USB_ON_RESET, 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    emit_evt(USB_ON_STATUS, 0);
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT, USB_REQ_GET_STATUS, 0, 0x81, 2);
    assert(s_dcd.eps[EP_MAP_IDX(0x00)].stalled && s_dcd.eps[EP_MAP_IDX(0x80)].stalled);
    printf("[DEFECT D2] vsf_usbd.c:549-565 GET_STATUS(EP) with bmRequestType=0x82 unconditionally STALLs EP0\n");
    confirmed++;

    harness_init(false);
    emit_evt(USB_ON_RESET, 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    emit_evt(USB_ON_STATUS, 0);
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT, USB_REQ_CLEAR_FEATURE,
                   USB_ENDPOINT_HALT, 0x05, 0);
    }
    g_vsf_test_catch_assert = false;
    assert(g_vsf_test_assert_count == 1);
    int d4_line_unmapped = g_vsf_test_last_assert_line;
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT, USB_REQ_CLEAR_FEATURE,
                   USB_ENDPOINT_HALT, 0x80, 0);
    }
    g_vsf_test_catch_assert = false;
    assert(g_vsf_test_assert_count == 1);
    printf("[DEFECT D4] vsf_usbd.c:%d CLEAR_FEATURE(HALT) on unmapped EP 0x05 and EP0 IN 0x80 hits VSF_USB_ASSERT(ifs != NULL) instead of STALL\n",
           d4_line_unmapped);
    confirmed++;

    harness_init(false);
    emit_evt(USB_ON_RESET, 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_ADDRESS, 3, 0, 0);
    emit_evt(USB_ON_STATUS, 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_dev.configured && s_dev.configuration == 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_ADDRESS, 9, 0, 0);
    assert(!s_dcd.eps[EP_MAP_IDX(0x00)].stalled && s_dcd.status_stage_count == 1);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_dcd.address == 9);
    printf("[DEFECT D5] vsf_usbd.c:423-429 SET_ADDRESS accepted in Configured state (cfg[0], dev->configuration==0) -> addr changed to %u\n",
           (unsigned)s_dcd.address);
    confirmed++;

    harness_init(false);
    emit_evt(USB_ON_RESET, 0);
    assert(!s_dev.configured);
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_CONFIGURATION, 0, 0, 1);
    drive_ep_in_to_completion(0);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == 1);
    uint8_t got_cfg = s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured[0];
    emit_evt(USB_ON_STATUS, 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 0, 0, 0);
    bool set_cfg0_stalled = s_dcd.eps[EP_MAP_IDX(0x00)].stalled;
    assert(got_cfg == 1 && set_cfg0_stalled);
    printf("[DEFECT D6] vsf_usbd.c:444-454 GET_CONFIGURATION returns %u when unconfigured; SET_CONFIGURATION(0) STALLs\n",
           (unsigned)got_cfg);
    confirmed++;

    harness_init(false);
    emit_evt(USB_ON_RESET, 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_FEATURE,
               USB_DEVICE_REMOTE_WAKEUP, 0, 0);
    emit_evt(USB_ON_STATUS, 0);
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_STATUS, 0, 0, 2);
    drive_ep_in_to_completion(0);
    uint8_t dev_status0 = s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured[0];
    emit_evt(USB_ON_STATUS, 0);
    assert(dev_status0 == USB_CONFIG_ATT_WAKEUP);
    printf("[DEFECT D7] vsf_usbd.c:405-422 GET_STATUS(Device) returns 0x%02x (USB_CONFIG_ATT_WAKEUP) instead of 0x02 (1<<USB_DEVICE_REMOTE_WAKEUP)\n",
           (unsigned)dev_status0);
    confirmed++;

    harness_init(false);
    emit_evt(USB_ON_RESET, 0);
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_DEVICE << 8) | 0, 0, USB_DT_DEVICE_SIZE);
    assert((void *)s_dev.trans_list.head == (void *)&s_dev.ctrl_handler.trans);
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_STRING << 8) | 0, 0, 4);
    assert((void *)s_dev.ctrl_handler.trans.node.next == (void *)&s_dev.ctrl_handler.trans);
    printf("[DEFECT D8] vsf_usbd.c:895-921 preempting USB_ON_SETUP during EP0 DATA stage creates self-cycle in dev->trans_list\n");
    confirmed++;

    harness_init(false);
    emit_evt(USB_ON_RESET, 0);
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    emit_evt(USB_ON_STATUS, 0);
    s_cls_prep_ret = VSF_ERR_FAIL;
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 3, 0, 0);
    assert(!s_dcd.eps[EP_MAP_IDX(0x00)].stalled && s_dcd.status_stage_count == 1);
    assert(s_ifs_cfg1[0].alternate_setting == 3);
    emit_evt(USB_ON_STATUS, 0);
    printf("[DEFECT D9] vsf_usbd.c:537-542 SET_INTERFACE ignores class_op->request_prepare()=VSF_ERR_FAIL and mutates alternate_setting=%u\n",
           (unsigned)s_ifs_cfg1[0].alternate_setting);
    confirmed++;

    printf("[PASS] confirmed_defects_probed=%d (D3 OOB tested via --probe-oob)\n", confirmed);
}

static uint32_t xorshift32(uint32_t *st)
{
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

typedef struct {
    uint8_t addr;
    uint8_t cfg;
    uint8_t alt;
    bool ep_in_halted;
    bool ep_out_halted;
} oracle_t;

static void test_random_diff(uint32_t seed, int steps, bool transfer_mode)
{
    harness_init(transfer_mode);
    emit_evt(USB_ON_RESET, 0);
    oracle_t ref = { 0, 0, 0, false, false };
    uint32_t rng = seed;

    for (int step = 0; step < steps; step++) {
        uint32_t r = xorshift32(&rng) % 10;
        if (r == 0) {
            emit_evt(USB_ON_RESET, 0);
            ref.addr = 0;
            ref.cfg = 0;
            ref.alt = 0;
            ref.ep_in_halted = false;
            ref.ep_out_halted = false;
            assert(s_dcd.address == 0);
            assert(!s_dev.configured);
        } else if (r == 1 && ref.cfg == 0) {
            uint8_t a = (uint8_t)(xorshift32(&rng) % 130);
            send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_ADDRESS, a, 0, 0);
            if (a > 127) {
                assert(s_dcd.eps[EP_MAP_IDX(0x00)].stalled);
            } else {
                assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
                assert(s_dcd.address == ref.addr);
                emit_evt(USB_ON_STATUS, 0);
                ref.addr = a;
                assert(s_dcd.address == ref.addr);
            }
        } else if (r == 2) {
            uint8_t c = (uint8_t)(1 + (xorshift32(&rng) % 3));
            send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, c, 0, 0);
            if (c > 2) {
                assert(s_dcd.eps[EP_MAP_IDX(0x00)].stalled);
            } else {
                assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
                emit_evt(USB_ON_STATUS, 0);
                ref.cfg = c;
                ref.alt = 0;
                ref.ep_in_halted = false;
                ref.ep_out_halted = false;
                assert(s_dev.configured);
            }
        } else if (r == 3 && ref.cfg > 0) {
            send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_CONFIGURATION, 0, 0, 1);
            drive_ep_in_to_completion(0);
            assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == 1);
            assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured[0] == ref.cfg);
            emit_evt(USB_ON_STATUS, 0);
        } else if (r == 4 && ref.cfg > 0) {
            uint8_t alt = (uint8_t)(xorshift32(&rng) % 3);
            send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, alt, 0, 0);
            assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
            emit_evt(USB_ON_STATUS, 0);
            ref.alt = alt;
            send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_GET_INTERFACE, 0, 0, 1);
            drive_ep_in_to_completion(0);
            assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured[0] == ref.alt);
            emit_evt(USB_ON_STATUS, 0);
        } else if (r == 5) {
            uint16_t wl = (uint16_t)(1 + (xorshift32(&rng) % 24));
            bool use_str = (xorshift32(&rng) & 1u) != 0;
            uint16_t wv = use_str ? (uint16_t)((USB_DT_STRING << 8) | 2) : (uint16_t)(USB_DT_DEVICE << 8);
            uint16_t wi = use_str ? 0x0409 : 0;
            const uint8_t *exp_buf = use_str ? s_str_16 : s_dev_desc;
            uint32_t exp_full = use_str ? sizeof(s_str_16) : sizeof(s_dev_desc);
            uint32_t exp_len = wl < exp_full ? wl : exp_full;
            send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR, wv, wi, wl);
            drive_ep_in_to_completion(0);
            assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == exp_len);
            assert(memcmp(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured, exp_buf, exp_len) == 0);
            bool need_zlp = (exp_len > 0) && (exp_len < wl) && ((exp_len % EP0_MPS) == 0);
            if (!transfer_mode) {
                uint32_t pkts = s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_count;
                assert(pkts > 0);
                if (need_zlp) {
                    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[pkts - 1] == 0);
                } else {
                    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[pkts - 1] != 0);
                }
            } else {
                assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_zlp_req == ((exp_len > 0) && (exp_len < wl)));
            }
            emit_evt(USB_ON_STATUS, 0);
        } else if (r == 6) {
            uint16_t wl = (uint16_t)(xorshift32(&rng) % 20);
            uint8_t buf[20];
            for (uint16_t i = 0; i < wl; i++) buf[i] = (uint8_t)(rng + i);
            int prev_proc = s_vendor_proc_count;
            send_setup(USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE, 0x55, 0, 0, wl);
            if (wl > 0) {
                drive_ep_out_packets(0, buf, wl);
            }
            assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
            emit_evt(USB_ON_STATUS, 0);
            assert(s_vendor_proc_count == prev_proc + 1);
            if (wl > 0) {
                assert(memcmp(s_vendor_out_buf, buf, wl) == 0);
            }
        } else if (r == 7 && ref.cfg > 0) {
            uint8_t ep_num = ref.cfg;
            uint8_t ep_in = (uint8_t)(ep_num | USB_DIR_IN);
            if (ref.ep_in_halted) {
                send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_ENDPOINT, USB_REQ_CLEAR_FEATURE,
                           USB_ENDPOINT_HALT, ep_in, 0);
                emit_evt(USB_ON_STATUS, 0);
                ref.ep_in_halted = false;
                assert(!s_dcd.eps[EP_MAP_IDX(ep_in)].stalled);
            } else if ((xorshift32(&rng) & 3u) == 0) {
                assert(vk_usbd_ep_stall(&s_dev, ep_in) == VSF_ERR_NONE);
                ref.ep_in_halted = true;
                assert(s_dcd.eps[EP_MAP_IDX(ep_in)].stalled);
            } else {
                uint32_t len = 1 + (xorshift32(&rng) % 20);
                bool zlp = (xorshift32(&rng) & 1u) != 0;
                uint8_t buf[20];
                for (uint32_t i = 0; i < len; i++) buf[i] = (uint8_t)(step + i);
                mock_ep_t *e = &s_dcd.eps[EP_MAP_IDX(ep_in)];
                e->tx_captured_len = 0;
                e->tx_pkt_count = 0;
                int cb = 0;
                vk_usbd_trans_t tr;
                memset(&tr, 0, sizeof(tr));
                tr.ep = ep_in;
                tr.use_as__vsf_mem_t.buffer = buf;
                tr.use_as__vsf_mem_t.size = len;
                tr.zlp = zlp;
                tr.on_finish = on_ep_finish;
                tr.param = &cb;
                assert(vk_usbd_ep_send(&s_dev, &tr) == VSF_ERR_NONE);
                drive_ep_in_to_completion(ep_num);
                assert(cb == 1);
                assert(e->tx_captured_len == len);
                assert(memcmp(e->tx_captured, buf, len) == 0);
                assert(s_dev.trans_list.head == NULL);
            }
        } else if (r == 8 && ref.cfg > 0) {
            uint8_t ep_num = ref.cfg;
            uint32_t cap = 1 + (xorshift32(&rng) % 20);
            uint32_t actual = 1 + (xorshift32(&rng) % cap);
            uint8_t src[20];
            uint8_t dst[20];
            for (uint32_t i = 0; i < actual; i++) src[i] = (uint8_t)(0x5A ^ (step + i));
            memset(dst, 0, sizeof(dst));
            int cb = 0;
            vk_usbd_trans_t tr;
            memset(&tr, 0, sizeof(tr));
            tr.ep = ep_num;
            tr.use_as__vsf_mem_t.buffer = dst;
            tr.use_as__vsf_mem_t.size = cap;
            tr.on_finish = on_ep_finish;
            tr.param = &cb;
            assert(vk_usbd_ep_recv(&s_dev, &tr) == VSF_ERR_NONE);
            drive_ep_out_packets(ep_num, src, actual);
            assert(cb == 1);
            assert(memcmp(dst, src, actual) == 0);
            assert(tr.use_as__vsf_mem_t.size == cap - actual);
            assert(s_dev.trans_list.head == NULL);
        } else {
            emit_evt(USB_ON_SUSPEND, 0);
            emit_evt(USB_ON_RESUME, 0);
        }
    }
    printf("[PASS] random_diff (seed=0x%x, steps=%d, transfer_mode=%d)\n", seed, steps, (int)transfer_mode);
}

static void test_ep0_data_start_fail(bool transfer_mode)
{
    harness_init(transfer_mode);
    emit_evt(USB_ON_RESET, 0);

    s_dcd.fail_next_ep0_in = true;
    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_DEVICE << 8) | 0, 0, USB_DT_DEVICE_SIZE);
    assert(!s_dcd.fail_next_ep0_in);
    assert(s_dev.trans_list.head == NULL);
    assert(!s_dcd.eps[EP_MAP_IDX(0x80)].tx_armed);
    assert(s_dcd.status_stage_count == 0);
    assert(s_dcd.eps[EP_MAP_IDX(0x00)].stalled && s_dcd.eps[EP_MAP_IDX(0x80)].stalled);

    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_DEVICE << 8) | 0, 0, USB_DT_DEVICE_SIZE);
    drive_ep_in_to_completion(0);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == USB_DT_DEVICE_SIZE);
    assert(memcmp(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured, s_dev_desc, USB_DT_DEVICE_SIZE) == 0);
    assert(s_dcd.status_stage_count == 1 && !s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_dev.trans_list.head == NULL);

    uint8_t vpayload[12];
    for (int i = 0; i < 12; i++) {
        vpayload[i] = (uint8_t)(0xB0 + i);
    }
    s_dcd.fail_next_ep0_out = true;
    send_setup(USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE, 0x42, 0, 0, sizeof(vpayload));
    assert(!s_dcd.fail_next_ep0_out);
    assert(s_dev.trans_list.head == NULL);
    assert(!s_dcd.eps[EP_MAP_IDX(0x00)].rx_armed);
    assert(s_dcd.status_stage_count == 0);
    assert(s_dcd.eps[EP_MAP_IDX(0x00)].stalled && s_dcd.eps[EP_MAP_IDX(0x80)].stalled);

    int prev_proc = s_vendor_proc_count;
    send_setup(USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE, 0x42, 0, 0, sizeof(vpayload));
    drive_ep_out_packets(0, vpayload, sizeof(vpayload));
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_vendor_proc_count == prev_proc + 1);
    assert(memcmp(s_vendor_out_buf, vpayload, sizeof(vpayload)) == 0);
    assert(s_dev.trans_list.head == NULL);

    printf("[PASS] ep0_data_start_fail (transfer_mode=%d)\n", (int)transfer_mode);
}

static const uint8_t s_dev_2ifs_desc[USB_DT_DEVICE_SIZE] = {
    USB_DESC_DEV(0x0200, 0x00, 0x00, 0x00, EP0_MPS, 0x1234, 0x5679, 0x0100, 0, 0, 0, 1)
};

static const uint8_t s_cfg_2ifs_desc[USB_DT_CONFIG_SIZE + 2 * USB_DT_INTERFACE_SIZE + 2 * USB_DT_ENDPOINT_SIZE] = {
    USB_DESC_CFG(sizeof(s_cfg_2ifs_desc), 2, 1, 0, USB_CONFIG_ATT_ONE, 50)
    USB_DESC_IFS(0, 0, 1, 0xFF, 0x00, 0x00, 0)
    USB_DESC_EP(0x81, USB_ENDPOINT_XFER_BULK, DATA_MPS, 0)
    USB_DESC_IFS(1, 0, 1, 0xFF, 0x00, 0x00, 0)
    USB_DESC_EP(0x01, USB_ENDPOINT_XFER_BULK, DATA_MPS, 0)
};

static vk_usbd_desc_t s_2ifs_descs[] = {
    VSF_USBD_DESC_DEVICE(s_dev_2ifs_desc, sizeof(s_dev_2ifs_desc)),
    VSF_USBD_DESC_CONFIG(0, s_cfg_2ifs_desc, sizeof(s_cfg_2ifs_desc)),
};

static int s_2ifs_init_cnt[2];
static int s_2ifs_fini_cnt[2];
static bool s_2ifs_fail_idx1;

static vsf_err_t two_ifs_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    uint_fast8_t idx = vk_usbd_get_ifs_no(dev, ifs);
    s_2ifs_init_cnt[idx]++;
    if ((idx == 1) && s_2ifs_fail_idx1) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t two_ifs_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    uint_fast8_t idx = vk_usbd_get_ifs_no(dev, ifs);
    s_2ifs_fini_cnt[idx]++;
    return VSF_ERR_NONE;
}

static const vk_usbd_class_op_t s_2ifs_cls_op = {
    .init = two_ifs_init,
    .fini = two_ifs_fini,
};

static void test_set_cfg_multi_ifs_rollback(void)
{
    vk_usbd_ifs_t ifs[2];
    vk_usbd_cfg_t cfg[1];
    vk_usbd_dev_t dev;

    memset(&s_dcd, 0, sizeof(s_dcd));
    memset(ifs, 0, sizeof(ifs));
    memset(cfg, 0, sizeof(cfg));
    memset(&dev, 0, sizeof(dev));
    memset(s_2ifs_init_cnt, 0, sizeof(s_2ifs_init_cnt));
    memset(s_2ifs_fini_cnt, 0, sizeof(s_2ifs_fini_cnt));
    s_2ifs_fail_idx1 = true;

    ifs[0].class_op = &s_2ifs_cls_op;
    ifs[1].class_op = &s_2ifs_cls_op;
    cfg[0].num_of_ifs = 2;
    cfg[0].ifs = ifs;

    dev.speed = 1;
    dev.num_of_config = 1;
    dev.config = cfg;
    dev.num_of_desc = (uint8_t)(sizeof(s_2ifs_descs) / sizeof(s_2ifs_descs[0]));
    dev.desc = s_2ifs_descs;
    dev.drv = &s_mock_drv;

    vk_usbd_init(&dev);
    vk_usbd_connect(&dev);
    emit_evt(USB_ON_RESET, 0);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    assert(s_2ifs_init_cnt[0] == 1 && s_2ifs_init_cnt[1] == 1);
    assert(s_2ifs_fini_cnt[0] == 1 && s_2ifs_fini_cnt[1] == 0);
    assert(!ifs[0].is_inited && !ifs[1].is_inited);
    assert(!dev.configured);
    assert(s_dcd.status_stage_count == 0);
    assert(s_dcd.eps[EP_MAP_IDX(0x00)].stalled && s_dcd.eps[EP_MAP_IDX(0x80)].stalled);

    emit_evt(USB_ON_RESET, 0);
    assert(s_2ifs_fini_cnt[0] == 1 && s_2ifs_fini_cnt[1] == 0);

    s_2ifs_fail_idx1 = false;
    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    assert(s_2ifs_init_cnt[0] == 2 && s_2ifs_init_cnt[1] == 2);
    assert(ifs[0].is_inited && ifs[1].is_inited);
    assert(!dev.configured);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(dev.configured);

    emit_evt(USB_ON_RESET, 0);
    assert(s_2ifs_fini_cnt[0] == 2 && s_2ifs_fini_cnt[1] == 1);
    assert(!ifs[0].is_inited && !ifs[1].is_inited);
    assert(!dev.configured);

    vk_usbd_fini(&dev);
    printf("[PASS] set_cfg_multi_ifs_rollback\n");
}

static void test_staged_cfg_and_ifs_switch(bool transfer_mode)
{
    harness_init(transfer_mode);
    emit_evt(USB_ON_RESET, 0);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    assert(s_dev.configuration == 0);
    assert(!s_dev.configured);
    assert(s_cls_init_count == 1 && s_cls_fini_count == 0);
    assert(s_ifs_cfg1[0].is_inited);
    assert(s_dcd.eps[EP_MAP_IDX(0x81)].added && s_dcd.eps[EP_MAP_IDX(0x01)].added);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);

    emit_evt(USB_ON_STATUS, 0);
    assert(s_dev.configured);
    assert(s_cls_init_count == 1 && s_cls_fini_count == 0);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_SET_INTERFACE, 1, 0, 0);
    assert(s_ifs_cfg1[0].alternate_setting == 1);
    assert(s_cls_prep_count == 1 && s_cls_proc_count == 0);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_ifs_cfg1[0].alternate_setting == 1);
    assert(s_cls_proc_count == 1);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 2, 0, 0);
    assert(s_dev.configuration == 1);
    assert(!s_dev.configured);
    assert(s_cls_fini_count == 1 && s_cls_init_count == 2);
    assert(!s_ifs_cfg1[0].is_inited && s_ifs_cfg2[0].is_inited);
    assert(s_dcd.eps[EP_MAP_IDX(0x82)].added && s_dcd.eps[EP_MAP_IDX(0x02)].added);

    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_DEVICE << 8) | 0, 0, USB_DT_DEVICE_SIZE);
    drive_ep_in_to_completion(0);
    emit_evt(USB_ON_STATUS, 0);
    assert(!s_dev.configured);
    assert(s_dev.configuration == 1);
    assert(s_ifs_cfg2[0].is_inited);
    assert(s_cls_fini_count == 1);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    assert(s_cls_fini_count == 2 && s_cls_init_count == 3);
    assert(!s_ifs_cfg2[0].is_inited && s_ifs_cfg1[0].is_inited);
    assert(!s_dev.configured);
    emit_evt(USB_ON_STATUS, 0);
    assert(s_dev.configured);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 2, 0, 0);
    assert(s_cls_fini_count == 3 && s_cls_init_count == 4);
    assert(!s_dev.configured);
    assert(s_ifs_cfg2[0].is_inited);

    emit_evt(USB_ON_RESET, 0);
    assert(s_cls_fini_count == 4);
    assert(!s_ifs_cfg2[0].is_inited);
    assert(!s_dev.configured);
    assert(s_dev.configuration == 0);
    assert(!s_dcd.eps[EP_MAP_IDX(0x82)].added && !s_dcd.eps[EP_MAP_IDX(0x02)].added);

    vk_usbd_fini(&s_dev);
    printf("[PASS] staged_cfg_and_ifs_switch (transfer_mode=%d)\n", (int)transfer_mode);
}

static void test_multipkt_byte_content(bool transfer_mode)
{
    harness_init(transfer_mode);
    emit_evt(USB_ON_RESET, 0);

    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_STRING << 8) | 2, 0x0409, 24);
    drive_ep_in_to_completion(0);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == 16);
    assert(memcmp(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured, s_str_16, 16) == 0);
    assert(memcmp(s_str_16, s_str_16 + 8, 8) != 0);
    if (!transfer_mode) {
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_count == 3);
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[0] == 8);
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[1] == 8);
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[2] == 0);
    } else {
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_zlp_req);
    }
    emit_evt(USB_ON_STATUS, 0);

    send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_GET_DESCRIPTOR,
               (USB_DT_STRING << 8) | 2, 0x0409, 12);
    drive_ep_in_to_completion(0);
    assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured_len == 12);
    assert(memcmp(s_dcd.eps[EP_MAP_IDX(0x80)].tx_captured, s_str_16, 12) == 0);
    if (!transfer_mode) {
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_count == 2);
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[0] == 8);
        assert(s_dcd.eps[EP_MAP_IDX(0x80)].tx_pkt_lens[1] == 4);
    }
    emit_evt(USB_ON_STATUS, 0);

    uint8_t vout_full[16];
    for (int i = 0; i < 16; i++) vout_full[i] = (uint8_t)(0x40 + i);
    memset(s_vendor_out_buf, 0, sizeof(s_vendor_out_buf));
    send_setup(USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE, 0x42, 0, 0, 16);
    drive_ep_out_packets(0, vout_full, 16);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(memcmp(s_vendor_out_buf, vout_full, 16) == 0);

    uint8_t vout_short[11];
    for (int i = 0; i < 11; i++) vout_short[i] = (uint8_t)(0xC0 + i);
    memset(s_vendor_out_buf, 0xEE, sizeof(s_vendor_out_buf));
    send_setup(USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE, 0x42, 0, 0, 16);
    drive_ep_out_packets(0, vout_short, 11);
    assert(s_dcd.status_stage_count == 1 && s_dcd.last_status_is_in);
    emit_evt(USB_ON_STATUS, 0);
    assert(memcmp(s_vendor_out_buf, vout_short, 11) == 0);

    send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
    emit_evt(USB_ON_STATUS, 0);

    uint8_t ep_in_src[16];
    for (int i = 0; i < 16; i++) ep_in_src[i] = (uint8_t)(0x21 + i * 3);
    mock_ep_t *ein = &s_dcd.eps[EP_MAP_IDX(0x81)];
    ein->tx_captured_len = 0;
    ein->tx_pkt_count = 0;
    int cb = 0;
    vk_usbd_trans_t tx_tr;
    memset(&tx_tr, 0, sizeof(tx_tr));
    tx_tr.ep = 0x81;
    tx_tr.use_as__vsf_mem_t.buffer = ep_in_src;
    tx_tr.use_as__vsf_mem_t.size = 16;
    tx_tr.zlp = true;
    tx_tr.on_finish = on_ep_finish;
    tx_tr.param = &cb;
    assert(vk_usbd_ep_send(&s_dev, &tx_tr) == VSF_ERR_NONE);
    drive_ep_in_to_completion(1);
    assert(cb == 1);
    assert(ein->tx_captured_len == 16);
    assert(memcmp(ein->tx_captured, ep_in_src, 16) == 0);
    if (!transfer_mode) {
        assert(ein->tx_pkt_count == 3);
        assert(ein->tx_pkt_lens[0] == 8);
        assert(ein->tx_pkt_lens[1] == 8);
        assert(ein->tx_pkt_lens[2] == 0);
    }

    uint8_t ep_out_src[13];
    uint8_t ep_out_dst[16];
    for (int i = 0; i < 13; i++) ep_out_src[i] = (uint8_t)(0x81 + i * 5);
    memset(ep_out_dst, 0xAA, sizeof(ep_out_dst));
    cb = 0;
    vk_usbd_trans_t rx_tr;
    memset(&rx_tr, 0, sizeof(rx_tr));
    rx_tr.ep = 0x01;
    rx_tr.use_as__vsf_mem_t.buffer = ep_out_dst;
    rx_tr.use_as__vsf_mem_t.size = 16;
    rx_tr.on_finish = on_ep_finish;
    rx_tr.param = &cb;
    assert(vk_usbd_ep_recv(&s_dev, &rx_tr) == VSF_ERR_NONE);
    drive_ep_out_packets(1, ep_out_src, 13);
    assert(cb == 1);
    assert(memcmp(ep_out_dst, ep_out_src, 13) == 0);
    assert(rx_tr.use_as__vsf_mem_t.size == 3);

    vk_usbd_fini(&s_dev);
    printf("[PASS] multipkt_byte_content (transfer_mode=%d)\n", (int)transfer_mode);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--probe-oob") == 0) {
        harness_init(false);
        emit_evt(USB_ON_RESET, 0);
        send_setup(USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE, USB_REQ_SET_CONFIGURATION, 1, 0, 0);
        emit_evt(USB_ON_STATUS, 0);
        send_setup(USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_INTERFACE, USB_REQ_GET_INTERFACE, 0, 1, 1);
        return 0;
    }

    if (argc > 1 && strcmp(argv[1], "--only-72") == 0) {
        test_ep0_data_start_fail(false);
        test_ep0_data_start_fail(true);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--only-73") == 0) {
        test_set_cfg_multi_ifs_rollback();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--only-83") == 0) {
        test_staged_cfg_and_ifs_switch(false);
        test_staged_cfg_and_ifs_switch(true);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--only-93") == 0) {
        test_multipkt_byte_content(false);
        test_multipkt_byte_content(true);
        return 0;
    }

    test_targeted_conformance(false);
    test_targeted_conformance(true);
    test_ep0_data_start_fail(false);
    test_ep0_data_start_fail(true);
    test_set_cfg_multi_ifs_rollback();
    test_staged_cfg_and_ifs_switch(false);
    test_staged_cfg_and_ifs_switch(true);
    test_multipkt_byte_content(false);
    test_multipkt_byte_content(true);
    probe_confirmed_defects();
    test_random_diff(0x12345678u, 5000, false);
    test_random_diff(0x9E3779B9u, 5000, true);
    test_random_diff(0xCAFEBABEu, 5000, false);
    test_random_diff(0xDEADBEEFu, 5000, true);
    printf("ALL USBD DIFF TESTS PASSED\n");
    return 0;
}
