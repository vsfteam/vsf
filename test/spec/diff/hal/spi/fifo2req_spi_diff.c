#define __VSF_HAL_USE_FIFO2REQ_SPI_CLASS_IMPLEMENT  ENABLED
#include "hal/driver/driver.h"
#include "hal/driver/common/spi/fifo2req_spi.h"
#include <inttypes.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;
extern bool g_vsf_test_irq_disabled;

#define MAX_FIFO_CAP        16u
#define MAX_REQ_LEN         20u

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
    SOP_INIT = 0,
    SOP_FINI,
    SOP_ENABLE,
    SOP_DISABLE,
    SOP_IRQ_EN_CPL,
    SOP_IRQ_DIS_CPL,
    SOP_IRQ_EN_ERR,
    SOP_IRQ_DIS_ERR,
    SOP_REQ_XFER,
    SOP_CANCEL,
    SOP_HW_SHIFT,
    SOP_ISR_TX,
    SOP_ISR_RX,
    SOP_ISR_BOTH,
    SOP_ISR_ERR,
    SOP_STALE_ISR_RX,
    SOP_STALE_ISR_TX,
    SOP_SET_CB_ACTION,
    SOP_COUNT
} sop_kind_t;

typedef enum {
    SCB_NONE = 0,
    SCB_TX_CANCEL,
    SCB_TX_CANCEL_RESUBMIT,
    SCB_CPL_RESUBMIT,
    SCB_DIS_CPL,
    SCB_COUNT
} scb_action_t;

typedef struct {
    uint8_t kind;
    uint8_t a;
    uint8_t b;
    uint8_t chunk;
} sop_t;

static const char *sop_name(uint8_t k)
{
    static const char *names[SOP_COUNT] = {
        "INIT", "FINI", "ENABLE", "DISABLE",
        "IRQ_EN_CPL", "IRQ_DIS_CPL", "IRQ_EN_ERR", "IRQ_DIS_ERR",
        "REQ_XFER", "CANCEL", "HW_SHIFT",
        "ISR_TX", "ISR_RX", "ISR_BOTH", "ISR_ERR",
        "STALE_ISR_RX", "STALE_ISR_TX", "SET_CB_ACTION"
    };
    return k < SOP_COUNT ? names[k] : "?";
}

typedef struct spi_harness_t spi_harness_t;

typedef struct {
    vsf_spi_t use_as__vsf_spi_t;
    spi_harness_t *h;
    vsf_spi_cfg_t cfg;
    vsf_spi_irq_mask_t irq_en;
    bool inited;
    bool enabled;
    bool fail_next_init;
    int init_cnt;
    int fini_cnt;
    uint32_t fifo_cap;
    uint32_t chunk_limit;
    uint8_t tx_fifo[MAX_FIFO_CAP];
    uint32_t tx_len;
    uint8_t rx_fifo[MAX_FIFO_CAP];
    uint32_t rx_len;
    uint64_t total_pushed;
    uint64_t total_shifted;
    uint64_t total_popped;
    uint32_t stale_rx_pending;
    bool fifo_xfer_outside_protect;
} mock_spi_t;

typedef struct {
    bool hw_inited;
    bool hw_enabled;
    vsf_spi_irq_mask_t user_irq_mask;
    bool req_active;
    uint32_t in_cnt;
    uint32_t in_off;
    uint32_t out_cnt;
    uint32_t out_off;
    uint32_t reported_tx;
    uint32_t reported_rx;
    bool has_out_buf;
    bool has_in_buf;
    uint8_t out_buf[MAX_REQ_LEN];
    uint8_t in_buf[MAX_REQ_LEN];
    uint8_t cb_out_buf[MAX_REQ_LEN];
    uint8_t cb_in_buf[MAX_REQ_LEN];
    uint8_t next_seq;
    scb_action_t pending_cb_action;
    uint32_t cb_depth;
    uint32_t tx_cpl_this_req;
    uint32_t cpl_this_req;
    uint32_t tx_cpl_events;
    uint32_t cpl_events;
    uint32_t err_events;
    uint32_t expected_err_events;
    uint32_t cb_resubmit_hits;
    uint32_t cb_cancel_hits;
    uint32_t stale_isr_hits;
    uint32_t fini_init_hits;
    bool dup_tx_cpl_seen;
    bool count_zero_on_cpl;
    bool spurious_irq_seen;
    bool payload_mismatch;
    char fail_reason[256];
} ref_spi_t;

struct spi_harness_t {
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    ref_spi_t ref;
};

static void record_spi_err(ref_spi_t *ref, const char *msg)
{
    if (ref->fail_reason[0] == '\0') {
        snprintf(ref->fail_reason, sizeof(ref->fail_reason), "%s", msg);
    }
}

static vsf_err_t mspi_init(vsf_spi_t *s, vsf_spi_cfg_t *cfg)
{
    mock_spi_t *m = (mock_spi_t *)s;
    if (m->fail_next_init) {
        m->fail_next_init = false;
        return VSF_ERR_FAIL;
    }
    m->cfg = *cfg;
    m->inited = true;
    m->enabled = false;
    m->irq_en = 0;
    m->tx_len = 0;
    m->rx_len = 0;
    m->stale_rx_pending = 0;
    m->init_cnt++;
    return VSF_ERR_NONE;
}

static void mspi_fini(vsf_spi_t *s)
{
    mock_spi_t *m = (mock_spi_t *)s;
    m->inited = false;
    m->enabled = false;
    m->irq_en = 0;
    m->tx_len = 0;
    m->rx_len = 0;
    m->stale_rx_pending = 0;
    m->fini_cnt++;
}

static fsm_rt_t mspi_enable(vsf_spi_t *s)
{
    ((mock_spi_t *)s)->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t mspi_disable(vsf_spi_t *s)
{
    ((mock_spi_t *)s)->enabled = false;
    return fsm_rt_cpl;
}

static void mspi_irq_enable(vsf_spi_t *s, vsf_spi_irq_mask_t mask)
{
    ((mock_spi_t *)s)->irq_en |= mask;
}

static void mspi_irq_disable(vsf_spi_t *s, vsf_spi_irq_mask_t mask)
{
    ((mock_spi_t *)s)->irq_en &= ~mask;
}

static vsf_spi_status_t mspi_status(vsf_spi_t *s)
{
    mock_spi_t *m = (mock_spi_t *)s;
    vsf_spi_status_t st = { 0 };
    st.is_busy = (m->tx_len > 0 || m->rx_len > 0);
    return st;
}

static vsf_spi_capability_t mspi_capability(vsf_spi_t *s)
{
    (void)s;
    vsf_spi_capability_t cap = { 0 };
    cap.irq_mask = VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX | VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR;
    return cap;
}

static void mspi_fifo_transfer(vsf_spi_t *s, void *out_buf, uint_fast32_t *out_off,
                               void *in_buf, uint_fast32_t *in_off, uint_fast32_t cnt)
{
    mock_spi_t *m = (mock_spi_t *)s;
    ref_spi_t *ref = &m->h->ref;
    if (!g_vsf_test_irq_disabled) {
        m->fifo_xfer_outside_protect = true;
    }
    if (out_off != NULL) {
        uint32_t pushed = 0;
        uint32_t limit = m->chunk_limit > 0 ? m->chunk_limit : m->fifo_cap;
        while (*out_off < cnt && m->tx_len < m->fifo_cap && pushed < limit) {
            uint8_t b = out_buf ? ((uint8_t *)out_buf)[*out_off] : 0xFFu;
            m->tx_fifo[m->tx_len++] = b;
            m->total_pushed++;
            if (ref->req_active && ref->out_off < ref->out_cnt) {
                uint8_t exp = ref->has_out_buf ? ref->out_buf[ref->out_off] : 0xFFu;
                if (b != exp) {
                    ref->payload_mismatch = true;
                    record_spi_err(ref, "invConservation: SPI TX byte mismatch");
                }
                ref->out_off++;
                ref->reported_tx = ref->out_off;
            } else {
                ref->payload_mismatch = true;
                record_spi_err(ref, "invNoTornState: TX fifo_transfer while idle");
            }
            (*out_off)++;
            pushed++;
        }
    }
    if (in_off != NULL) {
        uint32_t popped = 0;
        uint32_t limit = m->chunk_limit > 0 ? m->chunk_limit : m->fifo_cap;
        while (*in_off < cnt && m->rx_len > 0 && popped < limit) {
            uint8_t b = m->rx_fifo[0];
            memmove(m->rx_fifo, m->rx_fifo + 1, --m->rx_len);
            m->total_popped++;
            if (m->stale_rx_pending > 0) {
                m->stale_rx_pending--;
                if (in_buf != NULL) {
                    ref->payload_mismatch = true;
                    record_spi_err(ref, "invCancelIsolation: stale RX byte leaked into user buffer");
                }
            } else {
                if (in_buf) {
                    ((uint8_t *)in_buf)[*in_off] = b;
                }
                if (ref->req_active && ref->in_off < ref->in_cnt) {
                    uint8_t tx_b = ref->has_out_buf ? ref->out_buf[ref->in_off] : 0xFFu;
                    uint8_t exp_rx = (uint8_t)(tx_b ^ 0xA5u);
                    if (b != exp_rx) {
                        ref->payload_mismatch = true;
                        record_spi_err(ref, "invConservation: SPI RX byte mismatch");
                    }
                    ref->in_off++;
                    ref->reported_rx = ref->in_off;
                    if (ref->in_off == ref->in_cnt) {
                        ref->req_active = false;
                    }
                } else {
                    ref->payload_mismatch = true;
                    record_spi_err(ref, "invNoStaleTermination: RX fifo_transfer while idle");
                }
            }
            (*in_off)++;
            popped++;
        }
    }
}

static const vsf_spi_op_t s_mock_spi_op = {
    .init = mspi_init,
    .fini = mspi_fini,
    .enable = mspi_enable,
    .disable = mspi_disable,
    .irq_enable = mspi_irq_enable,
    .irq_disable = mspi_irq_disable,
    .status = mspi_status,
    .capability = mspi_capability,
    .fifo_transfer = mspi_fifo_transfer,
};

static void ref_begin_spi_xfer(ref_spi_t *ref, uint32_t len, bool has_out, bool has_in, bool use_cb_buf)
{
    uint8_t *ob = use_cb_buf ? ref->cb_out_buf : ref->out_buf;
    uint8_t *ib = use_cb_buf ? ref->cb_in_buf : ref->in_buf;
    for (uint32_t i = 0; i < len; i++) {
        uint8_t b = ref->next_seq++;
        ob[i] = b;
        ref->out_buf[i] = b;
    }
    memset(ib, 0xCC, MAX_REQ_LEN);
    ref->req_active = true;
    ref->in_cnt = len;
    ref->in_off = 0;
    ref->out_cnt = len;
    ref->out_off = 0;
    ref->reported_tx = 0;
    ref->reported_rx = 0;
    ref->has_out_buf = has_out;
    ref->has_in_buf = has_in;
    ref->tx_cpl_this_req = 0;
    ref->cpl_this_req = 0;
}

static void track_stale_rx_on_cancel(spi_harness_t *h)
{
    h->hw.stale_rx_pending = h->hw.tx_len + h->hw.rx_len;
}

static void user_spi_cb(void *target, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t mask)
{
    spi_harness_t *h = (spi_harness_t *)target;
    ref_spi_t *ref = &h->ref;
    if (spi_ptr != &h->f2r.use_as__vsf_spi_t) {
        record_spi_err(ref, "invIrqClean: callback spi_ptr mismatch");
        return;
    }
    if ((mask & ~ref->user_irq_mask) != 0) {
        ref->spurious_irq_seen = true;
        char buf[192];
        snprintf(buf, sizeof(buf),
                 "invIrqClean: unmasked callback mask=0x%x user_irq_mask=0x%x",
                 (unsigned)mask, (unsigned)ref->user_irq_mask);
        record_spi_err(ref, buf);
    }

    uint_fast32_t tx_c = 0, rx_c = 0;
    vsf_spi_get_transferred_count(spi_ptr, &tx_c, &rx_c);

    if (mask & VSF_SPI_IRQ_MASK_TX_CPL) {
        ref->tx_cpl_events++;
        ref->tx_cpl_this_req++;
        if (ref->tx_cpl_this_req > 1u) {
            ref->dup_tx_cpl_seen = true;
            record_spi_err(ref, "invNoDupTxCpl: duplicate TX_CPL for same request");
        }
        if (tx_c == 0 || tx_c != ref->reported_tx || ref->reported_tx != ref->out_cnt) {
            ref->count_zero_on_cpl = true;
            char buf[192];
            snprintf(buf, sizeof(buf),
                     "invCountPreserved: TX_CPL tx_cnt=%u ref=%u out_cnt=%u",
                     (unsigned)tx_c, ref->reported_tx, ref->out_cnt);
            record_spi_err(ref, buf);
        }
    }

    if (mask & VSF_SPI_IRQ_MASK_CPL) {
        ref->cpl_events++;
        ref->cpl_this_req++;
        if (ref->req_active || ref->cpl_this_req > 1u || ref->in_cnt == 0) {
            ref->spurious_irq_seen = true;
            record_spi_err(ref, "invIrqClean: spurious or duplicate CPL");
        }
        if (rx_c == 0 || rx_c != ref->reported_rx || ref->reported_rx != ref->in_cnt) {
            ref->count_zero_on_cpl = true;
            char buf[192];
            snprintf(buf, sizeof(buf),
                     "invCountPreserved: CPL rx_cnt=%u ref=%u in_cnt=%u",
                     (unsigned)rx_c, ref->reported_rx, ref->in_cnt);
            record_spi_err(ref, buf);
        }
    }

    if (mask & VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR) {
        ref->err_events++;
    }

    if (ref->cb_depth < 1 && ref->hw_enabled) {
        scb_action_t act = ref->pending_cb_action;
        if ((mask & VSF_SPI_IRQ_MASK_TX_CPL) && !(mask & VSF_SPI_IRQ_MASK_CPL) && ref->req_active) {
            if (act == SCB_TX_CANCEL) {
                ref->pending_cb_action = SCB_NONE;
                ref->cb_depth++;
                ref->cb_cancel_hits++;
                vsf_spi_cancel_transfer(spi_ptr);
                ref->req_active = false;
                ref->out_cnt = ref->out_off;
                track_stale_rx_on_cancel(h);
                ref->cb_depth--;
            } else if (act == SCB_TX_CANCEL_RESUBMIT) {
                ref->pending_cb_action = SCB_NONE;
                ref->cb_depth++;
                ref->cb_cancel_hits++;
                vsf_spi_cancel_transfer(spi_ptr);
                ref->req_active = false;
                track_stale_rx_on_cancel(h);
                uint32_t n = h->hw.fifo_cap + 2u;
                if (n > MAX_REQ_LEN) n = MAX_REQ_LEN;
                ref_begin_spi_xfer(ref, n, true, true, true);
                ref->cb_resubmit_hits++;
                vsf_spi_request_transfer(spi_ptr, ref->cb_out_buf, ref->cb_in_buf, n);
                ref->cb_depth--;
            }
        } else if ((mask & VSF_SPI_IRQ_MASK_CPL) && !ref->req_active) {
            if (act == SCB_CPL_RESUBMIT && h->hw.tx_len == 0 && h->hw.rx_len == 0) {
                ref->pending_cb_action = SCB_NONE;
                ref->cb_depth++;
                ref->cb_resubmit_hits++;
                uint32_t n = h->hw.fifo_cap + 1u;
                if (n > MAX_REQ_LEN) n = MAX_REQ_LEN;
                ref_begin_spi_xfer(ref, n, true, true, true);
                vsf_spi_request_transfer(spi_ptr, ref->cb_out_buf, ref->cb_in_buf, n);
                ref->cb_depth--;
            } else if (act == SCB_DIS_CPL) {
                ref->pending_cb_action = SCB_NONE;
                ref->user_irq_mask &= ~VSF_SPI_IRQ_MASK_CPL;
                vsf_spi_irq_disable(spi_ptr, VSF_SPI_IRQ_MASK_CPL);
            }
        }
    }
}

static void spi_harness_reset(spi_harness_t *h, uint32_t fifo_cap)
{
    memset(h, 0, sizeof(*h));
    h->hw.use_as__vsf_spi_t.op = &s_mock_spi_op;
    h->hw.h = h;
    h->hw.fifo_cap = fifo_cap;
    h->hw.chunk_limit = fifo_cap;
    h->f2r.use_as__vsf_spi_t.op = &vsf_fifo2req_spi_op;
    h->f2r.spi = &h->hw.use_as__vsf_spi_t;
}

static bool check_spi_invariants(spi_harness_t *h, char *err, size_t err_sz)
{
    mock_spi_t *hw = &h->hw;
    vsf_fifo2req_spi_t *f2r = &h->f2r;
    ref_spi_t *ref = &h->ref;

    if (ref->fail_reason[0] != '\0') {
        snprintf(err, err_sz, "%s", ref->fail_reason);
        return false;
    }
    if (hw->fifo_xfer_outside_protect) {
        snprintf(err, err_sz, "invNoTornState: fifo_transfer executed outside vsf_protect");
        return false;
    }
    if (hw->tx_len > hw->fifo_cap || hw->rx_len > hw->fifo_cap) {
        snprintf(err, err_sz, "invTypeOk: FIFO overflow tx=%u rx=%u cap=%u",
                 hw->tx_len, hw->rx_len, hw->fifo_cap);
        return false;
    }
    if (f2r->in.offset > f2r->in.cnt || f2r->out.offset > f2r->out.cnt) {
        snprintf(err, err_sz, "invTypeOk: offset>cnt in=%u/%u out=%u/%u",
                 (unsigned)f2r->in.offset, (unsigned)f2r->in.cnt,
                 (unsigned)f2r->out.offset, (unsigned)f2r->out.cnt);
        return false;
    }
    if (hw->total_pushed != hw->tx_len + hw->total_shifted ||
        hw->total_shifted != hw->rx_len + hw->total_popped) {
        snprintf(err, err_sz,
                 "invConservation: pushed=%" PRIu64 " tx=%u shifted=%" PRIu64 " rx=%u popped=%" PRIu64,
                 hw->total_pushed, hw->tx_len, hw->total_shifted, hw->rx_len, hw->total_popped);
        return false;
    }

    uint_fast32_t tx_c = 0, rx_c = 0;
    vsf_spi_get_transferred_count(&f2r->use_as__vsf_spi_t, &tx_c, &rx_c);
    if (tx_c != ref->reported_tx || rx_c != ref->reported_rx) {
        snprintf(err, err_sz,
                 "invCountPreserved: get_transferred_count=(%u,%u) != ref=(%u,%u)",
                 (unsigned)tx_c, (unsigned)rx_c, ref->reported_tx, ref->reported_rx);
        return false;
    }
    if (ref->dup_tx_cpl_seen) {
        snprintf(err, err_sz, "invNoDupTxCpl: duplicate TX_CPL");
        return false;
    }
    if (ref->err_events != ref->expected_err_events) {
        snprintf(err, err_sz, "invIrqClean: RX_OVERFLOW_ERR events=%u != expected=%u",
                 ref->err_events, ref->expected_err_events);
        return false;
    }
    if (!ref->req_active && (hw->irq_en & VSF_SPI_IRQ_MASK_RX)) {
        snprintf(err, err_sz, "invIrqClean/invNoCancelResurrection: hw RX IRQ enabled while idle (irq_en=0x%x)",
                 (unsigned)hw->irq_en);
        return false;
    }
    bool tx_pending = ref->req_active && (ref->out_off < ref->out_cnt);
    if (!tx_pending && (hw->irq_en & VSF_SPI_IRQ_MASK_TX)) {
        snprintf(err, err_sz, "invIrqClean/invNoDupTxCpl: hw TX IRQ enabled after TX done/idle (irq_en=0x%x)",
                 (unsigned)hw->irq_en);
        return false;
    }
    if (ref->req_active) {
        if (!(hw->irq_en & VSF_SPI_IRQ_MASK_RX)) {
            snprintf(err, err_sz, "invStructural: hw RX IRQ disabled while req_active");
            return false;
        }
        if (tx_pending && !(hw->irq_en & VSF_SPI_IRQ_MASK_TX)) {
            snprintf(err, err_sz, "invStructural: hw TX IRQ disabled while out_off<out_cnt");
            return false;
        }
        if (ref->out_off + hw->stale_rx_pending != ref->in_off + hw->tx_len + hw->rx_len) {
            snprintf(err, err_sz, "invStructural: out_off=%u stale=%u != in_off=%u + tx=%u + rx=%u",
                     ref->out_off, hw->stale_rx_pending, ref->in_off, hw->tx_len, hw->rx_len);
            return false;
        }
        if (f2r->in.cnt != ref->in_cnt || f2r->in.offset != ref->in_off) {
            snprintf(err, err_sz, "invStructural: in=(%u/%u) != ref=(%u/%u)",
                     (unsigned)f2r->in.offset, (unsigned)f2r->in.cnt, ref->in_off, ref->in_cnt);
            return false;
        }
    } else {
        if (f2r->in.cnt != 0 || f2r->out.cnt != 0) {
            snprintf(err, err_sz, "invCancelRecoverable/invStructural: non-zero in.cnt=%u out.cnt=%u while idle",
                     (unsigned)f2r->in.cnt, (unsigned)f2r->out.cnt);
            return false;
        }
    }
    if (ref->hw_enabled && !ref->hw_inited) {
        snprintf(err, err_sz, "invRefinesSpi: enabled without inited");
        return false;
    }
    if (!ref->hw_enabled && ref->req_active) {
        snprintf(err, err_sz, "invRefinesSpi: active request while disabled");
        return false;
    }
    if (!ref->hw_inited) {
        if (f2r->irq_mask != 0 || f2r->in.cnt != 0 || f2r->out.cnt != 0 ||
            tx_c != 0 || rx_c != 0) {
            snprintf(err, err_sz,
                     "invStructural: stale fields after fini (irq=0x%x in=%u out=%u rep=(%u,%u))",
                     (unsigned)f2r->irq_mask, (unsigned)f2r->in.cnt, (unsigned)f2r->out.cnt,
                     (unsigned)tx_c, (unsigned)rx_c);
            return false;
        }
    }
    if (f2r->irq_mask != ref->user_irq_mask) {
        snprintf(err, err_sz, "invStructural: irq_mask=0x%x != ref=0x%x",
                 (unsigned)f2r->irq_mask, (unsigned)ref->user_irq_mask);
        return false;
    }
    return true;
}

static bool apply_sop(spi_harness_t *h, const sop_t *op, char *err, size_t err_sz)
{
    mock_spi_t *hw = &h->hw;
    vsf_spi_t *s = &h->f2r.use_as__vsf_spi_t;
    ref_spi_t *ref = &h->ref;

    hw->chunk_limit = op->chunk > 0 ? (uint32_t)op->chunk : hw->fifo_cap;

    switch (op->kind) {
    case SOP_INIT:
        if (!ref->hw_enabled) {
            vsf_spi_cfg_t cfg = { 0 };
            cfg.isr.handler_fn = user_spi_cb;
            cfg.isr.target_ptr = h;
            vsf_err_t r = vsf_spi_init(s, &cfg);
            if (r != VSF_ERR_NONE) {
                snprintf(err, err_sz, "INIT returned %d", (int)r);
                return false;
            }
            ref->hw_inited = true;
            ref->hw_enabled = false;
            ref->user_irq_mask = 0;
            ref->req_active = false;
            ref->in_cnt = ref->in_off = 0;
            ref->out_cnt = ref->out_off = 0;
            ref->reported_tx = ref->reported_rx = 0;
            ref->pending_cb_action = SCB_NONE;
            hw->total_pushed = hw->total_shifted = hw->total_popped = 0;
            ref->fini_init_hits++;
        }
        break;
    case SOP_FINI:
        if (ref->hw_inited && !ref->hw_enabled && !ref->req_active) {
            vsf_spi_fini(s);
            ref->hw_inited = false;
            ref->user_irq_mask = 0;
            ref->in_cnt = ref->in_off = 0;
            ref->out_cnt = ref->out_off = 0;
            ref->reported_tx = ref->reported_rx = 0;
            ref->pending_cb_action = SCB_NONE;
            hw->total_pushed = hw->total_shifted = hw->total_popped = 0;
        }
        break;
    case SOP_ENABLE:
        if (ref->hw_inited && !ref->hw_enabled) {
            vsf_spi_enable(s);
            ref->hw_enabled = true;
        }
        break;
    case SOP_DISABLE:
        if (ref->hw_enabled && !ref->req_active) {
            vsf_spi_disable(s);
            ref->hw_enabled = false;
        }
        break;
    case SOP_IRQ_EN_CPL:
        if (ref->hw_inited) {
            vsf_spi_irq_mask_t m = 0;
            if (op->a & 1u) m |= VSF_SPI_IRQ_MASK_CPL;
            if (op->a & 2u) m |= VSF_SPI_IRQ_MASK_TX_CPL;
            if (m == 0) m = VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL;
            vsf_spi_irq_enable(s, m);
            ref->user_irq_mask |= m;
        }
        break;
    case SOP_IRQ_DIS_CPL:
        if (ref->hw_inited) {
            vsf_spi_irq_mask_t m = 0;
            if (op->a & 1u) m |= VSF_SPI_IRQ_MASK_CPL;
            if (op->a & 2u) m |= VSF_SPI_IRQ_MASK_TX_CPL;
            if (m == 0) m = VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL;
            vsf_spi_irq_disable(s, m);
            ref->user_irq_mask &= ~m;
        }
        break;
    case SOP_IRQ_EN_ERR:
        if (ref->hw_inited) {
            vsf_spi_irq_enable(s, VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR);
            ref->user_irq_mask |= VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR;
        }
        break;
    case SOP_IRQ_DIS_ERR:
        if (ref->hw_inited) {
            vsf_spi_irq_disable(s, VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR);
            ref->user_irq_mask &= ~VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR;
        }
        break;
    case SOP_REQ_XFER:
        if (ref->hw_enabled && !ref->req_active) {
            uint32_t len = (op->a % MAX_REQ_LEN) + 1u;
            bool has_out = ((op->b & 1u) == 0);
            bool has_in = ((op->b & 2u) == 0);
            ref_begin_spi_xfer(ref, len, has_out, has_in, false);
            g_vsf_test_assert_count = 0;
            g_vsf_test_catch_assert = true;
            if (setjmp(g_vsf_test_assert_jmp) == 0) {
                vsf_spi_request_transfer(s, has_out ? ref->out_buf : NULL,
                                         has_in ? ref->in_buf : NULL, len);
            }
            g_vsf_test_catch_assert = false;
            if (g_vsf_test_assert_count > 0) {
                snprintf(err, err_sz, "invCancelRecoverable: request_transfer asserted (%s)",
                         g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "?");
                return false;
            }
        }
        break;
    case SOP_CANCEL:
        if (ref->hw_enabled && ref->req_active) {
            vsf_spi_cancel_transfer(s);
            ref->req_active = false;
            ref->out_cnt = ref->out_off;
            track_stale_rx_on_cancel(h);
        }
        break;
    case SOP_HW_SHIFT:
        if (ref->hw_enabled && hw->tx_len > 0 && hw->rx_len < hw->fifo_cap) {
            uint32_t max_n = hw->tx_len;
            uint32_t rx_free = hw->fifo_cap - hw->rx_len;
            if (max_n > rx_free) max_n = rx_free;
            uint32_t n = (op->a % max_n) + 1u;
            for (uint32_t i = 0; i < n; i++) {
                uint8_t b = hw->tx_fifo[0];
                memmove(hw->tx_fifo, hw->tx_fifo + 1, --hw->tx_len);
                hw->rx_fifo[hw->rx_len++] = (uint8_t)(b ^ 0xA5u);
                hw->total_shifted++;
            }
        }
        break;
    case SOP_ISR_TX:
        if (ref->hw_enabled && (hw->irq_en & VSF_SPI_IRQ_MASK_TX) && hw->tx_len < hw->fifo_cap) {
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_TX);
        }
        break;
    case SOP_ISR_RX:
        if (ref->hw_enabled && (hw->irq_en & VSF_SPI_IRQ_MASK_RX) && hw->rx_len > 0) {
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_RX);
        }
        break;
    case SOP_ISR_BOTH:
        if (ref->hw_enabled) {
            vsf_spi_irq_mask_t m = 0;
            if ((hw->irq_en & VSF_SPI_IRQ_MASK_RX) && hw->rx_len > 0) m |= VSF_SPI_IRQ_MASK_RX;
            if ((hw->irq_en & VSF_SPI_IRQ_MASK_TX) && hw->tx_len < hw->fifo_cap) m |= VSF_SPI_IRQ_MASK_TX;
            if (m != 0) {
                hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_spi_t, m);
            }
        }
        break;
    case SOP_ISR_ERR:
        if (ref->hw_enabled && (hw->irq_en & VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR)) {
            ref->expected_err_events++;
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR);
        }
        break;
    case SOP_STALE_ISR_RX:
        if (ref->hw_enabled && !ref->req_active) {
            ref->stale_isr_hits++;
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_RX);
        }
        break;
    case SOP_STALE_ISR_TX:
        if (ref->hw_enabled && (!ref->req_active || ref->out_off >= ref->out_cnt)) {
            ref->stale_isr_hits++;
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_TX);
        }
        break;
    case SOP_SET_CB_ACTION:
        ref->pending_cb_action = (scb_action_t)(op->a % SCB_COUNT);
        break;
    default:
        break;
    }

    return check_spi_invariants(h, err, err_sz);
}

static bool replay_spi_seq(uint32_t fifo_cap, const sop_t *ops, uint32_t n,
                           char *err, size_t err_sz, uint32_t *fail_idx)
{
    spi_harness_t h;
    spi_harness_reset(&h, fifo_cap);
    for (uint32_t i = 0; i < n; i++) {
        if (!apply_sop(&h, &ops[i], err, err_sz)) {
            if (fail_idx) *fail_idx = i;
            return false;
        }
    }
    return true;
}

static uint32_t minimize_spi_seq(uint32_t fifo_cap, sop_t *ops, uint32_t n, char *err, size_t err_sz)
{
    sop_t *tmp = (sop_t *)malloc(n * sizeof(sop_t));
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
            if (!replay_spi_seq(fifo_cap, tmp, new_len, dummy, sizeof(dummy), NULL)) {
                memcpy(ops, tmp, new_len * sizeof(sop_t));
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
    replay_spi_seq(fifo_cap, ops, len, err, err_sz, NULL);
    free(tmp);
    return len;
}

static void print_spi_seq(const sop_t *ops, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        fprintf(stderr, "  [%u] %s(a=%u, b=%u, chunk=%u)\n",
                i, sop_name(ops[i].kind), ops[i].a, ops[i].b, ops[i].chunk);
    }
}

static int run_directed_spi_tests(void)
{
    int fails = 0;
    char err[256];

    {
        sop_t seq[] = {
            { SOP_INIT, 0, 0, 4 },
            { SOP_ENABLE, 0, 0, 4 },
            { SOP_IRQ_EN_CPL, 3, 0, 4 },
            { SOP_REQ_XFER, 1, 0, 4 },
            { SOP_HW_SHIFT, 1, 0, 4 },
            { SOP_ISR_TX, 0, 0, 4 },
            { SOP_ISR_RX, 0, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_spi_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_dup_tx_cpl_and_count step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_dup_tx_cpl_and_count\n");
        }
    }

    {
        sop_t seq[] = {
            { SOP_INIT, 0, 0, 4 },
            { SOP_ENABLE, 0, 0, 4 },
            { SOP_IRQ_EN_CPL, 3, 0, 4 },
            { SOP_SET_CB_ACTION, SCB_TX_CANCEL, 0, 4 },
            { SOP_REQ_XFER, 1, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_spi_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_cancel_resurrect step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_cancel_resurrect\n");
        }
    }

    {
        sop_t seq[] = {
            { SOP_INIT, 0, 0, 4 },
            { SOP_ENABLE, 0, 0, 4 },
            { SOP_IRQ_EN_CPL, 3, 0, 4 },
            { SOP_REQ_XFER, 5, 0, 4 },
            { SOP_CANCEL, 0, 0, 4 },
            { SOP_STALE_ISR_RX, 0, 0, 4 },
            { SOP_STALE_ISR_TX, 0, 0, 4 },
            { SOP_REQ_XFER, 1, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_spi_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_cancel_reuse_and_stale step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_cancel_reuse_and_stale\n");
        }
    }

    {
        spi_harness_t h;
        spi_harness_reset(&h, 4u);
        vsf_spi_cfg_t cfg = { .isr = { user_spi_cb, &h } };
        vsf_spi_init(&h.f2r.use_as__vsf_spi_t, &cfg);
        vsf_spi_capability_t cap = vsf_spi_capability(&h.f2r.use_as__vsf_spi_t);
        vsf_spi_irq_mask_t req = VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL;
        if ((cap.irq_mask & req) != req) {
            fprintf(stderr, "FAIL dir_capability: irq_mask=0x%x missing 0x%x\n",
                    (unsigned)cap.irq_mask, (unsigned)req);
            fails++;
        } else {
            printf("PASS dir_capability\n");
        }
    }

    {
        sop_t seq[] = {
            { SOP_INIT, 0, 0, 4 },
            { SOP_ENABLE, 0, 0, 4 },
            { SOP_IRQ_EN_CPL, 3, 0, 4 },
            { SOP_REQ_XFER, 1, 0, 4 },
            { SOP_HW_SHIFT, 1, 0, 4 },
            { SOP_ISR_RX, 0, 0, 4 },
            { SOP_DISABLE, 0, 0, 4 },
            { SOP_FINI, 0, 0, 4 },
            { SOP_INIT, 0, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_spi_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_fini_reinit_clean step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_fini_reinit_clean\n");
        }
    }

    {
        sop_t seq[] = {
            { SOP_INIT, 0, 0, 4 },
            { SOP_ENABLE, 0, 0, 4 },
            { SOP_IRQ_EN_ERR, 0, 0, 4 },
            { SOP_ISR_ERR, 0, 0, 4 },
            { SOP_IRQ_DIS_ERR, 0, 0, 4 },
            { SOP_ISR_ERR, 0, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_spi_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_err_irq_passthrough step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_err_irq_passthrough\n");
        }
    }

    {
        spi_harness_t h;
        spi_harness_reset(&h, 4u);
        vsf_spi_cfg_t cfg = { .isr = { user_spi_cb, &h } };
        vsf_spi_init(&h.f2r.use_as__vsf_spi_t, &cfg);
        vsf_spi_irq_enable(&h.f2r.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_RX);
        g_vsf_test_assert_count = 0;
        g_vsf_test_catch_assert = true;
        if (setjmp(g_vsf_test_assert_jmp) == 0) {
            vsf_spi_irq_enable(&h.f2r.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL);
        }
        g_vsf_test_catch_assert = false;
        if (g_vsf_test_assert_count == 0) {
            fprintf(stderr, "FAIL dir_irq_mutual_excl: RX then CPL bypassed assert\n");
            fails++;
        } else {
            printf("PASS dir_irq_mutual_excl\n");
        }
    }

    {
        spi_harness_t h;
        spi_harness_reset(&h, 4u);
        vsf_spi_cfg_t cfg = { .isr = { user_spi_cb, &h } };
        vsf_spi_init(&h.f2r.use_as__vsf_spi_t, &cfg);
        h.hw.fail_next_init = true;
        vsf_spi_cfg_t bad = { .isr = { NULL, NULL } };
        vsf_err_t r = vsf_spi_init(&h.f2r.use_as__vsf_spi_t, &bad);
        if (r != VSF_ERR_FAIL || h.f2r.isr.handler_fn != user_spi_cb) {
            fprintf(stderr, "FAIL dir_init_rollback: err=%d isr_restored=%d\n",
                    (int)r, (int)(h.f2r.isr.handler_fn == user_spi_cb));
            fails++;
        } else {
            printf("PASS dir_init_rollback\n");
        }
    }

    {
        spi_harness_t h;
        spi_harness_reset(&h, 4u);
        vsf_spi_cfg_t cfg = { .isr = { user_spi_cb, &h } };
        vsf_spi_init(&h.f2r.use_as__vsf_spi_t, &cfg);
        vsf_spi_enable(&h.f2r.use_as__vsf_spi_t);
        vsf_spi_irq_enable(&h.f2r.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL);
        uint8_t out[6] = { 1, 2, 3, 4, 5, 6 }, in[6] = { 0 };
        vsf_spi_request_transfer(&h.f2r.use_as__vsf_spi_t, out, in, 6);
        vsf_spi_irq_disable(&h.f2r.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX);
        if ((h.hw.irq_en & (VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX)) != (VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX)) {
            fprintf(stderr, "FAIL dir_irq_disable_active: hw RX|TX IRQ disabled while transfer active (irq_en=0x%x)\n",
                    (unsigned)h.hw.irq_en);
            fails++;
        } else {
            printf("PASS dir_irq_disable_active\n");
        }
    }

    return fails;
}

static sop_t gen_sop(rng_t *rng, const ref_spi_t *ref, const mock_spi_t *hw)
{
    sop_t op = { 0 };
    op.chunk = (uint8_t)(rng_range(rng, hw->fifo_cap) + 1u);
    op.a = (uint8_t)rng_range(rng, 256u);
    op.b = (uint8_t)rng_range(rng, 256u);

    if (!ref->hw_inited) {
        op.kind = SOP_INIT;
        return op;
    }
    if (!ref->hw_enabled) {
        uint32_t r = rng_range(rng, 100u);
        if (r < 60u) op.kind = SOP_ENABLE;
        else if (r < 75u) op.kind = SOP_IRQ_EN_CPL;
        else if (r < 85u) op.kind = SOP_IRQ_EN_ERR;
        else if (r < 93u) op.kind = SOP_FINI;
        else op.kind = SOP_INIT;
        return op;
    }

    uint32_t r = rng_range(rng, 100u);
    if (r < 18u) op.kind = SOP_REQ_XFER;
    else if (r < 38u) op.kind = SOP_HW_SHIFT;
    else if (r < 52u) op.kind = SOP_ISR_RX;
    else if (r < 64u) op.kind = SOP_ISR_TX;
    else if (r < 72u) op.kind = SOP_ISR_BOTH;
    else if (r < 78u) op.kind = SOP_CANCEL;
    else if (r < 83u) op.kind = SOP_SET_CB_ACTION;
    else if (r < 87u) op.kind = SOP_IRQ_EN_CPL;
    else if (r < 90u) op.kind = SOP_IRQ_DIS_CPL;
    else if (r < 92u) op.kind = SOP_STALE_ISR_RX;
    else if (r < 94u) op.kind = SOP_STALE_ISR_TX;
    else if (r < 96u) op.kind = SOP_ISR_ERR;
    else if (r < 97u) op.kind = SOP_IRQ_EN_ERR;
    else if (r < 98u) op.kind = SOP_IRQ_DIS_ERR;
    else op.kind = SOP_DISABLE;
    return op;
}

static int run_random_spi_seed(uint64_t seed, uint32_t fifo_cap, uint32_t steps,
                               uint64_t *tot_tx_cpl, uint64_t *tot_cpl,
                               uint64_t *tot_cb_resub, uint64_t *tot_cb_cancel,
                               uint64_t *tot_stale, uint64_t *tot_fini_init)
{
    sop_t *trace = (sop_t *)malloc(steps * sizeof(sop_t));
    if (!trace) return 1;

    rng_t rng = { seed };
    spi_harness_t h;
    spi_harness_reset(&h, fifo_cap);

    char err[256] = { 0 };
    for (uint32_t i = 0; i < steps; i++) {
        trace[i] = gen_sop(&rng, &h.ref, &h.hw);
        if (!apply_sop(&h, &trace[i], err, sizeof(err))) {
            uint32_t orig_len = i + 1u;
            uint32_t min_len = minimize_spi_seq(fifo_cap, trace, orig_len, err, sizeof(err));
            fprintf(stderr,
                    "FAIL seed=0x%" PRIx64 " fifo_cap=%u step=%u minimized_len=%u: %s\n",
                    seed, fifo_cap, i, min_len, err);
            print_spi_seq(trace, min_len);
            free(trace);
            return 1;
        }
    }

    *tot_tx_cpl += h.ref.tx_cpl_events;
    *tot_cpl += h.ref.cpl_events;
    *tot_cb_resub += h.ref.cb_resubmit_hits;
    *tot_cb_cancel += h.ref.cb_cancel_hits;
    *tot_stale += h.ref.stale_isr_hits;
    *tot_fini_init += h.ref.fini_init_hits;
    free(trace);
    return 0;
}

int main(void)
{
    int fails = run_directed_spi_tests();

    static const struct {
        uint64_t seed;
        uint32_t fifo_cap;
        uint32_t steps;
    } runs[] = {
        { 0xF2B01111ULL,  2u, 30000u },
        { 0xF2B02222ULL,  4u, 30000u },
        { 0xF2B03333ULL,  8u, 30000u },
        { 0xF2B04444ULL, 16u, 30000u },
    };

    uint64_t total_steps = 0;
    uint64_t tot_tx_cpl = 0, tot_cpl = 0, tot_cb_resub = 0;
    uint64_t tot_cb_cancel = 0, tot_stale = 0, tot_fini_init = 0;

    for (size_t i = 0; i < sizeof(runs) / sizeof(runs[0]); i++) {
        if (run_random_spi_seed(runs[i].seed, runs[i].fifo_cap, runs[i].steps,
                                &tot_tx_cpl, &tot_cpl, &tot_cb_resub,
                                &tot_cb_cancel, &tot_stale, &tot_fini_init) != 0) {
            fails++;
        } else {
            total_steps += runs[i].steps;
        }
    }

    printf("SUMMARY fifo2req_spi_diff: fails=%d steps=%" PRIu64
           " tx_cpl=%" PRIu64 " cpl=%" PRIu64
           " cb_resub=%" PRIu64 " cb_cancel=%" PRIu64
           " stale_isr=%" PRIu64 " fini_init=%" PRIu64 "\n",
           fails, total_steps, tot_tx_cpl, tot_cpl,
           tot_cb_resub, tot_cb_cancel, tot_stale, tot_fini_init);
    return fails == 0 ? 0 : 1;
}
