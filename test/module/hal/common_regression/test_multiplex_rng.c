#define __VSF_RNG_MULTIPLEX_CLASS_IMPLEMENT
#include "hal/driver/driver.h"
#include "hal/driver/common/rng/multiplex_rng.h"
#include <stdio.h>
#include <string.h>

typedef struct mock_hw_rng_t {
    vsf_rng_t use_as__vsf_rng_t;
    bool fail_next_init;
    int init_cnt;
    int fini_cnt;
    int req_cnt;
    uint32_t *last_buf;
    uint32_t last_num;
    void *last_param;
    vsf_rng_on_ready_callback_t *last_cb;
} mock_hw_rng_t;

static vsf_err_t hw_rng_init(vsf_rng_t *rng_ptr)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)rng_ptr;
    m->init_cnt++;
    if (m->fail_next_init) {
        m->fail_next_init = false;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

static void hw_rng_fini(vsf_rng_t *rng_ptr)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)rng_ptr;
    m->fini_cnt++;
}

static vsf_rng_capability_t hw_rng_cap(vsf_rng_t *rng_ptr)
{
    (void)rng_ptr;
    vsf_rng_capability_t cap = { 0 };
    return cap;
}

static vsf_err_t hw_rng_gen_req(vsf_rng_t *rng_ptr, uint32_t *buffer, uint32_t num,
                                void *param, vsf_rng_on_ready_callback_t *on_ready_cb)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)rng_ptr;
    m->req_cnt++;
    m->last_buf = buffer;
    m->last_num = num;
    m->last_param = param;
    m->last_cb = on_ready_cb;
    return VSF_ERR_NONE;
}

static vsf_err_t hw_rng_ctrl(vsf_rng_t *rng_ptr, vsf_rng_ctrl_t ctrl, void *param)
{
    (void)rng_ptr;
    (void)ctrl;
    (void)param;
    return VSF_ERR_NONE;
}

static const vsf_rng_op_t s_hw_rng_op = {
    .init = hw_rng_init,
    .fini = hw_rng_fini,
    .capability = hw_rng_cap,
    .generate_request = hw_rng_gen_req,
    .ctrl = hw_rng_ctrl,
};

typedef struct rng_cb_ctx_t {
    int count;
    uint32_t *buf;
    uint32_t num;
} rng_cb_ctx_t;

static void on_rng_ready(void *param, uint32_t *buffer, uint32_t num)
{
    rng_cb_ctx_t *ctx = (rng_cb_ctx_t *)param;
    ctx->count++;
    ctx->buf = buffer;
    ctx->num = num;
}

static int test_init_fail_rollback(void)
{
    mock_hw_rng_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_rng_t.op = &s_hw_rng_op;
    hw.fail_next_init = true;

    vsf_multiplexer_rng_t mux = {
        .rng_ptr = &hw.use_as__vsf_rng_t,
    };
    vsf_multiplex_rng_t c0 = {
        .use_as__vsf_rng_t.op = &vsf_multiplex_rng_op,
        .multiplexer = &mux,
    };

    vsf_err_t err = vsf_rng_init(&c0.use_as__vsf_rng_t);
    if (err != VSF_ERR_FAIL || hw.init_cnt != 1 || mux.init_mask != 0) {
        fprintf(stderr, "FAIL mrng_init_fail_rollback[first]: err=%d init_cnt=%d init_mask=0x%x\n",
                (int)err, hw.init_cnt, (unsigned)mux.init_mask);
        return 1;
    }

    err = vsf_rng_init(&c0.use_as__vsf_rng_t);
    if (err != VSF_ERR_NONE || hw.init_cnt != 2 || mux.init_mask != 1u) {
        fprintf(stderr, "FAIL mrng_init_fail_rollback[retry]: err=%d init_cnt=%d init_mask=0x%x\n",
                (int)err, hw.init_cnt, (unsigned)mux.init_mask);
        return 1;
    }

    uint32_t buf[2] = { 0 };
    rng_cb_ctx_t ctx = { 0 };
    err = vsf_rng_generate_request(&c0.use_as__vsf_rng_t, buf, 2, &ctx, on_rng_ready);
    if (err != VSF_ERR_NONE || hw.req_cnt != 1) {
        fprintf(stderr, "FAIL mrng_init_fail_rollback[req]: err=%d req_cnt=%d\n",
                (int)err, hw.req_cnt);
        return 1;
    }
    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    if (ctx.count != 1 || ctx.buf != buf || ctx.num != 2) {
        fprintf(stderr, "FAIL mrng_init_fail_rollback[cb]: count=%d\n", ctx.count);
        return 1;
    }

    vsf_rng_fini(&c0.use_as__vsf_rng_t);
    if (hw.fini_cnt != 1 || mux.init_mask != 0) {
        fprintf(stderr, "FAIL mrng_init_fail_rollback[fini]: fini_cnt=%d init_mask=0x%x\n",
                hw.fini_cnt, (unsigned)mux.init_mask);
        return 1;
    }

    printf("PASS mrng_init_fail_rollback\n");
    return 0;
}

static int test_multi_client_queue(void)
{
    mock_hw_rng_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_rng_t.op = &s_hw_rng_op;

    vsf_multiplexer_rng_t mux = {
        .rng_ptr = &hw.use_as__vsf_rng_t,
    };
    vsf_multiplex_rng_t c0 = {
        .use_as__vsf_rng_t.op = &vsf_multiplex_rng_op,
        .multiplexer = &mux,
    };
    vsf_multiplex_rng_t c1 = {
        .use_as__vsf_rng_t.op = &vsf_multiplex_rng_op,
        .multiplexer = &mux,
    };

    if (vsf_rng_init(&c0.use_as__vsf_rng_t) != VSF_ERR_NONE ||
        vsf_rng_init(&c1.use_as__vsf_rng_t) != VSF_ERR_NONE ||
        hw.init_cnt != 1 || mux.init_mask != 0x3u) {
        fprintf(stderr, "FAIL mrng_multi_client_queue[init]: init_cnt=%d mask=0x%x\n",
                hw.init_cnt, (unsigned)mux.init_mask);
        return 1;
    }

    uint32_t b0[2] = { 0 }, b1[3] = { 0 };
    rng_cb_ctx_t ctx0 = { 0 }, ctx1 = { 0 };
    if (vsf_rng_generate_request(&c0.use_as__vsf_rng_t, b0, 2, &ctx0, on_rng_ready) != VSF_ERR_NONE ||
        vsf_rng_generate_request(&c1.use_as__vsf_rng_t, b1, 3, &ctx1, on_rng_ready) != VSF_ERR_NONE ||
        hw.req_cnt != 1) {
        fprintf(stderr, "FAIL mrng_multi_client_queue[queue]: req_cnt=%d\n", hw.req_cnt);
        return 1;
    }

    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    if (ctx0.count != 1 || ctx1.count != 0 || hw.req_cnt != 2 || hw.last_buf != b1) {
        fprintf(stderr, "FAIL mrng_multi_client_queue[dispatch0]: c0=%d c1=%d req=%d\n",
                ctx0.count, ctx1.count, hw.req_cnt);
        return 1;
    }

    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    if (ctx1.count != 1 || ctx1.num != 3) {
        fprintf(stderr, "FAIL mrng_multi_client_queue[dispatch1]: c1=%d num=%u\n",
                ctx1.count, (unsigned)ctx1.num);
        return 1;
    }

    vsf_rng_fini(&c0.use_as__vsf_rng_t);
    if (hw.fini_cnt != 0) {
        fprintf(stderr, "FAIL mrng_multi_client_queue[fini0]: fini_cnt=%d\n", hw.fini_cnt);
        return 1;
    }
    vsf_rng_fini(&c1.use_as__vsf_rng_t);
    if (hw.fini_cnt != 1 || mux.init_mask != 0) {
        fprintf(stderr, "FAIL mrng_multi_client_queue[fini1]: fini_cnt=%d mask=0x%x\n",
                hw.fini_cnt, (unsigned)mux.init_mask);
        return 1;
    }

    printf("PASS mrng_multi_client_queue\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_init_fail_rollback() | test_multi_client_queue();
    }
    if (strcmp(argv[1], "init_fail_rollback") == 0) {
        return test_init_fail_rollback();
    }
    if (strcmp(argv[1], "multi_client_queue") == 0) {
        return test_multi_client_queue();
    }
    return 2;
}
