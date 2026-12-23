#include "hal/driver/driver.h"
#include "hal/driver/common/i2c/mrequest_i2c.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

typedef void (*vsf_test_hook_fn_t)(void);
extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern jmp_buf g_vsf_test_assert_jmp;
extern vsf_test_hook_fn_t g_vsf_test_unprotect_hook;
extern bool g_vsf_test_irq_disabled;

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
    bool fail_next_init;
    vsf_err_t next_req_err;
    fsm_rt_t next_enable_rt;
    fsm_rt_t next_disable_rt;
    void (*on_irq_disable)(struct mock_hw_i2c_t *m, vsf_i2c_irq_mask_t mask);
    bool irq_disabled_on_irq_op;
    bool saw_unprotected_irq_op;
} mock_hw_i2c_t;

static vsf_err_t hw_i2c_init(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (m->fail_next_init) {
        m->fail_next_init = false;
        return VSF_ERR_FAIL;
    }
    m->cfg = *cfg;
    m->irq_en = 0;
    m->req_active = false;
    return VSF_ERR_NONE;
}

static void hw_i2c_fini(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->req_active = false;
    m->enabled = false;
    m->irq_en = 0;
}

static vsf_err_t hw_i2c_get_cfg(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    *cfg = ((mock_hw_i2c_t *)p)->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t hw_i2c_enable(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    fsm_rt_t rt = m->next_enable_rt;
    m->next_enable_rt = fsm_rt_cpl;
    if (rt == fsm_rt_cpl) {
        m->enabled = true;
    }
    return rt;
}

static fsm_rt_t hw_i2c_disable(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    fsm_rt_t rt = m->next_disable_rt;
    m->next_disable_rt = fsm_rt_cpl;
    if (rt == fsm_rt_cpl) {
        m->enabled = false;
        m->req_active = false;
    }
    return rt;
}

static void hw_i2c_irq_enable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->irq_disabled_on_irq_op = g_vsf_test_irq_disabled;
    if (!g_vsf_test_irq_disabled) {
        m->saw_unprotected_irq_op = true;
    }
    m->irq_en |= mask;
}

static void hw_i2c_irq_disable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->irq_disabled_on_irq_op = g_vsf_test_irq_disabled;
    if (!g_vsf_test_irq_disabled) {
        m->saw_unprotected_irq_op = true;
    }
    m->irq_en &= ~mask;
    if (m->on_irq_disable != NULL) {
        m->on_irq_disable(m, mask);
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
    return VSF_ERR_NONE;
}

static void hw_i2c_fire_irq(mock_hw_i2c_t *m, vsf_i2c_irq_mask_t mask)
{
    m->req_active = false;
    vsf_i2c_irq_mask_t active = m->irq_en & mask;
    if (active && m->cfg.isr.handler_fn != NULL) {
        m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_i2c_t, active);
    }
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

typedef struct mreq_cb_ctx_t {
    int cpl_cnt;
    int err_cnt;
    vsf_i2c_irq_mask_t last_mask;
} mreq_cb_ctx_t;

static void user_mreq_cb(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    (void)i2c_ptr;
    mreq_cb_ctx_t *ctx = (mreq_cb_ctx_t *)target;
    ctx->last_mask = mask;
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
        ctx->cpl_cnt++;
    }
    if (mask & VSF_I2C_IRQ_MASK_MASTER_ERR) {
        ctx->err_cnt++;
    }
}

static void setup_mreq(mock_hw_i2c_t *hw, vsf_mrequest_i2c_t *mreq, mreq_cb_ctx_t *ctx)
{
    memset(hw, 0, sizeof(*hw));
    hw->use_as__vsf_i2c_t.op = &s_hw_i2c_op;
    memset(mreq, 0, sizeof(*mreq));
    mreq->use_as__vsf_i2c_t.op = &vsf_mrequest_i2c_op;
    mreq->i2c_ptr = &hw->use_as__vsf_i2c_t;
    memset(ctx, 0, sizeof(*ctx));

    vsf_i2c_cfg_t cfg = {
        .mode = VSF_I2C_MODE_MASTER,
        .clock_hz = 100000,
        .isr = { user_mreq_cb, ctx },
    };
    vsf_i2c_init(&mreq->use_as__vsf_i2c_t, &cfg);
    vsf_i2c_enable(&mreq->use_as__vsf_i2c_t);
    vsf_i2c_irq_enable(&mreq->use_as__vsf_i2c_t,
                       VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR);
}

static int test_busy_reject(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    uint8_t b0[2] = { 0x10, 0x20 };
    uint8_t b1[2] = { 0x30, 0x40 };
    vsf_i2c_cmd_t cmd_full = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
    vsf_i2c_cmd_t cmd_first = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE;

    if (vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_full, 2, b0) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL mreq_i2c_busy_reject: initial passthru failed\n");
        return 1;
    }

    vsf_err_t err_buf = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_first, 2, b1);
    if (err_buf != VSF_ERR_BUSY || ctx.cpl_cnt != 0) {
        fprintf(stderr, "FAIL mreq_i2c_busy_reject[buffer_first]: err=%d cpl=%d (expected BUSY, 0)\n",
                (int)err_buf, ctx.cpl_cnt);
        return 1;
    }

    vsf_err_t err_pass = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_full, 2, b1);
    if (err_pass != VSF_ERR_BUSY || hw.req_started_cnt != 1) {
        fprintf(stderr, "FAIL mreq_i2c_busy_reject[passthru]: err=%d started=%d (expected BUSY, 1)\n",
                (int)err_pass, hw.req_started_cnt);
        return 1;
    }

    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    if (ctx.cpl_cnt != 1) {
        fprintf(stderr, "FAIL mreq_i2c_busy_reject[complete]: cpl=%d (expected 1)\n", ctx.cpl_cnt);
        return 1;
    }

    printf("PASS mreq_i2c_busy_reject\n");
    return 0;
}

static int test_err_no_continue(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    uint8_t b0[2] = { 0x10, 0x20 };
    uint8_t b1[2] = { 0x00, 0x00 };
    vsf_i2c_cmd_t cmd_first = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE;
    vsf_i2c_cmd_t cmd_second = VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;

    vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_first, 2, b0);
    vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_second, 2, b1);

    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
    }
    g_vsf_test_catch_assert = false;
    g_vsf_test_irq_disabled = false;

    if (g_vsf_test_assert_count != 0 || hw.req_started_cnt != 1 || ctx.err_cnt != 1) {
        fprintf(stderr, "FAIL mreq_i2c_err_no_continue[err]: asserts=%d started=%d err_cnt=%d (expected 0, 1, 1)\n",
                g_vsf_test_assert_count, hw.req_started_cnt, ctx.err_cnt);
        return 1;
    }

    vsf_err_t err_next = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50,
                                                VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP,
                                                2, b0);
    if (err_next != VSF_ERR_NONE || hw.req_started_cnt != 2) {
        fprintf(stderr, "FAIL mreq_i2c_err_no_continue[recover]: err=%d started=%d\n",
                (int)err_next, hw.req_started_cnt);
        return 1;
    }

    printf("PASS mreq_i2c_err_no_continue\n");
    return 0;
}

static int test_zero_count_first(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    uint8_t b0[2] = { 0x10, 0x20 };
    vsf_i2c_cmd_t cmd_first = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;

    vsf_err_t err = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_first, 0, b0);
    if (err != VSF_ERR_NONE || hw.req_started_cnt != 1 || ctx.cpl_cnt != 0) {
        fprintf(stderr, "FAIL mreq_i2c_zero_count_first: err=%d hw_req=%d cpl=%d (expected 0, 1, 0)\n",
                (int)err, hw.req_started_cnt, ctx.cpl_cnt);
        return 1;
    }

    printf("PASS mreq_i2c_zero_count_first\n");
    return 0;
}

static int s_mr4_hook_cnt = 0;
static void mr4_unprotect_hook(void)
{
    s_mr4_hook_cnt++;
}

static int test_req_protect(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    uint8_t b0[2] = { 0x10, 0x20 };
    uint8_t b1[3] = { 0 };
    vsf_i2c_cmd_t cmd_first = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE;
    vsf_i2c_cmd_t cmd_second = VSF_I2C_CMD_START | VSF_I2C_CMD_READ | VSF_I2C_CMD_STOP;

    vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_first, 2, b0);

    s_mr4_hook_cnt = 0;
    g_vsf_test_unprotect_hook = mr4_unprotect_hook;
    vsf_err_t err = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_second, 3, b1);
    g_vsf_test_unprotect_hook = NULL;

    if (err != VSF_ERR_NONE || s_mr4_hook_cnt < 1 || hw.req_started_cnt != 1) {
        fprintf(stderr, "FAIL mreq_i2c_req_protect[submit]: err=%d hook=%d started=%d\n",
                (int)err, s_mr4_hook_cnt, hw.req_started_cnt);
        return 1;
    }

    s_mr4_hook_cnt = 0;
    g_vsf_test_unprotect_hook = mr4_unprotect_hook;
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    g_vsf_test_unprotect_hook = NULL;

    if (s_mr4_hook_cnt < 1 || hw.req_started_cnt != 2
     || hw.last_buf != b1 || hw.last_cnt != 3
     || (hw.last_cmd & VSF_I2C_CMD_RW_MASK) != VSF_I2C_CMD_READ) {
        fprintf(stderr, "FAIL mreq_i2c_req_protect[isr]: hook=%d started=%d cnt=%u cmd=0x%x\n",
                s_mr4_hook_cnt, hw.req_started_cnt, (unsigned)hw.last_cnt, (unsigned)hw.last_cmd);
        return 1;
    }

    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    if (ctx.cpl_cnt != 2 || g_vsf_test_irq_disabled) {
        fprintf(stderr, "FAIL mreq_i2c_req_protect[done]: cpl=%d irq_dis=%d\n",
                ctx.cpl_cnt, (int)g_vsf_test_irq_disabled);
        return 1;
    }

    printf("PASS mreq_i2c_req_protect\n");
    return 0;
}

static vsf_mrequest_i2c_t *s_mr5_mreq = NULL;
static void mr5_deferred_irq_enable(void)
{
    if (s_mr5_mreq != NULL) {
        vsf_i2c_irq_enable(&s_mr5_mreq->use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
    }
}

static void mr5_on_irq_disable(mock_hw_i2c_t *m, vsf_i2c_irq_mask_t mask)
{
    (void)m;
    if (mask & VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK) {
        if (!g_vsf_test_irq_disabled) {
            vsf_i2c_irq_enable(&s_mr5_mreq->use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
        } else {
            g_vsf_test_unprotect_hook = mr5_deferred_irq_enable;
        }
    }
}

static int test_irq_mask_protect(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    s_mr5_mreq = &mreq;
    hw.on_irq_disable = mr5_on_irq_disable;
    hw.irq_disabled_on_irq_op = false;

    vsf_i2c_irq_disable(&mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
    g_vsf_test_unprotect_hook = NULL;
    hw.on_irq_disable = NULL;
    s_mr5_mreq = NULL;

    bool prot_ok = hw.irq_disabled_on_irq_op;
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);

    if (!prot_ok || ctx.err_cnt != 1) {
        fprintf(stderr, "FAIL mreq_i2c_irq_mask_protect: prot=%d err_cnt=%d (expected 1, 1)\n",
                (int)prot_ok, ctx.err_cnt);
        return 1;
    }

    printf("PASS mreq_i2c_irq_mask_protect\n");
    return 0;
}

static int test_zero_count_second(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    uint8_t b0[2] = { 0x10, 0x20 };
    uint8_t b1[2] = { 0x30, 0x40 };
    vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE, 2, b0);
    vsf_err_t err = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP, 0, b1);
    if (err == VSF_ERR_NONE || hw.req_started_cnt != 0) {
        fprintf(stderr, "FAIL mreq_i2c_zero_count_second: err=%d started=%d (expected error, 0)\n",
                (int)err, hw.req_started_cnt);
        return 1;
    }
    printf("PASS mreq_i2c_zero_count_second\n");
    return 0;
}

static int test_write_cpl_tx_no_leak(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);
    hw.saw_unprotected_irq_op = false;

    uint8_t b0[2] = { 0x10, 0x20 };
    uint8_t b1[2] = { 0x30, 0x40 };
    vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE, 2, b0);
    vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP, 2, b1);
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    if (hw.saw_unprotected_irq_op || (hw.irq_en & VSF_I2C_IRQ_MASK_MASTER_TX) != 0) {
        fprintf(stderr, "FAIL mreq_i2c_write_cpl_tx_no_leak: unprot=%d irq_en=0x%x (expected 0, no MASTER_TX)\n",
                (int)hw.saw_unprotected_irq_op, (unsigned)hw.irq_en);
        return 1;
    }
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    printf("PASS mreq_i2c_write_cpl_tx_no_leak\n");
    return 0;
}

static int test_irq_disable_cpl_busy(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    uint8_t b0[2] = { 0x10, 0x20 };
    vsf_i2c_cmd_t cmd_full = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
    vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_full, 2, b0);
    vsf_i2c_irq_disable(&mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    hw_i2c_fire_irq(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);

    vsf_i2c_irq_enable(&mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    vsf_err_t err_next = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, cmd_full, 2, b0);
    if (ctx.cpl_cnt != 0 || err_next != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL mreq_i2c_irq_disable_cpl_busy: cpl=%d err_next=%d (expected 0, 0)\n",
                ctx.cpl_cnt, (int)err_next);
        return 1;
    }
    printf("PASS mreq_i2c_irq_disable_cpl_busy\n");
    return 0;
}

static int test_fini_reinit_clean(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    vsf_i2c_disable(&mreq.use_as__vsf_i2c_t);
    vsf_i2c_fini(&mreq.use_as__vsf_i2c_t);
    vsf_i2c_cfg_t cfg = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 100000, .isr = { user_mreq_cb, &ctx } };
    vsf_i2c_init(&mreq.use_as__vsf_i2c_t, &cfg);
    vsf_i2c_enable(&mreq.use_as__vsf_i2c_t);

    uint8_t b0[2] = { 0x10, 0x20 };
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE, 2, b0);
    }
    g_vsf_test_catch_assert = false;
    if (g_vsf_test_assert_count == 0 || ctx.cpl_cnt != 0) {
        fprintf(stderr, "FAIL mreq_i2c_fini_reinit_clean: asserts=%d cpl=%d (expected >=1, 0)\n",
                g_vsf_test_assert_count, ctx.cpl_cnt);
        return 1;
    }
    printf("PASS mreq_i2c_fini_reinit_clean\n");
    return 0;
}

static int test_init_rollback(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    hw.fail_next_init = true;
    vsf_i2c_cfg_t bad = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 400000, .isr = { NULL, NULL } };
    vsf_err_t err = vsf_i2c_init(&mreq.use_as__vsf_i2c_t, &bad);
    vsf_i2c_cfg_t got = { 0 };
    vsf_i2c_get_configuration(&mreq.use_as__vsf_i2c_t, &got);
    if (err != VSF_ERR_FAIL || got.isr.handler_fn != user_mreq_cb) {
        fprintf(stderr, "FAIL mreq_i2c_init_rollback: err=%d isr_restored=%d\n",
                (int)err, (int)(got.isr.handler_fn == user_mreq_cb));
        return 1;
    }
    printf("PASS mreq_i2c_init_rollback\n");
    return 0;
}

static int test_enable_disable_fsm_rt(void)
{
    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    mreq_cb_ctx_t ctx;
    setup_mreq(&hw, &mreq, &ctx);

    hw.next_enable_rt = fsm_rt_on_going;
    fsm_rt_t rt = vsf_i2c_enable(&mreq.use_as__vsf_i2c_t);
    if (rt != fsm_rt_on_going) {
        fprintf(stderr, "FAIL mreq_i2c_enable_disable_fsm_rt[enable_ongoing]: rt=%d\n", (int)rt);
        return 1;
    }

    hw.next_enable_rt = fsm_rt_cpl;
    rt = vsf_i2c_enable(&mreq.use_as__vsf_i2c_t);
    if (rt != fsm_rt_cpl) {
        fprintf(stderr, "FAIL mreq_i2c_enable_disable_fsm_rt[enable_cpl]: rt=%d\n", (int)rt);
        return 1;
    }

    hw.next_enable_rt = fsm_rt_err;
    rt = vsf_i2c_enable(&mreq.use_as__vsf_i2c_t);
    if (rt != fsm_rt_err) {
        fprintf(stderr, "FAIL mreq_i2c_enable_disable_fsm_rt[enable_err]: rt=%d\n", (int)rt);
        return 1;
    }

    hw.next_disable_rt = fsm_rt_on_going;
    rt = vsf_i2c_disable(&mreq.use_as__vsf_i2c_t);
    if (rt != fsm_rt_on_going) {
        fprintf(stderr, "FAIL mreq_i2c_enable_disable_fsm_rt[disable_ongoing]: rt=%d\n", (int)rt);
        return 1;
    }

    hw.next_disable_rt = fsm_rt_err;
    rt = vsf_i2c_disable(&mreq.use_as__vsf_i2c_t);
    if (rt != fsm_rt_err) {
        fprintf(stderr, "FAIL mreq_i2c_enable_disable_fsm_rt[disable_err]: rt=%d\n", (int)rt);
        return 1;
    }

    hw.next_disable_rt = fsm_rt_cpl;
    rt = vsf_i2c_disable(&mreq.use_as__vsf_i2c_t);
    if (rt != fsm_rt_cpl) {
        fprintf(stderr, "FAIL mreq_i2c_enable_disable_fsm_rt[disable_cpl]: rt=%d\n", (int)rt);
        return 1;
    }

    printf("PASS mreq_i2c_enable_disable_fsm_rt\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_busy_reject() | test_err_no_continue()
             | test_zero_count_first() | test_req_protect() | test_irq_mask_protect()
             | test_zero_count_second() | test_write_cpl_tx_no_leak()
             | test_irq_disable_cpl_busy() | test_fini_reinit_clean() | test_init_rollback()
             | test_enable_disable_fsm_rt();
    }
    if (strcmp(argv[1], "busy_reject") == 0) return test_busy_reject();
    if (strcmp(argv[1], "err_no_continue") == 0) return test_err_no_continue();
    if (strcmp(argv[1], "zero_count_first") == 0) return test_zero_count_first();
    if (strcmp(argv[1], "req_protect") == 0) return test_req_protect();
    if (strcmp(argv[1], "irq_mask_protect") == 0) return test_irq_mask_protect();
    if (strcmp(argv[1], "zero_count_second") == 0) return test_zero_count_second();
    if (strcmp(argv[1], "write_cpl_tx_no_leak") == 0) return test_write_cpl_tx_no_leak();
    if (strcmp(argv[1], "irq_disable_cpl_busy") == 0) return test_irq_disable_cpl_busy();
    if (strcmp(argv[1], "fini_reinit_clean") == 0) return test_fini_reinit_clean();
    if (strcmp(argv[1], "init_rollback") == 0) return test_init_rollback();
    if (strcmp(argv[1], "enable_disable_fsm_rt") == 0) return test_enable_disable_fsm_rt();
    return 2;
}
