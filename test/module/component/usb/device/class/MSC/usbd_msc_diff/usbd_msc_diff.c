#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_MSC_CLASS_IMPLEMENT
#define __VSF_SCSI_CLASS_INHERIT__

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/MSC/vsf_usbd_MSC.h"

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            exit(1);                                                            \
        }                                                                       \
    } while (0)

static bool g_expect_assert = false;
static jmp_buf g_assert_jmp;

void usbd_msc_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_expect_assert) {
        g_expect_assert = false;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED ASSERT %s:%d: %s\n", file, line, expr);
    exit(2);
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
} evt_item_t;

#define MAX_EVTS 64
static evt_item_t g_evtq[MAX_EVTS];
static int g_evt_head = 0;
static int g_evt_tail = 0;
static int32_t g_eda_return_val = 0;

static void evtq_reset(void)
{
    g_evt_head = 0;
    g_evt_tail = 0;
    g_eda_return_val = 0;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    CHECK(g_evt_tail < MAX_EVTS);
    g_evtq[g_evt_tail++] = (evt_item_t){ .eda = pthis, .evt = VSF_EVT_INIT };
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    CHECK(g_evt_tail < MAX_EVTS);
    g_evtq[g_evt_tail++] = (evt_item_t){ .eda = pthis, .evt = evt };
    return VSF_ERR_NONE;
}

uintptr_t vsf_eda_get_return_value(void)
{
    return (uintptr_t)(intptr_t)g_eda_return_val;
}

static void drain_evts(void)
{
    while (g_evt_head < g_evt_tail) {
        evt_item_t item = g_evtq[g_evt_head++];
        item.eda->fn.evthandler(item.eda, item.evt);
    }
}

typedef struct {
    vk_usbd_trans_t *last_recv_trans;
    vk_usbd_trans_t *last_send_trans;
    vk_usbd_ep_stream_t *last_send_stream;
    vk_usbd_ep_stream_t *last_recv_stream;
    uint32_t send_stream_size;
    uint32_t recv_stream_size;
    int recv_count;
    int send_count;
    int send_stream_count;
    int recv_stream_count;
    int stall_count;
    int cancel_count;
    uint8_t last_stall_ep;
    uint8_t last_send_ep;
    uint32_t last_send_size;
    usb_msc_csw_t last_csw;
    bool csw_captured;
    int scsi_init_count;
    vk_scsi_t *last_scsi_init_dev;
    int scsi_exec_count;
    int scsi_exec_stream_count;
    bool scsi_prepare_has_buf;
    uint8_t scsi_buf[64];
    uint32_t scsi_buf_size;
} mock_usbd_t;

static mock_usbd_t g_mock;

static void mock_reset(void)
{
    memset(&g_mock, 0, sizeof(g_mock));
    evtq_reset();
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    g_mock.recv_count++;
    g_mock.last_recv_trans = trans;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    g_mock.send_count++;
    g_mock.last_send_trans = trans;
    g_mock.last_send_ep = trans->ep;
    g_mock.last_send_size = trans->size;
    if ((trans->buffer != NULL) && (trans->size == sizeof(usb_msc_csw_t))) {
        memcpy(&g_mock.last_csw, trans->buffer, sizeof(usb_msc_csw_t));
        g_mock.csw_captured = true;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_stall(vk_usbd_dev_t *dev, uint_fast8_t ep)
{
    (void)dev;
    g_mock.stall_count++;
    g_mock.last_stall_ep = (uint8_t)ep;
    return VSF_ERR_NONE;
}

void vk_usbd_ep_cancel(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    g_mock.cancel_count++;
    if (trans != NULL) {
        trans->on_finish = NULL;
        trans->param = NULL;
        trans->size = 0;
    }
}

vsf_err_t vk_usbd_ep_send_stream(vk_usbd_ep_stream_t *pthis, uint_fast32_t size)
{
    g_mock.send_stream_count++;
    g_mock.last_send_stream = pthis;
    g_mock.send_stream_size = size;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv_stream(vk_usbd_ep_stream_t *pthis, uint_fast32_t size)
{
    g_mock.recv_stream_count++;
    g_mock.last_recv_stream = pthis;
    g_mock.recv_stream_size = size;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_stream_init(vsf_stream_t *stream)
{
    (void)stream;
    return VSF_ERR_NONE;
}

vsf_err_t vk_scsi_init(vk_scsi_t *pthis)
{
    g_mock.scsi_init_count++;
    g_mock.last_scsi_init_dev = pthis;
    return VSF_ERR_NONE;
}

bool vk_scsi_prepare_buffer(vk_scsi_t *pthis, uint8_t *cbd, vsf_mem_t *mem)
{
    (void)pthis;
    (void)cbd;
    if (g_mock.scsi_prepare_has_buf) {
        mem->buffer = g_mock.scsi_buf;
        mem->size = g_mock.scsi_buf_size;
        return true;
    }
    mem->buffer = NULL;
    mem->size = 0;
    return false;
}

vsf_err_t vk_scsi_execute(vk_scsi_t *pthis, uint8_t *cbd, vsf_mem_t *mem)
{
    (void)pthis;
    (void)cbd;
    (void)mem;
    g_mock.scsi_exec_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vk_scsi_execute_stream(vk_scsi_t *pthis, uint8_t *cbd, vsf_stream_t *stream)
{
    (void)pthis;
    (void)cbd;
    (void)stream;
    g_mock.scsi_exec_stream_count++;
    return VSF_ERR_NONE;
}

static void deliver_cbw(vk_usbd_msc_t *msc, const usb_msc_cbw_t *cbw, uint32_t remain_size)
{
    CHECK(g_mock.last_recv_trans != NULL);
    memcpy(g_mock.last_recv_trans->buffer, cbw, sizeof(*cbw));
    g_mock.last_recv_trans->size = remain_size;
    g_mock.last_recv_trans->on_finish(g_mock.last_recv_trans->param);
    drain_evts();
    (void)msc;
}

static void complete_scsi_return(vk_usbd_msc_t *msc, int32_t ret)
{
    g_eda_return_val = ret;
    vsf_eda_post_evt(&msc->eda, VSF_EVT_RETURN);
    drain_evts();
}

static void complete_last_send(void)
{
    CHECK(g_mock.last_send_trans != NULL);
    vk_usbd_trans_t *t = g_mock.last_send_trans;
    g_mock.last_send_trans = NULL;
    t->on_finish(t->param);
    drain_evts();
}

static void test_ctrl_requests(void)
{
    mock_reset();
    vk_scsi_t scsi0 = { 0 };
    vk_scsi_t *scsi_arr[1] = { &scsi0 };
    vsf_stream_t stream = { 0 };
    vk_usbd_msc_t msc = {
        .ep_out = 0x01,
        .ep_in = 0x81,
        .max_lun = 0,
        .stream = &stream,
        .scsi_devs = scsi_arr,
    };
    vk_usbd_dev_t dev = { 0 };
    vk_usbd_ifs_t ifs = { .class_param = &msc };

    dev.ctrl_handler.request.bRequest = USB_MSC_REQ_GET_MAX_LUN;
    dev.ctrl_handler.request.wValue = 0;
    dev.ctrl_handler.request.wLength = 1;
    CHECK(vk_usbd_msc.request_prepare(&dev, &ifs) == VSF_ERR_NONE);
    CHECK(dev.ctrl_handler.trans.size == 1);
    CHECK(*dev.ctrl_handler.trans.buffer == 0);

    dev.ctrl_handler.request.wLength = 2;
    CHECK(vk_usbd_msc.request_prepare(&dev, &ifs) == VSF_ERR_FAIL);

    dev.ctrl_handler.request.wLength = 1;
    dev.ctrl_handler.request.wValue = 1;
    CHECK(vk_usbd_msc.request_prepare(&dev, &ifs) == VSF_ERR_FAIL);

    dev.ctrl_handler.request.bRequest = USB_MSC_REQ_RESET;
    dev.ctrl_handler.request.wValue = 0;
    dev.ctrl_handler.request.wLength = 0;
    CHECK(vk_usbd_msc.request_prepare(&dev, &ifs) == VSF_ERR_NONE);
    dev.ctrl_handler.request.wLength = 1;
    CHECK(vk_usbd_msc.request_prepare(&dev, &ifs) == VSF_ERR_FAIL);
}

static void test_normal_in_out_stream_and_errors(void)
{
    mock_reset();
    vk_scsi_t scsi0 = { 0 };
    vk_scsi_t *scsi_arr[1] = { &scsi0 };
    vsf_stream_t stream = { 0 };
    vk_usbd_msc_t msc = {
        .ep_out = 0x01,
        .ep_in = 0x81,
        .max_lun = 0,
        .stream = &stream,
        .scsi_devs = scsi_arr,
    };
    vk_usbd_dev_t dev = { 0 };
    vk_usbd_ifs_t ifs = { .class_param = &msc };

    CHECK(vk_usbd_msc.init(&dev, &ifs) == VSF_ERR_NONE);
    drain_evts();
    CHECK(g_mock.recv_count == 1);

    g_mock.scsi_prepare_has_buf = true;
    g_mock.scsi_buf_size = 36;
    usb_msc_cbw_t cbw = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = cpu_to_le32(0x11223344),
        .dCBWDataTransferLength = cpu_to_le32(36),
        .bmCBWFlags = USB_DIR_IN,
        .bCBWLUN = 0,
        .bCBWCBLength = 6,
    };
    deliver_cbw(&msc, &cbw, 0);
    CHECK(g_mock.scsi_init_count == 1);
    complete_scsi_return(&msc, 0);
    CHECK(g_mock.scsi_exec_count == 1);
    complete_scsi_return(&msc, 36);
    CHECK(g_mock.send_count == 1);
    CHECK(g_mock.last_send_size == 36);
    complete_last_send();
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWSignature == cpu_to_le32(USB_MSC_CSW_SIGNATURE));
    CHECK(g_mock.last_csw.dCSWTag == cpu_to_le32(0x11223344));
    CHECK(g_mock.last_csw.dCSWDataResidue == 0);
    CHECK(g_mock.last_csw.dCSWStatus == USB_MSC_CSW_OK);
    complete_last_send();
    CHECK(g_mock.recv_count == 2);

    g_mock.csw_captured = false;
    g_mock.scsi_prepare_has_buf = false;
    cbw.dCBWTag = cpu_to_le32(0x22334455);
    cbw.dCBWDataTransferLength = cpu_to_le32(512);
    cbw.bmCBWFlags = USB_DIR_IN;
    deliver_cbw(&msc, &cbw, 0);
    CHECK(g_mock.send_stream_count == 1);
    CHECK(g_mock.scsi_exec_stream_count == 1);
    g_mock.last_send_stream->callback.on_finish(g_mock.last_send_stream->callback.param);
    CHECK(!g_mock.csw_captured);
    complete_scsi_return(&msc, 512);
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWStatus == USB_MSC_CSW_OK);
    CHECK(g_mock.last_csw.dCSWDataResidue == 0);
    complete_last_send();

    g_mock.csw_captured = false;
    cbw.dCBWTag = cpu_to_le32(0x33445566);
    deliver_cbw(&msc, &cbw, 0);
    complete_scsi_return(&msc, 512);
    CHECK(!g_mock.csw_captured);
    g_mock.last_send_stream->callback.on_finish(g_mock.last_send_stream->callback.param);
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWStatus == USB_MSC_CSW_OK);
    complete_last_send();

    g_mock.csw_captured = false;
    cbw.dCBWSignature = cpu_to_le32(0xDEADBEEF);
    cbw.dCBWDataTransferLength = cpu_to_le32(64);
    cbw.bmCBWFlags = USB_DIR_IN;
    deliver_cbw(&msc, &cbw, 0);
    CHECK(g_mock.last_send_size == 0);
    complete_last_send();
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWStatus == USB_MSC_CSW_PHASE_ERROR);
    complete_last_send();
}

static void test_bug_repros_nonfatal(void)
{
    mock_reset();
    vk_scsi_t scsi0 = { 0 };
    vk_scsi_t *scsi_arr[1] = { &scsi0 };
    vsf_stream_t stream = { 0 };
    vk_usbd_msc_t msc = {
        .ep_out = 0x01,
        .ep_in = 0x81,
        .max_lun = 0,
        .stream = &stream,
        .scsi_devs = scsi_arr,
    };
    vk_usbd_dev_t dev = { 0 };
    vk_usbd_ifs_t ifs = { .class_param = &msc };
    vk_usbd_mscbot_scsi_config(&msc, 0, true);

    CHECK(vk_usbd_msc.init(&dev, &ifs) == VSF_ERR_NONE);
    drain_evts();

    g_mock.csw_captured = false;
    usb_msc_cbw_t cbw = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = cpu_to_le32(0x44556677),
        .dCBWDataTransferLength = 0,
        .bmCBWFlags = USB_DIR_IN,
        .bCBWLUN = 0,
        .bCBWCBLength = 6,
    };
    deliver_cbw(&msc, &cbw, 0);
    complete_scsi_return(&msc, 0);
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWStatus == USB_MSC_CSW_OK);
    complete_last_send();

    g_mock.csw_captured = false;
    g_mock.scsi_prepare_has_buf = true;
    g_mock.scsi_buf_size = 8;
    cbw.dCBWTag = cpu_to_le32(0x55667788);
    cbw.dCBWDataTransferLength = cpu_to_le32(8);
    cbw.bmCBWFlags = USB_DIR_IN;
    deliver_cbw(&msc, &cbw, 0);
    complete_scsi_return(&msc, 12);
    complete_last_send();
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWDataResidue == 0);
    complete_last_send();

    g_mock.csw_captured = false;
    g_mock.stall_count = 0;
    cbw.dCBWTag = cpu_to_le32(0x66778899);
    cbw.dCBWDataTransferLength = cpu_to_le32(64);
    cbw.bmCBWFlags = USB_DIR_OUT;
    cbw.dCBWSignature = 0;
    deliver_cbw(&msc, &cbw, 0);
    CHECK(g_mock.stall_count == 1);
    CHECK(g_mock.last_stall_ep == 0x01);
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWStatus == USB_MSC_CSW_PHASE_ERROR);
    complete_last_send();

    g_mock.csw_captured = false;
    g_mock.cancel_count = 0;
    cbw.dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE);
    cbw.dCBWTag = cpu_to_le32(0x77001122);
    cbw.dCBWDataTransferLength = 0;
    cbw.bmCBWFlags = USB_DIR_IN;
    deliver_cbw(&msc, &cbw, 0);
    dev.ctrl_handler.request.bRequest = USB_MSC_REQ_RESET;
    dev.ctrl_handler.request.wValue = 0;
    dev.ctrl_handler.request.wLength = 0;
    CHECK(vk_usbd_msc.request_prepare(&dev, &ifs) == VSF_ERR_NONE);
    CHECK(g_mock.cancel_count == 1);
    complete_scsi_return(&msc, 0);
    CHECK(!g_mock.csw_captured);
}

static void repro_lun_oob(void)
{
    mock_reset();
    vk_scsi_t scsi0 = { 0 };
    vk_scsi_t **scsi_arr = (vk_scsi_t **)calloc(1, sizeof(vk_scsi_t *));
    CHECK(scsi_arr != NULL);
    scsi_arr[0] = &scsi0;
    vsf_stream_t stream = { 0 };
    vk_usbd_msc_t msc = {
        .ep_out = 0x01,
        .ep_in = 0x81,
        .max_lun = 0,
        .stream = &stream,
        .scsi_devs = scsi_arr,
    };
    vk_usbd_dev_t dev = { 0 };
    vk_usbd_ifs_t ifs = { .class_param = &msc };

    CHECK(vk_usbd_msc.init(&dev, &ifs) == VSF_ERR_NONE);
    drain_evts();

    usb_msc_cbw_t cbw = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = cpu_to_le32(0x778899AA),
        .dCBWDataTransferLength = 0,
        .bmCBWFlags = 0,
        .bCBWLUN = 5,
        .bCBWCBLength = 6,
    };
    deliver_cbw(&msc, &cbw, 0);
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWStatus == USB_MSC_CSW_FAIL);
    free(scsi_arr);
}

static void repro_lun_shift(void)
{
    mock_reset();
    vk_scsi_t scsi0 = { 0 };
    vk_scsi_t *scsi_arr[1] = { &scsi0 };
    vsf_stream_t stream = { 0 };
    vk_usbd_msc_t msc = {
        .ep_out = 0x01,
        .ep_in = 0x81,
        .max_lun = 0,
        .stream = &stream,
        .scsi_devs = scsi_arr,
    };
    vk_usbd_dev_t dev = { 0 };
    vk_usbd_ifs_t ifs = { .class_param = &msc };

    CHECK(vk_usbd_msc.init(&dev, &ifs) == VSF_ERR_NONE);
    drain_evts();

    usb_msc_cbw_t cbw = {
        .dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE),
        .dCBWTag = cpu_to_le32(0x8899AABB),
        .dCBWDataTransferLength = 0,
        .bmCBWFlags = 0,
        .bCBWLUN = 32,
        .bCBWCBLength = 6,
    };
    deliver_cbw(&msc, &cbw, 0);
    CHECK(g_mock.csw_captured);
    CHECK(g_mock.last_csw.dCSWStatus == USB_MSC_CSW_FAIL);
}

int main(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "--repro-lun-oob") == 0)) {
        repro_lun_oob();
        return 0;
    }
    if ((argc > 1) && (strcmp(argv[1], "--repro-lun-shift") == 0)) {
        repro_lun_shift();
        return 0;
    }

    test_ctrl_requests();
    test_normal_in_out_stream_and_errors();
    test_bug_repros_nonfatal();
    repro_lun_oob();
    repro_lun_shift();
    printf("usbd_msc_diff: PASS\n");
    return 0;
}
