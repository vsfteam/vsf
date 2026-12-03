#include "hal/driver/driver.h"
#include "hal/driver/common/usart/fifo2req_usart.h"
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_irq_disabled;

typedef struct mock_usart_t {
    vsf_usart_t use_as__vsf_usart_t;
    vsf_usart_cfg_t cfg;
    vsf_usart_irq_mask_t cap_mask;
    vsf_usart_irq_mask_t irq_en;
    int init_cnt;
    int fini_cnt;
    uint8_t tx_fifo[4];
    uint32_t tx_len;
    uint8_t rx_fifo[4];
    uint32_t rx_len;
    bool tx_write_saw_protect;
} mock_usart_t;

static vsf_err_t musart_init(vsf_usart_t *u, vsf_usart_cfg_t *cfg)
{
    mock_usart_t *m = (mock_usart_t *)u;
    m->cfg = *cfg;
    m->init_cnt++;
    return VSF_ERR_NONE;
}
static void musart_fini(vsf_usart_t *u) { ((mock_usart_t *)u)->fini_cnt++; }
static fsm_rt_t musart_enable(vsf_usart_t *u) { (void)u; return fsm_rt_cpl; }
static fsm_rt_t musart_disable(vsf_usart_t *u) { (void)u; return fsm_rt_cpl; }
static void musart_irq_enable(vsf_usart_t *u, vsf_usart_irq_mask_t mask) { ((mock_usart_t *)u)->irq_en |= mask; }
static void musart_irq_disable(vsf_usart_t *u, vsf_usart_irq_mask_t mask) { ((mock_usart_t *)u)->irq_en &= ~mask; }
static vsf_usart_status_t musart_status(vsf_usart_t *u) { (void)u; vsf_usart_status_t st = { 0 }; return st; }
static vsf_usart_capability_t musart_cap(vsf_usart_t *u)
{
    vsf_usart_capability_t cap = { 0 };
    cap.irq_mask = ((mock_usart_t *)u)->cap_mask;
    return cap;
}
static uint_fast32_t musart_tx_write(vsf_usart_t *u, void *buf, uint_fast32_t cnt)
{
    mock_usart_t *m = (mock_usart_t *)u;
    if (g_vsf_test_irq_disabled) {
        m->tx_write_saw_protect = true;
    }
    uint_fast32_t pushed = 0;
    while (pushed < cnt && m->tx_len < 2) {
        m->tx_fifo[m->tx_len++] = ((uint8_t *)buf)[pushed++];
    }
    return pushed;
}
static uint_fast32_t musart_rx_read(vsf_usart_t *u, void *buf, uint_fast32_t cnt)
{
    mock_usart_t *m = (mock_usart_t *)u;
    uint_fast32_t taken = 0;
    while (taken < cnt && m->rx_len > 0) {
        ((uint8_t *)buf)[taken++] = m->rx_fifo[0];
        memmove(m->rx_fifo, m->rx_fifo + 1, --m->rx_len);
    }
    return taken;
}
static void musart_fire_irq(mock_usart_t *m, vsf_usart_irq_mask_t mask)
{
    vsf_usart_irq_mask_t active = m->irq_en & mask;
    if (active && m->cfg.isr.handler_fn) {
        m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, (vsf_usart_t *)m, active);
    }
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

typedef struct {
    int tx_cpl_cnt;
    int rx_cpl_cnt;
    int spurious_tx_cnt;
    int spurious_rx_cnt;
    bool resub_and_cancel_in_tx_cpl;
    uint8_t b2[2];
} ucb_ctx_t;

static void user_usart_cb(void *target, vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t mask)
{
    ucb_ctx_t *ctx = (ucb_ctx_t *)target;
    if (mask & VSF_USART_IRQ_MASK_TX_CPL) {
        ctx->tx_cpl_cnt++;
        if (ctx->resub_and_cancel_in_tx_cpl) {
            ctx->resub_and_cancel_in_tx_cpl = false;
            vsf_usart_request_tx(usart_ptr, ctx->b2, 2);
            vsf_usart_cancel_tx(usart_ptr);
        }
    }
    if (mask & VSF_USART_IRQ_MASK_RX_CPL) {
        ctx->rx_cpl_cnt++;
    }
    if (mask & VSF_USART_IRQ_MASK_TX) {
        ctx->spurious_tx_cnt++;
    }
    if (mask & VSF_USART_IRQ_MASK_RX) {
        ctx->spurious_rx_cnt++;
    }
}

static void setup_f2r_u(mock_usart_t *hw, vsf_fifo2req_usart_t *f2r, ucb_ctx_t *ctx)
{
    memset(hw, 0, sizeof(*hw));
    hw->use_as__vsf_usart_t.op = &s_mock_usart_op;
    hw->cap_mask = VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX;
    memset(f2r, 0, sizeof(*f2r));
    f2r->use_as__vsf_usart_t.op = &vsf_fifo2req_usart_op;
    f2r->usart = &hw->use_as__vsf_usart_t;
    memset(ctx, 0, sizeof(*ctx));
    ctx->b2[0] = 0x33; ctx->b2[1] = 0x44;

    vsf_usart_cfg_t cfg = { .isr = { user_usart_cb, ctx } };
    vsf_usart_init(&f2r->use_as__vsf_usart_t, &cfg);
    vsf_usart_enable(&f2r->use_as__vsf_usart_t);
}

static int test_cancel_resurrect(void)
{
    mock_usart_t hw; vsf_fifo2req_usart_t f2r; ucb_ctx_t ctx;
    setup_f2r_u(&hw, &f2r, &ctx);
    vsf_usart_irq_enable(&f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_TX_CPL);
    ctx.resub_and_cancel_in_tx_cpl = true;

    uint8_t b1[2] = { 0x11, 0x22 };
    vsf_usart_request_tx(&f2r.use_as__vsf_usart_t, b1, 2);

    if (hw.irq_en & VSF_USART_IRQ_MASK_TX) {
        fprintf(stderr, "FAIL f2r_usart_cancel_resurrect: hw TX IRQ re-enabled after cancel_tx in callback (irq_en=0x%x)\n",
                (unsigned)hw.irq_en);
        return 1;
    }
    printf("PASS f2r_usart_cancel_resurrect\n");
    return 0;
}

static int test_spurious_irq(void)
{
    mock_usart_t hw; vsf_fifo2req_usart_t f2r; ucb_ctx_t ctx;
    setup_f2r_u(&hw, &f2r, &ctx);

    uint8_t tx[2] = { 1, 2 }, rx[2] = { 0 };
    vsf_usart_request_tx(&f2r.use_as__vsf_usart_t, tx, 2);
    vsf_usart_request_rx(&f2r.use_as__vsf_usart_t, rx, 2);
    hw.rx_fifo[0] = 0xAA; hw.rx_len = 1;
    musart_fire_irq(&hw, VSF_USART_IRQ_MASK_RX);

    if (ctx.spurious_tx_cnt != 0 || ctx.spurious_rx_cnt != 0) {
        fprintf(stderr, "FAIL f2r_usart_spurious_irq: spurious_tx=%d spurious_rx=%d (expected 0, 0)\n",
                ctx.spurious_tx_cnt, ctx.spurious_rx_cnt);
        return 1;
    }
    printf("PASS f2r_usart_spurious_irq\n");
    return 0;
}

static int test_init_rollback(void)
{
    mock_usart_t hw; vsf_fifo2req_usart_t f2r; ucb_ctx_t ctx;
    setup_f2r_u(&hw, &f2r, &ctx);
    hw.cap_mask = 0;

    vsf_usart_cfg_t bad_cfg = { .isr = { NULL, NULL } };
    vsf_err_t err = vsf_usart_init(&f2r.use_as__vsf_usart_t, &bad_cfg);
    if (err != VSF_ERR_NOT_SUPPORT || hw.fini_cnt != 1) {
        fprintf(stderr, "FAIL f2r_usart_init_rollback: err=%d hw.fini_cnt=%d (expected NOT_SUPPORT, fini_cnt=1)\n",
                (int)err, hw.fini_cnt);
        return 1;
    }
    printf("PASS f2r_usart_init_rollback\n");
    return 0;
}

static int test_protect_active(void)
{
    mock_usart_t hw; vsf_fifo2req_usart_t f2r; ucb_ctx_t ctx;
    setup_f2r_u(&hw, &f2r, &ctx);
    vsf_usart_irq_enable(&f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_TX_CPL);

    uint8_t b[2] = { 0x55, 0x66 };
    vsf_usart_request_tx(&f2r.use_as__vsf_usart_t, b, 2);
    if (!hw.tx_write_saw_protect) {
        fprintf(stderr, "FAIL f2r_usart_protect_active: request_tx modified tx item/FIFO outside vsf_protect\n");
        return 1;
    }
    printf("PASS f2r_usart_protect_active\n");
    return 0;
}

static int test_fini_reinit_clean(void)
{
    mock_usart_t hw; vsf_fifo2req_usart_t f2r; ucb_ctx_t ctx;
    setup_f2r_u(&hw, &f2r, &ctx);
    vsf_usart_irq_enable(&f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL);

    uint8_t tx[2] = { 0x11, 0x22 };
    vsf_usart_request_tx(&f2r.use_as__vsf_usart_t, tx, 2);
    vsf_usart_disable(&f2r.use_as__vsf_usart_t);
    vsf_usart_fini(&f2r.use_as__vsf_usart_t);

    vsf_usart_cfg_t cfg = { .isr = { user_usart_cb, &ctx } };
    vsf_usart_init(&f2r.use_as__vsf_usart_t, &cfg);
    int_fast32_t tx_cnt = vsf_usart_get_tx_count(&f2r.use_as__vsf_usart_t);
    int_fast32_t rx_cnt = vsf_usart_get_rx_count(&f2r.use_as__vsf_usart_t);
    if (tx_cnt != 0 || rx_cnt != 0) {
        fprintf(stderr, "FAIL f2r_usart_fini_reinit_clean: tx_cnt=%d rx_cnt=%d after fini+init (expected 0, 0)\n",
                (int)tx_cnt, (int)rx_cnt);
        return 1;
    }
    printf("PASS f2r_usart_fini_reinit_clean\n");
    return 0;
}

static int test_irq_disable_active(void)
{
    mock_usart_t hw; vsf_fifo2req_usart_t f2r; ucb_ctx_t ctx;
    setup_f2r_u(&hw, &f2r, &ctx);
    vsf_usart_irq_enable(&f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX_CPL);

    uint8_t rx[2] = { 0 };
    vsf_usart_request_rx(&f2r.use_as__vsf_usart_t, rx, 2);
    vsf_usart_irq_disable(&f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_RX);

    if ((hw.irq_en & VSF_USART_IRQ_MASK_RX) == 0) {
        fprintf(stderr, "FAIL f2r_usart_irq_disable_active: hw RX IRQ disabled while request_rx active (irq_en=0x%x)\n",
                (unsigned)hw.irq_en);
        return 1;
    }
    printf("PASS f2r_usart_irq_disable_active\n");
    return 0;
}

static int test_cancel_idle_idempotent(void)
{
    mock_usart_t hw; vsf_fifo2req_usart_t f2r; ucb_ctx_t ctx;
    setup_f2r_u(&hw, &f2r, &ctx);
    vsf_usart_irq_enable(&f2r.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL);

    vsf_err_t er = vsf_usart_cancel_rx(&f2r.use_as__vsf_usart_t);
    vsf_err_t et = vsf_usart_cancel_tx(&f2r.use_as__vsf_usart_t);
    if (er != VSF_ERR_NONE || et != VSF_ERR_NONE || ctx.rx_cpl_cnt != 0 || ctx.tx_cpl_cnt != 0) {
        fprintf(stderr, "FAIL f2r_usart_cancel_idle_idempotent: er=%d et=%d rx=%d tx=%d\n",
                (int)er, (int)et, ctx.rx_cpl_cnt, ctx.tx_cpl_cnt);
        return 1;
    }
    printf("PASS f2r_usart_cancel_idle_idempotent\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_cancel_resurrect() | test_spurious_irq() | test_init_rollback() |
               test_protect_active() | test_fini_reinit_clean() | test_irq_disable_active() |
               test_cancel_idle_idempotent();
    }
    if (strcmp(argv[1], "cancel_resurrect") == 0) return test_cancel_resurrect();
    if (strcmp(argv[1], "spurious_irq") == 0) return test_spurious_irq();
    if (strcmp(argv[1], "init_rollback") == 0) return test_init_rollback();
    if (strcmp(argv[1], "protect_active") == 0) return test_protect_active();
    if (strcmp(argv[1], "fini_reinit_clean") == 0) return test_fini_reinit_clean();
    if (strcmp(argv[1], "irq_disable_active") == 0) return test_irq_disable_active();
    if (strcmp(argv[1], "cancel_idle_idempotent") == 0) return test_cancel_idle_idempotent();
    return 2;
}
