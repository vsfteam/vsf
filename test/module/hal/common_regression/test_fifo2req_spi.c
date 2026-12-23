#include "hal/driver/driver.h"
#include "hal/driver/common/spi/fifo2req_spi.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct mock_spi_t {
    vsf_spi_t use_as__vsf_spi_t;
    vsf_spi_cfg_t cfg;
    vsf_spi_irq_mask_t irq_en;
    bool fail_next_init;
    uint8_t tx_fifo[8];
    uint32_t tx_len;
    uint8_t rx_fifo[8];
    uint32_t rx_len;
} mock_spi_t;

static vsf_err_t mspi_init(vsf_spi_t *s, vsf_spi_cfg_t *cfg)
{
    mock_spi_t *m = (mock_spi_t *)s;
    if (m->fail_next_init) {
        m->fail_next_init = false;
        return VSF_ERR_FAIL;
    }
    m->cfg = *cfg;
    m->irq_en = 0;
    m->tx_len = 0;
    m->rx_len = 0;
    return VSF_ERR_NONE;
}
static void mspi_fini(vsf_spi_t *s)
{
    mock_spi_t *m = (mock_spi_t *)s;
    m->irq_en = 0;
    m->tx_len = 0;
    m->rx_len = 0;
}
static vsf_err_t mspi_get_cfg(vsf_spi_t *s, vsf_spi_cfg_t *cfg)
{
    *cfg = ((mock_spi_t *)s)->cfg;
    return VSF_ERR_NONE;
}
static fsm_rt_t mspi_enable(vsf_spi_t *s) { (void)s; return fsm_rt_cpl; }
static fsm_rt_t mspi_disable(vsf_spi_t *s) { (void)s; return fsm_rt_cpl; }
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
    vsf_spi_status_t st = { 0 };
    st.is_busy = (((mock_spi_t *)s)->tx_len > 0);
    return st;
}
static vsf_spi_capability_t mspi_capability(vsf_spi_t *s)
{
    (void)s;
    vsf_spi_capability_t cap = { 0 };
    cap.irq_mask = VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX;
    return cap;
}
static void mspi_fifo_transfer(vsf_spi_t *s, void *out_buf, uint_fast32_t *out_off,
                               void *in_buf, uint_fast32_t *in_off, uint_fast32_t cnt)
{
    mock_spi_t *m = (mock_spi_t *)s;
    if (out_off != NULL) {
        while (*out_off < cnt && m->tx_len < 4) {
            uint8_t b = out_buf ? ((uint8_t *)out_buf)[*out_off] : 0xFF;
            m->tx_fifo[m->tx_len++] = b;
            (*out_off)++;
        }
    }
    if (in_off != NULL) {
        while (*in_off < cnt && m->rx_len > 0) {
            uint8_t b = m->rx_fifo[0];
            memmove(m->rx_fifo, m->rx_fifo + 1, --m->rx_len);
            if (in_buf) {
                ((uint8_t *)in_buf)[*in_off] = b;
            }
            (*in_off)++;
        }
    }
}
static void mspi_hw_shift_all(mock_spi_t *m)
{
    while (m->tx_len > 0 && m->rx_len < 8) {
        uint8_t b = m->tx_fifo[0];
        memmove(m->tx_fifo, m->tx_fifo + 1, --m->tx_len);
        m->rx_fifo[m->rx_len++] = (uint8_t)(b ^ 0xFF);
    }
}
static void mspi_fire_irq(mock_spi_t *m, vsf_spi_irq_mask_t mask)
{
    vsf_spi_irq_mask_t active = m->irq_en & mask;
    if (active && m->cfg.isr.handler_fn) {
        m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, (vsf_spi_t *)m, active);
    }
}

static const vsf_spi_op_t s_mock_spi_op = {
    .init = mspi_init,
    .fini = mspi_fini,
    .get_configuration = mspi_get_cfg,
    .enable = mspi_enable,
    .disable = mspi_disable,
    .irq_enable = mspi_irq_enable,
    .irq_disable = mspi_irq_disable,
    .status = mspi_status,
    .capability = mspi_capability,
    .fifo_transfer = mspi_fifo_transfer,
};

typedef struct {
    int tx_cpl_cnt;
    int cpl_cnt;
    int err_cnt;
    uint_fast32_t cb_tx_cnt;
    uint_fast32_t cb_rx_cnt;
    bool cancel_in_tx_cpl;
} cb_ctx_t;

static void user_spi_cb(void *target, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t mask)
{
    cb_ctx_t *ctx = (cb_ctx_t *)target;
    uint_fast32_t tx_c = 0, rx_c = 0;
    vsf_spi_get_transferred_count(spi_ptr, &tx_c, &rx_c);
    if (mask & VSF_SPI_IRQ_MASK_TX_CPL) {
        ctx->tx_cpl_cnt++;
        ctx->cb_tx_cnt = tx_c;
        if (ctx->cancel_in_tx_cpl) {
            vsf_spi_cancel_transfer(spi_ptr);
        }
    }
    if (mask & VSF_SPI_IRQ_MASK_CPL) {
        ctx->cpl_cnt++;
        ctx->cb_rx_cnt = rx_c;
    }
    if (mask & VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR) {
        ctx->err_cnt++;
    }
}

static void setup_f2r(mock_spi_t *hw, vsf_fifo2req_spi_t *f2r, cb_ctx_t *ctx)
{
    memset(hw, 0, sizeof(*hw));
    hw->use_as__vsf_spi_t.op = &s_mock_spi_op;
    memset(f2r, 0, sizeof(*f2r));
    f2r->use_as__vsf_spi_t.op = &vsf_fifo2req_spi_op;
    f2r->spi = &hw->use_as__vsf_spi_t;
    memset(ctx, 0, sizeof(*ctx));

    vsf_spi_cfg_t cfg = { 0 };
    cfg.isr.handler_fn = user_spi_cb;
    cfg.isr.target_ptr = ctx;
    vsf_spi_init(&f2r->use_as__vsf_spi_t, &cfg);
    vsf_spi_enable(&f2r->use_as__vsf_spi_t);
    vsf_spi_irq_enable(&f2r->use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL);
}

static int test_dup_tx_cpl(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    uint8_t out[2] = { 0x11, 0x22 }, in[2] = { 0 };
    vsf_spi_request_transfer(&f2r.use_as__vsf_spi_t, out, in, 2);
    mspi_hw_shift_all(&hw);
    mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_TX);
    mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_RX);

    if (ctx.tx_cpl_cnt != 1 || ctx.cpl_cnt != 1) {
        fprintf(stderr, "FAIL fifo2req_spi_dup_tx_cpl: tx_cpl=%d cpl=%d (expected 1, 1)\n",
                ctx.tx_cpl_cnt, ctx.cpl_cnt);
        return 1;
    }
    printf("PASS fifo2req_spi_dup_tx_cpl\n");
    return 0;
}

static int test_cancel_resurrect(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);
    ctx.cancel_in_tx_cpl = true;

    uint8_t out[2] = { 0x11, 0x22 }, in[2] = { 0 };
    vsf_spi_request_transfer(&f2r.use_as__vsf_spi_t, out, in, 2);

    if (hw.irq_en & (VSF_SPI_IRQ_MASK_RX | VSF_SPI_IRQ_MASK_TX)) {
        fprintf(stderr, "FAIL fifo2req_spi_cancel_resurrect: hw.irq_en=0x%x after cancel in callback\n",
                (unsigned)hw.irq_en);
        return 1;
    }
    printf("PASS fifo2req_spi_cancel_resurrect\n");
    return 0;
}

static int test_count_preserved(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    uint8_t out[2] = { 0x11, 0x22 }, in[2] = { 0 };
    vsf_spi_request_transfer(&f2r.use_as__vsf_spi_t, out, in, 2);
    mspi_hw_shift_all(&hw);
    mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_RX);

    uint_fast32_t post_tx = 0, post_rx = 0;
    vsf_spi_get_transferred_count(&f2r.use_as__vsf_spi_t, &post_tx, &post_rx);
    if (ctx.cb_tx_cnt != 2 || ctx.cb_rx_cnt != 2 || post_tx != 2 || post_rx != 2) {
        fprintf(stderr, "FAIL fifo2req_spi_count_preserved: cb_tx=%u cb_rx=%u post_tx=%u post_rx=%u (expected all 2)\n",
                (unsigned)ctx.cb_tx_cnt, (unsigned)ctx.cb_rx_cnt, (unsigned)post_tx, (unsigned)post_rx);
        return 1;
    }
    printf("PASS fifo2req_spi_count_preserved\n");
    return 0;
}

static int test_cancel_reuse(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    uint8_t out[6] = { 1, 2, 3, 4, 5, 6 }, in[6] = { 0 };
    vsf_spi_request_transfer(&f2r.use_as__vsf_spi_t, out, in, 6);
    vsf_spi_cancel_transfer(&f2r.use_as__vsf_spi_t);

    g_vsf_test_assert_count = 0;
    g_vsf_test_catch_assert = true;
    vsf_err_t err = VSF_ERR_FAIL;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        err = vsf_spi_request_transfer(&f2r.use_as__vsf_spi_t, out, in, 2);
    }
    g_vsf_test_catch_assert = false;

    if (g_vsf_test_assert_count != 0 || err != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL fifo2req_spi_cancel_reuse: asserts=%d expr=%s err=%d\n",
                g_vsf_test_assert_count,
                g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "(none)",
                (int)err);
        return 1;
    }
    printf("PASS fifo2req_spi_cancel_reuse\n");
    return 0;
}

static int test_capability(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    vsf_spi_capability_t cap = vsf_spi_capability(&f2r.use_as__vsf_spi_t);
    vsf_spi_irq_mask_t req_bits = VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL;
    if ((cap.irq_mask & req_bits) != req_bits) {
        fprintf(stderr, "FAIL fifo2req_spi_capability: irq_mask=0x%x missing CPL|TX_CPL (0x%x)\n",
                (unsigned)cap.irq_mask, (unsigned)req_bits);
        return 1;
    }
    printf("PASS fifo2req_spi_capability\n");
    return 0;
}

static int test_fini_reinit_clean(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    uint8_t out[2] = { 0x11, 0x22 }, in[2] = { 0 };
    vsf_spi_request_transfer(&f2r.use_as__vsf_spi_t, out, in, 2);
    mspi_hw_shift_all(&hw);
    mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_RX);

    vsf_spi_disable(&f2r.use_as__vsf_spi_t);
    vsf_spi_fini(&f2r.use_as__vsf_spi_t);

    vsf_spi_cfg_t cfg = { .isr = { user_spi_cb, &ctx } };
    vsf_spi_init(&f2r.use_as__vsf_spi_t, &cfg);
    vsf_spi_enable(&f2r.use_as__vsf_spi_t);

    uint_fast32_t tx_c = 99, rx_c = 99;
    vsf_spi_get_transferred_count(&f2r.use_as__vsf_spi_t, &tx_c, &rx_c);

    ctx.tx_cpl_cnt = 0;
    ctx.cpl_cnt = 0;
    vsf_spi_request_transfer(&f2r.use_as__vsf_spi_t, out, in, 2);
    mspi_hw_shift_all(&hw);
    mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_RX);

    if (tx_c != 0 || rx_c != 0 || ctx.tx_cpl_cnt != 0 || ctx.cpl_cnt != 0) {
        fprintf(stderr, "FAIL fifo2req_spi_fini_reinit_clean: post_init=(%u,%u) unmasked_cb=(tx=%d,cpl=%d)\n",
                (unsigned)tx_c, (unsigned)rx_c, ctx.tx_cpl_cnt, ctx.cpl_cnt);
        return 1;
    }
    printf("PASS fifo2req_spi_fini_reinit_clean\n");
    return 0;
}

static int test_err_irq_passthrough(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    vsf_spi_irq_enable(&f2r.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR);
    mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR);
    if (ctx.err_cnt != 1) {
        fprintf(stderr, "FAIL fifo2req_spi_err_irq_passthrough: err_cnt=%d (expected 1)\n", ctx.err_cnt);
        return 1;
    }
    printf("PASS fifo2req_spi_err_irq_passthrough\n");
    return 0;
}

static int test_irq_mutual_excl(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_spi_t.op = &s_mock_spi_op;
    memset(&f2r, 0, sizeof(f2r));
    f2r.use_as__vsf_spi_t.op = &vsf_fifo2req_spi_op;
    f2r.spi = &hw.use_as__vsf_spi_t;
    memset(&ctx, 0, sizeof(ctx));

    vsf_spi_cfg_t cfg = { .isr = { user_spi_cb, &ctx } };
    vsf_spi_init(&f2r.use_as__vsf_spi_t, &cfg);
    vsf_spi_irq_enable(&f2r.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_RX);

    g_vsf_test_assert_count = 0;
    g_vsf_test_catch_assert = true;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_spi_irq_enable(&f2r.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL);
    }
    g_vsf_test_catch_assert = false;

    if (g_vsf_test_assert_count == 0) {
        fprintf(stderr, "FAIL fifo2req_spi_irq_mutual_excl: RX then CPL bypassed mutual-exclusion assert\n");
        return 1;
    }
    printf("PASS fifo2req_spi_irq_mutual_excl\n");
    return 0;
}

static int test_init_rollback(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    hw.fail_next_init = true;
    vsf_spi_cfg_t bad = { .isr = { NULL, NULL } };
    vsf_err_t err = vsf_spi_init(&f2r.use_as__vsf_spi_t, &bad);
    vsf_spi_cfg_t got = { 0 };
    vsf_spi_get_configuration(&f2r.use_as__vsf_spi_t, &got);
    if (err != VSF_ERR_FAIL || got.isr.handler_fn != user_spi_cb) {
        fprintf(stderr, "FAIL fifo2req_spi_init_rollback: err=%d isr_restored=%d\n",
                (int)err, (int)(got.isr.handler_fn == user_spi_cb));
        return 1;
    }
    printf("PASS fifo2req_spi_init_rollback\n");
    return 0;
}

static int test_cancel_idle_idempotent(void)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    vsf_err_t e1 = vsf_spi_cancel_transfer(&f2r.use_as__vsf_spi_t);
    vsf_err_t e2 = vsf_spi_cancel_transfer(&f2r.use_as__vsf_spi_t);
    if (e1 != VSF_ERR_NONE || e2 != VSF_ERR_NONE || ctx.tx_cpl_cnt != 0 || ctx.cpl_cnt != 0) {
        fprintf(stderr, "FAIL fifo2req_spi_cancel_idle_idempotent: e1=%d e2=%d tx=%d cpl=%d\n",
                (int)e1, (int)e2, ctx.tx_cpl_cnt, ctx.cpl_cnt);
        return 1;
    }
    printf("PASS fifo2req_spi_cancel_idle_idempotent\n");
    return 0;
}

static int test_cancel_isolate(bool pending_rx)
{
    mock_spi_t hw;
    vsf_fifo2req_spi_t f2r;
    cb_ctx_t ctx;
    setup_f2r(&hw, &f2r, &ctx);

    vsf_spi_t *spi = &f2r.use_as__vsf_spi_t;
    uint8_t tx_a = 0x11, rx_a = 0, tx_b = 0xA5, rx_b = 0;
    if (vsf_spi_request_transfer(spi, &tx_a, &rx_a, 1) != VSF_ERR_NONE) {
        return 1;
    }
    if (pending_rx) {
        mspi_hw_shift_all(&hw);
    }
    if (vsf_spi_cancel_transfer(spi) != VSF_ERR_NONE) {
        return 1;
    }
    int cpl_before = ctx.cpl_cnt;
    if (vsf_spi_request_transfer(spi, &tx_b, &rx_b, 1) != VSF_ERR_NONE) {
        return 1;
    }
    mspi_hw_shift_all(&hw);
    mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_RX);
    if (ctx.cpl_cnt != cpl_before + 1 || rx_b != 0x5A) {
        fprintf(stderr, "FAIL fifo2req_spi_cancel_isolate_%s: rx_b=0x%02X cpl=%d\n",
                pending_rx ? "rx" : "tx", (unsigned)rx_b, ctx.cpl_cnt - cpl_before);
        return 1;
    }
    printf("PASS fifo2req_spi_cancel_isolate_%s\n", pending_rx ? "rx" : "tx");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_dup_tx_cpl() | test_cancel_resurrect() | test_count_preserved() |
               test_cancel_reuse() | test_capability() | test_fini_reinit_clean() |
               test_err_irq_passthrough() | test_irq_mutual_excl() | test_init_rollback() |
               test_cancel_idle_idempotent() | test_cancel_isolate(false) | test_cancel_isolate(true);
    }
    if (strcmp(argv[1], "dup_tx_cpl") == 0) return test_dup_tx_cpl();
    if (strcmp(argv[1], "cancel_resurrect") == 0) return test_cancel_resurrect();
    if (strcmp(argv[1], "count_preserved") == 0) return test_count_preserved();
    if (strcmp(argv[1], "cancel_reuse") == 0) return test_cancel_reuse();
    if (strcmp(argv[1], "capability") == 0) return test_capability();
    if (strcmp(argv[1], "fini_reinit_clean") == 0) return test_fini_reinit_clean();
    if (strcmp(argv[1], "err_irq_passthrough") == 0) return test_err_irq_passthrough();
    if (strcmp(argv[1], "irq_mutual_excl") == 0) return test_irq_mutual_excl();
    if (strcmp(argv[1], "init_rollback") == 0) return test_init_rollback();
    if (strcmp(argv[1], "cancel_idle_idempotent") == 0) return test_cancel_idle_idempotent();
    if (strcmp(argv[1], "cancel_isolate_tx") == 0) return test_cancel_isolate(false);
    if (strcmp(argv[1], "cancel_isolate_rx") == 0) return test_cancel_isolate(true);
    return 2;
}
