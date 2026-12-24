/* @cbmc-json {"sources": ["source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "source/service/simple_stream/vsf_simple_stream.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_USBD_MSC=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 4, "cfg": "usb_ext", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/device/class/MSC/vsf_usbd_MSC.c
 * and real service/simple_stream/vsf_simple_stream.c:
 * 1. vk_usbd_msc.fini disconnects TX and RX on msc->stream, terminates msc->eda,
 *    and clears msc->dev / is_stream / is_scsi_done / is_data_done cleanly.
 * 2. vk_usbd_msc.fini handles msc->stream == NULL safely without NULL deref.
 * 3. Re-init after fini succeeds cleanly and request_prepare checks GET_MAX_LUN bounds. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_MSC_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/MSC/vsf_usbd_MSC.h"

static uint32_t __msc_eda_init_cnt = 0u;
static uint32_t __msc_eda_fini_cnt = 0u;
static vsf_eda_t *__msc_last_eda_fini = NULL;
static uint32_t __msc_tx_disconnect_evt_cnt = 0u;
static uint32_t __msc_rx_disconnect_evt_cnt = 0u;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)this_ptr;
    (void)priority;
    (void)feature;
    __msc_eda_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    __msc_eda_fini_cnt++;
    __msc_last_eda_fini = this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

int_fast32_t vsf_eda_get_return_value(void) { return 0; }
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

static void __stub_stream_init(vsf_stream_t *stream) { (void)stream; }
static const vsf_stream_op_t __stub_stream_op = {
    .init = __stub_stream_init,
};

static void __tx_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    (void)stream;
    (void)param;
    if (evt == VSF_STREAM_ON_DISCONNECT) {
        __msc_tx_disconnect_evt_cnt++;
    }
}

static void __rx_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    (void)stream;
    (void)param;
    if (evt == VSF_STREAM_ON_DISCONNECT) {
        __msc_rx_disconnect_evt_cnt++;
    }
}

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

static void __verify_fini_with_stream(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_msc_t *msc, vsf_stream_t *stream)
{
    bool tx_conn = (__nondet_u8() & 1u) != 0u;
    bool rx_conn = (__nondet_u8() & 1u) != 0u;
    msc->is_stream = (__nondet_u8() & 1u) != 0u;
    msc->is_scsi_done = (__nondet_u8() & 1u) != 0u;
    msc->is_data_done = (__nondet_u8() & 1u) != 0u;

    vsf_stream_init(stream);
    stream->tx.evthandler = __tx_evthandler;
    stream->rx.evthandler = __rx_evthandler;
    if (tx_conn) {
        vsf_stream_connect_tx(stream);
    }
    if (rx_conn) {
        vsf_stream_connect_rx(stream);
    }

    __CPROVER_assert(vk_usbd_msc.fini(dev, ifs) == VSF_ERR_NONE, "MSC fini succeeds");
    __CPROVER_assert(!vsf_stream_is_tx_connected(stream), "MSC fini disconnects TX stream");
    __CPROVER_assert(!vsf_stream_is_rx_connected(stream), "MSC fini disconnects RX stream");
    if (tx_conn && rx_conn) {
        __CPROVER_assert(__msc_rx_disconnect_evt_cnt == 1u,
                         "RX notified on TX disconnect when both were connected");
    }
    __CPROVER_assert(__msc_eda_fini_cnt == 1u, "MSC fini terminates EDA once");
    __CPROVER_assert(__msc_last_eda_fini == &msc->eda, "MSC fini targets msc->eda");
    __CPROVER_assert(msc->dev == NULL, "MSC fini clears msc->dev");
    __CPROVER_assert(!msc->is_stream, "MSC fini clears is_stream");
    __CPROVER_assert(!msc->is_scsi_done, "MSC fini clears is_scsi_done");
    __CPROVER_assert(!msc->is_data_done, "MSC fini clears is_data_done");

    __CPROVER_assert(vk_usbd_msc.init(dev, ifs) == VSF_ERR_NONE, "MSC re-init succeeds after fini");
    __CPROVER_assert(msc->dev == dev, "MSC re-init restores msc->dev");
    __CPROVER_assert(__msc_eda_init_cnt == 2u, "MSC re-init re-initializes EDA");
}

static void __verify_fini_null_stream(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_msc_t *msc)
{
    msc->stream = NULL;
    msc->is_stream = true;
    msc->is_scsi_done = true;
    msc->is_data_done = true;

    __CPROVER_assert(vk_usbd_msc.fini(dev, ifs) == VSF_ERR_NONE, "MSC fini with NULL stream succeeds");
    __CPROVER_assert(__msc_eda_fini_cnt == 1u, "MSC fini stops EDA even with NULL stream");
    __CPROVER_assert(__msc_last_eda_fini == &msc->eda, "MSC fini targets msc->eda with NULL stream");
    __CPROVER_assert(msc->dev == NULL, "MSC fini clears msc->dev");
    __CPROVER_assert(!msc->is_stream && !msc->is_scsi_done && !msc->is_data_done,
                     "MSC fini clears state flags");
}

static void __verify_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_msc_t *msc)
{
    uint8_t breq = __nondet_u8();
    uint16_t wval = __nondet_u16();
    uint16_t wlen = __nondet_u16();
    dev->ctrl_handler.request = (struct usb_ctrlrequest_t){
        .bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
        .bRequest = breq,
        .wValue = wval,
        .wIndex = 0u,
        .wLength = wlen,
    };
    vsf_err_t err = vk_usbd_msc.request_prepare(dev, ifs);
    if (breq == USB_MSC_REQ_GET_MAX_LUN) {
        if ((wlen == 1u) && (wval == 0u)) {
            __CPROVER_assert(err == VSF_ERR_NONE, "valid GET_MAX_LUN succeeds");
            __CPROVER_assert(dev->ctrl_handler.trans.buffer == (uint8_t *)&msc->max_lun,
                             "GET_MAX_LUN points to max_lun");
            __CPROVER_assert(dev->ctrl_handler.trans.size == 1u, "GET_MAX_LUN size is 1");
        } else {
            __CPROVER_assert(err == VSF_ERR_FAIL, "invalid GET_MAX_LUN rejected");
        }
    } else {
        __CPROVER_assert(err == VSF_ERR_NOT_SUPPORT, "unsupported MSC request returns NOT_SUPPORT");
    }
}

int main(void)
{
    vsf_stream_t stream = { .op = &__stub_stream_op };
    vk_usbd_msc_t msc = {
        .ep_in = 0x81u,
        .ep_out = 0x01u,
        .max_lun = 0u,
        .stream = &stream,
    };
    vk_usbd_ifs_t ifs = { .class_op = &vk_usbd_msc, .class_param = &msc };
    vk_usbd_cfg_t cfg = { .num_of_ifs = 1u, .ifs = &ifs };
    vk_usbd_dev_t dev = { .num_of_config = 1u, .config = &cfg };

    __CPROVER_assert(vk_usbd_msc.init(&dev, &ifs) == VSF_ERR_NONE, "MSC init succeeds");
    __CPROVER_assert(msc.dev == &dev, "MSC init binds dev");

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 2u);
    if (scenario == 0u) {
        __verify_fini_with_stream(&dev, &ifs, &msc, &stream);
    } else if (scenario == 1u) {
        __verify_fini_null_stream(&dev, &ifs, &msc);
    } else {
        __verify_request_prepare(&dev, &ifs, &msc);
    }
    return 0;
}
