/* @cbmc cfg=hal unwind=4 lower_plooc=true extra_args=-DVSF_HAL_USE_RNG=ENABLED,-DVSF_HAL_USE_MULTIPLEX_RNG=ENABLED,-DVSF_MULTIPLEXER_RNG_CFG_CALL_PREFIX=mock,-DVSF_MULTIPLEX_RNG_PROTECT_LEVEL=none,-DVSF_CBMC_USE_HAL_ASSERT_HOOK=1,-std=gnu11 sources=source/hal/driver/common/rng/multiplex_rng.c,source/utilities/template/vsf_list.c,source/hal/arch/vsf_arch_abstraction.c */
/* Direct-link CBMC proof for real VSF hal/driver/common/rng/multiplex_rng.c:
 * proves init_mask rollback on init failure, re-entrancy rejection without
 * overwriting request fields + callback snapshot under lock, fini unlink for
 * both active and queued instances, and queue drain on start failure. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_RNG_CFG_FUNCTION_RENAME DISABLED
#define __VSF_RNG_MULTIPLEX_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include "hal/driver/common/rng/multiplex_rng.h"

typedef struct mock_hw_rng_t {
    vsf_rng_t base;
    bool fail_next_init;
    bool fail_next_req;
    bool fail_all_req;
    uint32_t init_cnt;
    uint32_t fini_cnt;
    uint32_t req_cnt;
    uint32_t *last_buf;
    uint32_t last_num;
    void *last_param;
    vsf_rng_on_ready_callback_t *last_cb;
} mock_hw_rng_t;

typedef struct rng_cb_ctx_t {
    uint32_t count;
    uint32_t *buf;
    uint32_t num;
    vsf_multiplex_rng_t *resubmit_rng;
    uint32_t *next_buf;
    uint32_t next_num;
    vsf_err_t resubmit_err;
} rng_cb_ctx_t;

static bool g_expect_hal_assert = false;
static uint32_t g_hal_assert_failures = 0u;

bool vsf_cbmc_hal_allow_assert(void)
{
    if (g_expect_hal_assert) {
        g_hal_assert_failures++;
        return true;
    }
    return false;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

vsf_err_t mock_rng_init(mock_rng_t *rng_ptr)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)rng_ptr;
    m->init_cnt++;
    if (m->fail_next_init) {
        m->fail_next_init = false;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

void mock_rng_fini(mock_rng_t *rng_ptr)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)rng_ptr;
    m->fini_cnt++;
}

vsf_rng_capability_t mock_rng_capability(mock_rng_t *rng_ptr)
{
    (void)rng_ptr;
    vsf_rng_capability_t cap = { 0 };
    return cap;
}

vsf_err_t mock_rng_generate_request(mock_rng_t *rng_ptr, uint32_t *buffer, uint32_t num,
                                    void *param, vsf_rng_on_ready_callback_t *on_ready_cb)
{
    mock_hw_rng_t *m = (mock_hw_rng_t *)rng_ptr;
    m->req_cnt++;
    if (m->fail_all_req || m->fail_next_req) {
        m->fail_next_req = false;
        return VSF_ERR_FAIL;
    }
    m->last_buf = buffer;
    m->last_num = num;
    m->last_param = param;
    m->last_cb = on_ready_cb;
    return VSF_ERR_NONE;
}

vsf_err_t mock_rng_ctrl(mock_rng_t *rng_ptr, vsf_rng_ctrl_t ctrl, void *param)
{
    (void)rng_ptr;
    (void)ctrl;
    (void)param;
    return VSF_ERR_NONE;
}

static void on_rng_ready(void *param, uint32_t *buffer, uint32_t num)
{
    rng_cb_ctx_t *ctx = (rng_cb_ctx_t *)param;
    ctx->count++;
    ctx->buf = buffer;
    ctx->num = num;
    if ((ctx->resubmit_rng != NULL) && (ctx->count == 1u)) {
        ctx->resubmit_err = vsf_multiplex_rng_generate_request(
            ctx->resubmit_rng, ctx->next_buf, ctx->next_num, ctx, on_rng_ready);
    }
}

static void on_rng_bad(void *param, uint32_t *buffer, uint32_t num)
{
    (void)param;
    (void)buffer;
    (void)num;
    __CPROVER_assert(false, "detached or rejected callback must never execute");
}

static void scenario_init_rollback(void)
{
    mock_hw_rng_t hw = { .fail_next_init = true };
    vsf_multiplexer_rng_t mux = { .rng_ptr = &hw.base };
    vsf_multiplex_rng_t c0 = { .multiplexer = &mux };

    __CPROVER_assert(vsf_multiplex_rng_init(&c0) == VSF_ERR_FAIL, "init propagates hw failure");
    __CPROVER_assert(hw.init_cnt == 1u && mux.init_mask == 0u,
                     "init failure rolls back init_mask bit");

    __CPROVER_assert(vsf_multiplex_rng_init(&c0) == VSF_ERR_NONE, "retry init succeeds");
    __CPROVER_assert(hw.init_cnt == 2u && mux.init_mask == 1u && c0.id == 0u,
                     "retry reuses rolled-back id 0");

    vsf_multiplex_rng_fini(&c0);
    __CPROVER_assert(hw.fini_cnt == 1u && mux.init_mask == 0u, "fini cleans up");
}

static void scenario_reentrancy_and_snapshot(void)
{
    mock_hw_rng_t hw = { 0 };
    vsf_multiplexer_rng_t mux = { .rng_ptr = &hw.base };
    vsf_multiplex_rng_t c0 = { .multiplexer = &mux };
    vsf_multiplex_rng_t c1 = { .multiplexer = &mux };
    __CPROVER_assert(vsf_multiplex_rng_init(&c0) == VSF_ERR_NONE, "init c0");
    __CPROVER_assert(vsf_multiplex_rng_init(&c1) == VSF_ERR_NONE, "init c1");

    uint32_t b0[2] = { 0 }, b1[2] = { 0 }, b_bad[2] = { 0 }, b_next[2] = { 0 };
    rng_cb_ctx_t ctx0 = { .resubmit_rng = &c0, .next_buf = b_next, .next_num = 4u, .resubmit_err = VSF_ERR_FAIL };
    rng_cb_ctx_t ctx1 = { 0 };
    rng_cb_ctx_t ctx_bad = { 0 };

    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c0, b0, 2u, &ctx0, on_rng_ready) == VSF_ERR_NONE,
                     "start c0");
    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c1, b1, 3u, &ctx1, on_rng_ready) == VSF_ERR_NONE,
                     "queue c1");

    g_expect_hal_assert = true;
    g_hal_assert_failures = 0u;
    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c0, b_bad, 99u, &ctx_bad, on_rng_bad) == VSF_ERR_FAIL,
                     "reentrant active request rejected");
    __CPROVER_assert(g_hal_assert_failures > 0u, "reentrancy triggers VSF_HAL_ASSERT");
    __CPROVER_assert(c0.request.buffer == b0 && c0.request.param == &ctx0 && c0.request.on_ready_cb == on_rng_ready,
                     "reentrant reject preserves active request fields");
    g_expect_hal_assert = false;

    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    __CPROVER_assert(ctx0.count == 1u && ctx0.buf == b0 && ctx0.num == 2u,
                     "snapshotted c0 callback runs with original args");
    __CPROVER_assert(ctx0.resubmit_err == VSF_ERR_NONE && mux.req_m_rng == &c1,
                     "callback resubmit succeeds while c1 is active");

    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    __CPROVER_assert(ctx1.count == 1u && ctx1.num == 3u && mux.req_m_rng == &c0 && hw.last_buf == b_next,
                     "c1 completes and advances to resubmitted c0");

    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    __CPROVER_assert(ctx0.count == 2u && ctx0.buf == b_next && ctx0.num == 4u && mux.req_m_rng == NULL,
                     "resubmitted c0 completes and clears active slot");
}

static void scenario_fini_unlink(void)
{
    mock_hw_rng_t hw = { 0 };
    vsf_multiplexer_rng_t mux = { .rng_ptr = &hw.base };
    vsf_multiplex_rng_t c0 = { .multiplexer = &mux };
    vsf_multiplex_rng_t c1 = { .multiplexer = &mux };
    vsf_multiplex_rng_t c2 = { .multiplexer = &mux };

    __CPROVER_assert(vsf_multiplex_rng_init(&c0) == VSF_ERR_NONE, "init c0");
    __CPROVER_assert(vsf_multiplex_rng_init(&c1) == VSF_ERR_NONE, "init c1");
    __CPROVER_assert(vsf_multiplex_rng_init(&c2) == VSF_ERR_NONE, "init c2");

    uint32_t b0[1] = { 0 }, b1[1] = { 0 }, b2[1] = { 0 };
    rng_cb_ctx_t ctx2 = { 0 };

    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c0, b0, 1u, NULL, on_rng_bad) == VSF_ERR_NONE, "start c0");
    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c1, b1, 1u, NULL, on_rng_bad) == VSF_ERR_NONE, "queue c1");
    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c2, b2, 1u, &ctx2, on_rng_ready) == VSF_ERR_NONE, "queue c2");

    vsf_multiplex_rng_fini(&c1);
    vsf_multiplex_rng_fini(&c0);
    __CPROVER_assert(mux.req_m_rng == NULL && hw.fini_cnt == 0u,
                     "fini clears active req_m_rng and keeps hw alive for c2");

    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    __CPROVER_assert(mux.req_m_rng == &c2 && hw.last_buf == b2,
                     "in-flight completion skips detached c0/c1 and starts c2");

    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    __CPROVER_assert(ctx2.count == 1u && mux.req_m_rng == NULL, "c2 completes cleanly");

    vsf_multiplex_rng_fini(&c2);
    __CPROVER_assert(hw.fini_cnt == 1u && mux.init_mask == 0u, "last fini tears down hw");
}

static void scenario_start_fail_drain(void)
{
    mock_hw_rng_t hw = { .fail_next_req = true };
    vsf_multiplexer_rng_t mux = { .rng_ptr = &hw.base };
    vsf_multiplex_rng_t c0 = { .multiplexer = &mux };
    vsf_multiplex_rng_t c1 = { .multiplexer = &mux };
    vsf_multiplex_rng_t c2 = { .multiplexer = &mux };

    __CPROVER_assert(vsf_multiplex_rng_init(&c0) == VSF_ERR_NONE, "init c0");
    __CPROVER_assert(vsf_multiplex_rng_init(&c1) == VSF_ERR_NONE, "init c1");
    __CPROVER_assert(vsf_multiplex_rng_init(&c2) == VSF_ERR_NONE, "init c2");

    uint32_t b0[1] = { 0 }, b1[1] = { 0 }, b2[1] = { 0 };
    rng_cb_ctx_t ctx0 = { 0 }, ctx1 = { 0 }, ctx2 = { 0 };

    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c0, b0, 1u, &ctx0, on_rng_ready) == VSF_ERR_FAIL,
                     "initial start failure propagates error");
    __CPROVER_assert(mux.req_m_rng == NULL, "start failure releases active slot");

    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c0, b0, 1u, &ctx0, on_rng_ready) == VSF_ERR_NONE, "start c0");
    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c1, b1, 1u, &ctx1, on_rng_ready) == VSF_ERR_NONE, "queue c1");
    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c2, b2, 1u, &ctx2, on_rng_ready) == VSF_ERR_NONE, "queue c2");

    hw.fail_next_req = true;
    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    __CPROVER_assert(ctx0.count == 1u && mux.req_m_rng == &c2 && hw.last_buf == b2,
                     "c1 start failure drains to c2");

    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    __CPROVER_assert(ctx2.count == 1u && ctx1.count == 0u && mux.req_m_rng == NULL,
                     "c2 completes and failed c1 was skipped");

    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c0, b0, 1u, &ctx0, on_rng_ready) == VSF_ERR_NONE, "restart c0");
    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c1, b1, 1u, &ctx1, on_rng_ready) == VSF_ERR_NONE, "requeue c1");
    hw.fail_all_req = true;
    hw.last_cb(hw.last_param, hw.last_buf, hw.last_num);
    __CPROVER_assert(mux.req_m_rng == NULL, "all-fail drain leaves multiplexer idle");
    hw.fail_all_req = false;
    __CPROVER_assert(vsf_multiplex_rng_generate_request(&c0, b0, 1u, &ctx0, on_rng_ready) == VSF_ERR_NONE,
                     "multiplexer accepts new request after all-fail drain");
    __CPROVER_assert(mux.req_m_rng == &c0, "new request becomes active");
}

int main(void)
{
    uint8_t mode = __nondet_u8();
    __CPROVER_assume(mode < 4u);

    if (mode == 0u) {
        scenario_init_rollback();
    } else if (mode == 1u) {
        scenario_reentrancy_and_snapshot();
    } else if (mode == 2u) {
        scenario_fini_unlink();
    } else {
        scenario_start_fail_drain();
    }
    return 0;
}
