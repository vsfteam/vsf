#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_DFU_CLASS_IMPLEMENT

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "component/usb/vsf_usb_cfg.h"
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/DFU/vsf_usbd_DFU.h"

#define TEST_TRANSFER_SIZE  16
#define TEST_UPLOAD_SIZE    24
#define MAX_GEN_SLOTS       32

typedef enum {
    CB_MODE_ASYNC_ACCEPT = 0,
    CB_MODE_SYNC_OK      = 1,
    CB_MODE_REJECT       = 2,
} cb_mode_t;

typedef struct {
    int call_count;
    uint64_t async_accept_count;
    uint64_t sync_ok_count;
    uint64_t reject_count;
    uint32_t last_addr;
    uint8_t *last_buf;
    uint16_t last_size;
    cb_mode_t mode;
} cb_log_t;

static cb_log_t g_cb;

vsf_err_t vsf_usbd_dfu_download(vk_usbd_dfu_t *dfu, uint32_t addr, uint8_t *buffer, uint16_t size)
{
    g_cb.call_count++;
    g_cb.last_addr = addr;
    g_cb.last_buf = buffer;
    g_cb.last_size = size;
    if (g_cb.mode == CB_MODE_REJECT) {
        g_cb.reject_count++;
        return VSF_ERR_FAIL;
    }
    if (g_cb.mode == CB_MODE_SYNC_OK) {
        g_cb.sync_ok_count++;
        vk_usbd_dfu_downloaded(dfu, VSF_ERR_NONE);
        return VSF_ERR_NONE;
    }
    g_cb.async_accept_count++;
    return VSF_ERR_NONE;
}

typedef struct {
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ifs;
    vk_usbd_dfu_t dfu;
    uint8_t *buf;
} dut_t;

static void dut_setup(dut_t *d, uint8_t protocol, uint8_t attr, uint8_t poison_status)
{
    memset(d, 0, sizeof(*d));
    d->buf = (uint8_t *)malloc(TEST_TRANSFER_SIZE);
    assert(d->buf != NULL);
    memset(d->buf, 0xA5, TEST_TRANSFER_SIZE);

    d->dfu.protocol = protocol;
    d->dfu.attribute = attr;
    d->dfu.transfer_size = TEST_TRANSFER_SIZE;
    d->dfu.transfer_buffer = d->buf;
    d->dfu.status.bStatus = poison_status;

    d->ifs.class_op = &vk_usbd_dfu;
    d->ifs.class_param = &d->dfu;

    g_cb.call_count = 0;
    g_cb.mode = CB_MODE_ASYNC_ACCEPT;

    vsf_err_t err = vk_usbd_dfu.init(&d->dev, &d->ifs);
    assert(err == VSF_ERR_NONE);
}

static void dut_teardown(dut_t *d)
{
    vk_usbd_dfu.fini(&d->dev, &d->ifs);
    free(d->buf);
    d->buf = NULL;
}

typedef struct {
    vsf_err_t prep_err;
    vsf_err_t proc_err;
    uint32_t wire_size;
    uint8_t wire_data[64];
} ctrl_result_t;

static ctrl_result_t dut_ctrl_xfer(dut_t *d, uint8_t bmRequestType, uint8_t bRequest,
                                   uint16_t wValue, uint16_t wIndex, uint16_t wLength,
                                   const uint8_t *out_payload)
{
    ctrl_result_t r;
    memset(&r, 0, sizeof(r));

    struct usb_ctrlrequest_t *req = &d->dev.ctrl_handler.request;
    vk_usbd_trans_t *trans = &d->dev.ctrl_handler.trans;
    memset(req, 0, sizeof(*req));
    memset(trans, 0, sizeof(*trans));

    req->bRequestType = bmRequestType;
    req->bRequest = bRequest;
    req->wValue = wValue;
    req->wIndex = wIndex;
    req->wLength = wLength;

    r.prep_err = vk_usbd_dfu.request_prepare(&d->dev, &d->ifs);
    if (r.prep_err != VSF_ERR_NONE) {
        return r;
    }

    uint32_t xfer_len = trans->use_as__vsf_mem_t.size;
    if (xfer_len > wLength) {
        xfer_len = wLength;
    }
    r.wire_size = xfer_len;

    if ((bmRequestType & USB_DIR_MASK) == USB_DIR_OUT) {
        if (xfer_len > 0 && trans->use_as__vsf_mem_t.buffer != NULL && out_payload != NULL) {
            memcpy(trans->use_as__vsf_mem_t.buffer, out_payload, xfer_len);
        }
    } else {
        if (xfer_len > 0 && trans->use_as__vsf_mem_t.buffer != NULL) {
            uint32_t copy_n = xfer_len < sizeof(r.wire_data) ? xfer_len : (uint32_t)sizeof(r.wire_data);
            memcpy(r.wire_data, trans->use_as__vsf_mem_t.buffer, copy_n);
        }
    }

    r.proc_err = vk_usbd_dfu.request_process(&d->dev, &d->ifs);
    return r;
}

typedef enum {
    GEN_UNUSED    = 0,
    GEN_PENDING   = 1,
    GEN_COMPLETED = 2,
    GEN_FAILED    = 3,
    GEN_REJECTED  = 4,
    GEN_CANCELLED = 5,
} gen_status_t;

typedef struct {
    bool manifest_tolerant;
    bool can_dnload;
    bool can_upload;
    uint8_t bState;
    uint8_t bStatus;
    uint16_t block_idx;
    uint32_t addr;
    uint16_t cur_size;
    uint16_t upload_block_idx;
    uint32_t upload_addr;
    uint8_t op_pending;
    bool manifest_done;
    uint32_t next_gen;
    uint32_t active_op_gen;
    uint32_t in_flight_mask;
    uint8_t gen_kind[MAX_GEN_SLOTS];
    uint8_t gen_status[MAX_GEN_SLOTS];
} oracle_t;

static void oracle_cancel_active(oracle_t *o)
{
    if (o->active_op_gen > 0) {
        uint32_t slot = o->active_op_gen % MAX_GEN_SLOTS;
        o->gen_status[slot] = GEN_CANCELLED;
        o->active_op_gen = 0;
    }
    o->op_pending = 0;
}

static void oracle_clear_xfer(oracle_t *o)
{
    oracle_cancel_active(o);
    o->block_idx = 0;
    o->addr = 0;
    o->cur_size = 0;
    o->upload_block_idx = 0;
    o->upload_addr = 0;
    o->manifest_done = false;
}

static bool oracle_is_dfu(uint8_t st)
{
    return st >= DFU_dfuIDLE;
}

static void oracle_stall(oracle_t *o)
{
    if (oracle_is_dfu(o->bState)) {
        oracle_cancel_active(o);
        o->bState = DFU_dfuERROR;
        o->bStatus = DFU_errSTALLEDPKT;
        o->cur_size = 0;
        o->upload_block_idx = 0;
        o->upload_addr = 0;
        o->manifest_done = false;
    }
}

static void oracle_init(oracle_t *o, bool mt, bool cd, bool cu)
{
    memset(o, 0, sizeof(*o));
    o->manifest_tolerant = mt;
    o->can_dnload = cd;
    o->can_upload = cu;
    o->bState = DFU_dfuIDLE;
    o->bStatus = DFU_OK;
    o->next_gen = 1;
}

static void oracle_reset_keep_inflight(oracle_t *o)
{
    oracle_clear_xfer(o);
    o->bState = DFU_dfuIDLE;
    o->bStatus = DFU_OK;
}

static void dut_sync_from_oracle(dut_t *d, const oracle_t *o)
{
    d->dfu.status.bState = o->bState;
    d->dfu.status.bStatus = o->bStatus;
    d->dfu.block_idx = o->block_idx;
    d->dfu.addr = o->addr;
    d->dfu.cur_size = o->cur_size;
    g_cb.call_count = 0;
}

typedef struct {
    uint64_t total_steps;
    uint64_t exact_matches;
    uint64_t kd_d1_init_keep_status;
    uint64_t kd_d2_getstate_proc_fail;
    uint64_t kd_d3_dnload_oversize;
    uint64_t kd_d4_abort_clrstatus_keep_cnt;
    uint64_t kd_d5a_getstatus_stale_wire_manifest;
    uint64_t kd_d5b_getstatus_no_sync_transition;
    uint64_t kd_d5c_downloaded_always_dnload_idle;
    uint64_t kd_d6a_stall_no_error;
    uint64_t kd_d6b_missing_state_guard;
    uint64_t kd_d6c_upload_unimplemented;
    uint64_t kd_d7a_backend_reject_ignored;
    uint64_t kd_d7b_stale_or_idle_complete;
    uint64_t div_uncategorized;
} diff_stats_t;

static uint64_t stats_total_divergences(const diff_stats_t *st)
{
    return st->kd_d1_init_keep_status
         + st->kd_d2_getstate_proc_fail
         + st->kd_d3_dnload_oversize
         + st->kd_d4_abort_clrstatus_keep_cnt
         + st->kd_d5a_getstatus_stale_wire_manifest
         + st->kd_d5b_getstatus_no_sync_transition
         + st->kd_d5c_downloaded_always_dnload_idle
         + st->kd_d6a_stall_no_error
         + st->kd_d6b_missing_state_guard
         + st->kd_d6c_upload_unimplemented
         + st->kd_d7a_backend_reject_ignored
         + st->kd_d7b_stale_or_idle_complete
         + st->div_uncategorized;
}

static bool state_fields_equal(const vk_usbd_dfu_t *dfu, const oracle_t *o)
{
    return dfu->status.bState == o->bState
        && dfu->status.bStatus == o->bStatus
        && dfu->block_idx == o->block_idx
        && dfu->addr == o->addr;
}

static void classify_getstatus_step(diff_stats_t *st, const oracle_t *pre, const oracle_t *post,
                                    bool o_ok, uint8_t o_wire_state, uint8_t o_wire_status,
                                    const ctrl_result_t *r, const usb_dfu_status_t *wire_st,
                                    const vk_usbd_dfu_t *dfu, uint32_t seed, int step)
{
    bool d_ok = (r->prep_err == VSF_ERR_NONE && r->proc_err == VSF_ERR_NONE);
    if (o_ok) {
        if (d_ok && r->wire_size == sizeof(usb_dfu_status_t)
            && wire_st->bState == o_wire_state && wire_st->bStatus == o_wire_status
            && state_fields_equal(dfu, post)) {
            st->exact_matches++;
            return;
        }
        if (pre->bState == DFU_dfuMANIFEST_SYNC && pre->op_pending == 2
            && d_ok && r->wire_size == sizeof(usb_dfu_status_t)
            && wire_st->bState == DFU_dfuMANIFEST_SYNC && wire_st->bStatus == pre->bStatus
            && dfu->status.bState == DFU_dfuMANIFEST && dfu->status.bStatus == pre->bStatus
            && dfu->block_idx == pre->block_idx && dfu->addr == pre->addr) {
            st->kd_d5a_getstatus_stale_wire_manifest++;
            return;
        }
        if (pre->bState == DFU_dfuDNLOAD_SYNC
            && d_ok && r->wire_size == sizeof(usb_dfu_status_t)
            && wire_st->bState == DFU_dfuDNLOAD_SYNC && wire_st->bStatus == pre->bStatus
            && dfu->status.bState == DFU_dfuDNLOAD_SYNC && dfu->status.bStatus == pre->bStatus
            && dfu->block_idx == pre->block_idx && dfu->addr == pre->addr) {
            st->kd_d5b_getstatus_no_sync_transition++;
            return;
        }
        if (pre->bState == DFU_dfuMANIFEST_SYNC && pre->op_pending == 0
            && d_ok && r->wire_size == sizeof(usb_dfu_status_t)
            && wire_st->bState == DFU_dfuMANIFEST_SYNC && wire_st->bStatus == pre->bStatus
            && dfu->status.bState == DFU_dfuMANIFEST && dfu->status.bStatus == pre->bStatus
            && dfu->block_idx == pre->block_idx && dfu->addr == pre->addr) {
            st->kd_d5b_getstatus_no_sync_transition++;
            return;
        }
    } else {
        if (!d_ok && state_fields_equal(dfu, post)) {
            st->exact_matches++;
            return;
        }
        if ((pre->bState == DFU_dfuDNBUSY || pre->bState == DFU_dfuMANIFEST || pre->bState == DFU_dfuMANIFEST_WAIT_RESET)
            && d_ok && r->wire_size == sizeof(usb_dfu_status_t)
            && wire_st->bState == pre->bState && wire_st->bStatus == pre->bStatus
            && dfu->status.bState == pre->bState && dfu->status.bStatus == pre->bStatus
            && dfu->block_idx == pre->block_idx && dfu->addr == pre->addr) {
            st->kd_d6b_missing_state_guard++;
            return;
        }
    }

    st->div_uncategorized++;
    printf("[UNCATEGORIZED GETSTATUS] seed=%u step=%d pre_state=%u o_ok=%d "
           "wire=(%u,%u) exp_wire=(%u,%u) dut=(%u,%u,%u,%u) exp=(%u,%u,%u,%u)\n",
           seed, step, pre->bState, (int)o_ok,
           wire_st->bState, wire_st->bStatus, o_wire_state, o_wire_status,
           dfu->status.bState, dfu->status.bStatus, dfu->block_idx, (unsigned)dfu->addr,
           post->bState, post->bStatus, post->block_idx, (unsigned)post->addr);
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_directed_backend_outcomes(void)
{
    dut_t d;
    oracle_t o;
    uint8_t payload[TEST_TRANSFER_SIZE];
    memset(payload, 0x5A, sizeof(payload));

    dut_setup(&d, USB_DFU_PROTOCOL_DFU, 0x07, DFU_OK);
    oracle_init(&o, true, true, true);
    g_cb.mode = CB_MODE_REJECT;
    ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                    USB_DFUREQ_DNLOAD, 0, 0, 8, payload);
    assert(g_cb.call_count == 1);
    bool reject_conforms = (d.dfu.status.bState == DFU_dfuERROR
                            && d.dfu.status.bStatus == DFU_errPROG
                            && d.dfu.block_idx == 0 && d.dfu.addr == 0);
    bool reject_known_d7a = (r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE
                             && d.dfu.status.bState == DFU_dfuDNLOAD_SYNC
                             && d.dfu.status.bStatus == DFU_OK
                             && d.dfu.block_idx == 0 && d.dfu.addr == 0);
    assert(reject_conforms || reject_known_d7a);
    printf("[DIRECTED BACKEND REJECT] conforms=%d known_d7a=%d dut_state=%u dut_status=%u block=%u addr=%u\n",
           (int)reject_conforms, (int)reject_known_d7a,
           d.dfu.status.bState, d.dfu.status.bStatus, d.dfu.block_idx, (unsigned)d.dfu.addr);
    dut_teardown(&d);

    dut_setup(&d, USB_DFU_PROTOCOL_DFU, 0x07, DFU_OK);
    g_cb.mode = CB_MODE_SYNC_OK;
    r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                      USB_DFUREQ_DNLOAD, 0, 0, 8, payload);
    assert(g_cb.call_count == 1);
    bool sync_conforms = (r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE
                          && d.dfu.status.bState == DFU_dfuDNLOAD_SYNC
                          && d.dfu.block_idx == 1 && d.dfu.addr == 8);
    bool sync_known_d5c = (r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE
                           && d.dfu.status.bState == DFU_dfuDNLOAD_IDLE
                           && d.dfu.block_idx == 1 && d.dfu.addr == 8);
    assert(sync_conforms || sync_known_d5c);
    printf("[DIRECTED BACKEND SYNC_OK] conforms=%d known_d5c=%d dut_state=%u block=%u addr=%u\n",
           (int)sync_conforms, (int)sync_known_d5c,
           d.dfu.status.bState, d.dfu.block_idx, (unsigned)d.dfu.addr);
    dut_teardown(&d);

    dut_setup(&d, USB_DFU_PROTOCOL_DFU, 0x07, DFU_OK);
    g_cb.mode = CB_MODE_ASYNC_ACCEPT;
    r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                      USB_DFUREQ_DNLOAD, 0, 0, 8, payload);
    assert(r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
    assert(g_cb.call_count == 1);
    assert(d.dfu.status.bState == DFU_dfuDNLOAD_SYNC && d.dfu.block_idx == 0 && d.dfu.addr == 0);
    printf("[DIRECTED BACKEND ASYNC_ACCEPT] conforms=1 dut_state=%u block=%u addr=%u\n",
           d.dfu.status.bState, d.dfu.block_idx, (unsigned)d.dfu.addr);
    dut_teardown(&d);
}

static void test_directed_op_generations(void)
{
    dut_t d;
    uint8_t payload[TEST_TRANSFER_SIZE];
    memset(payload, 0x33, sizeof(payload));

    dut_setup(&d, USB_DFU_PROTOCOL_DFU, 0x07, DFU_OK);
    g_cb.mode = CB_MODE_ASYNC_ACCEPT;
    ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                    USB_DFUREQ_DNLOAD, 0, 0, 4, payload);
    assert(r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
    r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                      USB_DFUREQ_ABORT, 0, 0, 0, NULL);
    assert(r.prep_err == VSF_ERR_NONE && d.dfu.status.bState == DFU_dfuIDLE);
    r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                      USB_DFUREQ_DNLOAD, 0, 0, 8, payload);
    assert(r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
    assert(d.dfu.status.bState == DFU_dfuDNLOAD_SYNC && d.dfu.block_idx == 0 && d.dfu.addr == 0);
    vk_usbd_dfu_downloaded(&d.dfu, VSF_ERR_NONE);
    bool stale_ignored = (d.dfu.status.bState == DFU_dfuDNLOAD_SYNC
                          && d.dfu.block_idx == 0 && d.dfu.addr == 0);
    bool stale_corrupted_d7b = (d.dfu.status.bState == DFU_dfuDNLOAD_IDLE
                                && d.dfu.block_idx == 1 && d.dfu.addr == 8);
    assert(stale_ignored || stale_corrupted_d7b);
    printf("[DIRECTED OP_GEN ABORT+NEW+STALE_CB] conforms=%d known_d7b=%d dut_state=%u block=%u addr=%u\n",
           (int)stale_ignored, (int)stale_corrupted_d7b,
           d.dfu.status.bState, d.dfu.block_idx, (unsigned)d.dfu.addr);
    dut_teardown(&d);

    dut_setup(&d, USB_DFU_PROTOCOL_DFU, 0x07, DFU_OK);
    g_cb.mode = CB_MODE_ASYNC_ACCEPT;
    r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                      USB_DFUREQ_DNLOAD, 0, 0, 4, payload);
    assert(r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
    vk_usbd_dfu.fini(&d.dev, &d.ifs);
    vk_usbd_dfu.init(&d.dev, &d.ifs);
    r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                      USB_DFUREQ_DNLOAD, 0, 0, 8, payload);
    assert(r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
    vk_usbd_dfu_downloaded(&d.dfu, VSF_ERR_NONE);
    stale_ignored = (d.dfu.status.bState == DFU_dfuDNLOAD_SYNC
                     && d.dfu.block_idx == 0 && d.dfu.addr == 0);
    stale_corrupted_d7b = (d.dfu.status.bState == DFU_dfuDNLOAD_IDLE
                           && d.dfu.block_idx == 1 && d.dfu.addr == 8);
    assert(stale_ignored || stale_corrupted_d7b);
    printf("[DIRECTED OP_GEN RESET+NEW+STALE_CB] conforms=%d known_d7b=%d dut_state=%u block=%u addr=%u\n",
           (int)stale_ignored, (int)stale_corrupted_d7b,
           d.dfu.status.bState, d.dfu.block_idx, (unsigned)d.dfu.addr);
    dut_teardown(&d);
}

static void test_mut_getstatus_single_field(void)
{
    dut_t d;
    oracle_t pre, post;
    diff_stats_t st;

    dut_setup(&d, USB_DFU_PROTOCOL_DFU, 0x07, DFU_OK);
    oracle_init(&pre, true, true, true);
    post = pre;

    ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                    USB_DFUREQ_GETSTATUS, 0, 0, sizeof(usb_dfu_status_t), NULL);
    assert(r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
    assert(r.wire_size == sizeof(usb_dfu_status_t));
    usb_dfu_status_t wire_st;
    memcpy(&wire_st, r.wire_data, sizeof(wire_st));

    memset(&st, 0, sizeof(st));
    wire_st.bStatus = DFU_errTARGET;
    classify_getstatus_step(&st, &pre, &post, true, post.bState, post.bStatus, &r, &wire_st, &d.dfu, 0, 1);
    assert(st.div_uncategorized == 1);
    assert(st.kd_d6a_stall_no_error == 0 && st.kd_d6b_missing_state_guard == 0 && st.kd_d6c_upload_unimplemented == 0);

    memcpy(&wire_st, r.wire_data, sizeof(wire_st));
    memset(&st, 0, sizeof(st));
    wire_st.bState = DFU_dfuERROR;
    classify_getstatus_step(&st, &pre, &post, true, post.bState, post.bStatus, &r, &wire_st, &d.dfu, 0, 2);
    assert(st.div_uncategorized == 1);
    assert(st.kd_d6a_stall_no_error == 0 && st.kd_d6b_missing_state_guard == 0 && st.kd_d6c_upload_unimplemented == 0);

    printf("[SELF-TEST GETSTATUS MUT] single-field wire.bStatus & wire.bState mutations -> uncategorized=1, d6=0 (PASS)\n");
    dut_teardown(&d);
}

static void run_random_diff(diff_stats_t *st, bool mut_getstatus_field)
{
    memset(st, 0, sizeof(*st));
    uint8_t payload[TEST_TRANSFER_SIZE + 8];
    memset(payload, 0x3C, sizeof(payload));
    bool injected_mut = false;

    for (uint32_t seed = 1; seed <= 200; seed++) {
        uint32_t rng = seed * 0x9E3779B9u + 1u;
        bool mt = (xorshift32(&rng) & 1u) != 0;
        uint8_t attr = 0x03 | (mt ? 0x04 : 0x00);

        dut_t d;
        oracle_t o;
        dut_setup(&d, USB_DFU_PROTOCOL_DFU, attr, DFU_OK);
        oracle_init(&o, mt, true, true);

        for (int step = 0; step < 100; step++) {
            st->total_steps++;
            oracle_t pre = o;
            dut_sync_from_oracle(&d, &pre);
            uint32_t op = xorshift32(&rng) % 9;

            if (op == 0) {
                uint16_t wValue = (xorshift32(&rng) % 3 == 0) ? (uint16_t)(pre.block_idx + 1) : pre.block_idx;
                uint16_t wLength;
                uint32_t lk = xorshift32(&rng) % 4;
                if (lk == 0) wLength = 0;
                else if (lk == 1) wLength = 4;
                else if (lk == 2) wLength = TEST_TRANSFER_SIZE;
                else wLength = TEST_TRANSFER_SIZE + 4;

                uint32_t mk = xorshift32(&rng) % 3;
                cb_mode_t cb_mode = (mk == 0) ? CB_MODE_ASYNC_ACCEPT : (mk == 1 ? CB_MODE_SYNC_OK : CB_MODE_REJECT);
                g_cb.mode = cb_mode;

                bool is_data_req = (pre.bState == DFU_dfuIDLE || pre.bState == DFU_dfuDNLOAD_IDLE)
                    && pre.can_dnload && wLength > 0 && wLength <= TEST_TRANSFER_SIZE && wValue == pre.block_idx;
                bool is_manifest_req = (pre.bState == DFU_dfuDNLOAD_IDLE)
                    && pre.can_dnload && wLength == 0 && wValue == pre.block_idx;
                bool o_ok = is_data_req || is_manifest_req;

                if (o_ok) {
                    uint32_t gen = o.next_gen++;
                    uint32_t slot = gen % MAX_GEN_SLOTS;
                    uint8_t kind = is_data_req ? 1 : 2;
                    o.gen_kind[slot] = kind;
                    if (cb_mode == CB_MODE_ASYNC_ACCEPT) {
                        o.gen_status[slot] = GEN_PENDING;
                        o.active_op_gen = gen;
                        o.in_flight_mask |= (1u << slot);
                        o.op_pending = kind;
                        o.cur_size = wLength;
                        o.bState = is_data_req ? DFU_dfuDNLOAD_SYNC : DFU_dfuMANIFEST_SYNC;
                        if (is_manifest_req) {
                            o.manifest_done = false;
                        }
                    } else if (cb_mode == CB_MODE_SYNC_OK) {
                        o.gen_status[slot] = GEN_COMPLETED;
                        o.active_op_gen = 0;
                        o.op_pending = 0;
                        o.cur_size = 0;
                        o.bStatus = DFU_OK;
                        if (is_data_req) {
                            o.addr += wLength;
                            o.block_idx++;
                            o.bState = DFU_dfuDNLOAD_SYNC;
                        } else {
                            o.manifest_done = true;
                            o.bState = DFU_dfuMANIFEST_SYNC;
                        }
                    } else {
                        o.gen_status[slot] = GEN_REJECTED;
                        o.active_op_gen = 0;
                        o.op_pending = 0;
                        o.cur_size = 0;
                        o.manifest_done = false;
                        o.bState = DFU_dfuERROR;
                        o.bStatus = is_data_req ? DFU_errPROG : DFU_errFIRMWARE;
                    }
                } else {
                    oracle_stall(&o);
                }

                ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                                USB_DFUREQ_DNLOAD, wValue, 0, wLength, payload);
                bool d_ok = (r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
                if (d_ok == o_ok && state_fields_equal(&d.dfu, &o)) {
                    st->exact_matches++;
                } else if (o_ok && cb_mode == CB_MODE_REJECT && d_ok && g_cb.call_count == 1
                           && d.dfu.status.bState == (wLength > 0 ? DFU_dfuDNLOAD_SYNC : DFU_dfuMANIFEST_SYNC)
                           && d.dfu.status.bStatus == pre.bStatus
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d7a_backend_reject_ignored++;
                } else if (o_ok && cb_mode == CB_MODE_SYNC_OK && d_ok && g_cb.call_count == 1
                           && d.dfu.status.bState == DFU_dfuDNLOAD_IDLE && d.dfu.status.bStatus == DFU_OK
                           && d.dfu.block_idx == (uint16_t)(pre.block_idx + 1)
                           && d.dfu.addr == pre.addr + wLength) {
                    st->kd_d5c_downloaded_always_dnload_idle++;
                } else if (!o_ok && wValue != pre.block_idx && r.prep_err == VSF_ERR_FAIL
                           && d.dfu.status.bState == pre.bState && d.dfu.status.bStatus == pre.bStatus
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d6a_stall_no_error++;
                } else if (!o_ok && wValue == pre.block_idx && wLength > TEST_TRANSFER_SIZE && d_ok && g_cb.call_count == 1
                           && g_cb.last_size == wLength
                           && ((cb_mode == CB_MODE_SYNC_OK
                                && d.dfu.status.bState == DFU_dfuDNLOAD_IDLE && d.dfu.status.bStatus == DFU_OK
                                && d.dfu.block_idx == (uint16_t)(pre.block_idx + 1) && d.dfu.addr == pre.addr + wLength)
                               || (cb_mode != CB_MODE_SYNC_OK
                                   && d.dfu.status.bState == DFU_dfuDNLOAD_SYNC && d.dfu.status.bStatus == pre.bStatus
                                   && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr))) {
                    st->kd_d3_dnload_oversize++;
                } else if (!o_ok && wValue == pre.block_idx && wLength <= TEST_TRANSFER_SIZE && d_ok && g_cb.call_count == 1
                           && ((cb_mode == CB_MODE_SYNC_OK
                                && d.dfu.status.bState == DFU_dfuDNLOAD_IDLE && d.dfu.status.bStatus == DFU_OK
                                && d.dfu.block_idx == (uint16_t)(pre.block_idx + 1) && d.dfu.addr == pre.addr + wLength)
                               || (cb_mode != CB_MODE_SYNC_OK
                                   && d.dfu.status.bState == (wLength > 0 ? DFU_dfuDNLOAD_SYNC : DFU_dfuMANIFEST_SYNC)
                                   && d.dfu.status.bStatus == pre.bStatus
                                   && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr))) {
                    st->kd_d6b_missing_state_guard++;
                } else {
                    st->div_uncategorized++;
                    printf("[UNCATEGORIZED DNLOAD] seed=%u step=%d pre=%u wv=%u wl=%u mode=%d\n",
                           seed, step, pre.bState, wValue, wLength, (int)cb_mode);
                }
            } else if (op == 1) {
                uint16_t wValue = pre.upload_block_idx;
                uint16_t wLength = 8;
                bool o_ok = (pre.bState == DFU_dfuIDLE || pre.bState == DFU_dfuUPLOAD_IDLE)
                    && pre.can_upload && wLength > 0 && wLength <= TEST_TRANSFER_SIZE && wValue == pre.upload_block_idx;
                if (o_ok) {
                    if (TEST_UPLOAD_SIZE - o.upload_addr > wLength) {
                        o.bState = DFU_dfuUPLOAD_IDLE;
                        o.upload_addr += wLength;
                        o.upload_block_idx++;
                    } else {
                        o.bState = DFU_dfuIDLE;
                        o.upload_addr = 0;
                        o.upload_block_idx = 0;
                    }
                } else {
                    oracle_stall(&o);
                }

                ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                                USB_DFUREQ_UPLOAD, wValue, 0, wLength, NULL);
                bool d_ok = (r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
                if (d_ok == o_ok && state_fields_equal(&d.dfu, &o)) {
                    st->exact_matches++;
                } else if (o_ok && r.prep_err == VSF_ERR_FAIL
                           && d.dfu.status.bState == pre.bState && d.dfu.status.bStatus == pre.bStatus
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d6c_upload_unimplemented++;
                } else if (!o_ok && r.prep_err == VSF_ERR_FAIL
                           && d.dfu.status.bState == pre.bState && d.dfu.status.bStatus == pre.bStatus
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d6a_stall_no_error++;
                } else {
                    st->div_uncategorized++;
                    printf("[UNCATEGORIZED UPLOAD] seed=%u step=%d pre=%u o_ok=%d\n",
                           seed, step, pre.bState, (int)o_ok);
                }
            } else if (op == 2) {
                bool o_ok = (pre.bState != DFU_dfuDNBUSY && pre.bState != DFU_dfuMANIFEST
                             && pre.bState != DFU_dfuMANIFEST_WAIT_RESET);
                uint8_t o_wire_state = pre.bState;
                uint8_t o_wire_status = pre.bStatus;
                if (o_ok) {
                    if (o.bState == DFU_dfuDNLOAD_SYNC) {
                        o.bState = (o.op_pending == 1) ? DFU_dfuDNBUSY : DFU_dfuDNLOAD_IDLE;
                    } else if (o.bState == DFU_dfuMANIFEST_SYNC) {
                        if (o.op_pending == 2) {
                            o.bState = DFU_dfuMANIFEST;
                        } else if (o.manifest_tolerant) {
                            oracle_clear_xfer(&o);
                            o.bState = DFU_dfuIDLE;
                        } else {
                            oracle_clear_xfer(&o);
                            o.bState = DFU_dfuMANIFEST_WAIT_RESET;
                        }
                    }
                    o_wire_state = o.bState;
                    o_wire_status = o.bStatus;
                } else {
                    oracle_stall(&o);
                }

                ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                                USB_DFUREQ_GETSTATUS, 0, 0, sizeof(usb_dfu_status_t), NULL);
                usb_dfu_status_t wire_st;
                memset(&wire_st, 0, sizeof(wire_st));
                if (r.prep_err == VSF_ERR_NONE && r.wire_size == sizeof(wire_st)) {
                    memcpy(&wire_st, r.wire_data, sizeof(wire_st));
                }
                if (mut_getstatus_field && !injected_mut && o_ok && pre.bState == DFU_dfuIDLE) {
                    wire_st.bStatus ^= 1;
                    injected_mut = true;
                }
                classify_getstatus_step(st, &pre, &o, o_ok, o_wire_state, o_wire_status,
                                        &r, &wire_st, &d.dfu, seed, step);
            } else if (op == 3) {
                bool o_ok = (pre.bState != DFU_dfuDNBUSY && pre.bState != DFU_dfuMANIFEST
                             && pre.bState != DFU_dfuMANIFEST_WAIT_RESET);
                if (!o_ok) {
                    oracle_stall(&o);
                }
                ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                                USB_DFUREQ_GETSTATE, 0, 0, 1, NULL);
                bool d_ok = (r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
                if (d_ok == o_ok && (!o_ok || (r.wire_size == 1 && r.wire_data[0] == pre.bState))
                    && state_fields_equal(&d.dfu, &o)) {
                    st->exact_matches++;
                } else if (o_ok && r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_FAIL
                           && r.wire_size == 1 && r.wire_data[0] == pre.bState
                           && state_fields_equal(&d.dfu, &o)) {
                    st->kd_d2_getstate_proc_fail++;
                } else if (!o_ok && r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_FAIL
                           && r.wire_size == 1 && r.wire_data[0] == pre.bState
                           && d.dfu.status.bState == pre.bState && d.dfu.status.bStatus == pre.bStatus
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d6b_missing_state_guard++;
                } else {
                    st->div_uncategorized++;
                    printf("[UNCATEGORIZED GETSTATE] seed=%u step=%d pre=%u o_ok=%d\n",
                           seed, step, pre.bState, (int)o_ok);
                }
            } else if (op == 4) {
                bool o_ok = (pre.bState == DFU_dfuERROR);
                if (o_ok) {
                    oracle_clear_xfer(&o);
                    o.bState = DFU_dfuIDLE;
                    o.bStatus = DFU_OK;
                } else {
                    oracle_stall(&o);
                }
                ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                                USB_DFUREQ_CLRSTATUS, 0, 0, 0, NULL);
                bool d_ok = (r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
                if (d_ok == o_ok && state_fields_equal(&d.dfu, &o)) {
                    st->exact_matches++;
                } else if (o_ok && d_ok && d.dfu.status.bState == DFU_dfuIDLE && d.dfu.status.bStatus == DFU_OK
                           && (pre.block_idx != 0 || pre.addr != 0)
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d4_abort_clrstatus_keep_cnt++;
                } else if (!o_ok && d_ok && d.dfu.status.bState == DFU_dfuIDLE && d.dfu.status.bStatus == DFU_OK
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d6b_missing_state_guard++;
                } else {
                    st->div_uncategorized++;
                    printf("[UNCATEGORIZED CLRSTATUS] seed=%u step=%d pre=%u o_ok=%d\n",
                           seed, step, pre.bState, (int)o_ok);
                }
            } else if (op == 5) {
                bool o_ok = (pre.bState == DFU_dfuIDLE || pre.bState == DFU_dfuDNLOAD_SYNC
                             || pre.bState == DFU_dfuDNLOAD_IDLE || pre.bState == DFU_dfuMANIFEST_SYNC
                             || pre.bState == DFU_dfuUPLOAD_IDLE);
                if (o_ok) {
                    oracle_clear_xfer(&o);
                    o.bState = DFU_dfuIDLE;
                    o.bStatus = DFU_OK;
                } else {
                    oracle_stall(&o);
                }
                ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                                USB_DFUREQ_ABORT, 0, 0, 0, NULL);
                bool d_ok = (r.prep_err == VSF_ERR_NONE && r.proc_err == VSF_ERR_NONE);
                if (d_ok == o_ok && state_fields_equal(&d.dfu, &o)) {
                    st->exact_matches++;
                } else if (o_ok && d_ok && d.dfu.status.bState == DFU_dfuIDLE && d.dfu.status.bStatus == pre.bStatus
                           && (pre.block_idx != 0 || pre.addr != 0)
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d4_abort_clrstatus_keep_cnt++;
                } else if (!o_ok && d_ok && d.dfu.status.bState == DFU_dfuIDLE && d.dfu.status.bStatus == pre.bStatus
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d6b_missing_state_guard++;
                } else {
                    st->div_uncategorized++;
                    printf("[UNCATEGORIZED ABORT] seed=%u step=%d pre=%u o_ok=%d\n",
                           seed, step, pre.bState, (int)o_ok);
                }
            } else if (op == 6) {
                oracle_stall(&o);
                ctrl_result_t r = dut_ctrl_xfer(&d, USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE,
                                                USB_DFUREQ_DETACH, 0, 0, 0, NULL);
                if (r.prep_err == VSF_ERR_FAIL && state_fields_equal(&d.dfu, &o)) {
                    st->exact_matches++;
                } else if (r.prep_err == VSF_ERR_FAIL
                           && d.dfu.status.bState == pre.bState && d.dfu.status.bStatus == pre.bStatus
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d6a_stall_no_error++;
                } else {
                    st->div_uncategorized++;
                    printf("[UNCATEGORIZED DETACH] seed=%u step=%d pre=%u\n",
                           seed, step, pre.bState);
                }
            } else if (op == 7) {
                bool ok = (xorshift32(&rng) % 4) != 0;
                uint32_t stale_mask = o.in_flight_mask;
                if (o.active_op_gen > 0) {
                    stale_mask &= ~(1u << (o.active_op_gen % MAX_GEN_SLOTS));
                }
                bool fire_stale = (stale_mask != 0) && ((xorshift32(&rng) & 1u) != 0);
                bool is_active_op = false;

                if (fire_stale) {
                    for (uint32_t slot = 0; slot < MAX_GEN_SLOTS; slot++) {
                        if ((stale_mask & (1u << slot)) != 0) {
                            o.in_flight_mask &= ~(1u << slot);
                            break;
                        }
                    }
                } else if (o.active_op_gen > 0 && o.op_pending == 1
                           && (o.bState == DFU_dfuDNLOAD_SYNC || o.bState == DFU_dfuDNBUSY)) {
                    uint32_t slot = o.active_op_gen % MAX_GEN_SLOTS;
                    is_active_op = true;
                    o.in_flight_mask &= ~(1u << slot);
                    o.active_op_gen = 0;
                    o.op_pending = 0;
                    if (ok) {
                        o.gen_status[slot] = GEN_COMPLETED;
                        o.addr += o.cur_size;
                        o.block_idx++;
                        o.cur_size = 0;
                        o.bState = DFU_dfuDNLOAD_SYNC;
                        o.bStatus = DFU_OK;
                    } else {
                        o.gen_status[slot] = GEN_FAILED;
                        o.cur_size = 0;
                        o.bState = DFU_dfuERROR;
                        o.bStatus = DFU_errPROG;
                    }
                } else if (o.active_op_gen > 0 && o.op_pending == 2
                           && (o.bState == DFU_dfuMANIFEST_SYNC || o.bState == DFU_dfuMANIFEST)) {
                    uint32_t slot = o.active_op_gen % MAX_GEN_SLOTS;
                    is_active_op = true;
                    o.in_flight_mask &= ~(1u << slot);
                    o.active_op_gen = 0;
                    o.op_pending = 0;
                    if (ok) {
                        o.gen_status[slot] = GEN_COMPLETED;
                        o.bStatus = DFU_OK;
                        if (o.bState == DFU_dfuMANIFEST) {
                            if (o.manifest_tolerant) {
                                o.bState = DFU_dfuMANIFEST_SYNC;
                                o.manifest_done = true;
                            } else {
                                oracle_clear_xfer(&o);
                                o.bState = DFU_dfuMANIFEST_WAIT_RESET;
                            }
                        } else {
                            o.manifest_done = true;
                        }
                    } else {
                        o.gen_status[slot] = GEN_FAILED;
                        o.manifest_done = false;
                        o.bState = DFU_dfuERROR;
                        o.bStatus = DFU_errFIRMWARE;
                    }
                }

                vk_usbd_dfu_downloaded(&d.dfu, ok ? VSF_ERR_NONE : VSF_ERR_FAIL);
                if (state_fields_equal(&d.dfu, &o)) {
                    st->exact_matches++;
                } else if (!is_active_op
                           && d.dfu.status.bState == (ok ? DFU_dfuDNLOAD_IDLE : DFU_dfuERROR)
                           && d.dfu.status.bStatus == (ok ? DFU_OK : DFU_errPROG)
                           && d.dfu.block_idx == (uint16_t)(ok ? pre.block_idx + 1 : pre.block_idx)
                           && d.dfu.addr == (ok ? pre.addr + pre.cur_size : pre.addr)) {
                    st->kd_d7b_stale_or_idle_complete++;
                } else if (is_active_op && ok
                           && d.dfu.status.bState == DFU_dfuDNLOAD_IDLE && d.dfu.status.bStatus == DFU_OK
                           && d.dfu.block_idx == (uint16_t)(pre.block_idx + 1)
                           && d.dfu.addr == pre.addr + pre.cur_size) {
                    st->kd_d5c_downloaded_always_dnload_idle++;
                } else if (is_active_op && !ok && pre.op_pending == 2
                           && d.dfu.status.bState == DFU_dfuERROR && d.dfu.status.bStatus == DFU_errPROG
                           && d.dfu.block_idx == pre.block_idx && d.dfu.addr == pre.addr) {
                    st->kd_d5c_downloaded_always_dnload_idle++;
                } else {
                    st->div_uncategorized++;
                    printf("[UNCATEGORIZED COMPLETE] seed=%u step=%d pre=%u active=%d ok=%d\n",
                           seed, step, pre.bState, (int)is_active_op, (int)ok);
                }
            } else {
                vk_usbd_dfu.fini(&d.dev, &d.ifs);
                vk_usbd_dfu.init(&d.dev, &d.ifs);
                oracle_reset_keep_inflight(&o);
                if (state_fields_equal(&d.dfu, &o)) {
                    st->exact_matches++;
                } else if (pre.bStatus != DFU_OK
                           && d.dfu.status.bState == DFU_dfuIDLE && d.dfu.status.bStatus == pre.bStatus
                           && d.dfu.block_idx == 0 && d.dfu.addr == 0) {
                    st->kd_d1_init_keep_status++;
                } else {
                    st->div_uncategorized++;
                    printf("[UNCATEGORIZED RESET] seed=%u step=%d pre_status=%u\n",
                           seed, step, pre.bStatus);
                }
            }
        }
        dut_teardown(&d);
    }
}

int main(int argc, char **argv)
{
    bool strict_contract = false;
    bool mut_getstatus_field = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--strict-contract") == 0) {
            strict_contract = true;
        } else if (strcmp(argv[i], "--mut-getstatus-field") == 0) {
            mut_getstatus_field = true;
        }
    }

    memset(&g_cb, 0, sizeof(g_cb));
    test_directed_backend_outcomes();
    test_directed_op_generations();
    test_mut_getstatus_single_field();

    diff_stats_t st;
    run_random_diff(&st, mut_getstatus_field);
    uint64_t total_div = stats_total_divergences(&st);

    printf("[BACKEND STUB COUNTS] async_accept=%llu sync_ok=%llu reject=%llu\n",
           (unsigned long long)g_cb.async_accept_count,
           (unsigned long long)g_cb.sync_ok_count,
           (unsigned long long)g_cb.reject_count);
    printf("[RANDOM DIFF] steps=%llu exact=%llu total_div=%llu uncategorized=%llu "
           "D1_init=%llu D2_getstate=%llu D3_oversize=%llu D4_cnt=%llu "
           "D5a_wire=%llu D5b_sync=%llu D5c_cb=%llu "
           "D6a_stall=%llu D6b_guard=%llu D6c_upload=%llu "
           "D7a_reject=%llu D7b_stale=%llu\n",
           (unsigned long long)st.total_steps,
           (unsigned long long)st.exact_matches,
           (unsigned long long)total_div,
           (unsigned long long)st.div_uncategorized,
           (unsigned long long)st.kd_d1_init_keep_status,
           (unsigned long long)st.kd_d2_getstate_proc_fail,
           (unsigned long long)st.kd_d3_dnload_oversize,
           (unsigned long long)st.kd_d4_abort_clrstatus_keep_cnt,
           (unsigned long long)st.kd_d5a_getstatus_stale_wire_manifest,
           (unsigned long long)st.kd_d5b_getstatus_no_sync_transition,
           (unsigned long long)st.kd_d5c_downloaded_always_dnload_idle,
           (unsigned long long)st.kd_d6a_stall_no_error,
           (unsigned long long)st.kd_d6b_missing_state_guard,
           (unsigned long long)st.kd_d6c_upload_unimplemented,
           (unsigned long long)st.kd_d7a_backend_reject_ignored,
           (unsigned long long)st.kd_d7b_stale_or_idle_complete);

    printf("[CURRENT-C-BEHAVIOR] %s (uncategorized=%llu)\n",
           st.div_uncategorized == 0 ? "PASS" : "FAIL",
           (unsigned long long)st.div_uncategorized);
    printf("[CONTRACT-CONFORMANCE] %s (divergences=%llu)\n",
           total_div == 0 ? "PASS" : "FAIL",
           (unsigned long long)total_div);

    if (st.div_uncategorized != 0) {
        return 1;
    }
    if (strict_contract && total_div != 0) {
        return 1;
    }
    return 0;
}
