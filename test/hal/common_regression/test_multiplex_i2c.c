#include "hal/driver/driver.h"
#include "hal/driver/common/i2c/multiplex_i2c.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

typedef void (*vsf_test_hook_fn_t)(void);
extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern jmp_buf g_vsf_test_assert_jmp;
extern vsf_test_hook_fn_t g_vsf_test_unprotect_hook;

typedef struct mock_hw_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
    vsf_i2c_cfg_t cfg;
    vsf_i2c_irq_mask_t irq_en;
    bool enabled;
    bool req_active;
    int req_started_cnt;
    uint16_t last_addr;
    vsf_i2c_cmd_t last_cmd;
    uint_fast16_t last_cnt;
    uint8_t *last_buf;
    uint_fast16_t transferred_cnt;
    vsf_err_t next_req_err;
} mock_hw_i2c_t;

static vsf_err_t hw_i2c_init(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->cfg = *cfg;
    return VSF_ERR_NONE;
}
static void hw_i2c_fini(vsf_i2c_t *p) { (void)p; }
static fsm_rt_t hw_i2c_enable(vsf_i2c_t *p) { ((mock_hw_i2c_t *)p)->enabled = true; return fsm_rt_cpl; }
static fsm_rt_t hw_i2c_disable(vsf_i2c_t *p) { ((mock_hw_i2c_t *)p)->enabled = false; return fsm_rt_cpl; }
static void hw_i2c_irq_enable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask) { ((mock_hw_i2c_t *)p)->irq_en |= mask; }
static void hw_i2c_irq_disable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask) { ((mock_hw_i2c_t *)p)->irq_en &= ~mask; }
static vsf_i2c_status_t hw_i2c_status(vsf_i2c_t *p)
{
    vsf_i2c_status_t st = { 0 };
    st.use_as__vsf_peripheral_status_t.is_busy = ((mock_hw_i2c_t *)p)->req_active;
    return st;
}
static vsf_err_t hw_i2c_master_req(vsf_i2c_t *p, uint16_t addr, vsf_i2c_cmd_t cmd, uint_fast16_t cnt, uint8_t *buf)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (m->next_req_err != VSF_ERR_NONE) {
        vsf_err_t e = m->next_req_err;
        m->next_req_err = VSF_ERR_NONE;
        return e;
    }
    m->req_active = true;
    m->req_started_cnt++;
    m->last_addr = addr;
    m->last_cmd = cmd;
    m->last_cnt = cnt;
    m->last_buf = buf;
    m->transferred_cnt = cnt;
    return VSF_ERR_NONE;
}
static uint_fast16_t hw_i2c_get_cnt(vsf_i2c_t *p)
{
    return ((mock_hw_i2c_t *)p)->transferred_cnt;
}
static void hw_i2c_fire_irq(mock_hw_i2c_t *m, vsf_i2c_irq_mask_t mask, bool clear_active)
{
    if (clear_active) {
        m->req_active = false;
    }
    vsf_i2c_irq_mask_t active = m->irq_en & mask;
    if (active && m->cfg.isr.handler_fn) {
        m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, (vsf_i2c_t *)m, active);
    }
}

static const vsf_i2c_op_t s_hw_i2c_op = {
    .init = hw_i2c_init,
    .fini = hw_i2c_fini,
    .enable = hw_i2c_enable,
    .disable = hw_i2c_disable,
    .irq_enable = hw_i2c_irq_enable,
    .irq_disable = hw_i2c_irq_disable,
    .status = hw_i2c_status,
    .master_request = hw_i2c_master_req,
    .master_get_transferred_count = hw_i2c_get_cnt,
};

typedef struct {
    int cpl_cnt;
    uint_fast16_t cb_transferred;
} i2c_cb_ctx_t;

static void user_i2c_cb(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    i2c_cb_ctx_t *ctx = (i2c_cb_ctx_t *)target;
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
        ctx->cpl_cnt++;
        ctx->cb_transferred = vsf_i2c_master_get_transferred_count(i2c_ptr);
    }
}

static void setup_mi2c(mock_hw_i2c_t *hw, vsf_multiplexer_i2c_t *mux,
                       vsf_multiplex_i2c_t *v0, vsf_multiplex_i2c_t *v1,
                       i2c_cb_ctx_t *c0, i2c_cb_ctx_t *c1)
{
    memset(hw, 0, sizeof(*hw));
    hw->use_as__vsf_i2c_t.op = &s_hw_i2c_op;
    memset(mux, 0, sizeof(*mux));
    mux->i2c_ptr = &hw->use_as__vsf_i2c_t;
    memset(v0, 0, sizeof(*v0));
    memset(v1, 0, sizeof(*v1));
    v0->use_as__vsf_i2c_t.op = &vsf_multiplex_i2c_op;
    v1->use_as__vsf_i2c_t.op = &vsf_multiplex_i2c_op;
    *(vsf_multiplexer_i2c_t **)&v0->multiplexer = mux;
    *(vsf_multiplexer_i2c_t **)&v1->multiplexer = mux;
    memset(c0, 0, sizeof(*c0));
    memset(c1, 0, sizeof(*c1));

    vsf_i2c_cfg_t cfg0 = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 100000, .isr = { user_i2c_cb, c0 } };
    vsf_i2c_cfg_t cfg1 = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 100000, .isr = { user_i2c_cb, c1 } };
    vsf_i2c_init(&v0->use_as__vsf_i2c_t, &cfg0);
    vsf_i2c_init(&v1->use_as__vsf_i2c_t, &cfg1);
    vsf_i2c_enable(&v0->use_as__vsf_i2c_t);
    vsf_i2c_enable(&v1->use_as__vsf_i2c_t);
}

static int test_irq_disable_internal(void)
{
    mock_hw_i2c_t hw; vsf_multiplexer_i2c_t mux; vsf_multiplex_i2c_t v0, v1; i2c_cb_ctx_t c0, c1;
    setup_mi2c(&hw, &mux, &v0, &v1, &c0, &c1);
    vsf_i2c_irq_enable(&v0.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR);
    vsf_i2c_irq_enable(&v1.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);

    uint8_t b0[1] = { 1 }, b1[1] = { 2 };
    vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
    vsf_i2c_master_request(&v0.use_as__vsf_i2c_t, 0x50, cmd, 1, b0);
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, true);

    vsf_i2c_irq_disable(&v0.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR);
    vsf_i2c_master_request(&v0.use_as__vsf_i2c_t, 0x50, cmd, 1, b0);
    vsf_i2c_master_request(&v1.use_as__vsf_i2c_t, 0x51, cmd, 1, b1);

    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK, true);
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, true);

    if (c1.cpl_cnt != 1) {
        fprintf(stderr, "FAIL mi2c_irq_disable_internal: v1 cpl_cnt=%d hw.irq_en=0x%x (expected 1)\n",
                c1.cpl_cnt, (unsigned)hw.irq_en);
        return 1;
    }
    printf("PASS mi2c_irq_disable_internal\n");
    return 0;
}

static int test_late_stop_detect(void)
{
    mock_hw_i2c_t hw; vsf_multiplexer_i2c_t mux; vsf_multiplex_i2c_t v0, v1; i2c_cb_ctx_t c0, c1;
    setup_mi2c(&hw, &mux, &v0, &v1, &c0, &c1);
    vsf_i2c_irq_enable(&v0.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    vsf_i2c_irq_enable(&v1.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);

    uint8_t b0[1] = { 1 }, b1[1] = { 2 };
    vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
    vsf_i2c_master_request(&v1.use_as__vsf_i2c_t, 0x51, cmd, 1, b1);
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, true);

    vsf_i2c_master_request(&v1.use_as__vsf_i2c_t, 0x51, cmd, 1, b1);
    vsf_i2c_master_request(&v0.use_as__vsf_i2c_t, 0x50, cmd, 1, b0);

    int before = hw.req_started_cnt;
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT, false);
    if (hw.req_started_cnt != before) {
        fprintf(stderr, "FAIL mi2c_late_stop_detect: stale STOP_DETECT prematurely released v1 and started v0 (started %d->%d)\n",
                before, hw.req_started_cnt);
        return 1;
    }
    printf("PASS mi2c_late_stop_detect\n");
    return 0;
}

static vsf_multiplex_i2c_t *s_toctou_v1 = NULL;
static uint8_t s_toctou_buf[1] = { 0x42 };
static void toctou_preempt_hook(void)
{
    vsf_i2c_enable(&s_toctou_v1->use_as__vsf_i2c_t);
    vsf_i2c_master_request(&s_toctou_v1->use_as__vsf_i2c_t, 0x51,
                           VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP, 1, s_toctou_buf);
}

static int test_disable_toctou(void)
{
    mock_hw_i2c_t hw; vsf_multiplexer_i2c_t mux; vsf_multiplex_i2c_t v0, v1; i2c_cb_ctx_t c0, c1;
    setup_mi2c(&hw, &mux, &v0, &v1, &c0, &c1);
    vsf_i2c_disable(&v1.use_as__vsf_i2c_t);

    s_toctou_v1 = &v1;
    g_vsf_test_unprotect_hook = toctou_preempt_hook;
    vsf_i2c_disable(&v0.use_as__vsf_i2c_t);
    g_vsf_test_unprotect_hook = NULL;

    if (!hw.enabled || !hw.req_active) {
        fprintf(stderr, "FAIL mi2c_disable_toctou: hw.enabled=%d hw.req_active=%d after preempting enable+request\n",
                (int)hw.enabled, (int)hw.req_active);
        return 1;
    }
    printf("PASS mi2c_disable_toctou\n");
    return 0;
}

static int test_unprotected_req_write(void)
{
    mock_hw_i2c_t hw; vsf_multiplexer_i2c_t mux; vsf_multiplex_i2c_t v0, v1; i2c_cb_ctx_t c0, c1;
    setup_mi2c(&hw, &mux, &v0, &v1, &c0, &c1);
    vsf_i2c_irq_enable(&v0.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    vsf_i2c_irq_enable(&v1.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);

    uint8_t b0[2] = { 1, 2 }, b1[2] = { 3, 4 }, bbad[4] = { 9, 9, 9, 9 };
    vsf_i2c_cmd_t cmd_stop = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
    vsf_i2c_master_request(&v0.use_as__vsf_i2c_t, 0x50, cmd_stop, 2, b0);
    vsf_i2c_master_request(&v1.use_as__vsf_i2c_t, 0x51, cmd_stop, 2, b1);

    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_i2c_master_request(&v1.use_as__vsf_i2c_t, 0x77, VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE, 4, bbad);
    }
    g_vsf_test_catch_assert = false;

    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, true);
    if (hw.last_addr != 0x51 || hw.last_cnt != 2 || hw.last_buf != b1 || !(hw.last_cmd & VSF_I2C_CMD_STOP)) {
        fprintf(stderr, "FAIL mi2c_unprotected_req_write: queued v1 corrupted (addr=0x%x cnt=%u cmd=0x%x)\n",
                (unsigned)hw.last_addr, (unsigned)hw.last_cnt, (unsigned)hw.last_cmd);
        return 1;
    }
    printf("PASS mi2c_unprotected_req_write\n");
    return 0;
}

static int test_transferred_count(void)
{
    mock_hw_i2c_t hw; vsf_multiplexer_i2c_t mux; vsf_multiplex_i2c_t v0, v1; i2c_cb_ctx_t c0, c1;
    setup_mi2c(&hw, &mux, &v0, &v1, &c0, &c1);
    vsf_i2c_irq_enable(&v0.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);

    uint8_t b0[3] = { 1, 2, 3 };
    vsf_i2c_master_request(&v0.use_as__vsf_i2c_t, 0x50, VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP, 3, b0);
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, true);
    uint_fast16_t post_cnt = vsf_i2c_master_get_transferred_count(&v0.use_as__vsf_i2c_t);
    if (c0.cb_transferred != 3 || post_cnt != 3) {
        fprintf(stderr, "FAIL mi2c_transferred_count: cb=%u post=%u (expected 3, 3)\n",
                (unsigned)c0.cb_transferred, (unsigned)post_cnt);
        return 1;
    }
    printf("PASS mi2c_transferred_count\n");
    return 0;
}

static int test_queued_is_busy(void)
{
    mock_hw_i2c_t hw; vsf_multiplexer_i2c_t mux; vsf_multiplex_i2c_t v0, v1; i2c_cb_ctx_t c0, c1;
    setup_mi2c(&hw, &mux, &v0, &v1, &c0, &c1);
    uint8_t b0[1] = { 1 }, b1[1] = { 2 };
    vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
    vsf_i2c_master_request(&v0.use_as__vsf_i2c_t, 0x50, cmd, 1, b0);
    vsf_i2c_master_request(&v1.use_as__vsf_i2c_t, 0x51, cmd, 1, b1);

    vsf_i2c_status_t st1 = vsf_i2c_status(&v1.use_as__vsf_i2c_t);
    if (!st1.use_as__vsf_peripheral_status_t.is_busy) {
        fprintf(stderr, "FAIL mi2c_queued_is_busy: queued v1 reported is_busy=0\n");
        return 1;
    }
    printf("PASS mi2c_queued_is_busy\n");
    return 0;
}

static int test_reinit_leak(void)
{
    mock_hw_i2c_t hw; vsf_multiplexer_i2c_t mux; vsf_multiplex_i2c_t v0, v1; i2c_cb_ctx_t c0, c1;
    setup_mi2c(&hw, &mux, &v0, &v1, &c0, &c1);
    vsf_i2c_disable(&v0.use_as__vsf_i2c_t);

    vsf_i2c_cfg_t cfg = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 400000, .isr = { user_i2c_cb, &c0 } };
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    vsf_err_t err = VSF_ERR_NONE;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        for (int i = 0; i < 10; i++) {
            err = vsf_i2c_init(&v0.use_as__vsf_i2c_t, &cfg);
            if (err != VSF_ERR_NONE) break;
        }
        if (err == VSF_ERR_NONE) {
            vsf_i2c_enable(&v0.use_as__vsf_i2c_t);
        }
    }
    g_vsf_test_catch_assert = false;

    if (err != VSF_ERR_NONE || g_vsf_test_assert_count != 0) {
        fprintf(stderr, "FAIL mi2c_reinit_leak: err=%d asserts=%d after 10 re-inits\n",
                (int)err, g_vsf_test_assert_count);
        return 1;
    }
    printf("PASS mi2c_reinit_leak\n");
    return 0;
}

static int test_queued_start_and_ret(void)
{
    mock_hw_i2c_t hw; vsf_multiplexer_i2c_t mux; vsf_multiplex_i2c_t v0, v1; i2c_cb_ctx_t c0, c1;
    setup_mi2c(&hw, &mux, &v0, &v1, &c0, &c1);
    uint8_t b0[1] = { 1 }, b1[1] = { 2 };
    vsf_i2c_cmd_t cmd_stop = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;

    hw.next_req_err = VSF_ERR_BUSY;
    vsf_err_t e_prop = vsf_i2c_master_request(&v0.use_as__vsf_i2c_t, 0x50, cmd_stop, 1, b0);
    if (e_prop == VSF_ERR_NONE) {
        fprintf(stderr, "FAIL mi2c_queued_start_and_ret: underlying master_request error was discarded (returned VSF_ERR_NONE)\n");
        return 1;
    }

    vsf_i2c_master_request(&v0.use_as__vsf_i2c_t, 0x50, cmd_stop, 1, b0);
    vsf_err_t e_nostart = vsf_i2c_master_request(&v1.use_as__vsf_i2c_t, 0x51, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP, 1, b1);
    if (e_nostart == VSF_ERR_NONE) {
        fprintf(stderr, "FAIL mi2c_queued_start_and_ret: queued request without START was accepted\n");
        return 1;
    }
    printf("PASS mi2c_queued_start_and_ret\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_irq_disable_internal() | test_late_stop_detect() | test_disable_toctou()
             | test_unprotected_req_write() | test_transferred_count() | test_queued_is_busy()
             | test_reinit_leak() | test_queued_start_and_ret();
    }
    if (strcmp(argv[1], "irq_disable_internal") == 0) return test_irq_disable_internal();
    if (strcmp(argv[1], "late_stop_detect") == 0) return test_late_stop_detect();
    if (strcmp(argv[1], "disable_toctou") == 0) return test_disable_toctou();
    if (strcmp(argv[1], "unprotected_req_write") == 0) return test_unprotected_req_write();
    if (strcmp(argv[1], "transferred_count") == 0) return test_transferred_count();
    if (strcmp(argv[1], "queued_is_busy") == 0) return test_queued_is_busy();
    if (strcmp(argv[1], "reinit_leak") == 0) return test_reinit_leak();
    if (strcmp(argv[1], "queued_start_and_ret") == 0) return test_queued_start_and_ret();
    return 2;
}
