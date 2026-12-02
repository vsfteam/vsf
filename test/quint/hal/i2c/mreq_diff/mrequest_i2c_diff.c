#define __VSF_I2C_MERGER_REQUEST_CLASS_IMPLEMENT
#include "hal/driver/driver.h"
#include "hal/driver/common/i2c/mrequest_i2c.h"
#include <inttypes.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void (*vsf_test_hook_fn_t)(void);
extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;
extern vsf_test_hook_fn_t g_vsf_test_unprotect_hook;
extern bool g_vsf_test_irq_disabled;

#define MAX_XFER_LEN        32u
#define SEG1_BUF_MAX        VSF_MREQUEST_I2C_CFG_REQEUST_BUFFER_SIZE

typedef struct {
    uint64_t state;
} rng_t;

static uint32_t rng_next(rng_t *r)
{
    uint64_t x = r->state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    r->state = x;
    return (uint32_t)((x * 2685821657736338717ULL) >> 32);
}

static uint32_t rng_range(rng_t *r, uint32_t n)
{
    return n == 0 ? 0 : (rng_next(r) % n);
}

typedef enum {
    MOP_INIT = 0,
    MOP_FINI,
    MOP_ENABLE,
    MOP_DISABLE,
    MOP_IRQ_EN,
    MOP_IRQ_DIS,
    MOP_REQ_PASSTHRU,
    MOP_REQ_FIRST,
    MOP_REQ_FIRST_ZERO,
    MOP_REQ_FIRST_OVERSIZE,
    MOP_REQ_SECOND,
    MOP_REQ_SECOND_ZERO,
    MOP_REQ_BUSY_PROBE,
    MOP_HW_CPL,
    MOP_HW_TX_CPL,
    MOP_HW_ERR,
    MOP_SET_CB_ACTION,
    MOP_SET_HW_FAIL_NEXT,
    MOP_COUNT
} mop_kind_t;

typedef enum {
    MCB_NONE = 0,
    MCB_RESUBMIT_PASSTHRU,
    MCB_RESUBMIT_FIRST,
    MCB_RESUBMIT_SECOND,
    MCB_TOGGLE_ERR_IRQ,
    MCB_COUNT
} mcb_action_t;

typedef struct {
    uint8_t kind;
    uint8_t a;
    uint8_t b;
    uint8_t c;
} mop_t;

static const char *mop_name(uint8_t k)
{
    static const char *names[MOP_COUNT] = {
        "INIT", "FINI", "ENABLE", "DISABLE",
        "IRQ_EN", "IRQ_DIS",
        "REQ_PASSTHRU", "REQ_FIRST", "REQ_FIRST_ZERO", "REQ_FIRST_OVERSIZE",
        "REQ_SECOND", "REQ_SECOND_ZERO", "REQ_BUSY_PROBE",
        "HW_CPL", "HW_TX_CPL", "HW_ERR",
        "SET_CB_ACTION", "SET_HW_FAIL_NEXT"
    };
    return k < MOP_COUNT ? names[k] : "?";
}

typedef enum {
    HW_IDLE = 0,
    HW_PASSTHRU,
    HW_FIRST,
    HW_SECOND
} hw_state_t;

typedef struct mreq_harness_t mreq_harness_t;

typedef struct {
    vsf_i2c_t use_as__vsf_i2c_t;
    mreq_harness_t *h;
    vsf_i2c_cfg_t cfg;
    vsf_i2c_irq_mask_t irq_en;
    bool inited;
    bool enabled;
    bool req_active;
    bool fail_next_init;
    bool fail_next_req;
    int init_cnt;
    int fini_cnt;
    int req_started_cnt;
    uint16_t last_addr;
    vsf_i2c_cmd_t last_cmd;
    uint_fast16_t last_cnt;
    uint8_t *last_buf;
    uint8_t captured_tx[MAX_XFER_LEN];
    bool irq_op_outside_protect;
    void (*on_irq_disable)(mreq_harness_t *h, vsf_i2c_irq_mask_t mask);
} mock_hw_i2c_t;

typedef struct {
    bool hw_inited;
    bool hw_enabled;
    vsf_i2c_irq_mask_t user_irq_mask;
    hw_state_t hw_state;
    uint16_t buf_cnt;
    uint16_t buf_addr;
    vsf_i2c_cmd_t buf_cmd;
    uint8_t seg1_data[SEG1_BUF_MAX];
    uint16_t seg1_cnt;
    uint16_t seg2_cnt;
    uint16_t seg2_addr;
    vsf_i2c_cmd_t seg2_cmd;
    bool seg2_is_read;
    bool hw_is_read;
    bool seg2_needs_tx_irq;
    uint8_t caller_tmp[MAX_XFER_LEN];
    uint8_t seg2_tx_buf[MAX_XFER_LEN];
    uint8_t seg2_rx_buf[MAX_XFER_LEN];
    uint8_t seg2_rx_expected[MAX_XFER_LEN];
    uint8_t passthru_buf[MAX_XFER_LEN];
    uint8_t passthru_expected[MAX_XFER_LEN];
    uint16_t passthru_cnt;
    uint8_t cb_buf[MAX_XFER_LEN];
    uint8_t next_seq;
    mcb_action_t pending_cb_action;
    uint32_t cb_depth;
    bool in_sync_first_cpl;
    uint32_t cpl_events;
    uint32_t err_events;
    uint32_t tx_events;
    uint32_t two_seg_done;
    uint32_t passthru_done;
    uint32_t err_aborts;
    uint32_t seg2_rejects;
    uint32_t busy_rejects;
    uint32_t zero_rejects;
    uint32_t oversize_rejects;
    uint32_t cb_resubmits;
    uint32_t fini_init_hits;
    bool wire_bad;
    bool busy_corrupt;
    bool zero_alias;
    bool double_submit;
    bool unmasked_deliver;
    bool silent_drop;
    bool payload_mismatch;
    bool check_irq_prot;
    char fail_reason[256];
} ref_mreq_t;

struct mreq_harness_t {
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    ref_mreq_t ref;
};

static void record_mreq_err(ref_mreq_t *ref, const char *msg)
{
    if (ref->fail_reason[0] == '\0') {
        snprintf(ref->fail_reason, sizeof(ref->fail_reason), "%s", msg);
    }
}

static vsf_err_t hw_i2c_init(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (m->fail_next_init) {
        m->fail_next_init = false;
        return VSF_ERR_FAIL;
    }
    m->cfg = *cfg;
    m->inited = true;
    m->enabled = false;
    m->irq_en = 0;
    m->req_active = false;
    m->init_cnt++;
    return VSF_ERR_NONE;
}

static void hw_i2c_fini(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->inited = false;
    m->enabled = false;
    m->irq_en = 0;
    m->req_active = false;
    m->fini_cnt++;
}

static vsf_err_t hw_i2c_get_cfg(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    *cfg = ((mock_hw_i2c_t *)p)->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t hw_i2c_enable(vsf_i2c_t *p)
{
    ((mock_hw_i2c_t *)p)->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t hw_i2c_disable(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->enabled = false;
    m->req_active = false;
    return fsm_rt_cpl;
}

static void hw_i2c_irq_enable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (!g_vsf_test_irq_disabled) {
        m->irq_op_outside_protect = true;
    }
    m->irq_en |= mask;
}

static void hw_i2c_irq_disable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (!g_vsf_test_irq_disabled) {
        m->irq_op_outside_protect = true;
    }
    m->irq_en &= ~mask;
    if (m->on_irq_disable != NULL) {
        m->on_irq_disable(m->h, mask);
    }
}

static vsf_i2c_status_t hw_i2c_status(vsf_i2c_t *p)
{
    vsf_i2c_status_t st = { 0 };
    st.use_as__vsf_peripheral_status_t.is_busy = ((mock_hw_i2c_t *)p)->req_active;
    return st;
}

static vsf_i2c_capability_t hw_i2c_cap(vsf_i2c_t *p)
{
    (void)p;
    vsf_i2c_capability_t cap = { 0 };
    return cap;
}

static vsf_err_t hw_i2c_master_req(vsf_i2c_t *p, uint16_t addr, vsf_i2c_cmd_t cmd,
                                   uint_fast16_t cnt, uint8_t *buf)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    ref_mreq_t *ref = &m->h->ref;
    if (m->req_active) {
        ref->busy_corrupt = true;
        record_mreq_err(ref, "invNoBusyCorrupt: hw master_request called while hw req_active");
    }
    if (m->fail_next_req) {
        m->fail_next_req = false;
        return VSF_ERR_FAIL;
    }
    m->req_active = true;
    m->req_started_cnt++;
    m->last_addr = addr;
    m->last_cmd = cmd;
    m->last_cnt = cnt;
    m->last_buf = buf;

    bool is_read = ((cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ);
    if (!is_read && buf != NULL && cnt > 0 && cnt <= MAX_XFER_LEN) {
        memcpy(m->captured_tx, buf, cnt);
    }
    return VSF_ERR_NONE;
}

static const vsf_i2c_op_t s_hw_i2c_op = {
    .init = hw_i2c_init,
    .fini = hw_i2c_fini,
    .get_configuration = hw_i2c_get_cfg,
    .enable = hw_i2c_enable,
    .disable = hw_i2c_disable,
    .irq_enable = hw_i2c_irq_enable,
    .irq_disable = hw_i2c_irq_disable,
    .status = hw_i2c_status,
    .capability = hw_i2c_cap,
    .master_request = hw_i2c_master_req,
};

static void mreq_harness_reset(mreq_harness_t *h)
{
    memset(h, 0, sizeof(*h));
    h->hw.use_as__vsf_i2c_t.op = &s_hw_i2c_op;
    h->hw.h = h;
    h->mreq.use_as__vsf_i2c_t.op = &vsf_mrequest_i2c_op;
    h->mreq.i2c_ptr = &h->hw.use_as__vsf_i2c_t;
    h->ref.check_irq_prot = true;
}

static void user_mreq_cb(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    mreq_harness_t *h = (mreq_harness_t *)target;
    ref_mreq_t *ref = &h->ref;
    if (i2c_ptr != &h->mreq.use_as__vsf_i2c_t) {
        record_mreq_err(ref, "invUserIrqGate: callback i2c_ptr mismatch");
        return;
    }
    if ((mask & ~ref->user_irq_mask) != 0) {
        ref->unmasked_deliver = true;
        char buf[192];
        snprintf(buf, sizeof(buf),
                 "invUserIrqGate: unmasked callback mask=0x%x user_irq_mask=0x%x",
                 (unsigned)mask, (unsigned)ref->user_irq_mask);
        record_mreq_err(ref, buf);
    }
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
        ref->cpl_events++;
    }
    if (mask & VSF_I2C_IRQ_MASK_MASTER_ERR) {
        ref->err_events++;
    }
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TX) {
        ref->tx_events++;
    }

    if (ref->cb_depth < 1 && ref->hw_enabled &&
        (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
        mcb_action_t act = ref->pending_cb_action;
        if (act == MCB_RESUBMIT_SECOND && ref->in_sync_first_cpl &&
            ref->hw_state == HW_IDLE && ref->buf_cnt > 0) {
            ref->pending_cb_action = MCB_NONE;
            ref->cb_depth++;
            ref->cb_resubmits++;
            uint16_t cnt = 3u;
            for (uint16_t i = 0; i < cnt; i++) {
                ref->seg2_tx_buf[i] = ref->next_seq++;
            }
            vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_READ | VSF_I2C_CMD_STOP;
            ref->seg2_addr = ref->buf_addr;
            ref->seg2_cmd = cmd;
            ref->seg2_cnt = cnt;
            ref->seg2_is_read = true;
            ref->seg2_needs_tx_irq = false;
            ref->hw_is_read = false;
            int prev_started = h->hw.req_started_cnt;
            vsf_err_t r = vsf_i2c_master_request(i2c_ptr, ref->buf_addr, cmd, cnt, ref->seg2_rx_buf);
            if (r == VSF_ERR_NONE) {
                ref->hw_state = HW_FIRST;
                ref->buf_cnt = cnt;
                if (h->hw.req_started_cnt != prev_started + 1 ||
                    h->hw.last_cnt != ref->seg1_cnt ||
                    memcmp(h->hw.captured_tx, ref->seg1_data, ref->seg1_cnt) != 0) {
                    ref->payload_mismatch = true;
                    record_mreq_err(ref, "invWireOk: seg1 payload mismatch on cb resubmit");
                }
            } else {
                ref->hw_state = HW_IDLE;
                ref->buf_cnt = 0;
            }
            ref->cb_depth--;
        } else if (!ref->in_sync_first_cpl && ref->hw_state == HW_IDLE && ref->buf_cnt == 0) {
            if (act == MCB_RESUBMIT_PASSTHRU) {
                ref->pending_cb_action = MCB_NONE;
                ref->cb_depth++;
                ref->cb_resubmits++;
                uint16_t cnt = 2u;
                for (uint16_t i = 0; i < cnt; i++) {
                    ref->passthru_buf[i] = ref->next_seq++;
                    ref->passthru_expected[i] = ref->passthru_buf[i];
                }
                ref->passthru_cnt = cnt;
                ref->hw_is_read = false;
                vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
                vsf_err_t r = vsf_i2c_master_request(i2c_ptr, 0x50, cmd, cnt, ref->passthru_buf);
                if (r == VSF_ERR_NONE) {
                    ref->hw_state = HW_PASSTHRU;
                    if (memcmp(h->hw.captured_tx, ref->passthru_expected, cnt) != 0) {
                        ref->payload_mismatch = true;
                        record_mreq_err(ref, "invWireOk: passthru payload mismatch on cb resubmit");
                    }
                }
                ref->cb_depth--;
            } else if (act == MCB_RESUBMIT_FIRST) {
                ref->pending_cb_action = MCB_NONE;
                ref->cb_depth++;
                ref->cb_resubmits++;
                uint16_t cnt = 2u;
                for (uint16_t i = 0; i < cnt; i++) {
                    ref->cb_buf[i] = ref->next_seq++;
                    ref->seg1_data[i] = ref->cb_buf[i];
                }
                ref->seg1_cnt = cnt;
                ref->buf_cnt = cnt;
                ref->buf_addr = 0x51;
                ref->buf_cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE;
                ref->in_sync_first_cpl = true;
                vsf_err_t r = vsf_i2c_master_request(i2c_ptr, 0x51, ref->buf_cmd, cnt, ref->cb_buf);
                ref->in_sync_first_cpl = false;
                memset(ref->cb_buf, 0xEE, cnt);
                if (r != VSF_ERR_NONE) {
                    ref->buf_cnt = 0;
                    record_mreq_err(ref, "invNoBusyCorrupt: cb resubmit first failed unexpectedly");
                }
                ref->cb_depth--;
            } else if (act == MCB_TOGGLE_ERR_IRQ) {
                ref->pending_cb_action = MCB_NONE;
                if (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK) {
                    ref->user_irq_mask &= ~VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
                    vsf_i2c_irq_disable(i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
                } else {
                    ref->user_irq_mask |= VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
                    vsf_i2c_irq_enable(i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
                }
            }
        }
    }
}

static bool check_mreq_invariants(mreq_harness_t *h, char *err, size_t err_sz)
{
    mock_hw_i2c_t *hw = &h->hw;
    vsf_mrequest_i2c_t *m = &h->mreq;
    ref_mreq_t *ref = &h->ref;

    if (ref->fail_reason[0] != '\0') {
        snprintf(err, err_sz, "%s", ref->fail_reason);
        return false;
    }
    if (ref->check_irq_prot && hw->irq_op_outside_protect) {
        snprintf(err, err_sz, "invNoIrqMaskLost: hw irq_enable/disable called outside vsf_protect_int");
        return false;
    }
    if (ref->wire_bad) {
        snprintf(err, err_sz, "invWireOk: wire protocol violated");
        return false;
    }
    if (ref->busy_corrupt) {
        snprintf(err, err_sz, "invNoBusyCorrupt: active request corrupted");
        return false;
    }
    if (ref->zero_alias) {
        snprintf(err, err_sz, "invZeroNoAlias: count==0 aliased empty buffer state");
        return false;
    }
    if (ref->double_submit) {
        snprintf(err, err_sz, "invSingleConsume: buffered request double-submitted");
        return false;
    }
    if (ref->unmasked_deliver) {
        snprintf(err, err_sz, "invUserIrqGate: unmasked interrupt delivered");
        return false;
    }
    if (ref->silent_drop) {
        snprintf(err, err_sz, "invReqTerminal: seg2 rejection cleared busy without error termination notification");
        return false;
    }
    if (ref->hw_state == HW_IDLE && m->request.count > SEG1_BUF_MAX) {
        snprintf(err, err_sz, "invTypeOk: buffered request.count=%u > %u",
                 (unsigned)m->request.count, (unsigned)SEG1_BUF_MAX);
        return false;
    }
    if (ref->hw_state == HW_SECOND && m->request.count != 0) {
        snprintf(err, err_sz, "invSingleConsume: request.count=%u not cleared in HW_SECOND",
                 (unsigned)m->request.count);
        return false;
    }
    if (m->request.count != ref->buf_cnt) {
        snprintf(err, err_sz, "invTypeOk: mreq.request.count=%u != ref.buf_cnt=%u (hw_state=%d)",
                 (unsigned)m->request.count, (unsigned)ref->buf_cnt, (int)ref->hw_state);
        return false;
    }
    bool expect_hw_active = (ref->hw_state != HW_IDLE);
    if (hw->req_active != expect_hw_active) {
        snprintf(err, err_sz, "invTypeOk: hw.req_active=%d != expected=%d (hw_state=%d)",
                 (int)hw->req_active, (int)expect_hw_active, (int)ref->hw_state);
        return false;
    }
#ifndef MREQ_BEFORE_VERSION
    if (m->is_busy != expect_hw_active) {
        snprintf(err, err_sz, "invNoBusyCorrupt: mreq.is_busy=%d != expected=%d (hw_state=%d)",
                 (int)m->is_busy, (int)expect_hw_active, (int)ref->hw_state);
        return false;
    }
#endif
    if (!ref->hw_inited) {
        if (m->irq_mask != 0 || m->request.count != 0) {
            snprintf(err, err_sz, "invUserIrqGate: stale state after fini (irq_mask=0x%x req_cnt=%u)",
                     (unsigned)m->irq_mask, (unsigned)m->request.count);
            return false;
        }
    }
    if (m->irq_mask != ref->user_irq_mask) {
        snprintf(err, err_sz, "invNoIrqMaskLost: mreq.irq_mask=0x%x != ref=0x%x",
                 (unsigned)m->irq_mask, (unsigned)ref->user_irq_mask);
        return false;
    }
    bool user_tx = (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TX) != 0;
    bool need_internal_tx = (ref->hw_state == HW_FIRST && ref->seg2_needs_tx_irq);
    if (!user_tx && !need_internal_tx && (hw->irq_en & VSF_I2C_IRQ_MASK_MASTER_TX)) {
        snprintf(err, err_sz, "invUserIrqGate: HW MASTER_TX IRQ leaked enabled (irq_en=0x%x hw_state=%d)",
                 (unsigned)hw->irq_en, (int)ref->hw_state);
        return false;
    }
    if (expect_hw_active && !(hw->irq_en & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
        snprintf(err, err_sz, "invWireOk: HW MASTER_TRANSFER_COMPLETE disabled while hw_state=%d",
                 (int)ref->hw_state);
        return false;
    }
    return true;
}

static bool apply_mop(mreq_harness_t *h, const mop_t *op, char *err, size_t err_sz)
{
    mock_hw_i2c_t *hw = &h->hw;
    vsf_i2c_t *i2c = &h->mreq.use_as__vsf_i2c_t;
    ref_mreq_t *ref = &h->ref;

    switch (op->kind) {
    case MOP_INIT:
        if (!ref->hw_enabled) {
            vsf_i2c_cfg_t cfg = {
                .mode = VSF_I2C_MODE_MASTER,
                .clock_hz = 100000,
                .isr = { user_mreq_cb, h },
            };
            vsf_err_t r = vsf_i2c_init(i2c, &cfg);
            if (r != VSF_ERR_NONE) {
                snprintf(err, err_sz, "INIT returned %d", (int)r);
                return false;
            }
            ref->hw_inited = true;
            ref->hw_enabled = false;
            ref->user_irq_mask = 0;
            ref->hw_state = HW_IDLE;
            ref->buf_cnt = 0;
            ref->seg2_needs_tx_irq = false;
            ref->pending_cb_action = MCB_NONE;
            ref->fini_init_hits++;
        }
        break;
    case MOP_FINI:
        if (ref->hw_inited && !ref->hw_enabled && ref->hw_state == HW_IDLE) {
            vsf_i2c_fini(i2c);
            ref->hw_inited = false;
            ref->user_irq_mask = 0;
            ref->buf_cnt = 0;
            ref->seg2_needs_tx_irq = false;
            ref->pending_cb_action = MCB_NONE;
        }
        break;
    case MOP_ENABLE:
        if (ref->hw_inited && !ref->hw_enabled) {
            vsf_i2c_enable(i2c);
            ref->hw_enabled = true;
        }
        break;
    case MOP_DISABLE:
        if (ref->hw_enabled && ref->hw_state == HW_IDLE) {
            vsf_i2c_disable(i2c);
            ref->hw_enabled = false;
            ref->buf_cnt = 0;
            ref->seg2_needs_tx_irq = false;
        }
        break;
    case MOP_IRQ_EN:
        if (ref->hw_inited) {
            vsf_i2c_irq_mask_t m = 0;
            if (op->a & 1u) m |= VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
            if (op->a & 2u) m |= VSF_I2C_IRQ_MASK_MASTER_ERR;
            if (op->a & 4u) m |= VSF_I2C_IRQ_MASK_MASTER_TX;
            if (m == 0) m = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR;
            vsf_i2c_irq_enable(i2c, m);
            ref->user_irq_mask |= m;
        }
        break;
    case MOP_IRQ_DIS:
        if (ref->hw_inited) {
            vsf_i2c_irq_mask_t m = 0;
            if (op->a & 1u) m |= VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
            if (op->a & 2u) m |= VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
            if (op->a & 4u) m |= VSF_I2C_IRQ_MASK_MASTER_TX;
            if (m == 0) m = VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
            vsf_i2c_irq_disable(i2c, m);
            ref->user_irq_mask &= ~m;
        }
        break;
    case MOP_REQ_PASSTHRU:
        if (ref->hw_enabled && ref->hw_state == HW_IDLE && ref->buf_cnt == 0 &&
            (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
            bool is_read = (op->a & 1u) != 0;
            uint16_t cnt = (uint16_t)(op->b % (MAX_XFER_LEN + 1u));
            uint16_t addr = (uint16_t)(0x40u + (op->c & 0x0Fu));
            vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_STOP |
                                (is_read ? VSF_I2C_CMD_READ : VSF_I2C_CMD_WRITE);
            for (uint16_t i = 0; i < cnt; i++) {
                ref->passthru_buf[i] = ref->next_seq++;
                ref->passthru_expected[i] = ref->passthru_buf[i];
            }
            ref->passthru_cnt = cnt;
            ref->hw_is_read = is_read;
            bool will_fail = hw->fail_next_req;
            vsf_err_t r = vsf_i2c_master_request(i2c, addr, cmd, cnt, ref->passthru_buf);
            if (will_fail) {
                if (r == VSF_ERR_NONE) {
                    record_mreq_err(ref, "passthru expected hw failure");
                }
            } else if (r != VSF_ERR_NONE) {
                snprintf(err, err_sz, "passthru failed with %d", (int)r);
                return false;
            } else {
                ref->hw_state = HW_PASSTHRU;
                if (!is_read && cnt > 0 && memcmp(hw->captured_tx, ref->passthru_expected, cnt) != 0) {
                    ref->payload_mismatch = true;
                    record_mreq_err(ref, "invWireOk: passthru TX payload mismatch");
                }
            }
        }
        break;
    case MOP_REQ_FIRST:
        if (ref->hw_enabled && ref->hw_state == HW_IDLE && ref->buf_cnt == 0 &&
            (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
            uint16_t cnt = (uint16_t)((op->a % SEG1_BUF_MAX) + 1u);
            uint16_t addr = (uint16_t)(0x50u + (op->c & 0x07u));
            vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE;
            for (uint16_t i = 0; i < cnt; i++) {
                ref->caller_tmp[i] = ref->next_seq++;
                ref->seg1_data[i] = ref->caller_tmp[i];
            }
            ref->seg1_cnt = cnt;
            ref->buf_cnt = cnt;
            ref->buf_addr = addr;
            ref->buf_cmd = cmd;
            uint32_t prev_cpl = ref->cpl_events;
            ref->in_sync_first_cpl = true;
            vsf_err_t r = vsf_i2c_master_request(i2c, addr, cmd, cnt, ref->caller_tmp);
            ref->in_sync_first_cpl = false;
            memset(ref->caller_tmp, 0xEE, cnt);
            if (r != VSF_ERR_NONE) {
                snprintf(err, err_sz, "REQ_FIRST failed with %d", (int)r);
                return false;
            }
            if (ref->cpl_events == prev_cpl) {
                record_mreq_err(ref, "REQ_FIRST did not emit synchronous CPL");
            }
        }
        break;
    case MOP_REQ_FIRST_ZERO:
        if (ref->hw_enabled && ref->hw_state == HW_IDLE && ref->buf_cnt == 0 &&
            (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
            uint32_t prev_cpl = ref->cpl_events;
            vsf_err_t r = vsf_i2c_master_request(i2c, 0x50, VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE,
                                                 0, ref->caller_tmp);
            if (r == VSF_ERR_NONE || ref->cpl_events != prev_cpl) {
                ref->zero_alias = true;
                record_mreq_err(ref, "invZeroNoAlias: count==0 first segment accepted");
            } else {
                ref->zero_rejects++;
            }
        }
        break;
    case MOP_REQ_FIRST_OVERSIZE:
        if (ref->hw_enabled && ref->hw_state == HW_IDLE && ref->buf_cnt == 0 &&
            (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
            uint32_t prev_cpl = ref->cpl_events;
            vsf_err_t r = vsf_i2c_master_request(i2c, 0x50, VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE,
                                                 SEG1_BUF_MAX + 1u, ref->caller_tmp);
            if (r == VSF_ERR_NONE || ref->cpl_events != prev_cpl) {
                record_mreq_err(ref, "invTypeOk: oversize first segment accepted");
            } else {
                ref->oversize_rejects++;
            }
        }
        break;
    case MOP_REQ_SECOND:
        if (ref->hw_enabled && ref->hw_state == HW_IDLE && ref->buf_cnt > 0 &&
            (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
            bool is_read = (op->a & 1u) != 0;
            uint16_t cnt = (uint16_t)((op->b % MAX_XFER_LEN) + 1u);
            vsf_i2c_cmd_t cmd = is_read
                ? (VSF_I2C_CMD_START | VSF_I2C_CMD_READ | VSF_I2C_CMD_STOP)
                : (((op->c & 1u) ? VSF_I2C_CMD_START : (vsf_i2c_cmd_t)0) | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP);
            uint8_t *buf = is_read ? ref->seg2_rx_buf : ref->seg2_tx_buf;
            if (!is_read) {
                for (uint16_t i = 0; i < cnt; i++) {
                    ref->seg2_tx_buf[i] = ref->next_seq++;
                }
            } else {
                memset(ref->seg2_rx_buf, 0xAA, cnt);
            }
            ref->seg2_addr = ref->buf_addr;
            ref->seg2_cmd = cmd;
            ref->seg2_cnt = cnt;
            ref->seg2_is_read = is_read;
            ref->seg2_needs_tx_irq = !is_read;
            ref->hw_is_read = false;
            bool will_fail = hw->fail_next_req;
            int prev_started = hw->req_started_cnt;
            vsf_err_t r = vsf_i2c_master_request(i2c, ref->buf_addr, cmd, cnt, buf);
            if (will_fail) {
                if (r == VSF_ERR_NONE) {
                    record_mreq_err(ref, "REQ_SECOND expected hw failure");
                }
                ref->hw_state = HW_IDLE;
                ref->buf_cnt = 0;
                ref->seg2_needs_tx_irq = false;
            } else if (r != VSF_ERR_NONE) {
                snprintf(err, err_sz, "REQ_SECOND failed with %d", (int)r);
                return false;
            } else {
                ref->hw_state = HW_FIRST;
                ref->buf_cnt = cnt;
                if (hw->req_started_cnt != prev_started + 1 ||
                    hw->last_addr != ref->buf_addr ||
                    hw->last_cnt != ref->seg1_cnt ||
                    memcmp(hw->captured_tx, ref->seg1_data, ref->seg1_cnt) != 0) {
                    ref->payload_mismatch = true;
                    record_mreq_err(ref, "invWireOk: seg1 HW request mismatch");
                }
            }
        }
        break;
    case MOP_REQ_SECOND_ZERO:
        if (ref->hw_enabled && ref->hw_state == HW_IDLE && ref->buf_cnt > 0 &&
            (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
            bool is_read = (op->a & 1u) != 0;
            vsf_i2c_cmd_t cmd = is_read
                ? (VSF_I2C_CMD_START | VSF_I2C_CMD_READ | VSF_I2C_CMD_STOP)
                : (VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP);
            int prev_started = hw->req_started_cnt;
            vsf_err_t r = vsf_i2c_master_request(i2c, ref->buf_addr, cmd, 0, ref->caller_tmp);
            if (r == VSF_ERR_NONE || hw->req_started_cnt != prev_started) {
                ref->zero_alias = true;
                record_mreq_err(ref, "invZeroNoAlias: count==0 second segment accepted");
            } else {
                ref->zero_rejects++;
            }
        }
        break;
    case MOP_REQ_BUSY_PROBE:
        if (ref->hw_enabled && ref->hw_state != HW_IDLE &&
            (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
            vsf_i2c_cmd_t cmd = (op->a & 1u)
                ? (VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP)
                : (VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE);
            int prev_started = hw->req_started_cnt;
            uint32_t prev_cpl = ref->cpl_events;
            vsf_err_t r = vsf_i2c_master_request(i2c, 0x55, cmd, 2, ref->caller_tmp);
            if (r != VSF_ERR_BUSY || hw->req_started_cnt != prev_started || ref->cpl_events != prev_cpl) {
                ref->busy_corrupt = true;
                snprintf(err, err_sz,
                         "invNoBusyCorrupt: busy probe err=%d started_delta=%d cpl_delta=%u",
                         (int)r, hw->req_started_cnt - prev_started, ref->cpl_events - prev_cpl);
                return false;
            }
            ref->busy_rejects++;
        }
        break;
    case MOP_HW_CPL:
    case MOP_HW_TX_CPL:
        if (ref->hw_enabled && ref->hw_state != HW_IDLE) {
            bool use_tx = (op->kind == MOP_HW_TX_CPL && ref->hw_state == HW_FIRST &&
                           (hw->irq_en & VSF_I2C_IRQ_MASK_MASTER_TX));
            vsf_i2c_irq_mask_t fire_mask = use_tx
                ? VSF_I2C_IRQ_MASK_MASTER_TX
                : VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
            if ((hw->irq_en & fire_mask) == 0) {
                break;
            }
            hw->req_active = false;
            if (ref->hw_state == HW_FIRST) {
                bool will_fail = hw->fail_next_req;
                bool expect_err_cb = (ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_ERR) != 0;
                int prev_started = hw->req_started_cnt;
                uint32_t prev_err = ref->err_events;
                uint32_t prev_cpl = ref->cpl_events;
                uint32_t prev_cb_resub = ref->cb_resubmits;
                ref->hw_state = will_fail ? HW_IDLE : HW_SECOND;
                ref->buf_cnt = 0;
                ref->hw_is_read = ref->seg2_is_read;
                ref->seg2_needs_tx_irq = false;
                if (will_fail) {
                    ref->seg2_rejects++;
                }
                g_vsf_test_catch_assert = true;
                g_vsf_test_assert_count = 0;
                if (setjmp(g_vsf_test_assert_jmp) == 0) {
                    hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_i2c_t, fire_mask);
                }
                g_vsf_test_catch_assert = false;
                g_vsf_test_irq_disabled = false;
                if (g_vsf_test_assert_count > 0) {
                    snprintf(err, err_sz, "HW_FIRST CPL asserted (%s)",
                             g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "?");
                    return false;
                }
                if (!will_fail) {
                    if (hw->req_started_cnt != prev_started + 1 ||
                        hw->last_addr != ref->seg2_addr ||
                        hw->last_cmd != ref->seg2_cmd ||
                        hw->last_cnt != ref->seg2_cnt) {
                        ref->wire_bad = true;
                        record_mreq_err(ref, "invWireOk: seg2 HW submission mismatch");
                    } else if (!ref->seg2_is_read &&
                               memcmp(hw->captured_tx, ref->seg2_tx_buf, ref->seg2_cnt) != 0) {
                        ref->payload_mismatch = true;
                        record_mreq_err(ref, "invWireOk: seg2 TX payload mismatch");
                    }
                } else {
                    if (expect_err_cb && ref->err_events != prev_err + 1u) {
                        ref->silent_drop = true;
                        record_mreq_err(ref, "invReqTerminal: seg2 hw rejection cleared busy without error termination callback");
                    } else if (ref->cb_resubmits == prev_cb_resub && ref->cpl_events != prev_cpl) {
                        ref->silent_drop = true;
                        record_mreq_err(ref, "invReqTerminal: seg2 hw rejection falsely signaled MASTER_TRANSFER_COMPLETE");
                    }
                }
            } else {
                bool was_second = (ref->hw_state == HW_SECOND);
                uint16_t rx_cnt = was_second ? ref->seg2_cnt : ref->passthru_cnt;
                uint8_t *rx_exp = was_second ? ref->seg2_rx_expected : ref->passthru_expected;
                uint8_t *rx_dst = was_second ? ref->seg2_rx_buf : ref->passthru_buf;
                if (ref->hw_is_read && hw->last_buf != NULL && rx_cnt > 0) {
                    for (uint16_t i = 0; i < rx_cnt; i++) {
                        uint8_t b = ref->next_seq++;
                        hw->last_buf[i] = b;
                        rx_exp[i] = b;
                    }
                }
                ref->hw_state = HW_IDLE;
                if (was_second) ref->two_seg_done++;
                else ref->passthru_done++;
                hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_i2c_t, fire_mask);
                if (ref->hw_is_read && rx_cnt > 0 && memcmp(rx_dst, rx_exp, rx_cnt) != 0) {
                    ref->payload_mismatch = true;
                    record_mreq_err(ref, "invWireOk: RX payload mismatch after CPL");
                }
            }
        }
        break;
    case MOP_HW_ERR:
        if (ref->hw_enabled && ref->hw_state != HW_IDLE) {
            vsf_i2c_irq_mask_t err_bits[3] = {
                VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK,
                VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT,
                VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST,
            };
            vsf_i2c_irq_mask_t fire_mask = err_bits[op->a % 3u];
            if ((hw->irq_en & fire_mask) == 0) {
                break;
            }
            hw->req_active = false;
            int prev_started = hw->req_started_cnt;
            uint32_t prev_cb_resub = ref->cb_resubmits;
            bool was_first = (ref->hw_state == HW_FIRST);
            ref->hw_state = HW_IDLE;
            ref->buf_cnt = 0;
            ref->seg2_needs_tx_irq = false;
            ref->err_aborts++;
            g_vsf_test_catch_assert = true;
            g_vsf_test_assert_count = 0;
            if (setjmp(g_vsf_test_assert_jmp) == 0) {
                hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_i2c_t, fire_mask);
            }
            g_vsf_test_catch_assert = false;
            g_vsf_test_irq_disabled = false;
            if (g_vsf_test_assert_count > 0) {
                ref->wire_bad = true;
                snprintf(err, err_sz, "invWireOk: HW_ERR asserted (%s)",
                         g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "?");
                return false;
            }
            if (was_first && ref->cb_resubmits == prev_cb_resub && hw->req_started_cnt != prev_started) {
                ref->wire_bad = true;
                record_mreq_err(ref, "invWireOk: second segment submitted after first-segment error");
            }
        }
        break;
    case MOP_SET_CB_ACTION:
        ref->pending_cb_action = (mcb_action_t)(op->a % MCB_COUNT);
        break;
    case MOP_SET_HW_FAIL_NEXT:
        if (ref->hw_enabled && (ref->hw_state == HW_IDLE || ref->hw_state == HW_FIRST)) {
            hw->fail_next_req = true;
        }
        break;
    default:
        break;
    }

    return check_mreq_invariants(h, err, err_sz);
}

static bool replay_mseq_ex(const mop_t *ops, uint32_t n, bool check_irq_prot,
                           char *err, size_t err_sz, uint32_t *fail_idx)
{
    mreq_harness_t h;
    mreq_harness_reset(&h);
    h.ref.check_irq_prot = check_irq_prot;
    for (uint32_t i = 0; i < n; i++) {
        if (!apply_mop(&h, &ops[i], err, err_sz)) {
            if (fail_idx) *fail_idx = i;
            return false;
        }
    }
    return true;
}

static bool replay_mseq(const mop_t *ops, uint32_t n, char *err, size_t err_sz, uint32_t *fail_idx)
{
    return replay_mseq_ex(ops, n, true, err, err_sz, fail_idx);
}

static uint32_t minimize_mseq(mop_t *ops, uint32_t n, char *err, size_t err_sz)
{
    mop_t *tmp = (mop_t *)malloc(n * sizeof(mop_t));
    if (!tmp) return n;
    uint32_t len = n;
    uint32_t gran = 2u;
    while (len >= 2u) {
        bool reduced = false;
        uint32_t chunk = (len + gran - 1u) / gran;
        for (uint32_t i = 0; i < len; i += chunk) {
            uint32_t end = (i + chunk < len) ? (i + chunk) : len;
            uint32_t new_len = 0;
            for (uint32_t j = 0; j < len; j++) {
                if (j < i || j >= end) tmp[new_len++] = ops[j];
            }
            char dummy[256];
            if (!replay_mseq(tmp, new_len, dummy, sizeof(dummy), NULL)) {
                memcpy(ops, tmp, new_len * sizeof(mop_t));
                len = new_len;
                reduced = true;
                break;
            }
        }
        if (reduced) {
            if (gran > 2u) gran--;
        } else {
            if (gran >= len) break;
            gran = (gran * 2u < len) ? (gran * 2u) : len;
        }
    }
    replay_mseq(ops, len, err, err_sz, NULL);
    free(tmp);
    return len;
}

static void print_mseq(const mop_t *ops, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        fprintf(stderr, "  [%u] %s(a=%u, b=%u, c=%u)\n",
                i, mop_name(ops[i].kind), ops[i].a, ops[i].b, ops[i].c);
    }
}

static mreq_harness_t *s_conc_h = NULL;
static void conc_deferred_irq_en(void)
{
    if (s_conc_h != NULL) {
        vsf_i2c_irq_enable(&s_conc_h->mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
    }
}
static void conc_on_irq_dis(mreq_harness_t *h, vsf_i2c_irq_mask_t mask)
{
    if (mask & VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK) {
        if (!g_vsf_test_irq_disabled) {
            vsf_i2c_irq_enable(&h->mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
        } else {
            g_vsf_test_unprotect_hook = conc_deferred_irq_en;
        }
    }
}

static int run_directed_mreq_tests(void)
{
    int fails = 0;
    char err[256];

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_REQ_PASSTHRU, 0, 2, 0 },
            { MOP_REQ_BUSY_PROBE, 0, 0, 0 },
            { MOP_REQ_BUSY_PROBE, 1, 0, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq_ex(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), false, err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_busy_reject step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_busy_reject\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_REQ_FIRST, 1, 0, 0 },
            { MOP_REQ_SECOND, 0, 2, 0 },
            { MOP_HW_ERR, 0, 0, 0 },
            { MOP_REQ_PASSTHRU, 0, 2, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq_ex(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), false, err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_err_no_continue step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_err_no_continue\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_REQ_FIRST_ZERO, 0, 0, 0 },
            { MOP_REQ_FIRST_OVERSIZE, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq_ex(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), false, err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_zero_and_oversize_first step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_zero_and_oversize_first\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_REQ_FIRST, 1, 0, 0 },
            { MOP_REQ_SECOND_ZERO, 0, 0, 0 },
            { MOP_REQ_SECOND_ZERO, 1, 0, 0 },
            { MOP_REQ_SECOND, 1, 2, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq_ex(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), false, err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_zero_count_second step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_zero_count_second\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_REQ_FIRST, 2, 0, 0 },
            { MOP_REQ_SECOND, 0, 4, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_two_seg_write_cpl_tx_leak step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_two_seg_write_cpl_tx_leak\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_REQ_PASSTHRU, 0, 2, 0 },
            { MOP_IRQ_DIS, 1, 0, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
            { MOP_IRQ_EN, 1, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq_ex(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), false, err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_irq_disable_cpl_while_busy step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_irq_disable_cpl_while_busy\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_DISABLE, 0, 0, 0 },
            { MOP_FINI, 0, 0, 0 },
            { MOP_INIT, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq_ex(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), false, err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_fini_reinit_clean step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_fini_reinit_clean\n");
        }
    }

    {
        mreq_harness_t h;
        mreq_harness_reset(&h);
        vsf_i2c_cfg_t cfg = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 100000, .isr = { user_mreq_cb, &h } };
        vsf_i2c_init(&h.mreq.use_as__vsf_i2c_t, &cfg);
        h.hw.fail_next_init = true;
        vsf_i2c_cfg_t bad = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 400000, .isr = { NULL, NULL } };
        vsf_err_t r = vsf_i2c_init(&h.mreq.use_as__vsf_i2c_t, &bad);
        vsf_i2c_cfg_t got = { 0 };
        vsf_i2c_get_configuration(&h.mreq.use_as__vsf_i2c_t, &got);
        if (r != VSF_ERR_FAIL || got.isr.handler_fn != user_mreq_cb) {
            fprintf(stderr, "FAIL dir_init_rollback: err=%d isr_restored=%d\n",
                    (int)r, (int)(got.isr.handler_fn == user_mreq_cb));
            fails++;
        } else {
            printf("PASS dir_init_rollback\n");
        }
    }

    {
        mreq_harness_t h;
        mreq_harness_reset(&h);
        vsf_i2c_cfg_t cfg = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 100000, .isr = { user_mreq_cb, &h } };
        vsf_i2c_init(&h.mreq.use_as__vsf_i2c_t, &cfg);
        vsf_i2c_enable(&h.mreq.use_as__vsf_i2c_t);
        vsf_i2c_irq_enable(&h.mreq.use_as__vsf_i2c_t,
                           VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR);
        h.ref.hw_inited = true;
        h.ref.hw_enabled = true;
        h.ref.user_irq_mask = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR;
        s_conc_h = &h;
        h.hw.on_irq_disable = conc_on_irq_dis;
        h.hw.irq_op_outside_protect = false;
        vsf_i2c_irq_disable(&h.mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
        g_vsf_test_unprotect_hook = NULL;
        h.hw.on_irq_disable = NULL;
        s_conc_h = NULL;
        if (h.hw.irq_op_outside_protect ||
            !(h.mreq.irq_mask & VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK)) {
            fprintf(stderr, "FAIL dir_irq_mask_protect: outside_prot=%d mask=0x%x\n",
                    (int)h.hw.irq_op_outside_protect, (unsigned)h.mreq.irq_mask);
            fails++;
        } else {
            printf("PASS dir_irq_mask_protect\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_SET_CB_ACTION, MCB_RESUBMIT_SECOND, 0, 0 },
            { MOP_REQ_FIRST, 2, 0, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_cb_resubmit_second step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_cb_resubmit_second\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_REQ_FIRST, 1, 0, 0 },
            { MOP_REQ_SECOND, 1, 2, 0 },
            { MOP_SET_HW_FAIL_NEXT, 0, 0, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
            { MOP_REQ_PASSTHRU, 0, 2, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_seg2_hw_reject_err_notify step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_seg2_hw_reject_err_notify\n");
        }
    }

    {
        mop_t seq[] = {
            { MOP_INIT, 0, 0, 0 },
            { MOP_ENABLE, 0, 0, 0 },
            { MOP_IRQ_EN, 3, 0, 0 },
            { MOP_IRQ_DIS, 2, 0, 0 },
            { MOP_REQ_FIRST, 2, 0, 0 },
            { MOP_REQ_SECOND, 0, 4, 0 },
            { MOP_SET_HW_FAIL_NEXT, 0, 0, 0 },
            { MOP_HW_TX_CPL, 0, 0, 0 },
            { MOP_REQ_PASSTHRU, 1, 3, 0 },
            { MOP_HW_CPL, 0, 0, 0 },
        };
        uint32_t fi = 0;
        if (!replay_mseq(seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_seg2_hw_reject_tx_cpl_partial_mask step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_seg2_hw_reject_tx_cpl_partial_mask\n");
        }
    }

    return fails;
}

static mop_t gen_mop(rng_t *rng, const ref_mreq_t *ref)
{
    mop_t op = { 0 };
    op.a = (uint8_t)rng_range(rng, 256u);
    op.b = (uint8_t)rng_range(rng, 256u);
    op.c = (uint8_t)rng_range(rng, 256u);

    if (!ref->hw_inited) {
        op.kind = MOP_INIT;
        return op;
    }
    if (!ref->hw_enabled) {
        uint32_t r = rng_range(rng, 100u);
        if (r < 60u) op.kind = MOP_ENABLE;
        else if (r < 80u) op.kind = MOP_IRQ_EN;
        else if (r < 92u) op.kind = MOP_FINI;
        else op.kind = MOP_INIT;
        return op;
    }

    uint32_t r = rng_range(rng, 100u);
    if (ref->hw_state != HW_IDLE) {
        if (r < 36u) op.kind = MOP_HW_CPL;
        else if (r < 54u) op.kind = MOP_HW_TX_CPL;
        else if (r < 72u) op.kind = MOP_HW_ERR;
        else if (r < 82u) op.kind = MOP_REQ_BUSY_PROBE;
        else if (r < 88u && ref->hw_state == HW_FIRST) op.kind = MOP_SET_HW_FAIL_NEXT;
        else if (r < 93u) op.kind = MOP_IRQ_DIS;
        else if (r < 97u) op.kind = MOP_IRQ_EN;
        else op.kind = MOP_SET_CB_ACTION;
        return op;
    }

    if (!(ref->user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE)) {
        if (r < 80u) {
            op.kind = MOP_IRQ_EN;
            op.a = 3u;
        } else if (r < 90u) {
            op.kind = MOP_DISABLE;
        } else {
            op.kind = MOP_IRQ_DIS;
        }
        return op;
    }

    if (ref->buf_cnt > 0) {
        if (r < 65u) op.kind = MOP_REQ_SECOND;
        else if (r < 78u) op.kind = MOP_REQ_SECOND_ZERO;
        else if (r < 85u) op.kind = MOP_SET_CB_ACTION;
        else if (r < 90u) op.kind = MOP_IRQ_EN;
        else if (r < 94u) op.kind = MOP_IRQ_DIS;
        else if (r < 97u) op.kind = MOP_SET_HW_FAIL_NEXT;
        else op.kind = MOP_DISABLE;
        return op;
    }

    if (r < 28u) op.kind = MOP_REQ_PASSTHRU;
    else if (r < 62u) op.kind = MOP_REQ_FIRST;
    else if (r < 70u) op.kind = MOP_REQ_FIRST_ZERO;
    else if (r < 77u) op.kind = MOP_REQ_FIRST_OVERSIZE;
    else if (r < 85u) op.kind = MOP_SET_CB_ACTION;
    else if (r < 90u) op.kind = MOP_IRQ_EN;
    else if (r < 94u) op.kind = MOP_IRQ_DIS;
    else if (r < 97u) op.kind = MOP_SET_HW_FAIL_NEXT;
    else op.kind = MOP_DISABLE;
    return op;
}

static int run_random_mreq_seed(uint64_t seed, uint32_t steps,
                                uint64_t *tot_two_seg, uint64_t *tot_passthru,
                                uint64_t *tot_err, uint64_t *tot_seg2_rej,
                                uint64_t *tot_busy, uint64_t *tot_zero,
                                uint64_t *tot_cb_resub, uint64_t *tot_fini_init)
{
    mop_t *trace = (mop_t *)malloc(steps * sizeof(mop_t));
    if (!trace) return 1;

    rng_t rng = { seed };
    mreq_harness_t h;
    mreq_harness_reset(&h);

    char err[256] = { 0 };
    for (uint32_t i = 0; i < steps; i++) {
        trace[i] = gen_mop(&rng, &h.ref);
        if (!apply_mop(&h, &trace[i], err, sizeof(err))) {
            uint32_t orig_len = i + 1u;
            uint32_t min_len = minimize_mseq(trace, orig_len, err, sizeof(err));
            fprintf(stderr, "FAIL seed=0x%" PRIx64 " step=%u minimized_len=%u: %s\n",
                    seed, i, min_len, err);
            print_mseq(trace, min_len);
            free(trace);
            return 1;
        }
    }

    *tot_two_seg += h.ref.two_seg_done;
    *tot_passthru += h.ref.passthru_done;
    *tot_err += h.ref.err_aborts;
    *tot_seg2_rej += h.ref.seg2_rejects;
    *tot_busy += h.ref.busy_rejects;
    *tot_zero += h.ref.zero_rejects;
    *tot_cb_resub += h.ref.cb_resubmits;
    *tot_fini_init += h.ref.fini_init_hits;
    free(trace);
    return 0;
}

int main(void)
{
    int fails = run_directed_mreq_tests();

    static const struct {
        uint64_t seed;
        uint32_t steps;
    } runs[] = {
        { 0xA1E01111ULL, 30000u },
        { 0xA1E02222ULL, 30000u },
        { 0xA1E03333ULL, 30000u },
        { 0xA1E04444ULL, 30000u },
    };

    uint64_t total_steps = 0;
    uint64_t tot_two_seg = 0, tot_passthru = 0, tot_err = 0, tot_seg2_rej = 0;
    uint64_t tot_busy = 0, tot_zero = 0, tot_cb_resub = 0, tot_fini_init = 0;

    for (size_t i = 0; i < sizeof(runs) / sizeof(runs[0]); i++) {
        if (run_random_mreq_seed(runs[i].seed, runs[i].steps,
                                 &tot_two_seg, &tot_passthru, &tot_err,
                                 &tot_seg2_rej, &tot_busy, &tot_zero,
                                 &tot_cb_resub, &tot_fini_init) != 0) {
            fails++;
        } else {
            total_steps += runs[i].steps;
        }
    }

    printf("SUMMARY mrequest_i2c_diff: fails=%d steps=%" PRIu64
           " two_seg=%" PRIu64 " passthru=%" PRIu64 " err_abort=%" PRIu64
           " seg2_rej=%" PRIu64 " busy_rej=%" PRIu64 " zero_rej=%" PRIu64
           " cb_resub=%" PRIu64 " fini_init=%" PRIu64 "\n",
           fails, total_steps, tot_two_seg, tot_passthru, tot_err,
           tot_seg2_rej, tot_busy, tot_zero, tot_cb_resub, tot_fini_init);
    return fails == 0 ? 0 : 1;
}
