#define __VSF_HAL_USE_FIFO2REQ_USART_CLASS_IMPLEMENT  ENABLED
#include "hal/driver/driver.h"
#include "hal/driver/common/usart/fifo2req_usart.h"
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
#define WIRE_Q_CAP          64u
#define MAX_TRACE_LEN       40000u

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
    UOP_INIT = 0,
    UOP_FINI,
    UOP_ENABLE,
    UOP_DISABLE,
    UOP_IRQ_EN_CPL,
    UOP_IRQ_DIS_CPL,
    UOP_IRQ_EN_ERR,
    UOP_IRQ_DIS_ERR,
    UOP_IRQ_EN_RAW_RX,
    UOP_IRQ_DIS_RAW_RX,
    UOP_REQ_RX,
    UOP_REQ_TX,
    UOP_CANCEL_RX,
    UOP_CANCEL_TX,
    UOP_WIRE_TX_DRAIN,
    UOP_WIRE_RX_ARRIVE,
    UOP_ISR_RX,
    UOP_ISR_TX,
    UOP_ISR_BOTH,
    UOP_ISR_ERR,
    UOP_STALE_ISR_RX,
    UOP_STALE_ISR_TX,
    UOP_SET_CB_ACTION,
    UOP_COUNT
} uop_kind_t;

typedef enum {
    UCB_NONE = 0,
    UCB_TX_RESUBMIT,
    UCB_TX_RESUBMIT_CANCEL,
    UCB_RX_RESUBMIT,
    UCB_RX_RESUBMIT_CANCEL,
    UCB_DIS_CPL,
    UCB_COUNT
} ucb_action_t;

typedef struct {
    uint8_t kind;
    uint8_t a;
    uint8_t b;
    uint8_t chunk;
} uop_t;

static const char *uop_name(uint8_t k)
{
    static const char *names[UOP_COUNT] = {
        "INIT", "FINI", "ENABLE", "DISABLE",
        "IRQ_EN_CPL", "IRQ_DIS_CPL", "IRQ_EN_ERR", "IRQ_DIS_ERR",
        "IRQ_EN_RAW_RX", "IRQ_DIS_RAW_RX",
        "REQ_RX", "REQ_TX", "CANCEL_RX", "CANCEL_TX",
        "WIRE_TX_DRAIN", "WIRE_RX_ARRIVE",
        "ISR_RX", "ISR_TX", "ISR_BOTH", "ISR_ERR",
        "STALE_ISR_RX", "STALE_ISR_TX", "SET_CB_ACTION"
    };
    return k < UOP_COUNT ? names[k] : "?";
}

typedef struct {
    uint8_t buf[WIRE_Q_CAP];
    uint32_t head;
    uint32_t tail;
    uint32_t len;
} byte_q_t;

static void bq_reset(byte_q_t *q)
{
    q->head = 0;
    q->tail = 0;
    q->len = 0;
}

static bool bq_push(byte_q_t *q, uint8_t v)
{
    if (q->len >= WIRE_Q_CAP) {
        return false;
    }
    q->buf[q->tail] = v;
    q->tail = (q->tail + 1u) % WIRE_Q_CAP;
    q->len++;
    return true;
}

static bool bq_pop(byte_q_t *q, uint8_t *out)
{
    if (q->len == 0) {
        return false;
    }
    *out = q->buf[q->head];
    q->head = (q->head + 1u) % WIRE_Q_CAP;
    q->len--;
    return true;
}

typedef struct usart_harness_t usart_harness_t;

typedef struct {
    vsf_usart_t use_as__vsf_usart_t;
    usart_harness_t *h;
    vsf_usart_cfg_t cfg;
    vsf_usart_irq_mask_t cap_mask;
    vsf_usart_irq_mask_t irq_en;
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
    uint64_t tx_submitted_bytes;
    uint64_t tx_wire_sent_bytes;
    uint64_t rx_wire_recvd_bytes;
    uint64_t rx_delivered_bytes;
    bool tx_write_outside_protect;
    bool rx_read_outside_protect;
} mock_usart_t;

typedef struct {
    bool hw_inited;
    bool hw_enabled;
    vsf_usart_irq_mask_t user_irq_mask;
    bool rx_active;
    uint32_t rx_max;
    uint32_t rx_cnt;
    bool tx_active;
    uint32_t tx_max;
    uint32_t tx_cnt;
    uint8_t tx_buf[MAX_REQ_LEN];
    uint8_t rx_buf[MAX_REQ_LEN];
    uint8_t rx_expected[MAX_REQ_LEN];
    uint32_t rx_expected_len;
    uint8_t cb_tx_buf[MAX_REQ_LEN];
    uint8_t cb_rx_buf[MAX_REQ_LEN];
    byte_q_t tx_wire_expected;
    byte_q_t rx_wire_expected;
    uint8_t next_tx_seq;
    uint8_t next_rx_seq;
    ucb_action_t pending_cb_action;
    uint32_t cb_depth;
    uint32_t tx_cpl_events;
    uint32_t rx_cpl_events;
    uint32_t raw_rx_events;
    uint32_t err_events;
    uint32_t expected_err_events;
    uint32_t cb_resubmit_hits;
    uint32_t cb_cancel_hits;
    uint32_t stale_isr_hits;
    uint32_t fini_init_hits;
    bool spurious_irq_seen;
    bool payload_mismatch;
    bool count_mismatch_in_cb;
    bool unexpected_cpl_while_idle;
    char fail_reason[256];
} ref_usart_t;

struct usart_harness_t {
    mock_usart_t hw;
    vsf_fifo2req_usart_t f2r;
    ref_usart_t ref;
};

static void record_err(ref_usart_t *ref, const char *msg)
{
    if (ref->fail_reason[0] == '\0') {
        snprintf(ref->fail_reason, sizeof(ref->fail_reason), "%s", msg);
    }
}

static vsf_err_t musart_init(vsf_usart_t *u, vsf_usart_cfg_t *cfg)
{
    mock_usart_t *m = (mock_usart_t *)u;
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
    m->init_cnt++;
    return VSF_ERR_NONE;
}

static void musart_fini(vsf_usart_t *u)
{
    mock_usart_t *m = (mock_usart_t *)u;
    m->inited = false;
    m->enabled = false;
    m->irq_en = 0;
    m->tx_len = 0;
    m->rx_len = 0;
    m->fini_cnt++;
}

static fsm_rt_t musart_enable(vsf_usart_t *u)
{
    mock_usart_t *m = (mock_usart_t *)u;
    m->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t musart_disable(vsf_usart_t *u)
{
    mock_usart_t *m = (mock_usart_t *)u;
    m->enabled = false;
    return fsm_rt_cpl;
}

static void musart_irq_enable(vsf_usart_t *u, vsf_usart_irq_mask_t mask)
{
    ((mock_usart_t *)u)->irq_en |= mask;
}

static void musart_irq_disable(vsf_usart_t *u, vsf_usart_irq_mask_t mask)
{
    ((mock_usart_t *)u)->irq_en &= ~mask;
}

static vsf_usart_status_t musart_status(vsf_usart_t *u)
{
    mock_usart_t *m = (mock_usart_t *)u;
    vsf_usart_status_t st = { 0 };
    st.is_tx_busy = (m->tx_len > 0);
    st.is_rx_busy = (m->rx_len > 0);
    st.is_busy = st.is_tx_busy || st.is_rx_busy;
    return st;
}

static vsf_usart_capability_t musart_cap(vsf_usart_t *u)
{
    mock_usart_t *m = (mock_usart_t *)u;
    vsf_usart_capability_t cap = { 0 };
    cap.irq_mask = m->cap_mask;
    return cap;
}

static uint_fast32_t musart_tx_write(vsf_usart_t *u, void *buf, uint_fast32_t cnt)
{
    mock_usart_t *m = (mock_usart_t *)u;
    ref_usart_t *ref = &m->h->ref;
    if (!g_vsf_test_irq_disabled) {
        m->tx_write_outside_protect = true;
    }
    uint32_t free_slots = m->fifo_cap - m->tx_len;
    uint32_t limit = m->chunk_limit;
    if (limit == 0 || limit > free_slots) {
        limit = free_slots;
    }
    uint32_t n = cnt < limit ? (uint32_t)cnt : limit;
    const uint8_t *src = (const uint8_t *)buf;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t b = src[i];
        m->tx_fifo[m->tx_len++] = b;
        m->tx_submitted_bytes++;
        if (ref->tx_active && ref->tx_cnt < ref->tx_max) {
            if (b != ref->tx_buf[ref->tx_cnt]) {
                ref->payload_mismatch = true;
                record_err(ref, "invConservation: TX byte mismatch in txfifo_write");
            }
            bq_push(&ref->tx_wire_expected, b);
            ref->tx_cnt++;
            if (ref->tx_cnt == ref->tx_max) {
                ref->tx_active = false;
            }
        } else {
            ref->payload_mismatch = true;
            record_err(ref, "invNoTornTxState: txfifo_write called while tx_active is false");
        }
    }
    return n;
}

static uint_fast32_t musart_rx_read(vsf_usart_t *u, void *buf, uint_fast32_t cnt)
{
    mock_usart_t *m = (mock_usart_t *)u;
    ref_usart_t *ref = &m->h->ref;
    if (!g_vsf_test_irq_disabled) {
        m->rx_read_outside_protect = true;
    }
    uint32_t limit = m->chunk_limit;
    if (limit == 0 || limit > m->rx_len) {
        limit = m->rx_len;
    }
    uint32_t n = cnt < limit ? (uint32_t)cnt : limit;
    uint8_t *dst = (uint8_t *)buf;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t b = m->rx_fifo[0];
        memmove(m->rx_fifo, m->rx_fifo + 1, --m->rx_len);
        dst[i] = b;
        m->rx_delivered_bytes++;
        uint8_t exp = 0;
        if (!bq_pop(&ref->rx_wire_expected, &exp) || exp != b) {
            ref->payload_mismatch = true;
            record_err(ref, "invConservation: RX wire byte mismatch");
        }
        if (ref->rx_active && ref->rx_cnt < ref->rx_max) {
            ref->rx_expected[ref->rx_cnt] = b;
            ref->rx_cnt++;
            if (ref->rx_cnt == ref->rx_max) {
                ref->rx_active = false;
            }
        } else {
            ref->payload_mismatch = true;
            record_err(ref, "invNoStaleTermination: rxfifo_read called while rx_active is false");
        }
    }
    return n;
}

static const vsf_usart_op_t s_mock_usart_op = {
    .init = musart_init,
    .fini = musart_fini,
    .enable = musart_enable,
    .disable = musart_disable,
    .irq_enable = musart_irq_enable,
    .irq_disable = musart_irq_disable,
    .status = musart_status,
    .capability = musart_cap,
    .rxfifo_read = musart_rx_read,
    .txfifo_write = musart_tx_write,
};

static void ref_begin_tx(ref_usart_t *ref, uint32_t len, bool use_cb_buf)
{
    uint8_t *buf = use_cb_buf ? ref->cb_tx_buf : ref->tx_buf;
    for (uint32_t i = 0; i < len; i++) {
        uint8_t b = ref->next_tx_seq++;
        buf[i] = b;
        ref->tx_buf[i] = b;
    }
    ref->tx_active = true;
    ref->tx_max = len;
    ref->tx_cnt = 0;
}

static void ref_begin_rx(ref_usart_t *ref, uint32_t len)
{
    memset(ref->rx_buf, 0xCC, sizeof(ref->rx_buf));
    memset(ref->rx_expected, 0xDD, sizeof(ref->rx_expected));
    ref->rx_active = true;
    ref->rx_max = len;
    ref->rx_cnt = 0;
    ref->rx_expected_len = len;
}

static void user_usart_cb(void *target, vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t mask)
{
    usart_harness_t *h = (usart_harness_t *)target;
    ref_usart_t *ref = &h->ref;
    if (usart_ptr != &h->f2r.use_as__vsf_usart_t) {
        record_err(ref, "invNoSpuriousIrq: callback usart_ptr mismatch");
        return;
    }
    if ((mask & ~ref->user_irq_mask) != 0) {
        ref->spurious_irq_seen = true;
        char buf[192];
        snprintf(buf, sizeof(buf),
                 "invNoSpuriousIrq: unmasked callback mask=0x%x user_irq_mask=0x%x",
                 (unsigned)mask, (unsigned)ref->user_irq_mask);
        record_err(ref, buf);
    }

    if (mask & VSF_USART_IRQ_MASK_TX_CPL) {
        ref->tx_cpl_events++;
        int_fast32_t c = vsf_usart_get_tx_count(usart_ptr);
        if (ref->tx_active || ref->tx_max == 0 || c != (int_fast32_t)ref->tx_max) {
            ref->count_mismatch_in_cb = true;
            char buf[192];
            snprintf(buf, sizeof(buf),
                     "invIrqAndCountClean: TX_CPL active=%d got_cnt=%d expected=%u",
                     (int)ref->tx_active, (int)c, (unsigned)ref->tx_max);
            record_err(ref, buf);
        }
        if (ref->cb_depth < 1 && ref->hw_enabled) {
            ucb_action_t act = ref->pending_cb_action;
            if (act == UCB_TX_RESUBMIT && !ref->tx_active) {
                ref->pending_cb_action = UCB_NONE;
                ref->cb_depth++;
                ref->cb_resubmit_hits++;
                uint32_t n = h->hw.fifo_cap + 2u;
                if (n > MAX_REQ_LEN) n = MAX_REQ_LEN;
                ref_begin_tx(ref, n, true);
                vsf_usart_request_tx(usart_ptr, ref->cb_tx_buf, n);
                ref->cb_depth--;
            } else if (act == UCB_TX_RESUBMIT_CANCEL && !ref->tx_active) {
                ref->pending_cb_action = UCB_NONE;
                ref->cb_depth++;
                ref->cb_cancel_hits++;
                uint32_t n = h->hw.fifo_cap + 2u;
                if (n > MAX_REQ_LEN) n = MAX_REQ_LEN;
                ref_begin_tx(ref, n, true);
                vsf_usart_request_tx(usart_ptr, ref->cb_tx_buf, n);
                vsf_usart_cancel_tx(usart_ptr);
                ref->tx_active = false;
                ref->tx_max = ref->tx_cnt;
                ref->cb_depth--;
            } else if (act == UCB_DIS_CPL) {
                ref->pending_cb_action = UCB_NONE;
                ref->user_irq_mask &= ~VSF_USART_IRQ_MASK_TX_CPL;
                vsf_usart_irq_disable(usart_ptr, VSF_USART_IRQ_MASK_TX_CPL);
            }
        }
    }

    if (mask & VSF_USART_IRQ_MASK_RX_CPL) {
        ref->rx_cpl_events++;
        int_fast32_t c = vsf_usart_get_rx_count(usart_ptr);
        if (ref->rx_active || ref->rx_max == 0 || c != (int_fast32_t)ref->rx_max) {
            ref->count_mismatch_in_cb = true;
            char buf[192];
            snprintf(buf, sizeof(buf),
                     "invIrqAndCountClean: RX_CPL active=%d got_cnt=%d expected=%u",
                     (int)ref->rx_active, (int)c, (unsigned)ref->rx_max);
            record_err(ref, buf);
        } else if (memcmp(ref->rx_buf, ref->rx_expected, ref->rx_max) != 0) {
            ref->payload_mismatch = true;
            record_err(ref, "invConservation: RX payload mismatch in RX_CPL callback");
        }
        if (ref->cb_depth < 1 && ref->hw_enabled) {
            ucb_action_t act = ref->pending_cb_action;
            if (act == UCB_RX_RESUBMIT && !ref->rx_active) {
                ref->pending_cb_action = UCB_NONE;
                ref->cb_depth++;
                ref->cb_resubmit_hits++;
                ref_begin_rx(ref, 3u);
                vsf_usart_request_rx(usart_ptr, ref->rx_buf, 3u);
                ref->cb_depth--;
            } else if (act == UCB_RX_RESUBMIT_CANCEL && !ref->rx_active) {
                ref->pending_cb_action = UCB_NONE;
                ref->cb_depth++;
                ref->cb_cancel_hits++;
                ref_begin_rx(ref, 3u);
                vsf_usart_request_rx(usart_ptr, ref->rx_buf, 3u);
                vsf_usart_cancel_rx(usart_ptr);
                ref->rx_active = false;
                ref->rx_max = ref->rx_cnt;
                ref->cb_depth--;
            } else if (act == UCB_DIS_CPL) {
                ref->pending_cb_action = UCB_NONE;
                ref->user_irq_mask &= ~VSF_USART_IRQ_MASK_RX_CPL;
                vsf_usart_irq_disable(usart_ptr, VSF_USART_IRQ_MASK_RX_CPL);
            }
        }
    }

    if (mask & VSF_USART_IRQ_MASK_RX) {
        ref->raw_rx_events++;
    }
    if (mask & VSF_USART_IRQ_MASK_RX_TIMEOUT) {
        ref->err_events++;
    }
}

static void harness_reset(usart_harness_t *h, uint32_t fifo_cap)
{
    memset(h, 0, sizeof(*h));
    h->hw.use_as__vsf_usart_t.op = &s_mock_usart_op;
    h->hw.h = h;
    h->hw.fifo_cap = fifo_cap;
    h->hw.chunk_limit = fifo_cap;
    h->hw.cap_mask = VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX | VSF_USART_IRQ_MASK_RX_TIMEOUT;
    h->f2r.use_as__vsf_usart_t.op = &vsf_fifo2req_usart_op;
    h->f2r.usart = &h->hw.use_as__vsf_usart_t;
    bq_reset(&h->ref.tx_wire_expected);
    bq_reset(&h->ref.rx_wire_expected);
}

static bool check_invariants(usart_harness_t *h, char *err, size_t err_sz)
{
    mock_usart_t *hw = &h->hw;
    vsf_fifo2req_usart_t *f2r = &h->f2r;
    ref_usart_t *ref = &h->ref;

    if (ref->fail_reason[0] != '\0') {
        snprintf(err, err_sz, "%s", ref->fail_reason);
        return false;
    }
    if (hw->tx_write_outside_protect || hw->rx_read_outside_protect) {
        snprintf(err, err_sz,
                 "invNoTornTxState: FIFO access outside vsf_protect (tx=%d rx=%d)",
                 (int)hw->tx_write_outside_protect, (int)hw->rx_read_outside_protect);
        return false;
    }
    if (hw->tx_len > hw->fifo_cap || hw->rx_len > hw->fifo_cap) {
        snprintf(err, err_sz, "invTypeOk: FIFO overflow tx=%u rx=%u cap=%u",
                 hw->tx_len, hw->rx_len, hw->fifo_cap);
        return false;
    }
    if (f2r->rx.count > f2r->rx.max_count || f2r->tx.count > f2r->tx.max_count) {
        snprintf(err, err_sz, "invTypeOk: count>max rx=%u/%u tx=%u/%u",
                 (unsigned)f2r->rx.count, (unsigned)f2r->rx.max_count,
                 (unsigned)f2r->tx.count, (unsigned)f2r->tx.max_count);
        return false;
    }
    if (hw->tx_submitted_bytes != hw->tx_len + hw->tx_wire_sent_bytes) {
        snprintf(err, err_sz, "invConservation: TX sub=%" PRIu64 " != fifo=%u + wire=%" PRIu64,
                 hw->tx_submitted_bytes, hw->tx_len, hw->tx_wire_sent_bytes);
        return false;
    }
    if (hw->rx_wire_recvd_bytes != hw->rx_len + hw->rx_delivered_bytes) {
        snprintf(err, err_sz, "invConservation: RX wire=%" PRIu64 " != fifo=%u + deliv=%" PRIu64,
                 hw->rx_wire_recvd_bytes, hw->rx_len, hw->rx_delivered_bytes);
        return false;
    }
    bool user_rx = (ref->user_irq_mask & VSF_USART_IRQ_MASK_RX) != 0;
    bool user_tx = (ref->user_irq_mask & VSF_USART_IRQ_MASK_TX) != 0;
    if (!ref->rx_active && !user_rx && (hw->irq_en & VSF_USART_IRQ_MASK_RX)) {
        snprintf(err, err_sz, "invIrqAndCountClean: hw RX IRQ left enabled while idle (irq_en=0x%x)",
                 (unsigned)hw->irq_en);
        return false;
    }
    if (!ref->tx_active && !user_tx && (hw->irq_en & VSF_USART_IRQ_MASK_TX)) {
        snprintf(err, err_sz, "invIrqAndCountClean/invNoCancelResurrection: hw TX IRQ left enabled while idle (irq_en=0x%x)",
                 (unsigned)hw->irq_en);
        return false;
    }
    if (ref->rx_active && !(hw->irq_en & VSF_USART_IRQ_MASK_RX)) {
        snprintf(err, err_sz, "invStructural: hw RX IRQ disabled while rx_active");
        return false;
    }
    if (ref->tx_active && !(hw->irq_en & VSF_USART_IRQ_MASK_TX)) {
        snprintf(err, err_sz, "invStructural: hw TX IRQ disabled while tx_active");
        return false;
    }
    if (vsf_usart_get_rx_count(&f2r->use_as__vsf_usart_t) != (int_fast32_t)ref->rx_cnt) {
        snprintf(err, err_sz, "invIrqAndCountClean: get_rx_count=%d != ref=%u",
                 (int)vsf_usart_get_rx_count(&f2r->use_as__vsf_usart_t), ref->rx_cnt);
        return false;
    }
    if (vsf_usart_get_tx_count(&f2r->use_as__vsf_usart_t) != (int_fast32_t)ref->tx_cnt) {
        snprintf(err, err_sz, "invIrqAndCountClean: get_tx_count=%d != ref=%u",
                 (int)vsf_usart_get_tx_count(&f2r->use_as__vsf_usart_t), ref->tx_cnt);
        return false;
    }
    if (ref->err_events != ref->expected_err_events) {
        snprintf(err, err_sz, "invNoSpuriousIrq: RX_TIMEOUT err_events=%u != expected=%u",
                 ref->err_events, ref->expected_err_events);
        return false;
    }
    if (ref->hw_enabled && !ref->hw_inited) {
        snprintf(err, err_sz, "invRefinesUsart: enabled without inited");
        return false;
    }
    if (!ref->hw_enabled && (ref->rx_active || ref->tx_active)) {
        snprintf(err, err_sz, "invRefinesUsart: active request while disabled");
        return false;
    }
    if (!ref->hw_inited) {
        if (f2r->irq_mask != 0 || f2r->rx.count != 0 || f2r->rx.max_count != 0 ||
            f2r->tx.count != 0 || f2r->tx.max_count != 0) {
            snprintf(err, err_sz,
                     "invStructural: stale fields after fini (irq=0x%x rx=%u/%u tx=%u/%u)",
                     (unsigned)f2r->irq_mask,
                     (unsigned)f2r->rx.count, (unsigned)f2r->rx.max_count,
                     (unsigned)f2r->tx.count, (unsigned)f2r->tx.max_count);
            return false;
        }
    }
#ifndef F2R_BEFORE_VERSION
    if (f2r->rx_active != ref->rx_active || f2r->tx_active != ref->tx_active) {
        snprintf(err, err_sz, "invStructural: active flag mismatch f2r=(%d,%d) ref=(%d,%d)",
                 (int)f2r->rx_active, (int)f2r->tx_active,
                 (int)ref->rx_active, (int)ref->tx_active);
        return false;
    }
#endif
    if (f2r->irq_mask != ref->user_irq_mask) {
        snprintf(err, err_sz, "invStructural: irq_mask=0x%x != ref=0x%x",
                 (unsigned)f2r->irq_mask, (unsigned)ref->user_irq_mask);
        return false;
    }
    return true;
}

static bool apply_uop(usart_harness_t *h, const uop_t *op, char *err, size_t err_sz)
{
    mock_usart_t *hw = &h->hw;
    vsf_usart_t *u = &h->f2r.use_as__vsf_usart_t;
    ref_usart_t *ref = &h->ref;

    hw->chunk_limit = op->chunk > 0 ? (uint32_t)op->chunk : hw->fifo_cap;

    switch (op->kind) {
    case UOP_INIT:
        if (!ref->hw_enabled) {
            vsf_usart_cfg_t cfg = { 0 };
            cfg.isr.handler_fn = user_usart_cb;
            cfg.isr.target_ptr = h;
            vsf_err_t r = vsf_usart_init(u, &cfg);
            if (r != VSF_ERR_NONE) {
                snprintf(err, err_sz, "INIT returned %d", (int)r);
                return false;
            }
            ref->hw_inited = true;
            ref->hw_enabled = false;
            ref->user_irq_mask = 0;
            ref->rx_active = false;
            ref->tx_active = false;
            ref->rx_max = ref->rx_cnt = 0;
            ref->tx_max = ref->tx_cnt = 0;
            ref->pending_cb_action = UCB_NONE;
            hw->tx_submitted_bytes = hw->tx_wire_sent_bytes = 0;
            hw->rx_wire_recvd_bytes = hw->rx_delivered_bytes = 0;
            bq_reset(&ref->tx_wire_expected);
            bq_reset(&ref->rx_wire_expected);
            ref->fini_init_hits++;
        }
        break;
    case UOP_FINI:
        if (ref->hw_inited && !ref->hw_enabled && !ref->rx_active && !ref->tx_active) {
            vsf_usart_fini(u);
            ref->hw_inited = false;
            ref->user_irq_mask = 0;
            ref->rx_max = ref->rx_cnt = 0;
            ref->tx_max = ref->tx_cnt = 0;
            ref->pending_cb_action = UCB_NONE;
            hw->tx_submitted_bytes = hw->tx_wire_sent_bytes = 0;
            hw->rx_wire_recvd_bytes = hw->rx_delivered_bytes = 0;
            bq_reset(&ref->tx_wire_expected);
            bq_reset(&ref->rx_wire_expected);
        }
        break;
    case UOP_ENABLE:
        if (ref->hw_inited && !ref->hw_enabled) {
            vsf_usart_enable(u);
            ref->hw_enabled = true;
        }
        break;
    case UOP_DISABLE:
        if (ref->hw_enabled && !ref->rx_active && !ref->tx_active) {
            vsf_usart_disable(u);
            ref->hw_enabled = false;
        }
        break;
    case UOP_IRQ_EN_CPL:
        if (ref->hw_inited && !(ref->user_irq_mask & (VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX))) {
            vsf_usart_irq_mask_t m = 0;
            if (op->a & 1u) m |= VSF_USART_IRQ_MASK_RX_CPL;
            if (op->a & 2u) m |= VSF_USART_IRQ_MASK_TX_CPL;
            if (m == 0) m = VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL;
            vsf_usart_irq_enable(u, m);
            ref->user_irq_mask |= m;
        }
        break;
    case UOP_IRQ_DIS_CPL:
        if (ref->hw_inited) {
            vsf_usart_irq_mask_t m = 0;
            if (op->a & 1u) m |= VSF_USART_IRQ_MASK_RX_CPL;
            if (op->a & 2u) m |= VSF_USART_IRQ_MASK_TX_CPL;
            if (m == 0) m = VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL;
            vsf_usart_irq_disable(u, m);
            ref->user_irq_mask &= ~m;
        }
        break;
    case UOP_IRQ_EN_ERR:
        if (ref->hw_inited) {
            vsf_usart_irq_enable(u, VSF_USART_IRQ_MASK_RX_TIMEOUT);
            ref->user_irq_mask |= VSF_USART_IRQ_MASK_RX_TIMEOUT;
        }
        break;
    case UOP_IRQ_DIS_ERR:
        if (ref->hw_inited) {
            vsf_usart_irq_disable(u, VSF_USART_IRQ_MASK_RX_TIMEOUT);
            ref->user_irq_mask &= ~VSF_USART_IRQ_MASK_RX_TIMEOUT;
        }
        break;
    case UOP_IRQ_EN_RAW_RX:
        if (ref->hw_inited && !ref->rx_active && !(ref->user_irq_mask & VSF_USART_IRQ_MASK_RX_CPL)) {
            vsf_usart_irq_enable(u, VSF_USART_IRQ_MASK_RX);
            ref->user_irq_mask |= VSF_USART_IRQ_MASK_RX;
        }
        break;
    case UOP_IRQ_DIS_RAW_RX:
        if (ref->hw_inited && !ref->rx_active) {
            vsf_usart_irq_disable(u, VSF_USART_IRQ_MASK_RX);
            ref->user_irq_mask &= ~VSF_USART_IRQ_MASK_RX;
        }
        break;
    case UOP_REQ_RX:
        if (ref->hw_enabled && !ref->rx_active && !(ref->user_irq_mask & VSF_USART_IRQ_MASK_RX)) {
            uint32_t len = (op->a % MAX_REQ_LEN) + 1u;
            ref_begin_rx(ref, len);
            vsf_usart_request_rx(u, ref->rx_buf, len);
        }
        break;
    case UOP_REQ_TX:
        if (ref->hw_enabled && !ref->tx_active && !(ref->user_irq_mask & VSF_USART_IRQ_MASK_TX) &&
            ref->tx_wire_expected.len + MAX_REQ_LEN < WIRE_Q_CAP) {
            uint32_t len = (op->a % MAX_REQ_LEN) + 1u;
            ref_begin_tx(ref, len, false);
            vsf_usart_request_tx(u, ref->tx_buf, len);
        }
        break;
    case UOP_CANCEL_RX:
        if (ref->hw_enabled && ref->rx_active) {
            vsf_usart_cancel_rx(u);
            ref->rx_active = false;
            ref->rx_max = ref->rx_cnt;
        }
        break;
    case UOP_CANCEL_TX:
        if (ref->hw_enabled && ref->tx_active) {
            vsf_usart_cancel_tx(u);
            ref->tx_active = false;
            ref->tx_max = ref->tx_cnt;
        }
        break;
    case UOP_WIRE_TX_DRAIN:
        if (ref->hw_enabled && hw->tx_len > 0) {
            uint32_t n = (op->a % hw->tx_len) + 1u;
            for (uint32_t i = 0; i < n; i++) {
                uint8_t b = hw->tx_fifo[0];
                memmove(hw->tx_fifo, hw->tx_fifo + 1, --hw->tx_len);
                hw->tx_wire_sent_bytes++;
                uint8_t exp = 0;
                if (!bq_pop(&ref->tx_wire_expected, &exp) || exp != b) {
                    ref->payload_mismatch = true;
                    record_err(ref, "invConservation: TX wire drained byte mismatch");
                }
            }
        }
        break;
    case UOP_WIRE_RX_ARRIVE:
        if (ref->hw_enabled && hw->rx_len < hw->fifo_cap &&
            ref->rx_wire_expected.len + hw->fifo_cap < WIRE_Q_CAP) {
            uint32_t space = hw->fifo_cap - hw->rx_len;
            uint32_t n = (op->a % space) + 1u;
            for (uint32_t i = 0; i < n; i++) {
                uint8_t b = ref->next_rx_seq++;
                hw->rx_fifo[hw->rx_len++] = b;
                hw->rx_wire_recvd_bytes++;
                bq_push(&ref->rx_wire_expected, b);
            }
        }
        break;
    case UOP_ISR_RX:
        if (ref->hw_enabled && (hw->irq_en & VSF_USART_IRQ_MASK_RX) && hw->rx_len > 0) {
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX);
        }
        break;
    case UOP_ISR_TX:
        if (ref->hw_enabled && (hw->irq_en & VSF_USART_IRQ_MASK_TX) && hw->tx_len < hw->fifo_cap) {
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_usart_t, VSF_USART_IRQ_MASK_TX);
        }
        break;
    case UOP_ISR_BOTH:
        if (ref->hw_enabled) {
            vsf_usart_irq_mask_t m = 0;
            if ((hw->irq_en & VSF_USART_IRQ_MASK_RX) && hw->rx_len > 0) m |= VSF_USART_IRQ_MASK_RX;
            if ((hw->irq_en & VSF_USART_IRQ_MASK_TX) && hw->tx_len < hw->fifo_cap) m |= VSF_USART_IRQ_MASK_TX;
            if (m != 0) {
                hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_usart_t, m);
            }
        }
        break;
    case UOP_ISR_ERR:
        if (ref->hw_enabled && (hw->irq_en & VSF_USART_IRQ_MASK_RX_TIMEOUT)) {
            ref->expected_err_events++;
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX_TIMEOUT);
        }
        break;
    case UOP_STALE_ISR_RX:
        if (ref->hw_enabled && !ref->rx_active && !(ref->user_irq_mask & VSF_USART_IRQ_MASK_RX)) {
            ref->stale_isr_hits++;
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX);
        }
        break;
    case UOP_STALE_ISR_TX:
        if (ref->hw_enabled && !ref->tx_active && !(ref->user_irq_mask & VSF_USART_IRQ_MASK_TX)) {
            ref->stale_isr_hits++;
            hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_usart_t, VSF_USART_IRQ_MASK_TX);
        }
        break;
    case UOP_SET_CB_ACTION:
        ref->pending_cb_action = (ucb_action_t)(op->a % UCB_COUNT);
        break;
    default:
        break;
    }

    return check_invariants(h, err, err_sz);
}

static bool replay_seq(uint32_t fifo_cap, const uop_t *ops, uint32_t n,
                       char *err, size_t err_sz, uint32_t *fail_idx)
{
    usart_harness_t h;
    harness_reset(&h, fifo_cap);
    for (uint32_t i = 0; i < n; i++) {
        if (!apply_uop(&h, &ops[i], err, err_sz)) {
            if (fail_idx) *fail_idx = i;
            return false;
        }
    }
    return true;
}

static uint32_t minimize_seq(uint32_t fifo_cap, uop_t *ops, uint32_t n, char *err, size_t err_sz)
{
    uop_t *tmp = (uop_t *)malloc(n * sizeof(uop_t));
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
            if (!replay_seq(fifo_cap, tmp, new_len, dummy, sizeof(dummy), NULL)) {
                memcpy(ops, tmp, new_len * sizeof(uop_t));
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
    replay_seq(fifo_cap, ops, len, err, err_sz, NULL);
    free(tmp);
    return len;
}

static void print_seq(const uop_t *ops, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        fprintf(stderr, "  [%u] %s(a=%u, b=%u, chunk=%u)\n",
                i, uop_name(ops[i].kind), ops[i].a, ops[i].b, ops[i].chunk);
    }
}

static int run_directed_tests(void)
{
    int fails = 0;
    char err[256];

    {
        usart_harness_t h;
        harness_reset(&h, 4u);
        uop_t seq[] = {
            { UOP_INIT, 0, 0, 4 },
            { UOP_ENABLE, 0, 0, 4 },
            { UOP_IRQ_EN_CPL, 3, 0, 4 },
            { UOP_SET_CB_ACTION, UCB_TX_RESUBMIT_CANCEL, 0, 4 },
            { UOP_REQ_TX, 1, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_cancel_resurrect step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_cancel_resurrect\n");
        }
    }

    {
        uop_t seq[] = {
            { UOP_INIT, 0, 0, 4 },
            { UOP_ENABLE, 0, 0, 4 },
            { UOP_REQ_TX, 1, 0, 4 },
            { UOP_REQ_RX, 1, 0, 4 },
            { UOP_WIRE_RX_ARRIVE, 0, 0, 4 },
            { UOP_ISR_RX, 0, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_spurious_irq step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_spurious_irq\n");
        }
    }

    {
        usart_harness_t h;
        harness_reset(&h, 4u);
        vsf_usart_cfg_t cfg = { .isr = { user_usart_cb, &h } };
        vsf_usart_init(&h.f2r.use_as__vsf_usart_t, &cfg);
        vsf_usart_enable(&h.f2r.use_as__vsf_usart_t);
        uint8_t dummy[2] = { 0 };
        g_vsf_test_assert_count = 0;
        g_vsf_test_catch_assert = true;
        if (setjmp(g_vsf_test_assert_jmp) == 0) {
            vsf_usart_request_rx(&h.f2r.use_as__vsf_usart_t, dummy, 0);
        }
        g_vsf_test_catch_assert = false;
        if (g_vsf_test_assert_count == 0) {
            fprintf(stderr, "FAIL dir_zero_rx_assert: request_rx(count=0) did not assert (invNoZeroRxStall)\n");
            fails++;
        } else {
            printf("PASS dir_zero_rx_assert\n");
        }
    }

    {
        usart_harness_t h;
        harness_reset(&h, 4u);
        vsf_usart_cfg_t cfg = { .isr = { user_usart_cb, &h } };
        vsf_usart_init(&h.f2r.use_as__vsf_usart_t, &cfg);
        h.hw.cap_mask = 0;
        vsf_usart_cfg_t bad = { .isr = { NULL, NULL } };
        vsf_err_t r = vsf_usart_init(&h.f2r.use_as__vsf_usart_t, &bad);
        if (r != VSF_ERR_NOT_SUPPORT || h.hw.fini_cnt != 1 || h.f2r.isr.handler_fn != user_usart_cb) {
            fprintf(stderr, "FAIL dir_init_rollback: err=%d fini_cnt=%d isr_restored=%d\n",
                    (int)r, h.hw.fini_cnt, (int)(h.f2r.isr.handler_fn == user_usart_cb));
            fails++;
        } else {
            printf("PASS dir_init_rollback\n");
        }
    }

    {
        uop_t seq[] = {
            { UOP_INIT, 0, 0, 4 },
            { UOP_ENABLE, 0, 0, 4 },
            { UOP_IRQ_EN_CPL, 3, 0, 4 },
            { UOP_REQ_RX, 3, 0, 4 },
            { UOP_WIRE_RX_ARRIVE, 0, 0, 4 },
            { UOP_ISR_RX, 0, 0, 4 },
            { UOP_CANCEL_RX, 0, 0, 4 },
            { UOP_STALE_ISR_RX, 0, 0, 4 },
            { UOP_REQ_TX, 5, 0, 4 },
            { UOP_CANCEL_TX, 0, 0, 4 },
            { UOP_STALE_ISR_TX, 0, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_stale_irq_after_cancel step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_stale_irq_after_cancel\n");
        }
    }

    {
        uop_t seq[] = {
            { UOP_INIT, 0, 0, 4 },
            { UOP_ENABLE, 0, 0, 4 },
            { UOP_IRQ_EN_CPL, 3, 0, 4 },
            { UOP_REQ_TX, 2, 0, 4 },
            { UOP_WIRE_TX_DRAIN, 2, 0, 4 },
            { UOP_DISABLE, 0, 0, 4 },
            { UOP_FINI, 0, 0, 4 },
            { UOP_INIT, 0, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_fini_reinit_clean step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_fini_reinit_clean\n");
        }
    }

    {
        uop_t seq[] = {
            { UOP_INIT, 0, 0, 4 },
            { UOP_ENABLE, 0, 0, 4 },
            { UOP_IRQ_EN_ERR, 0, 0, 4 },
            { UOP_ISR_ERR, 0, 0, 4 },
            { UOP_IRQ_DIS_ERR, 0, 0, 4 },
            { UOP_ISR_ERR, 0, 0, 4 },
        };
        uint32_t fi = 0;
        if (!replay_seq(4u, seq, (uint32_t)(sizeof(seq) / sizeof(seq[0])), err, sizeof(err), &fi)) {
            fprintf(stderr, "FAIL dir_err_irq_passthrough step=%u: %s\n", fi, err);
            fails++;
        } else {
            printf("PASS dir_err_irq_passthrough\n");
        }
    }

    {
        usart_harness_t h;
        harness_reset(&h, 4u);
        vsf_usart_cfg_t cfg = { .isr = { user_usart_cb, &h } };
        vsf_usart_init(&h.f2r.use_as__vsf_usart_t, &cfg);
        vsf_usart_enable(&h.f2r.use_as__vsf_usart_t);
        vsf_usart_irq_enable(&h.f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX);
        g_vsf_test_assert_count = 0;
        g_vsf_test_catch_assert = true;
        if (setjmp(g_vsf_test_assert_jmp) == 0) {
            vsf_usart_irq_enable(&h.f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX_CPL);
        }
        g_vsf_test_catch_assert = false;
        if (g_vsf_test_assert_count == 0) {
            fprintf(stderr, "FAIL dir_irq_mutual_excl: RX then RX_CPL bypassed assert\n");
            fails++;
        } else {
            printf("PASS dir_irq_mutual_excl\n");
        }
    }

    {
        usart_harness_t h;
        harness_reset(&h, 4u);
        vsf_usart_cfg_t cfg = { .isr = { user_usart_cb, &h } };
        vsf_usart_init(&h.f2r.use_as__vsf_usart_t, &cfg);
        vsf_usart_enable(&h.f2r.use_as__vsf_usart_t);
        vsf_usart_irq_enable(&h.f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX_CPL);
        uint8_t rx[2] = { 0 };
        vsf_usart_request_rx(&h.f2r.use_as__vsf_usart_t, rx, 2);
        vsf_usart_irq_disable(&h.f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_RX);
        if ((h.hw.irq_en & VSF_USART_IRQ_MASK_RX) == 0) {
            fprintf(stderr, "FAIL dir_irq_disable_active: hw RX IRQ disabled while request_rx active (irq_en=0x%x)\n",
                    (unsigned)h.hw.irq_en);
            fails++;
        } else {
            printf("PASS dir_irq_disable_active\n");
        }
    }

    return fails;
}

static uop_t gen_uop(rng_t *rng, const ref_usart_t *ref, const mock_usart_t *hw)
{
    uop_t op = { 0 };
    op.chunk = (uint8_t)(rng_range(rng, hw->fifo_cap) + 1u);
    op.a = (uint8_t)rng_range(rng, 256u);
    op.b = (uint8_t)rng_range(rng, 256u);

    if (!ref->hw_inited) {
        op.kind = UOP_INIT;
        return op;
    }
    if (!ref->hw_enabled) {
        uint32_t r = rng_range(rng, 100u);
        if (r < 60u) op.kind = UOP_ENABLE;
        else if (r < 75u) op.kind = UOP_IRQ_EN_CPL;
        else if (r < 85u) op.kind = UOP_IRQ_EN_ERR;
        else if (r < 92u) op.kind = UOP_FINI;
        else op.kind = UOP_INIT;
        return op;
    }

    uint32_t r = rng_range(rng, 100u);
    if (r < 12u) op.kind = UOP_REQ_TX;
    else if (r < 24u) op.kind = UOP_REQ_RX;
    else if (r < 36u) op.kind = UOP_WIRE_TX_DRAIN;
    else if (r < 48u) op.kind = UOP_WIRE_RX_ARRIVE;
    else if (r < 57u) op.kind = UOP_ISR_TX;
    else if (r < 66u) op.kind = UOP_ISR_RX;
    else if (r < 72u) op.kind = UOP_ISR_BOTH;
    else if (r < 76u) op.kind = UOP_CANCEL_TX;
    else if (r < 80u) op.kind = UOP_CANCEL_RX;
    else if (r < 84u) op.kind = UOP_SET_CB_ACTION;
    else if (r < 87u) op.kind = UOP_IRQ_EN_CPL;
    else if (r < 90u) op.kind = UOP_IRQ_DIS_CPL;
    else if (r < 92u) op.kind = UOP_STALE_ISR_RX;
    else if (r < 94u) op.kind = UOP_STALE_ISR_TX;
    else if (r < 96u) op.kind = UOP_ISR_ERR;
    else if (r < 97u) op.kind = UOP_IRQ_EN_ERR;
    else if (r < 98u) op.kind = UOP_IRQ_DIS_ERR;
    else if (r < 99u) op.kind = (rng_range(rng, 2u) ? UOP_IRQ_EN_RAW_RX : UOP_IRQ_DIS_RAW_RX);
    else op.kind = UOP_DISABLE;
    return op;
}

static int run_random_seed(uint64_t seed, uint32_t fifo_cap, uint32_t steps,
                           uint64_t *tot_tx_cpl, uint64_t *tot_rx_cpl,
                           uint64_t *tot_cb_resub, uint64_t *tot_cb_cancel,
                           uint64_t *tot_stale, uint64_t *tot_fini_init)
{
    uop_t *trace = (uop_t *)malloc(steps * sizeof(uop_t));
    if (!trace) return 1;

    rng_t rng = { seed };
    usart_harness_t h;
    harness_reset(&h, fifo_cap);

    char err[256] = { 0 };
    for (uint32_t i = 0; i < steps; i++) {
        trace[i] = gen_uop(&rng, &h.ref, &h.hw);
        if (!apply_uop(&h, &trace[i], err, sizeof(err))) {
            uint32_t orig_len = i + 1u;
            uint32_t min_len = minimize_seq(fifo_cap, trace, orig_len, err, sizeof(err));
            fprintf(stderr,
                    "FAIL seed=0x%" PRIx64 " fifo_cap=%u step=%u minimized_len=%u: %s\n",
                    seed, fifo_cap, i, min_len, err);
            print_seq(trace, min_len);
            free(trace);
            return 1;
        }
    }

    *tot_tx_cpl += h.ref.tx_cpl_events;
    *tot_rx_cpl += h.ref.rx_cpl_events;
    *tot_cb_resub += h.ref.cb_resubmit_hits;
    *tot_cb_cancel += h.ref.cb_cancel_hits;
    *tot_stale += h.ref.stale_isr_hits;
    *tot_fini_init += h.ref.fini_init_hits;
    free(trace);
    return 0;
}

int main(void)
{
    int fails = run_directed_tests();

    static const struct {
        uint64_t seed;
        uint32_t fifo_cap;
        uint32_t steps;
    } runs[] = {
        { 0xF2A01111ULL,  2u, 30000u },
        { 0xF2A02222ULL,  4u, 30000u },
        { 0xF2A03333ULL,  8u, 30000u },
        { 0xF2A04444ULL, 16u, 30000u },
    };

    uint64_t total_steps = 0;
    uint64_t tot_tx_cpl = 0, tot_rx_cpl = 0, tot_cb_resub = 0;
    uint64_t tot_cb_cancel = 0, tot_stale = 0, tot_fini_init = 0;

    for (size_t i = 0; i < sizeof(runs) / sizeof(runs[0]); i++) {
        if (run_random_seed(runs[i].seed, runs[i].fifo_cap, runs[i].steps,
                            &tot_tx_cpl, &tot_rx_cpl, &tot_cb_resub,
                            &tot_cb_cancel, &tot_stale, &tot_fini_init) != 0) {
            fails++;
        } else {
            total_steps += runs[i].steps;
        }
    }

    printf("SUMMARY fifo2req_usart_diff: fails=%d steps=%" PRIu64
           " tx_cpl=%" PRIu64 " rx_cpl=%" PRIu64
           " cb_resub=%" PRIu64 " cb_cancel=%" PRIu64
           " stale_isr=%" PRIu64 " fini_init=%" PRIu64 "\n",
           fails, total_steps, tot_tx_cpl, tot_rx_cpl,
           tot_cb_resub, tot_cb_cancel, tot_stale, tot_fini_init);
    return fails == 0 ? 0 : 1;
}
