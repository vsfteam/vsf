/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "./vsf_spec_internal.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED)

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_spec_loop_ctx_t {
    bool in_loop;
    uint16_t start_idx;
    uint32_t rem;
} vsf_spec_loop_ctx_t;

/*============================ PROTOTYPES ====================================*/

static bool __vsf_spec_tag_matches(const char *inst_tag, const char *req_tag);
static bool __vsf_spec_case_needs_err_inject(const vsf_spec_case_t *spec_case);
static bool __vsf_spec_pop_event(vsf_spec_state_t *state, uint32_t expect_mask, uint32_t *ev_out);
static bool __vsf_spec_default_cleanup(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                       vsf_spec_state_t *state, uint32_t timeout_ms);
static void __vsf_spec_assert_eq(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, const vsf_spec_case_t *spec_case,
                                 uint16_t step_idx, const vsf_spec_resolved_step_t *step, int32_t expect,
                                 int32_t actual);
static void __vsf_spec_init_state(vsf_spec_runner_t *runner, vsf_test_ctx_t *ctx, vsf_spec_state_t *state);
static void __vsf_spec_exec_wait_cb(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                    vsf_spec_state_t *state, const vsf_spec_case_t *spec_case, uint16_t idx,
                                    const vsf_spec_resolved_step_t *step);
static void __vsf_spec_exec_expect_data(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                        vsf_spec_state_t *state, const vsf_spec_case_t *spec_case, uint16_t idx,
                                        const vsf_spec_resolved_step_t *step);
static void __vsf_spec_exec_poll_en_dis(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                        vsf_spec_state_t *state, const vsf_spec_case_t *spec_case, uint16_t idx,
                                        const vsf_spec_resolved_step_t *step);
static void __vsf_spec_exec_start_op(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                     vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step);
static void __vsf_spec_exec_single_step(vsf_spec_runner_t *runner, vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops,
                                        void *inst_ptr, const vsf_spec_case_t *spec_case, vsf_spec_state_t *state,
                                        uint16_t *idx_io, vsf_spec_loop_ctx_t *loop);
static void __vsf_spec_finish_case(vsf_spec_runner_t *runner, vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops,
                                   void *inst_ptr, vsf_spec_state_t *state);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

_Static_assert(offsetof(vsf_spec_state_t, tx_buf) == 0u, "tx_buf must sit at start of vsf_spec_state_t");
_Static_assert((offsetof(vsf_spec_state_t, rx_buf) % 16u) == 0u, "rx_buf must be 16-byte aligned");
_Static_assert((offsetof(vsf_spec_state_t, rx_expect_buf) % 16u) == 0u, "rx_expect_buf must be 16-byte aligned");
_Static_assert((VSF_SPEC_BUF_SIZE >= 256u) && ((VSF_SPEC_BUF_SIZE % 16u) == 0u),
               "VSF_SPEC_BUF_SIZE must be >= 256 and 16-byte aligned");
_Static_assert(sizeof(((vsf_spec_state_t *)0)->tx_buf) == VSF_SPEC_BUF_SIZE, "tx_buf must match VSF_SPEC_BUF_SIZE");
_Static_assert(sizeof(((vsf_spec_state_t *)0)->rx_buf) == VSF_SPEC_BUF_SIZE, "rx_buf must match VSF_SPEC_BUF_SIZE");

/*============================ IMPLEMENTATION ================================*/

uintptr_t vsf_spec_irq_lock(const vsf_test_t *eng)
{
    const vsf_test_t *resolved = (eng != NULL) ? eng : vsf_test_active();
    if ((resolved != NULL) && (resolved->port != NULL) && (resolved->port->irq_lock != NULL)) {
        return resolved->port->irq_lock(resolved->port->target);
    }
    return 0u;
}

void vsf_spec_irq_unlock(const vsf_test_t *eng, uintptr_t state)
{
    const vsf_test_t *resolved = (eng != NULL) ? eng : vsf_test_active();
    if ((resolved != NULL) && (resolved->port != NULL) && (resolved->port->irq_unlock != NULL)) {
        resolved->port->irq_unlock(resolved->port->target, state);
    }
}

void vsf_spec_wdt_feed(vsf_test_ctx_t *ctx)
{
    if ((ctx != NULL) && (ctx->engine != NULL) && (ctx->engine->port != NULL) &&
        (ctx->engine->port->wdt_feed != NULL)) {
        ctx->engine->port->wdt_feed(ctx->engine->port->target);
    }
}

void vsf_spec_delay_with_wdt(vsf_test_ctx_t *ctx, uint32_t ms)
{
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
    uint32_t rem = ms;
    while (rem > 0u) {
        uint32_t slice = (rem > 10u) ? 10u : rem;
        vsf_test_delay_ms_ctx(eng, slice);
        vsf_spec_wdt_feed(ctx);
        rem -= slice;
    }
}

static bool __vsf_spec_tag_matches(const char *inst_tag, const char *req_tag)
{
    if ((inst_tag == NULL) || (req_tag == NULL)) {
        return false;
    }
    if (strcmp(inst_tag, req_tag) == 0) {
        return true;
    }
    if ((strncmp(inst_tag, "hal.", 4u) == 0) && (strcmp(inst_tag + 4u, req_tag) == 0)) {
        return true;
    }
    return false;
}

static bool __vsf_spec_case_needs_err_inject(const vsf_spec_case_t *spec_case)
{
    VSF_ASSERT(spec_case != NULL);
    if (spec_case->steps == NULL) {
        return false;
    }
    for (uint16_t i = 0u; i < spec_case->step_count; i++) {
        if (spec_case->steps[i].op == (uint8_t)VSF_SPEC_OP_INJECT_ERR_EVENT) {
            return true;
        }
    }
    return false;
}

static bool __vsf_spec_pop_event(vsf_spec_state_t *state, uint32_t expect_mask, uint32_t *ev_out)
{
    VSF_ASSERT(state != NULL);
    bool found = false;
    vsf_test_t *eng = (state->runner != NULL) ? state->runner->engine : NULL;
    vsf_spec_irq_state_t orig = vsf_spec_irq_lock(eng);
    if (state->evt_count > 0u) {
        uint8_t idx = state->evt_tail;
        for (uint8_t i = 0u; i < state->evt_count; i++) {
            uint32_t ev = state->evt_ring[idx];
            if ((expect_mask == 0u) || ((ev & expect_mask) != 0u)) {
                for (uint8_t j = i; (uint8_t)(j + 1u) < state->evt_count; j++) {
                    uint8_t cur = (uint8_t)((state->evt_tail + j) % VSF_SPEC_EVT_RING_CAP);
                    uint8_t nxt = (uint8_t)((state->evt_tail + j + 1u) % VSF_SPEC_EVT_RING_CAP);
                    state->evt_ring[cur] = state->evt_ring[nxt];
                }
                state->evt_head = (uint8_t)((state->evt_head + VSF_SPEC_EVT_RING_CAP - 1u) % VSF_SPEC_EVT_RING_CAP);
                state->evt_count--;
                if (ev_out != NULL) {
                    *ev_out = ev;
                }
                found = true;
                break;
            }
            idx = (uint8_t)((idx + 1u) % VSF_SPEC_EVT_RING_CAP);
        }
    }
    vsf_spec_irq_unlock(eng, orig);
    return found;
}

static bool __vsf_spec_default_cleanup(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                       vsf_spec_state_t *state, uint32_t timeout_ms)
{
    const char *unused_skip = NULL;
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;

    VSF_ASSERT(ops != NULL);
    VSF_ASSERT(ops->exec_step != NULL);
    VSF_ASSERT(state != NULL);

    if (state->xfer_active != 0u) {
        vsf_spec_resolved_step_t cancel_step = {
            .op = (uint8_t)VSF_SPEC_OP_CANCEL,
            .flags = 0u,
            .arg0 = 0u,
            .arg1 = 0u,
        };
        vsf_err_t cancel_err = ops->exec_step(inst_ptr, state, &cancel_step, &unused_skip);
        VSF_UNUSED_PARAM(cancel_err);

        uint64_t t0_us = vsf_test_uptime_us_ctx(eng);
        uint64_t limit_us = (uint64_t)timeout_ms * 1000ULL;
        uint32_t polls = 0u;
        vsf_spec_resolved_step_t busy_step = {
            .op = (uint8_t)VSF_SPEC_OP_EXPECT_BUSY,
            .flags = 0u,
            .arg0 = 0u,
            .arg1 = 0u,
        };
        while (true) {
            state->busy = 0u;
            vsf_err_t busy_err = ops->exec_step(inst_ptr, state, &busy_step, &unused_skip);
            VSF_UNUSED_PARAM(busy_err);
            if ((state->busy == 0u) && (state->cb_in_flight == 0u)) {
                state->xfer_active = 0u;
                break;
            }
            if (vsf_test_has_uptime_ctx(eng)) {
                if ((vsf_test_uptime_us_ctx(eng) - t0_us) >= limit_us) {
                    return false;
                }
            } else if (polls >= timeout_ms) {
                return false;
            }
            vsf_test_delay_ms_ctx(eng, 1u);
            vsf_spec_wdt_feed(ctx);
            polls++;
        }
    }

    if (state->irq_mask_enabled != 0u) {
        vsf_spec_resolved_step_t irq_dis_step = {
            .op = (uint8_t)VSF_SPEC_OP_IRQ_DISABLE,
            .flags = 0u,
            .arg0 = 0u,
            .arg1 = state->irq_mask_enabled,
        };
        vsf_err_t irq_err = ops->exec_step(inst_ptr, state, &irq_dis_step, &unused_skip);
        VSF_UNUSED_PARAM(irq_err);
        state->irq_mask_enabled = 0u;
    }

    if (state->enabled != 0u) {
        vsf_spec_resolved_step_t dis_step = {
            .op = (uint8_t)VSF_SPEC_OP_DISABLE,
            .flags = 0u,
            .arg0 = 0u,
            .arg1 = 0u,
        };
        vsf_err_t err = VSF_ERR_NOT_READY;
        uint32_t polls = 0u;
        while ((err == VSF_ERR_NOT_READY) && (polls < VSF_SPEC_DISABLE_MAX_POLLS)) {
            err = ops->exec_step(inst_ptr, state, &dis_step, &unused_skip);
            if (err == VSF_ERR_NONE) {
                break;
            }
            if (err == VSF_ERR_BUSY) {
                return false;
            }
            vsf_test_delay_ms_ctx(eng, 1u);
            vsf_spec_wdt_feed(ctx);
            polls++;
        }
        if (err != VSF_ERR_NONE) {
            return false;
        }
        state->enabled = 0u;
    }

    if (state->inited != 0u) {
        vsf_spec_resolved_step_t fini_step = {
            .op = (uint8_t)VSF_SPEC_OP_FINI,
            .flags = 0u,
            .arg0 = 0u,
            .arg1 = 0u,
        };
        vsf_err_t fini_err = ops->exec_step(inst_ptr, state, &fini_step, &unused_skip);
        VSF_UNUSED_PARAM(fini_err);
        state->inited = 0u;
    }

    return true;
}

static void __vsf_spec_assert_eq(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, const vsf_spec_case_t *spec_case,
                                 uint16_t step_idx, const vsf_spec_resolved_step_t *step, int32_t expect,
                                 int32_t actual)
{
    if (actual != expect) {
        vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
        vsf_test_printf_ctx(eng, "HAL_SPEC FAIL periph=%s case=%s step=%u op=%s expect=%ld actual=%ld\n",
                            (ops != NULL && ops->periph_name != NULL) ? ops->periph_name : "unknown",
                            (spec_case != NULL && spec_case->name != NULL) ? spec_case->name : "unknown",
                            (unsigned)step_idx, vsf_spec_op_name(step->op), (long)expect, (long)actual);
        VSF_TEST_ASSERT_EQ_CTX(ctx, actual, expect);
    }
}

void vsf_spec_runner_init(vsf_spec_runner_t *runner, vsf_spec_state_t *state)
{
    VSF_ASSERT(runner != NULL);
    VSF_ASSERT(state != NULL);
    memset(runner, 0, sizeof(*runner));
    runner->state = state;
    runner->max_wait_budget_ms = VSF_SPEC_CFG_MAX_WAIT_BUDGET_MS;
}

void vsf_spec_register_sim_hook(vsf_spec_runner_t *runner, vsf_spec_sim_hook_t hook)
{
    VSF_ASSERT(runner != NULL);
    runner->sim_hook = hook;
}

bool vsf_spec_is_mock(const vsf_spec_runner_t *runner)
{
    return (runner != NULL) && (runner->sim_hook != NULL);
}

bool vsf_spec_register_ops(vsf_spec_runner_t *runner, const vsf_spec_ops_t *ops)
{
    VSF_ASSERT(runner != NULL);
    if ((ops == NULL) || (ops->periph_name == NULL) || (ops->periph_name[0] == '\0') || (ops->exec_step == NULL)) {
        return false;
    }
    for (uint16_t i = 0u; i < runner->ops_count; i++) {
        if ((runner->ops[i] == ops) || (strcmp(runner->ops[i]->periph_name, ops->periph_name) == 0)) {
            runner->ops[i] = ops;
            return true;
        }
    }
    if (runner->ops_count >= VSF_SPEC_MAX_OPS) {
        return false;
    }
    runner->ops[runner->ops_count++] = ops;
    return true;
}

const vsf_spec_ops_t *vsf_spec_find_ops(const vsf_spec_runner_t *runner, const char *periph_name)
{
    VSF_ASSERT(runner != NULL);
    if ((periph_name == NULL) || (periph_name[0] == '\0')) {
        return NULL;
    }
    for (uint16_t i = 0u; i < runner->ops_count; i++) {
        if ((runner->ops[i] != NULL) && (strcmp(runner->ops[i]->periph_name, periph_name) == 0)) {
            return runner->ops[i];
        }
    }
    return NULL;
}

void vsf_spec_set_sync_callbacks(vsf_spec_runner_t *runner, vsf_spec_peer_fn_t signal_peer,
                                 vsf_spec_peer_fn_t wait_peer, vsf_spec_sync_disarm_fn_t sync_disarm, void *sync_target)
{
    VSF_ASSERT(runner != NULL);
    runner->signal_peer = signal_peer;
    runner->wait_peer = wait_peer;
    runner->sync_disarm = sync_disarm;
    runner->sync_target = sync_target;
}

bool vsf_spec_is_pool_locked(const vsf_spec_runner_t *runner)
{
    VSF_ASSERT(runner != NULL);
    return runner->pool_locked;
}

void vsf_spec_on_irq(vsf_spec_state_t *state, uint32_t event_mask, bool clear_busy)
{
    VSF_ASSERT(state != NULL);
    vsf_test_t *eng = (state->runner != NULL) ? state->runner->engine : NULL;
    vsf_spec_irq_state_t orig = vsf_spec_irq_lock(eng);
    state->cb_in_flight++;
    state->cb_cnt++;
    state->cb_mask_accum |= event_mask;
    if (state->evt_count < VSF_SPEC_EVT_RING_CAP) {
        state->evt_ring[state->evt_head] = event_mask;
        state->evt_head = (uint8_t)((state->evt_head + 1u) % VSF_SPEC_EVT_RING_CAP);
        state->evt_count++;
    } else {
        state->evt_overflow = 1u;
    }
    if (clear_busy) {
        state->busy = 0u;
        state->xfer_active = 0u;
    }
    state->cb_in_flight--;
    vsf_spec_irq_unlock(eng, orig);
}

void *vsf_spec_find_inst(vsf_test_ctx_t *ctx, const char *cap_tag, uint16_t index)
{
    if ((ctx == NULL) || (cap_tag == NULL)) {
        VSF_TEST_SKIP_CTX(ctx, "no_inst");
        return NULL;
    }
    if ((index == 0u) && (ctx->inst != NULL) && __vsf_spec_tag_matches(ctx->inst->cap_tag, cap_tag)) {
        return ctx->inst->handle;
    }
    if (ctx->engine != NULL) {
        uint16_t matched = 0u;
        for (uint16_t i = 0u; i < ctx->engine->instance_count; i++) {
            const vsf_test_inst_t *inst = ctx->engine->instances[i];
            if ((inst != NULL) && __vsf_spec_tag_matches(inst->cap_tag, cap_tag)) {
                if (matched == index) {
                    return inst->handle;
                }
                matched++;
            }
        }
    }
    char skip_reason[48];
    snprintf(skip_reason, sizeof(skip_reason), "no_inst:%s", cap_tag);
    VSF_TEST_SKIP_CTX(ctx, skip_reason);
    return NULL;
}

static void __vsf_spec_init_state(vsf_spec_runner_t *runner, vsf_test_ctx_t *ctx, vsf_spec_state_t *state)
{
    memset(state, 0, sizeof(*state));
    state->prng_initial_seed = VSF_SPEC_PRNG_DEFAULT_SEED;
    state->prng_state = VSF_SPEC_PRNG_DEFAULT_SEED;
    state->runner = ctx;
    state->spec_runner = runner;

    state->role = vsf_spec_parse_role(vsf_test_param_get_ctx(ctx, "role", NULL), (uint32_t)VSF_SPEC_ROLE_MASTER);
    state->spi_mode = vsf_spec_parse_spi_mode(vsf_test_param_get_ctx(ctx, "mode", NULL), 0u);
    state->clock_hz = (uint32_t)vsf_test_param_get_int_ctx(ctx, "clock_hz", 1000000L);
    long wait_kv = vsf_test_param_get_int_ctx(ctx, "wait_ms", -1L);
    if (wait_kv > 0L) {
        state->wait_ms = (uint32_t)wait_kv;
    } else {
        state->wait_ms = (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? 2000u : 500u;
    }
    state->allow_sync_cb = (uint8_t)(vsf_test_param_get_int_ctx(ctx, "allow_sync_cb", 1L) != 0L);
    state->loopback = (uint8_t)(vsf_test_param_get_int_ctx(ctx, "loopback", 0L) != 0L);

    vsf_spec_fill_pattern(state->tx_buf, sizeof(state->tx_buf), vsf_test_param_get_ctx(ctx, "tx_pat", NULL),
                          (uint32_t)VSF_SPEC_PAT_DEFAULT);
    const char *rx_pat = vsf_test_param_get_ctx(ctx, "rx_expect_pat", NULL);
    if ((rx_pat != NULL) && (rx_pat[0] != '\0')) {
        vsf_spec_fill_pattern(state->rx_expect_buf, sizeof(state->rx_expect_buf), rx_pat,
                              (uint32_t)VSF_SPEC_PAT_DEFAULT);
    } else {
        memcpy(state->rx_expect_buf, state->tx_buf, sizeof(state->rx_expect_buf));
    }
}

static void __vsf_spec_exec_wait_cb(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                    vsf_spec_state_t *state, const vsf_spec_case_t *spec_case, uint16_t idx,
                                    const vsf_spec_resolved_step_t *step)
{
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
    uint32_t timeout_ms = (step->arg0 > 0u) ? step->arg0 : state->wait_ms;
    uint32_t expect_mask = step->arg1;
    uint32_t ev = 0u;
    uint64_t t0_us = vsf_test_uptime_us_ctx(eng);
    uint64_t limit_us = (uint64_t)timeout_ms * 1000ULL;
    uint32_t polls = 0u;
    bool got_cb = false;

    while (true) {
        if (__vsf_spec_pop_event(state, expect_mask, &ev)) {
            got_cb = true;
            break;
        }
        if (vsf_test_has_uptime_ctx(eng)) {
            if ((vsf_test_uptime_us_ctx(eng) - t0_us) >= limit_us) {
                break;
            }
        } else if (polls >= timeout_ms) {
            break;
        }
        vsf_test_delay_ms_ctx(eng, 1u);
        vsf_spec_wdt_feed(ctx);
        polls++;
    }

    if (state->evt_overflow != 0u) {
        vsf_test_printf_ctx(eng, "SPEC FAIL periph=%s case=%s step=%u op=WAIT_CB event ring overflow\n",
                            (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                            (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)idx);
        VSF_TEST_ASSERT_CTX(ctx, state->evt_overflow == 0u);
        return;
    }
    if (!got_cb) {
        vsf_test_printf_ctx(
            eng, "SPEC FAIL periph=%s case=%s step=%u op=WAIT_CB timeout_ms=%lu expect_mask=0x%lx cb_cnt=%lu\n",
            (ops->periph_name != NULL) ? ops->periph_name : "unknown",
            (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)idx, (unsigned long)timeout_ms,
            (unsigned long)expect_mask, (unsigned long)state->cb_cnt);
        VSF_TEST_ASSERT_CTX(ctx, got_cb);
        return;
    }
    if (ops->sync_xfer_cnt != NULL) {
        ops->sync_xfer_cnt(inst_ptr, state);
        VSF_TEST_METRIC_CTX(ctx, "tx_cnt", "%lu", (unsigned long)state->actual_tx_cnt);
        VSF_TEST_METRIC_CTX(ctx, "rx_cnt", "%lu", (unsigned long)state->actual_rx_cnt);
    }
    if ((state->armed_ts_us > 0u) && vsf_test_has_uptime_ctx(eng)) {
        uint64_t elapsed_us = vsf_test_uptime_us_ctx(eng) - state->armed_ts_us;
        VSF_TEST_METRIC_CTX(ctx, "xfer_us", "%llu", (unsigned long long)elapsed_us);
        state->armed_ts_us = 0u;
    }
}

static void __vsf_spec_exec_expect_data(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                        vsf_spec_state_t *state, const vsf_spec_case_t *spec_case, uint16_t idx,
                                        const vsf_spec_resolved_step_t *step)
{
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
    if (ops->sync_xfer_cnt != NULL) {
        ops->sync_xfer_cnt(inst_ptr, state);
    }
    bool is_sym_max = ((step->flags & VSF_SPEC_FLAG_ARG0_SYM_LEN) != 0u) && (step->arg0 == (uint32_t)VSF_SPEC_LEN_MAX);
    uint32_t exp_len = is_sym_max ? ((state->last_read_len > 0u) ? state->last_read_len : state->tx_len) : step->arg0;
    if (exp_len == 0u) {
        return;
    }
    if (state->rx_len == 0u) {
        vsf_test_printf_ctx(eng, "SPEC FAIL periph=%s case=%s step=%u op=EXPECT_DATA rx_len=0 expect=%lu\n",
                            (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                            (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)idx,
                            (unsigned long)exp_len);
        VSF_TEST_ASSERT_CTX(ctx, state->rx_len > 0u);
        return;
    }
    __vsf_spec_assert_eq(ctx, ops, spec_case, idx, step, (int32_t)exp_len, (int32_t)state->rx_len);
    if ((ctx != NULL) && ctx->finished) {
        return;
    }
    uint32_t off = ((uint32_t)state->buf_offset < (uint32_t)VSF_SPEC_BUF_SIZE) ? (uint32_t)state->buf_offset : 0u;
    uint32_t max_cmp = (uint32_t)VSF_SPEC_BUF_SIZE - off;
    uint32_t cmp_len = (exp_len <= max_cmp) ? exp_len : max_cmp;
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, &state->rx_buf[off], &state->rx_expect_buf[off], cmp_len);
    if ((ctx != NULL) && ctx->finished) {
        return;
    }
    if (state->rx_canary_armed != 0u) {
        for (uint32_t ci = 0u; ci < off; ci++) {
            if (state->rx_buf[ci] != VSF_SPEC_RX_CANARY_BYTE) {
                vsf_test_printf_ctx(eng,
                                    "SPEC FAIL periph=%s case=%s step=%u op=EXPECT_DATA leading canary clobbered at idx=%lu (val=0x%02x)\n",
                                    (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                                    (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)idx,
                                    (unsigned long)ci, (unsigned)state->rx_buf[ci]);
                VSF_TEST_ASSERT_CTX(ctx, state->rx_buf[ci] == VSF_SPEC_RX_CANARY_BYTE);
                return;
            }
        }
        uint32_t tail_end = off + cmp_len + 16u;
        if (tail_end > (uint32_t)VSF_SPEC_BUF_SIZE) {
            tail_end = (uint32_t)VSF_SPEC_BUF_SIZE;
        }
        for (uint32_t ci = off + cmp_len; ci < tail_end; ci++) {
            if (state->rx_buf[ci] != VSF_SPEC_RX_CANARY_BYTE) {
                vsf_test_printf_ctx(eng,
                                    "SPEC FAIL periph=%s case=%s step=%u op=EXPECT_DATA trailing canary clobbered at idx=%lu (len=%lu val=0x%02x)\n",
                                    (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                                    (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)idx,
                                    (unsigned long)ci, (unsigned long)cmp_len, (unsigned)state->rx_buf[ci]);
                VSF_TEST_ASSERT_CTX(ctx, state->rx_buf[ci] == VSF_SPEC_RX_CANARY_BYTE);
                return;
            }
        }
    }
}

static void __vsf_spec_exec_poll_en_dis(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                        vsf_spec_state_t *state, const vsf_spec_case_t *spec_case, uint16_t idx,
                                        const vsf_spec_resolved_step_t *step)
{
    uint32_t max_polls = (step->op == (uint8_t)VSF_SPEC_OP_ENABLE) ? VSF_SPEC_ENABLE_MAX_POLLS
                                                                   : VSF_SPEC_DISABLE_MAX_POLLS;
    uint32_t polls = 0u;
    vsf_err_t err = VSF_ERR_NOT_READY;
    const char *skip_reason = NULL;
    while ((err == VSF_ERR_NOT_READY) && (polls < max_polls)) {
        err = ops->exec_step(inst_ptr, state, step, &skip_reason);
        if (skip_reason != NULL) {
            VSF_TEST_SKIP_CTX(ctx, skip_reason);
            return;
        }
        if (err == VSF_ERR_NOT_READY) {
            vsf_spec_wdt_feed(ctx);
        }
        polls++;
    }
    state->last_err = err;
    __vsf_spec_assert_eq(ctx, ops, spec_case, idx, step, (int32_t)VSF_ERR_NONE, (int32_t)err);
    if ((ctx != NULL) && ctx->finished) {
        return;
    }
    if (step->op == (uint8_t)VSF_SPEC_OP_ENABLE) {
        state->enabled = 1u;
    } else {
        state->enabled = 0u;
        state->xfer_active = 0u;
    }
}

static void __vsf_spec_exec_start_op(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                                     vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step)
{
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
    uint32_t wait_cb_polls = 0u;
    while ((state->cb_in_flight > 0u) && (wait_cb_polls < 50u)) {
        vsf_test_delay_ms_ctx(eng, 1u);
        vsf_spec_wdt_feed(ctx);
        wait_cb_polls++;
    }
    VSF_TEST_ASSERT_CTX(ctx, state->cb_in_flight == 0u);
    if ((ctx != NULL) && ctx->finished) {
        return;
    }
    VSF_TEST_ASSERT_CTX(ctx, state->xfer_active == 0u);
    if ((ctx != NULL) && ctx->finished) {
        return;
    }

    state->xfer_gen++;
    state->active_gen = state->xfer_gen;
    if ((step->op == (uint8_t)VSF_SPEC_OP_START_XFER) || (step->op == (uint8_t)VSF_SPEC_OP_FLASH_READ)) {
        state->rx_len = 0u;
        memset(state->rx_buf, VSF_SPEC_RX_CANARY_BYTE, sizeof(state->rx_buf));
        state->rx_canary_armed = 1u;
    }
    if (step->op == (uint8_t)VSF_SPEC_OP_START_XFER) {
        state->actual_tx_cnt = 0u;
        state->actual_rx_cnt = 0u;
        state->last_read_len = 0u;
    }
    state->xfer_active = 1u;
    state->armed_ts_us = vsf_test_uptime_us_ctx(eng);

    const char *skip_reason = NULL;
    vsf_err_t err = ops->exec_step(inst_ptr, state, step, &skip_reason);
    state->last_err = err;
    if (skip_reason != NULL) {
        state->xfer_active = 0u;
        VSF_TEST_SKIP_CTX(ctx, skip_reason);
        return;
    }
    if (err != VSF_ERR_NONE) {
        state->xfer_active = 0u;
    }
}

static void __vsf_spec_exec_single_step(vsf_spec_runner_t *runner, vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops,
                                        void *inst_ptr, const vsf_spec_case_t *spec_case, vsf_spec_state_t *state,
                                        uint16_t *idx_io, vsf_spec_loop_ctx_t *loop)
{
    uint16_t idx = *idx_io;
    const vsf_spec_step_t *raw_step = &spec_case->steps[idx];
    vsf_spec_resolved_step_t step;
    const char *skip_reason = NULL;
    vsf_spec_wdt_feed(ctx);

    VSF_TEST_ASSERT_CTX(ctx, vsf_spec_resolve_step(raw_step, spec_case->pool, spec_case->pool_count, state, &step));
    if ((ctx != NULL) && ctx->finished) {
        return;
    }

    bool next_is_expect_err = ((idx + 1u) < spec_case->step_count) &&
                              (spec_case->steps[idx + 1u].op == (uint8_t)VSF_SPEC_OP_EXPECT_ERR);

    switch (step.op) {
    case VSF_SPEC_OP_LOOP_BEGIN:
        loop->in_loop = true;
        loop->start_idx = idx;
        loop->rem = step.arg0;
        state->loop_iter = 1u;
        state->loop_used = 1u;
        vsf_spec_wdt_feed(ctx);
        return;
    case VSF_SPEC_OP_LOOP_END:
        if (loop->in_loop && (loop->rem > 1u)) {
            loop->rem--;
            state->loop_iter++;
            *idx_io = loop->start_idx;
            vsf_spec_wdt_feed(ctx);
            return;
        }
        loop->in_loop = false;
        return;
    case VSF_SPEC_OP_SIGNAL_PEER:
        if (runner->signal_peer == NULL) {
            VSF_TEST_ASSERT_CTX(ctx, runner->signal_peer != NULL);
            return;
        }
        runner->signal_peer(ctx, ops, spec_case, idx, state, &step, runner->sync_target);
        return;
    case VSF_SPEC_OP_WAIT_PEER:
        if (runner->wait_peer == NULL) {
            VSF_TEST_ASSERT_CTX(ctx, runner->wait_peer != NULL);
            return;
        }
        runner->wait_peer(ctx, ops, spec_case, idx, state, &step, runner->sync_target);
        return;
    case VSF_SPEC_OP_EXPECT_CPL_EVENT:
        if (runner->sim_hook != NULL) {
            runner->sim_hook(ops->periph_name, inst_ptr, VSF_SPEC_SIM_CPL);
        }
        return;
    case VSF_SPEC_OP_INJECT_ERR_EVENT:
        if (runner->sim_hook == NULL) {
            VSF_TEST_SKIP_CTX(ctx, "err_inject_required");
            return;
        }
        runner->sim_hook(ops->periph_name, inst_ptr, VSF_SPEC_SIM_ERR);
        return;
    case VSF_SPEC_OP_DELAY_MS:
        vsf_spec_delay_with_wdt(ctx, step.arg0);
        return;
    case VSF_SPEC_OP_SET_PATTERN:
        vsf_spec_fill_pattern_u32(state->tx_buf, sizeof(state->tx_buf), step.arg1);
        memcpy(state->rx_expect_buf, state->tx_buf, sizeof(state->rx_expect_buf));
        state->last_err = VSF_ERR_NONE;
        return;
    case VSF_SPEC_OP_SET_SEED: {
        uint32_t seed = (step.arg1 != 0u) ? step.arg1 : VSF_SPEC_PRNG_DEFAULT_SEED;
        state->prng_initial_seed = seed;
        state->prng_state = seed;
        state->prng_iter = 0u;
        state->prng_used = 1u;
        state->last_err = VSF_ERR_NONE;
        return;
    }
    case VSF_SPEC_OP_RAND_RANGE: {
        uint32_t min_v = spec_case->pool[step.arg1 + 0u];
        uint32_t max_v = spec_case->pool[step.arg1 + 1u];
        uint32_t align = spec_case->pool[step.arg1 + 2u];
        uint64_t first = (((uint64_t)min_v + (uint64_t)align - 1ULL) / (uint64_t)align) * (uint64_t)align;
        uint64_t count = (((uint64_t)max_v - first) / (uint64_t)align) + 1ULL;
        uint32_t r = vsf_spec_xorshift32(state);
        state->regs[step.arg0] = (uint32_t)(first + ((uint64_t)r % count) * (uint64_t)align);
        state->prng_used = 1u;
        state->last_err = VSF_ERR_NONE;
        return;
    }
    case VSF_SPEC_OP_WAIT_CB:
        __vsf_spec_exec_wait_cb(ctx, ops, inst_ptr, state, spec_case, idx, &step);
        return;
    case VSF_SPEC_OP_EXPECT_BUSY:
        state->last_err = ops->exec_step(inst_ptr, state, &step, &skip_reason);
        if (skip_reason != NULL) {
            VSF_TEST_SKIP_CTX(ctx, skip_reason);
            return;
        }
        __vsf_spec_assert_eq(ctx, ops, spec_case, idx, &step, (int32_t)step.arg0, (int32_t)state->busy);
        return;
    case VSF_SPEC_OP_EXPECT_CB_CNT:
        __vsf_spec_assert_eq(ctx, ops, spec_case, idx, &step, (int32_t)step.arg0, (int32_t)state->cb_cnt);
        return;
    case VSF_SPEC_OP_EXPECT_ERR: {
        int32_t expect_err = (step.arg1 != 0u) ? (int32_t)step.arg1 : (int32_t)(int16_t)step.arg0;
        __vsf_spec_assert_eq(ctx, ops, spec_case, idx, &step, expect_err, (int32_t)state->last_err);
        return;
    }
    case VSF_SPEC_OP_EXPECT_TX_CNT: {
        if (ops->sync_xfer_cnt != NULL) {
            ops->sync_xfer_cnt(inst_ptr, state);
        }
        bool is_sym_max = ((step.flags & VSF_SPEC_FLAG_ARG0_SYM_LEN) != 0u) &&
                          (step.arg0 == (uint32_t)VSF_SPEC_LEN_MAX);
        uint32_t exp_cnt = is_sym_max ? state->tx_len : step.arg0;
        __vsf_spec_assert_eq(ctx, ops, spec_case, idx, &step, (int32_t)exp_cnt, (int32_t)state->actual_tx_cnt);
        return;
    }
    case VSF_SPEC_OP_EXPECT_DATA:
        __vsf_spec_exec_expect_data(ctx, ops, inst_ptr, state, spec_case, idx, &step);
        return;
    case VSF_SPEC_OP_ENABLE:
    case VSF_SPEC_OP_DISABLE:
        __vsf_spec_exec_poll_en_dis(ctx, ops, inst_ptr, state, spec_case, idx, &step);
        return;
    case VSF_SPEC_OP_DISABLE_ONCE: {
        vsf_err_t err = ops->exec_step(inst_ptr, state, &step, &skip_reason);
        if (skip_reason != NULL) {
            VSF_TEST_SKIP_CTX(ctx, skip_reason);
            return;
        }
        state->last_err = err;
        if (err == VSF_ERR_NONE) {
            state->enabled = 0u;
            state->xfer_active = 0u;
        }
        return;
    }
    case VSF_SPEC_OP_START_XFER:
    case VSF_SPEC_OP_FLASH_ERASE_SECTOR:
    case VSF_SPEC_OP_FLASH_WRITE:
    case VSF_SPEC_OP_FLASH_READ:
        __vsf_spec_exec_start_op(ctx, ops, inst_ptr, state, &step);
        if (((ctx == NULL) || !ctx->finished) && !next_is_expect_err) {
            __vsf_spec_assert_eq(ctx, ops, spec_case, idx, &step, (int32_t)VSF_ERR_NONE, (int32_t)state->last_err);
        }
        return;
    default:
        break;
    }

    state->last_err = ops->exec_step(inst_ptr, state, &step, &skip_reason);
    if (skip_reason != NULL) {
        VSF_TEST_SKIP_CTX(ctx, skip_reason);
        return;
    }
    if (state->last_err == VSF_ERR_NONE) {
        if (step.op == (uint8_t)VSF_SPEC_OP_INIT) {
            state->inited = 1u;
        } else if (step.op == (uint8_t)VSF_SPEC_OP_FINI) {
            state->inited = 0u;
            state->enabled = 0u;
            state->irq_mask_enabled = 0u;
            state->xfer_active = 0u;
        } else if (step.op == (uint8_t)VSF_SPEC_OP_IRQ_ENABLE) {
            state->irq_mask_enabled |= step.arg1;
        } else if (step.op == (uint8_t)VSF_SPEC_OP_IRQ_DISABLE) {
            state->irq_mask_enabled &= ~step.arg1;
        } else if (step.op == (uint8_t)VSF_SPEC_OP_CANCEL) {
            state->xfer_active = 0u;
        }
    }
    if (!next_is_expect_err &&
        ((step.op == (uint8_t)VSF_SPEC_OP_INIT) || (step.op == (uint8_t)VSF_SPEC_OP_CANCEL) ||
         (step.op == (uint8_t)VSF_SPEC_OP_CUSTOM))) {
        __vsf_spec_assert_eq(ctx, ops, spec_case, idx, &step, (int32_t)VSF_ERR_NONE, (int32_t)state->last_err);
    }
}

static void __vsf_spec_finish_case(vsf_spec_runner_t *runner, vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops,
                                   void *inst_ptr, vsf_spec_state_t *state)
{
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
    if (((state->prng_used != 0u) || (state->loop_used != 0u)) && (ctx != NULL) &&
        ((ctx->result == VSF_TEST_RESULT_FAIL) || (ctx->result == VSF_TEST_RESULT_FAULT))) {
        uint32_t note_iter = (state->loop_used != 0u) ? state->loop_iter : state->prng_iter;
        vsf_test_printf_ctx(eng, "@VT NOTE seed=0x%08lx iter=%lu r0=0x%08lx r1=0x%08lx r2=0x%08lx r3=0x%08lx\n",
                            (unsigned long)state->prng_initial_seed, (unsigned long)note_iter,
                            (unsigned long)state->regs[0], (unsigned long)state->regs[1], (unsigned long)state->regs[2],
                            (unsigned long)state->regs[3]);
    }

    if ((state->cov_bitmap != 0ULL) && (ctx != NULL)) {
        VSF_TEST_METRIC_CTX(ctx, "cov_bitmap", "0x%08lx%08lx",
                            (unsigned long)(state->cov_bitmap >> 32u),
                            (unsigned long)(state->cov_bitmap & 0xFFFFFFFFu));
    }

    if (runner->sync_disarm != NULL) {
        runner->sync_disarm(state, runner->sync_target);
    }

    bool cleanup_ok = true;
    if (ops->cleanup != NULL) {
        cleanup_ok = ops->cleanup(inst_ptr, state, VSF_SPEC_CLEANUP_TIMEOUT_MS);
    } else {
        cleanup_ok = __vsf_spec_default_cleanup(ctx, ops, inst_ptr, state, VSF_SPEC_CLEANUP_TIMEOUT_MS);
    }

    if (!cleanup_ok) {
        state->cleanup_timed_out = 1u;
        runner->pool_locked = true;
        vsf_test_fault(ctx, "cleanup_timeout");
    }
}

void vsf_spec_run_case(vsf_spec_runner_t *runner, vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                       const vsf_spec_case_t *spec_case)
{
    VSF_ASSERT(runner != NULL);
    VSF_ASSERT(runner->state != NULL);
    VSF_ASSERT(ctx != NULL);
    VSF_TEST_ASSERT_CTX(ctx, ops != NULL);
    VSF_TEST_ASSERT_CTX(ctx, ops->exec_step != NULL);
    VSF_TEST_ASSERT_CTX(ctx, spec_case != NULL);
    VSF_TEST_ASSERT_CTX(ctx, spec_case->steps != NULL);
    if (ctx->finished) {
        return;
    }

    if (runner->pool_locked) {
        vsf_test_fault(ctx, "cleanup_pool_locked");
        return;
    }

    if ((runner->sim_hook == NULL) && __vsf_spec_case_needs_err_inject(spec_case)) {
        VSF_TEST_SKIP_CTX(ctx, "err_inject_required");
        return;
    }

    const char *val_err = NULL;
    if (!vsf_spec_validate_case(runner, spec_case, &val_err)) {
        vsf_test_printf_ctx(ctx->engine, "SPEC FAIL periph=%s case=%s invalid_case=%s\n",
                            (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                            (spec_case->name != NULL) ? spec_case->name : "unknown",
                            (val_err != NULL) ? val_err : "unknown");
        VSF_TEST_ASSERT_CTX(ctx, false);
        return;
    }

    vsf_spec_state_t *state = runner->state;
    __vsf_spec_init_state(runner, ctx, state);
    if (runner->on_case_begin != NULL) {
        runner->on_case_begin(runner->ext_ctx);
    }

    vsf_spec_loop_ctx_t loop = { 0 };
#if VSF_TEST_CFG_LONGJMP == ENABLED
    vsf_test_t *eng = ctx->engine;
    jmp_buf *saved_jmp = (eng != NULL) ? eng->active_jmp : NULL;
    jmp_buf local_jmp;
    if (eng != NULL) {
        eng->active_jmp = &local_jmp;
    }
    if ((eng == NULL) || (setjmp(local_jmp) == 0)) {
#endif
        for (uint16_t idx = 0u; idx < spec_case->step_count; idx++) {
            uint8_t step_op = spec_case->steps[idx].op;
            uint32_t prev_bits = ((uint32_t)state->inited << 0u) | ((uint32_t)state->enabled << 1u) |
                                 ((uint32_t)state->xfer_active << 2u) | ((uint32_t)(state->busy != 0u) << 3u);
            __vsf_spec_exec_single_step(runner, ctx, ops, inst_ptr, spec_case, state, &idx, &loop);
            uint32_t next_bits = ((uint32_t)state->inited << 0u) | ((uint32_t)state->enabled << 1u) |
                                 ((uint32_t)state->xfer_active << 2u) | ((uint32_t)(state->busy != 0u) << 3u) |
                                 ((uint32_t)(state->last_err != VSF_ERR_NONE) << 4u);
            uint32_t edge = (prev_bits << 4u) ^ ((uint32_t)step_op * 5u) ^ (next_bits << 1u);
            state->cov_bitmap |= (1ULL << (edge & 63u));
            if (ctx->finished) {
                break;
            }
        }
#if VSF_TEST_CFG_LONGJMP == ENABLED
    }
    if (eng != NULL) {
        eng->active_jmp = saved_jmp;
    }
#endif

    __vsf_spec_finish_case(runner, ctx, ops, inst_ptr, state);

#if VSF_TEST_CFG_LONGJMP == ENABLED
    if ((saved_jmp != NULL) && ctx->finished) {
        longjmp(*saved_jmp, 1);
    }
#endif
}

void vsf_spec_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_spec_suite_desc_t *desc = (const vsf_spec_suite_desc_t *)(
        (runner != NULL) ? ((runner->user_data != NULL) ? runner->user_data : runner->params) : NULL);
    VSF_TEST_ASSERT_CTX(runner, desc != NULL);
    VSF_TEST_ASSERT_CTX(runner, desc->ops != NULL);
    VSF_TEST_ASSERT_CTX(runner, desc->cases != NULL);
    if ((runner == NULL) || runner->finished) {
        return;
    }

    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL)) ? vt_inst->handle
                                                                 : vsf_spec_find_inst(runner, desc->cap_tag, 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT_CTX(runner, case_idx < desc->case_count);
    if (runner->finished) {
        return;
    }
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, desc->ops, dev, &desc->cases[case_idx]);
}

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_CFG_SPEC_RUNNER == ENABLED */
