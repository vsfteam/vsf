#include "hal/driver/driver.h"
#include "hal/driver/common/rng/multiplex_rng.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern jmp_buf g_vsf_test_assert_jmp;
extern bool g_vsf_test_irq_disabled;

typedef struct mock_hw_rng_t {
    vsf_rng_t use_as__vsf_rng_t;
    bool inited;
    int init_cnt;
    int fini_cnt;
    bool active;
    int req_cnt;
    uint32_t *cur_buf;
    uint32_t cur_num;
    void *cur_param;
    vsf_rng_on_ready_callback_t *cur_cb;
    vsf_err_t next_err;
} mock_hw_rng_t;

static vsf_err_t hw_rng_init(vsf_rng_t *p)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)p;
    m->inited = true;
    m->init_cnt++;
    return VSF_ERR_NONE;
}

static void hw_rng_fini(vsf_rng_t *p)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)p;
    m->inited = false;
    m->fini_cnt++;
}

static vsf_rng_capability_t hw_rng_cap(vsf_rng_t *p)
{
    (void)p;
    vsf_rng_capability_t cap = { 0 };
    return cap;
}

static vsf_err_t hw_rng_gen_req(vsf_rng_t *p, uint32_t *buffer, uint32_t num,
                                void *param, vsf_rng_on_ready_callback_t *cb)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)p;
    if (m->next_err != VSF_ERR_NONE) {
        vsf_err_t err = m->next_err;
        m->next_err = VSF_ERR_NONE;
        return err;
    }
    m->active = true;
    m->req_cnt++;
    m->cur_buf = buffer;
    m->cur_num = num;
    m->cur_param = param;
    m->cur_cb = cb;
    return VSF_ERR_NONE;
}

static vsf_err_t hw_rng_ctrl(vsf_rng_t *p, vsf_rng_ctrl_t ctrl, void *param)
{
    (void)p;
    (void)ctrl;
    (void)param;
    return VSF_ERR_NONE;
}

static void hw_rng_complete(mock_hw_rng_t *m)
{
    if (!m->active) {
        return;
    }
    uint32_t *buf = m->cur_buf;
    uint32_t num = m->cur_num;
    void *param = m->cur_param;
    vsf_rng_on_ready_callback_t *cb = m->cur_cb;
    m->active = false;
    for (uint32_t i = 0; i < num; i++) {
        buf[i] = 0xA5000000u | (uint32_t)m->req_cnt;
    }
    if (cb != NULL) {
        cb(param, buf, num);
    }
}

static const vsf_rng_op_t s_hw_rng_op = {
    .init = hw_rng_init,
    .fini = hw_rng_fini,
    .capability = hw_rng_cap,
    .generate_request = hw_rng_gen_req,
    .ctrl = hw_rng_ctrl,
};

typedef struct rng_cb_ctx_t {
    int called;
    uint32_t *last_buf;
    uint32_t last_num;
    int tag;
} rng_cb_ctx_t;

static void user_rng_cb(void *param, uint32_t *buffer, uint32_t num)
{
    rng_cb_ctx_t *ctx = (rng_cb_ctx_t *)param;
    ctx->called++;
    ctx->last_buf = buffer;
    ctx->last_num = num;
}

static void setup_mrng(mock_hw_rng_t *hw, vsf_multiplexer_rng_t *mux,
                       vsf_multiplex_rng_t *v0, vsf_multiplex_rng_t *v1)
{
    memset(hw, 0, sizeof(*hw));
    hw->use_as__vsf_rng_t.op = &s_hw_rng_op;
    memset(mux, 0, sizeof(*mux));
    mux->rng_ptr = &hw->use_as__vsf_rng_t;

    memset(v0, 0, sizeof(*v0));
    v0->use_as__vsf_rng_t.op = &vsf_multiplex_rng_op;
    *(vsf_multiplexer_rng_t **)&v0->multiplexer = mux;

    memset(v1, 0, sizeof(*v1));
    v1->use_as__vsf_rng_t.op = &vsf_multiplex_rng_op;
    *(vsf_multiplexer_rng_t **)&v1->multiplexer = mux;

    vsf_rng_init(&v0->use_as__vsf_rng_t);
    vsf_rng_init(&v1->use_as__vsf_rng_t);
}

static int test_reentry_overwrite(void)
{
    mock_hw_rng_t hw;
    vsf_multiplexer_rng_t mux;
    vsf_multiplex_rng_t v0, v1;
    setup_mrng(&hw, &mux, &v0, &v1);

    uint32_t buf0[2] = { 0 }, buf1[2] = { 0 }, buf_bad[4] = { 0 };
    rng_cb_ctx_t c0 = { .tag = 0 }, c1 = { .tag = 1 }, c_bad = { .tag = 9 };

    vsf_rng_generate_request(&v0.use_as__vsf_rng_t, buf0, 2, &c0, user_rng_cb);
    vsf_rng_generate_request(&v1.use_as__vsf_rng_t, buf1, 2, &c1, user_rng_cb);

    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_rng_generate_request(&v1.use_as__vsf_rng_t, buf_bad, 4, &c_bad, user_rng_cb);
    }
    g_vsf_test_catch_assert = false;
    g_vsf_test_irq_disabled = false;

    hw_rng_complete(&hw);
    if (hw.cur_buf != buf1 || hw.cur_num != 2) {
        fprintf(stderr, "FAIL mrng_reentry_overwrite: queued v1 overwritten (buf=%p expected %p, num=%u expected 2)\n",
                (void *)hw.cur_buf, (void *)buf1, (unsigned)hw.cur_num);
        return 1;
    }

    hw_rng_complete(&hw);
    if (c1.called != 1 || c1.last_buf != buf1 || c_bad.called != 0) {
        fprintf(stderr, "FAIL mrng_reentry_overwrite: c1.called=%d c_bad.called=%d\n",
                c1.called, c_bad.called);
        return 1;
    }

    printf("PASS mrng_reentry_overwrite\n");
    return 0;
}

static int test_cb_buffer_match(void)
{
    mock_hw_rng_t hw;
    vsf_multiplexer_rng_t mux;
    vsf_multiplex_rng_t v0, v1;
    setup_mrng(&hw, &mux, &v0, &v1);

    uint32_t buf1[2] = { 0 }, buf2[3] = { 0 };
    rng_cb_ctx_t c1 = { .tag = 1 }, c2 = { .tag = 2 };

    vsf_rng_generate_request(&v0.use_as__vsf_rng_t, buf1, 2, &c1, user_rng_cb);

    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_rng_generate_request(&v0.use_as__vsf_rng_t, buf2, 3, &c2, user_rng_cb);
    }
    g_vsf_test_catch_assert = false;
    g_vsf_test_irq_disabled = false;

    hw_rng_complete(&hw);
    if (c1.called != 1 || c1.last_buf != buf1 || c1.last_num != 2 || c2.called != 0) {
        fprintf(stderr, "FAIL mrng_cb_buffer_match: c1.called=%d c2.called=%d c2.last_buf=%p\n",
                c1.called, c2.called, (void *)c2.last_buf);
        return 1;
    }

    printf("PASS mrng_cb_buffer_match\n");
    return 0;
}

static int test_fini_in_service(void)
{
    mock_hw_rng_t hw;
    vsf_multiplexer_rng_t mux;
    vsf_multiplex_rng_t v0, v1;
    uint32_t buf0[2] = { 0 }, buf1[2] = { 0 };
    rng_cb_ctx_t c0 = { .tag = 0 }, c1 = { .tag = 1 };

    setup_mrng(&hw, &mux, &v0, &v1);
    vsf_rng_generate_request(&v0.use_as__vsf_rng_t, buf0, 2, &c0, user_rng_cb);
    vsf_rng_generate_request(&v1.use_as__vsf_rng_t, buf1, 2, &c1, user_rng_cb);

    vsf_rng_fini(&v0.use_as__vsf_rng_t);
    memset(&v0, 0xCC, sizeof(v0));

    hw_rng_complete(&hw);
    if (c0.called != 0) {
        fprintf(stderr, "FAIL mrng_fini_in_service[running]: fini'd v0 callback invoked (%d)\n", c0.called);
        return 1;
    }
    if (!hw.active || hw.cur_buf != buf1) {
        fprintf(stderr, "FAIL mrng_fini_in_service[running]: queued v1 not started after v0 fini\n");
        return 1;
    }
    hw_rng_complete(&hw);
    if (c1.called != 1 || c1.last_buf != buf1) {
        fprintf(stderr, "FAIL mrng_fini_in_service[running]: v1 did not complete (called=%d)\n", c1.called);
        return 1;
    }

    memset(&c0, 0, sizeof(c0));
    memset(&c1, 0, sizeof(c1));
    setup_mrng(&hw, &mux, &v0, &v1);
    vsf_rng_generate_request(&v0.use_as__vsf_rng_t, buf0, 2, &c0, user_rng_cb);
    vsf_rng_generate_request(&v1.use_as__vsf_rng_t, buf1, 2, &c1, user_rng_cb);

    vsf_rng_fini(&v1.use_as__vsf_rng_t);
    memset(&v1, 0xCC, sizeof(v1));

    hw_rng_complete(&hw);
    if (c0.called != 1 || hw.active || c1.called != 0) {
        fprintf(stderr, "FAIL mrng_fini_in_service[queued]: fini'd v1 was started or invoked (hw.active=%d c1.called=%d)\n",
                (int)hw.active, c1.called);
        return 1;
    }

    printf("PASS mrng_fini_in_service\n");
    return 0;
}

static int test_start_fail_recover(void)
{
    mock_hw_rng_t hw;
    vsf_multiplexer_rng_t mux;
    vsf_multiplex_rng_t v0, v1;
    uint32_t buf0[2] = { 0 }, buf1[2] = { 0 };
    rng_cb_ctx_t c0 = { .tag = 0 }, c1 = { .tag = 1 };

    setup_mrng(&hw, &mux, &v0, &v1);

    hw.next_err = VSF_ERR_FAIL;
    vsf_err_t err = VSF_ERR_NONE;
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        err = vsf_rng_generate_request(&v0.use_as__vsf_rng_t, buf0, 2, &c0, user_rng_cb);
    }
    g_vsf_test_catch_assert = false;
    g_vsf_test_irq_disabled = false;

    if (g_vsf_test_assert_count != 0 || err != VSF_ERR_FAIL) {
        fprintf(stderr, "FAIL mrng_start_fail_recover[direct]: asserts=%d err=%d (expected 0, VSF_ERR_FAIL)\n",
                g_vsf_test_assert_count, (int)err);
        return 1;
    }

    err = vsf_rng_generate_request(&v0.use_as__vsf_rng_t, buf0, 2, &c0, user_rng_cb);
    if (err != VSF_ERR_NONE || !hw.active) {
        fprintf(stderr, "FAIL mrng_start_fail_recover[retry]: err=%d hw.active=%d\n", (int)err, (int)hw.active);
        return 1;
    }

    vsf_rng_generate_request(&v1.use_as__vsf_rng_t, buf1, 2, &c1, user_rng_cb);
    hw.next_err = VSF_ERR_FAIL;
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        hw_rng_complete(&hw);
    }
    g_vsf_test_catch_assert = false;
    g_vsf_test_irq_disabled = false;

    if (g_vsf_test_assert_count != 0 || hw.active) {
        fprintf(stderr, "FAIL mrng_start_fail_recover[queued]: asserts=%d hw.active=%d\n",
                g_vsf_test_assert_count, (int)hw.active);
        return 1;
    }

    err = vsf_rng_generate_request(&v1.use_as__vsf_rng_t, buf1, 2, &c1, user_rng_cb);
    if (err != VSF_ERR_NONE || !hw.active) {
        fprintf(stderr, "FAIL mrng_start_fail_recover[post_queued]: err=%d hw.active=%d\n", (int)err, (int)hw.active);
        return 1;
    }
    hw_rng_complete(&hw);
    if (c0.called != 1 || c1.called != 1) {
        fprintf(stderr, "FAIL mrng_start_fail_recover[done]: c0=%d c1=%d\n", c0.called, c1.called);
        return 1;
    }

    printf("PASS mrng_start_fail_recover\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_reentry_overwrite() | test_cb_buffer_match()
             | test_fini_in_service() | test_start_fail_recover();
    }
    if (strcmp(argv[1], "reentry_overwrite") == 0) return test_reentry_overwrite();
    if (strcmp(argv[1], "cb_buffer_match") == 0) return test_cb_buffer_match();
    if (strcmp(argv[1], "fini_in_service") == 0) return test_fini_in_service();
    if (strcmp(argv[1], "start_fail_recover") == 0) return test_start_fail_recover();
    return 2;
}
