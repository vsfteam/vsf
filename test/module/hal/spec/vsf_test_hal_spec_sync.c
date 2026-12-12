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

#include "vsf_test_hal_spec_sync.h"

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_spec_sync_sample_locked(vsf_spec_sync_state_t *sync, uint8_t cur_level);
static bool __vsf_spec_sync_ensure_armed(vsf_spec_sync_ctx_t *sctx, uint16_t line_id);
static bool __vsf_spec_sync_wait_idle_pin(vsf_test_ctx_t *ctx, const vsf_spec_sync_hw_ops_t *hw_ops,
                                          const vsf_board_sync_line_t *line, uint8_t idle_level, uint32_t timeout_ms);

#if (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED)
static void __vsf_test_hal_spec_gpio_sync_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                              const char *kv);
#endif

/*============================ LOCAL VARIABLES ===============================*/

#if (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED)
static const vsf_spec_step_t __steps_sync_signal_round[] = {
    VSF_SPEC_STEP_SIGNAL_PEER(0u, 20u),
};

static const vsf_spec_step_t __steps_sync_wait_round[] = {
    VSF_SPEC_STEP_WAIT_PEER(0u, 2000u),
};

static const vsf_spec_step_t __steps_sync_turnaround_master[] = {
    VSF_SPEC_STEP_SIGNAL_PEER(0u, 20u),
    VSF_SPEC_STEP_WAIT_PEER(0u, 2000u),
};

static const vsf_spec_step_t __steps_sync_turnaround_slave[] = {
    VSF_SPEC_STEP_WAIT_PEER(0u, 2000u),
    VSF_SPEC_STEP_SIGNAL_PEER(0u, 20u),
};

static const vsf_spec_case_t __vsf_hal_spec_gpio_sync_cases[] = {
    { "sync_signal_round", __steps_sync_signal_round, (uint16_t)dimof(__steps_sync_signal_round), 0u, NULL },
    { "sync_wait_round", __steps_sync_wait_round, (uint16_t)dimof(__steps_sync_wait_round), 0u, NULL },
    { "sync_turnaround_master", __steps_sync_turnaround_master, (uint16_t)dimof(__steps_sync_turnaround_master), 0u,
      NULL },
    { "sync_turnaround_slave", __steps_sync_turnaround_slave, (uint16_t)dimof(__steps_sync_turnaround_slave), 0u,
      NULL },
};
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED)

void vsf_spec_sync_init(vsf_spec_sync_ctx_t *ctx, const vsf_test_t *engine)
{
    VSF_ASSERT(ctx != NULL);
    memset(ctx, 0, sizeof(*ctx));
    ctx->engine = engine;
}

void vsf_spec_sync_attach(vsf_spec_sync_ctx_t *ctx, vsf_spec_runner_t *runner)
{
    VSF_ASSERT(ctx != NULL);
    VSF_ASSERT(runner != NULL);
    vsf_spec_set_sync_callbacks(runner, vsf_spec_exec_signal_peer, vsf_spec_exec_wait_peer, vsf_spec_sync_disarm, ctx);
}

void vsf_spec_sync_set_lines(vsf_spec_sync_ctx_t *ctx, const vsf_board_sync_line_t *lines, uint16_t count)
{
    VSF_ASSERT(ctx != NULL);
    ctx->lines = lines;
    ctx->line_count = count;
}

VSF_CAL_WEAK(vsf_board_get_sync_lines)
const vsf_board_sync_line_t *vsf_board_get_sync_lines(uint16_t *count_out)
{
    if (count_out != NULL) {
        *count_out = 0u;
    }
    return NULL;
}

const vsf_board_sync_line_t *vsf_spec_sync_find_line(const vsf_spec_sync_ctx_t *ctx, uint16_t line_id)
{
    uint16_t count = 0u;
    const vsf_board_sync_line_t *lines = NULL;
    if ((ctx != NULL) && (ctx->lines != NULL)) {
        lines = ctx->lines;
        count = ctx->line_count;
    } else {
        lines = vsf_board_get_sync_lines(&count);
    }
    if ((lines == NULL) || (count == 0u)) {
        return NULL;
    }
    for (uint16_t i = 0u; i < count; i++) {
        if (lines[i].line_id == line_id) {
            return &lines[i];
        }
    }
    return NULL;
}

void vsf_spec_sync_set_hw_ops(vsf_spec_sync_ctx_t *ctx, const vsf_spec_sync_hw_ops_t *hw_ops)
{
    VSF_ASSERT(ctx != NULL);
    ctx->hw_ops = hw_ops;
}

static void __vsf_spec_sync_sample_locked(vsf_spec_sync_state_t *sync, uint8_t cur_level)
{
    if ((sync->armed != 0u) && (sync->self_driving == 0u)) {
        uint8_t norm = (cur_level != 0u) ? 1u : 0u;
        if (norm != sync->last_level) {
            sync->last_level = norm;
            if (norm == sync->active_level) {
                sync->active_edge_seq++;
            } else {
                sync->idle_edge_seq++;
            }
        }
    }
}

void vsf_spec_sync_sample_level(vsf_spec_sync_ctx_t *ctx, uint8_t cur_level)
{
    VSF_ASSERT(ctx != NULL);
    uintptr_t orig = vsf_spec_irq_lock(ctx->engine);
    __vsf_spec_sync_sample_locked(&ctx->sync, cur_level);
    vsf_spec_irq_unlock(ctx->engine, orig);
}

void vsf_spec_sync_on_exti_isr(vsf_spec_sync_ctx_t *ctx)
{
    if ((ctx == NULL) || (ctx->hw_ops == NULL) || (ctx->hw_ops->read_level == NULL)) {
        return;
    }
    uintptr_t orig = vsf_spec_irq_lock(ctx->engine);
    if ((ctx->sync.armed != 0u) && (ctx->sync.line != NULL) && (ctx->sync.self_driving == 0u)) {
        uint8_t cur_level = ctx->hw_ops->read_level(ctx->sync.line);
        __vsf_spec_sync_sample_locked(&ctx->sync, cur_level);
    }
    vsf_spec_irq_unlock(ctx->engine, orig);
}

void vsf_spec_sync_disarm(vsf_spec_state_t *state, void *sync_target)
{
    VSF_UNUSED_PARAM(state);
    vsf_spec_sync_ctx_t *ctx = (vsf_spec_sync_ctx_t *)sync_target;
    if ((ctx == NULL) || (ctx->sync.armed == 0u)) {
        return;
    }
    const vsf_board_sync_line_t *line = ctx->sync.line;
    uintptr_t orig = vsf_spec_irq_lock(ctx->engine);
    ctx->sync.armed = 0u;
    ctx->sync.self_driving = 0u;
    vsf_spec_irq_unlock(ctx->engine, orig);

    if ((ctx->hw_ops != NULL) && (line != NULL)) {
        if (ctx->hw_ops->disarm != NULL) {
            ctx->hw_ops->disarm(line);
        } else if (ctx->hw_ops->set_input != NULL) {
            ctx->hw_ops->set_input(line);
        }
    }
    ctx->sync.line = NULL;
}

static bool __vsf_spec_sync_ensure_armed(vsf_spec_sync_ctx_t *sctx, uint16_t line_id)
{
    if ((sctx == NULL) || (sctx->hw_ops == NULL) || (sctx->hw_ops->arm == NULL) || (sctx->hw_ops->set_output == NULL) ||
        (sctx->hw_ops->set_input == NULL) || (sctx->hw_ops->read_level == NULL)) {
        return false;
    }
    if ((sctx->sync.armed != 0u) && (sctx->sync.line_id == line_id) && (sctx->sync.line != NULL)) {
        return true;
    }
    if (sctx->sync.armed != 0u) {
        vsf_spec_sync_disarm(NULL, sctx);
    }

    const vsf_board_sync_line_t *line = vsf_spec_sync_find_line(sctx, line_id);
    if (line == NULL) {
        return false;
    }

    memset(&sctx->sync, 0, sizeof(sctx->sync));
    sctx->sync.line = line;
    sctx->sync.line_id = line_id;
    sctx->sync.idle_level = (line->idle_level != 0u) ? 1u : 0u;
    sctx->sync.active_level = (uint8_t)(sctx->sync.idle_level ^ 1u);
    sctx->sync.last_level = sctx->sync.idle_level;
    sctx->sync.armed = 1u;

    if (!sctx->hw_ops->arm(line, sctx)) {
        sctx->sync.armed = 0u;
        sctx->sync.line = NULL;
        return false;
    }
    return true;
}

static bool __vsf_spec_sync_wait_idle_pin(vsf_test_ctx_t *ctx, const vsf_spec_sync_hw_ops_t *hw_ops,
                                          const vsf_board_sync_line_t *line, uint8_t idle_level, uint32_t timeout_ms)
{
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
    uint64_t t0_us = vsf_test_uptime_us_ctx(eng);
    uint64_t limit_us = (uint64_t)timeout_ms * 1000ULL;
    uint32_t polls = 0u;
    while (true) {
        uint8_t cur = (hw_ops->read_level(line) != 0u) ? 1u : 0u;
        if (cur == idle_level) {
            return true;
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

void vsf_spec_exec_signal_peer(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, const vsf_spec_case_t *spec_case,
                               uint16_t step_idx, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                               void *sync_target)
{
    vsf_spec_sync_ctx_t *sctx = (vsf_spec_sync_ctx_t *)sync_target;
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
    uint16_t line_id = (uint16_t)step->arg0;
    uint32_t hold_ms = step->arg1;
    if ((sctx != NULL) && (sctx->engine == NULL)) {
        sctx->engine = eng;
    }
    if (!__vsf_spec_sync_ensure_armed(sctx, line_id)) {
        vsf_test_printf_ctx(eng, "SPEC FAIL periph=%s case=%s step=%u op=SIGNAL_PEER line=%u missing_hw\n",
                            (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                            (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)step_idx,
                            (unsigned)line_id);
        VSF_TEST_ASSERT_CTX(ctx, false);
        return;
    }
    const vsf_board_sync_line_t *line = sctx->sync.line;
    if (!__vsf_spec_sync_wait_idle_pin(ctx, sctx->hw_ops, line, sctx->sync.idle_level, VSF_SPEC_SYNC_IDLE_WAIT_MS)) {
        vsf_test_printf_ctx(eng, "SPEC FAIL periph=%s case=%s step=%u op=SIGNAL_PEER line=%u line_busy\n",
                            (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                            (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)step_idx,
                            (unsigned)line_id);
        VSF_TEST_ASSERT_CTX(ctx, false);
        return;
    }
    vsf_spec_delay_with_wdt(ctx, VSF_SPEC_SYNC_GUARD_MS);

    uintptr_t orig = vsf_spec_irq_lock(eng);
    sctx->sync.self_driving = 1u;
    vsf_spec_irq_unlock(eng, orig);

    bool out_ok = sctx->hw_ops->set_output(line, sctx->sync.active_level);
    if (!out_ok) {
        sctx->hw_ops->set_input(line);
        orig = vsf_spec_irq_lock(eng);
        sctx->sync.self_driving = 0u;
        vsf_spec_irq_unlock(eng, orig);
        VSF_TEST_ASSERT_CTX(ctx, out_ok);
        return;
    }
    if (hold_ms > 0u) {
        vsf_spec_delay_with_wdt(ctx, hold_ms);
    }
    sctx->hw_ops->set_input(line);
    __vsf_spec_sync_wait_idle_pin(ctx, sctx->hw_ops, line, sctx->sync.idle_level, VSF_SPEC_SYNC_IDLE_WAIT_MS);

    orig = vsf_spec_irq_lock(eng);
    if (sctx->hw_ops->irq_clear != NULL) {
        sctx->hw_ops->irq_clear(line);
    }
    sctx->sync.self_driving = 0u;
    sctx->sync.last_level = sctx->sync.idle_level;
    sctx->sync.consumed_active_seq = sctx->sync.active_edge_seq;
    sctx->sync.consumed_idle_seq = sctx->sync.idle_edge_seq;
    sctx->sync.has_consumed_active = 0u;
    vsf_spec_irq_unlock(eng, orig);
    state->last_err = VSF_ERR_NONE;
}

void vsf_spec_exec_wait_peer(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, const vsf_spec_case_t *spec_case,
                             uint16_t step_idx, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                             void *sync_target)
{
    vsf_spec_sync_ctx_t *sctx = (vsf_spec_sync_ctx_t *)sync_target;
    vsf_test_t *eng = (ctx != NULL) ? ctx->engine : NULL;
    uint16_t line_id = (uint16_t)step->arg0;
    uint32_t timeout_ms = (step->arg1 > 0u) ? step->arg1 : VSF_SPEC_SYNC_DEFAULT_TIMEOUT_MS;
    if ((sctx != NULL) && (sctx->engine == NULL)) {
        sctx->engine = eng;
    }
    if (!__vsf_spec_sync_ensure_armed(sctx, line_id)) {
        vsf_test_printf_ctx(eng, "SPEC FAIL periph=%s case=%s step=%u op=WAIT_PEER line=%u missing_hw\n",
                            (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                            (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)step_idx,
                            (unsigned)line_id);
        VSF_TEST_ASSERT_CTX(ctx, false);
        return;
    }
    if (ctx != NULL) {
        const char *txn = vsf_test_param_get_ctx(ctx, "txn", NULL);
        if ((txn != NULL) && (txn[0] != '\0')) {
            VSF_TEST_STEP_CTX(ctx, "armed", "line=%u txn=%s", (unsigned)line_id, txn);
        } else {
            VSF_TEST_STEP_CTX(ctx, "armed", "line=%u", (unsigned)line_id);
        }
    }
    const vsf_board_sync_line_t *line = sctx->sync.line;
    uint64_t t0_us = vsf_test_uptime_us_ctx(eng);
    uint64_t limit_us = (uint64_t)timeout_ms * 1000ULL;
    uint32_t polls = 0u;

    if (sctx->sync.has_consumed_active != 0u) {
        bool idle_ok = false;
        while (!idle_ok) {
            uint8_t cur = (sctx->hw_ops->read_level(line) != 0u) ? 1u : 0u;
            uintptr_t orig = vsf_spec_irq_lock(eng);
            __vsf_spec_sync_sample_locked(&sctx->sync, cur);
            if ((sctx->sync.idle_edge_seq > sctx->sync.consumed_idle_seq) || (cur == sctx->sync.idle_level)) {
                sctx->sync.consumed_idle_seq = sctx->sync.idle_edge_seq;
                idle_ok = true;
            }
            vsf_spec_irq_unlock(eng, orig);
            if (idle_ok) {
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
        if (!idle_ok) {
            vsf_test_printf_ctx(eng, "SPEC FAIL periph=%s case=%s step=%u op=WAIT_PEER line=%u idle_timeout_ms=%lu\n",
                                (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                                (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)step_idx,
                                (unsigned)line_id, (unsigned long)timeout_ms);
            VSF_TEST_ASSERT_CTX(ctx, idle_ok);
            return;
        }
    }

    bool got_active = false;
    while (!got_active) {
        uint8_t cur = (sctx->hw_ops->read_level(line) != 0u) ? 1u : 0u;
        uintptr_t orig = vsf_spec_irq_lock(eng);
        __vsf_spec_sync_sample_locked(&sctx->sync, cur);
        if (sctx->sync.active_edge_seq > sctx->sync.consumed_active_seq) {
            sctx->sync.consumed_active_seq = sctx->sync.active_edge_seq;
            sctx->sync.consumed_idle_seq = sctx->sync.idle_edge_seq;
            sctx->sync.has_consumed_active = 1u;
            got_active = true;
        }
        vsf_spec_irq_unlock(eng, orig);
        if (got_active) {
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
    if (!got_active) {
        vsf_test_printf_ctx(eng,
                            "SPEC FAIL periph=%s case=%s step=%u op=WAIT_PEER line=%u timeout_ms=%lu active_seq=%lu\n",
                            (ops->periph_name != NULL) ? ops->periph_name : "unknown",
                            (spec_case->name != NULL) ? spec_case->name : "unknown", (unsigned)step_idx,
                            (unsigned)line_id, (unsigned long)timeout_ms, (unsigned long)sctx->sync.active_edge_seq);
        VSF_TEST_ASSERT_CTX(ctx, got_active);
        return;
    }
    state->last_err = VSF_ERR_NONE;
}

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_CFG_SPEC_RUNNER == ENABLED */

#if (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED)

static void __vsf_hal_spec_sync_exti_isr(void *target_ptr, vsf_exti_t *dev_ptr, vsf_exti_channel_mask_t ch_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    VSF_UNUSED_PARAM(ch_mask);
    vsf_spec_sync_on_exti_isr((vsf_spec_sync_ctx_t *)target_ptr);
}

static bool __vsf_hal_spec_sync_arm(const vsf_board_sync_line_t *line, vsf_spec_sync_ctx_t *sync_ctx)
{
    if ((line == NULL) || (line->gpio == NULL) || (line->exti == NULL) || (line->pin_mask == 0ULL) ||
        (line->exti_mask == 0ULL) || (sync_ctx == NULL)) {
        return false;
    }

    vsf_gpio_mode_t pull_mode = (line->idle_level != 0u) ? VSF_GPIO_PULL_UP : VSF_GPIO_PULL_DOWN;
    vsf_gpio_cfg_t gpio_cfg = {
        .mode = VSF_GPIO_INPUT | VSF_GPIO_EXTI | pull_mode,
        .alternate_function = 0u,
    };
    if (vsf_gpio_port_config_pins((vsf_gpio_t *)line->gpio, (vsf_gpio_pin_mask_t)line->pin_mask, &gpio_cfg) !=
        VSF_ERR_NONE) {
        return false;
    }
    if (vsf_exti_init((vsf_exti_t *)line->exti) != VSF_ERR_NONE) {
        return false;
    }

    (void)vsf_exti_irq_clear((vsf_exti_t *)line->exti, (vsf_exti_channel_mask_t)line->exti_mask);
    vsf_exti_channel_cfg_t ch_cfg = {
        .mode = VSF_EXTI_MODE_RISING_FALLING,
        .handler_fn = __vsf_hal_spec_sync_exti_isr,
        .target_ptr = sync_ctx,
        .prio = vsf_arch_prio_0,
    };
    if (vsf_exti_config_channels((vsf_exti_t *)line->exti, (vsf_exti_channel_mask_t)line->exti_mask, &ch_cfg) !=
        VSF_ERR_NONE) {
        return false;
    }
    (void)vsf_exti_irq_clear((vsf_exti_t *)line->exti, (vsf_exti_channel_mask_t)line->exti_mask);
    return vsf_exti_irq_enable((vsf_exti_t *)line->exti, (vsf_exti_channel_mask_t)line->exti_mask) == VSF_ERR_NONE;
}

static void __vsf_hal_spec_sync_disarm(const vsf_board_sync_line_t *line)
{
    if (line == NULL) {
        return;
    }
    if ((line->exti != NULL) && (line->exti_mask != 0ULL)) {
        (void)vsf_exti_irq_disable((vsf_exti_t *)line->exti, (vsf_exti_channel_mask_t)line->exti_mask);
        (void)vsf_exti_irq_clear((vsf_exti_t *)line->exti, (vsf_exti_channel_mask_t)line->exti_mask);
        vsf_exti_channel_cfg_t off_cfg = {
            .mode = VSF_EXTI_MODE_NONE,
            .handler_fn = NULL,
            .target_ptr = NULL,
            .prio = vsf_arch_prio_0,
        };
        (void)vsf_exti_config_channels((vsf_exti_t *)line->exti, (vsf_exti_channel_mask_t)line->exti_mask, &off_cfg);
    }
    if ((line->gpio != NULL) && (line->pin_mask != 0ULL)) {
        vsf_gpio_mode_t pull_mode = (line->idle_level != 0u) ? VSF_GPIO_PULL_UP : VSF_GPIO_PULL_DOWN;
        vsf_gpio_cfg_t in_cfg = {
            .mode = VSF_GPIO_INPUT | pull_mode,
            .alternate_function = 0u,
        };
        (void)vsf_gpio_port_config_pins((vsf_gpio_t *)line->gpio, (vsf_gpio_pin_mask_t)line->pin_mask, &in_cfg);
    }
}

static bool __vsf_hal_spec_sync_set_output(const vsf_board_sync_line_t *line, uint8_t level)
{
    if ((line == NULL) || (line->gpio == NULL) || (line->pin_mask == 0ULL)) {
        return false;
    }
    if (level != 0u) {
        vsf_gpio_set((vsf_gpio_t *)line->gpio, (vsf_gpio_pin_mask_t)line->pin_mask);
    } else {
        vsf_gpio_clear((vsf_gpio_t *)line->gpio, (vsf_gpio_pin_mask_t)line->pin_mask);
    }
    vsf_gpio_set_output((vsf_gpio_t *)line->gpio, (vsf_gpio_pin_mask_t)line->pin_mask);
    return true;
}

static void __vsf_hal_spec_sync_set_input(const vsf_board_sync_line_t *line)
{
    if ((line == NULL) || (line->gpio == NULL) || (line->pin_mask == 0ULL)) {
        return;
    }
    vsf_gpio_set_input((vsf_gpio_t *)line->gpio, (vsf_gpio_pin_mask_t)line->pin_mask);
}

static uint8_t __vsf_hal_spec_sync_read_level(const vsf_board_sync_line_t *line)
{
    if ((line == NULL) || (line->gpio == NULL) || (line->pin_mask == 0ULL)) {
        return 0u;
    }
    vsf_gpio_pin_mask_t val = vsf_gpio_read((vsf_gpio_t *)line->gpio);
    return ((val & (vsf_gpio_pin_mask_t)line->pin_mask) != 0) ? 1u : 0u;
}

static void __vsf_hal_spec_sync_irq_clear(const vsf_board_sync_line_t *line)
{
    if ((line == NULL) || (line->exti == NULL) || (line->exti_mask == 0ULL)) {
        return;
    }
    (void)vsf_exti_irq_clear((vsf_exti_t *)line->exti, (vsf_exti_channel_mask_t)line->exti_mask);
}

static vsf_err_t __vsf_hal_spec_sync_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                          const char **skip_reason)
{
    VSF_UNUSED_PARAM(inst_ptr);
    VSF_UNUSED_PARAM(state);
    VSF_UNUSED_PARAM(step);
    VSF_UNUSED_PARAM(skip_reason);
    return VSF_ERR_NONE;
}

const vsf_spec_sync_hw_ops_t vsf_test_hal_spec_sync_hw_ops = {
    .arm = __vsf_hal_spec_sync_arm,
    .disarm = __vsf_hal_spec_sync_disarm,
    .set_output = __vsf_hal_spec_sync_set_output,
    .set_input = __vsf_hal_spec_sync_set_input,
    .read_level = __vsf_hal_spec_sync_read_level,
    .irq_clear = __vsf_hal_spec_sync_irq_clear,
};

const vsf_spec_ops_t vsf_test_hal_spec_sync_ops = {
    .periph_name = "gpio_sync",
    .exec_step = __vsf_hal_spec_sync_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_gpio_sync = {
    .name = "hal_spec_gpio_sync",
    .tags = "module,hal,spec,gpio,sync",
    .cap_req = "hal.gpio.sync",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_gpio_sync_cases),
    .run_fn = __vsf_test_hal_spec_gpio_sync_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_gpio_sync);

static void __vsf_test_hal_spec_gpio_sync_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                              const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL)) ? vt_inst->handle
                                                                 : vsf_spec_find_inst(runner, "hal.gpio.sync", 0u);
    vsf_spec_runner_t *spec_runner = vsf_spec_runner_from_ctx(runner);
    vsf_spec_sync_ctx_t *sctx = (spec_runner != NULL) ? (vsf_spec_sync_ctx_t *)spec_runner->sync_target : NULL;
    if ((dev == NULL) || (vsf_spec_sync_find_line(sctx, 0u) == NULL)) {
        if ((runner != NULL) && !runner->finished) {
            VSF_TEST_SKIP_CTX(runner, "no_sync_line");
        }
        return;
    }
    VSF_TEST_ASSERT_CTX(runner, spec_runner != NULL);
    VSF_TEST_ASSERT_CTX(runner, case_idx < dimof(__vsf_hal_spec_gpio_sync_cases));
    if (runner->finished) {
        return;
    }
    vsf_spec_sync_ctx_t local_ctx;
    bool attached_local = false;
    if (sctx == NULL) {
        vsf_spec_sync_init(&local_ctx, runner->engine);
        vsf_spec_sync_set_hw_ops(&local_ctx, &vsf_test_hal_spec_sync_hw_ops);
        vsf_spec_sync_attach(&local_ctx, spec_runner);
        attached_local = true;
    } else if (sctx->hw_ops == NULL) {
        vsf_spec_sync_set_hw_ops(sctx, &vsf_test_hal_spec_sync_hw_ops);
    }
    vsf_spec_run_case(spec_runner, runner, &vsf_test_hal_spec_sync_ops, dev, &__vsf_hal_spec_gpio_sync_cases[case_idx]);
    if (attached_local) {
        vsf_spec_set_sync_callbacks(spec_runner, NULL, NULL, NULL, NULL);
    }
}

#endif /* (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED) */
