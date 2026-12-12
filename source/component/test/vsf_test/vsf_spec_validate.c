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

#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static bool __vsf_spec_validate_step_common(const vsf_spec_step_t *step, const uint32_t *pool, uint16_t pool_count,
                                            const char **err_reason);
static uint64_t __vsf_spec_step_wait_ms(const vsf_spec_step_t *step, const uint32_t *pool, uint16_t pool_count);

/*============================ LOCAL VARIABLES ===============================*/

static const char *const __vsf_spec_op_names[] = {
    "INIT",
    "FINI",
    "ENABLE",
    "DISABLE",
    "DISABLE_ONCE",
    "IRQ_ENABLE",
    "IRQ_DISABLE",
    "CAP_CHECK",
    "START_XFER",
    "CANCEL",
    "EXPECT_CPL_EVENT",
    "INJECT_ERR_EVENT",
    "WAIT_CB",
    "DELAY_MS",
    "EXPECT_BUSY",
    "EXPECT_CB_CNT",
    "EXPECT_ERR",
    "EXPECT_DATA",
    "EXPECT_TX_CNT",
    "CUSTOM",
    "SET_PATTERN",
    "FLASH_ERASE_SECTOR",
    "FLASH_WRITE",
    "FLASH_READ",
    "SET_SEED",
    "RAND_RANGE",
    "LOOP_BEGIN",
    "LOOP_END",
    "SIGNAL_PEER",
    "WAIT_PEER",
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

const char *vsf_spec_op_name(uint8_t op)
{
    if ((size_t)op < dimof(__vsf_spec_op_names)) {
        return __vsf_spec_op_names[op];
    }
    return "UNKNOWN";
}

bool vsf_spec_parse_op(const char *name, vsf_spec_op_t *op_out)
{
    if ((name == NULL) || (name[0] == '\0') || (op_out == NULL)) {
        return false;
    }
    if (strcmp(name, "EXPECT_CB") == 0) {
        *op_out = VSF_SPEC_OP_EXPECT_CB_CNT;
        return true;
    }
    for (size_t i = 0u; i < dimof(__vsf_spec_op_names); i++) {
        if (strcmp(name, __vsf_spec_op_names[i]) == 0) {
            *op_out = (vsf_spec_op_t)i;
            return true;
        }
    }
    return false;
}

uint32_t vsf_spec_xorshift32(vsf_spec_state_t *state)
{
    VSF_ASSERT(state != NULL);
    uint32_t x = state->prng_state;
    if (x == 0u) {
        x = VSF_SPEC_PRNG_DEFAULT_SEED;
    }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    state->prng_state = x;
    state->prng_iter++;
    return x;
}

uint32_t vsf_spec_resolve_sym_len(uint32_t raw_len, uint8_t flags, uint32_t fifo_depth, uint32_t align_size,
                                  uint32_t max_len)
{
    if ((flags & VSF_SPEC_FLAG_ARG0_SYM_LEN) == 0u) {
        return raw_len;
    }
    uint32_t eff_align = (align_size > 0u) ? align_size : 1u;
    uint32_t cap_len = (max_len > 0u) ? max_len : VSF_SPEC_BUF_SIZE;
    if (cap_len > VSF_SPEC_BUF_SIZE) {
        cap_len = VSF_SPEC_BUF_SIZE;
    }

    if (raw_len == (uint32_t)VSF_SPEC_LEN_1) {
        return (eff_align > 1u) ? eff_align : 1u;
    }
    if (raw_len == (uint32_t)VSF_SPEC_LEN_FIFO) {
        return (fifo_depth > 0u) ? fifo_depth : eff_align;
    }
    if (raw_len == (uint32_t)VSF_SPEC_LEN_FIFO_PLUS1) {
        return (fifo_depth > 0u) ? (fifo_depth + eff_align) : eff_align;
    }
    if (raw_len == (uint32_t)VSF_SPEC_LEN_MAX) {
        return (cap_len / eff_align) * eff_align;
    }
    return 0u;
}

uint32_t vsf_spec_parse_role(const char *val, uint32_t def_role)
{
    if ((val == NULL) || (val[0] == '\0')) {
        return def_role;
    }
    if ((strcmp(val, "slave") == 0) || (strcmp(val, "SLAVE") == 0) || (strcmp(val, "1") == 0)) {
        return (uint32_t)VSF_SPEC_ROLE_SLAVE;
    }
    if ((strcmp(val, "master") == 0) || (strcmp(val, "MASTER") == 0) || (strcmp(val, "0") == 0)) {
        return (uint32_t)VSF_SPEC_ROLE_MASTER;
    }
    return def_role;
}

uint32_t vsf_spec_parse_spi_mode(const char *val, uint32_t def_mode)
{
    if ((val == NULL) || (val[0] == '\0')) {
        return def_mode;
    }
    char *endp = NULL;
    long parsed = strtol(val, &endp, 0);
    if ((endp != val) && (*endp == '\0') && (parsed >= 0L) && (parsed <= 3L)) {
        return (uint32_t)parsed;
    }
    return def_mode;
}

void vsf_spec_fill_pattern_u32(uint8_t *buf, size_t len, uint32_t pat)
{
    VSF_ASSERT(buf != NULL);
    for (size_t i = 0u; i < len; i++) {
        if ((pat == (uint32_t)VSF_SPEC_PAT_DEFAULT) || (pat == (uint32_t)VSF_SPEC_PAT_MASTER)) {
            buf[i] = (uint8_t)(0xA0u + (i & 0x3Fu));
        } else if (pat == (uint32_t)VSF_SPEC_PAT_SLAVE) {
            buf[i] = (uint8_t)(0x50u + (i & 0x3Fu));
        } else if (pat == (uint32_t)VSF_SPEC_PAT_INC) {
            buf[i] = (uint8_t)(i & 0xFFu);
        } else if ((pat >= (uint32_t)VSF_SPEC_PAT_BYTE_BASE) && (pat <= ((uint32_t)VSF_SPEC_PAT_BYTE_BASE + 0xFFu))) {
            uint8_t base = (uint8_t)(pat - (uint32_t)VSF_SPEC_PAT_BYTE_BASE);
            buf[i] = (uint8_t)((base + i) & 0xFFu);
        } else {
            buf[i] = (uint8_t)(((pat >> ((i & 3u) * 8u)) ^ (uint32_t)i) & 0xFFu);
        }
    }
}

void vsf_spec_fill_pattern(uint8_t *buf, size_t len, const char *pat_str, uint32_t def_pat)
{
    VSF_ASSERT(buf != NULL);
    if (len == 0u) {
        return;
    }
    uint32_t mode = def_pat;
    if ((pat_str != NULL) && (pat_str[0] != '\0')) {
        if ((strcmp(pat_str, "default") == 0) || (strcmp(pat_str, "DEFAULT") == 0)) {
            mode = (uint32_t)VSF_SPEC_PAT_DEFAULT;
        } else if ((strcmp(pat_str, "master") == 0) || (strcmp(pat_str, "MASTER") == 0)) {
            mode = (uint32_t)VSF_SPEC_PAT_MASTER;
        } else if ((strcmp(pat_str, "slave") == 0) || (strcmp(pat_str, "SLAVE") == 0)) {
            mode = (uint32_t)VSF_SPEC_PAT_SLAVE;
        } else if ((strcmp(pat_str, "inc") == 0) || (strcmp(pat_str, "seq") == 0)) {
            mode = (uint32_t)VSF_SPEC_PAT_INC;
        } else {
            char *endp = NULL;
            long v = strtol(pat_str, &endp, 0);
            if ((endp != pat_str) && (*endp == '\0') && (v >= 0L) && (v <= 255L)) {
                mode = (uint32_t)VSF_SPEC_PAT_BYTE_BASE + (uint32_t)v;
            }
        }
    }
    vsf_spec_fill_pattern_u32(buf, len, mode);
}

static bool __vsf_spec_validate_step_common(const vsf_spec_step_t *step, const uint32_t *pool, uint16_t pool_count,
                                            const char **err_reason)
{
    if (step == NULL) {
        if (err_reason != NULL) {
            *err_reason = "null_step";
        }
        return false;
    }
    if ((step->flags & VSF_SPEC_FLAG_RESERVED_MASK) != 0u) {
        if (err_reason != NULL) {
            *err_reason = "reserved_flags";
        }
        return false;
    }
    uint8_t a0_src = (uint8_t)(step->flags & VSF_SPEC_FLAG_ARG0_SRC_MASK);
    if ((a0_src != 0u) && ((a0_src & (uint8_t)(a0_src - 1u)) != 0u)) {
        if (err_reason != NULL) {
            *err_reason = "conflicting_arg0_flags";
        }
        return false;
    }
    uint8_t a1_src = (uint8_t)(step->flags & VSF_SPEC_FLAG_ARG1_SRC_MASK);
    if ((a1_src != 0u) && ((a1_src & (uint8_t)(a1_src - 1u)) != 0u)) {
        if (err_reason != NULL) {
            *err_reason = "conflicting_arg1_flags";
        }
        return false;
    }
    if ((step->flags & VSF_SPEC_FLAG_ARG0_SYM_LEN) != 0u) {
        if ((step->arg0 < (uint16_t)VSF_SPEC_LEN_1) || (step->arg0 > (uint16_t)VSF_SPEC_LEN_MAX)) {
            if (err_reason != NULL) {
                *err_reason = "invalid_sym_len";
            }
            return false;
        }
    }
    if ((step->flags & VSF_SPEC_FLAG_ARG0_REG) != 0u) {
        if (step->arg0 >= 4u) {
            if (err_reason != NULL) {
                *err_reason = "invalid_arg0_reg";
            }
            return false;
        }
    }
    if ((step->flags & VSF_SPEC_FLAG_ARG1_REG) != 0u) {
        if (step->arg1 >= 4u) {
            if (err_reason != NULL) {
                *err_reason = "invalid_arg1_reg";
            }
            return false;
        }
    }
    if ((step->flags & VSF_SPEC_FLAG_ARG0_POOL) != 0u) {
        if ((pool == NULL) || (1u > pool_count) || ((uint32_t)step->arg0 > (uint32_t)(pool_count - 1u))) {
            if (err_reason != NULL) {
                *err_reason = "arg0_pool_oob";
            }
            return false;
        }
    }
    if (step->op == (uint8_t)VSF_SPEC_OP_RAND_RANGE) {
        if (step->flags != (uint8_t)VSF_SPEC_FLAG_ARG1_POOL) {
            if (err_reason != NULL) {
                *err_reason = "rand_range_flags";
            }
            return false;
        }
        if (step->arg0 >= 4u) {
            if (err_reason != NULL) {
                *err_reason = "rand_range_reg";
            }
            return false;
        }
        if ((pool == NULL) || (3u > pool_count) || (step->arg1 > (uint32_t)(pool_count - 3u))) {
            if (err_reason != NULL) {
                *err_reason = "rand_range_pool_oob";
            }
            return false;
        }
        uint32_t min_v = pool[step->arg1 + 0u];
        uint32_t max_v = pool[step->arg1 + 1u];
        uint32_t align = pool[step->arg1 + 2u];
        if ((align == 0u) || (min_v > max_v)) {
            if (err_reason != NULL) {
                *err_reason = "rand_range_desc";
            }
            return false;
        }
        uint64_t first = (((uint64_t)min_v + (uint64_t)align - 1ULL) / (uint64_t)align) * (uint64_t)align;
        if (first > (uint64_t)max_v) {
            if (err_reason != NULL) {
                *err_reason = "rand_range_empty";
            }
            return false;
        }
    } else if ((step->flags & VSF_SPEC_FLAG_ARG1_POOL) != 0u) {
        if ((pool == NULL) || (1u > pool_count) || (step->arg1 > (uint32_t)(pool_count - 1u))) {
            if (err_reason != NULL) {
                *err_reason = "arg1_pool_oob";
            }
            return false;
        }
    }
    return true;
}

bool vsf_spec_validate_step(const vsf_spec_step_t *step, const uint32_t *pool, uint16_t pool_count,
                            const char **err_reason)
{
    if (!__vsf_spec_validate_step_common(step, pool, pool_count, err_reason)) {
        return false;
    }
    if (step->op == (uint8_t)VSF_SPEC_OP_LOOP_BEGIN) {
        if (step->flags != 0u) {
            if (err_reason != NULL) {
                *err_reason = "loop_flags";
            }
            return false;
        }
        if ((step->arg0 == 0u) || (step->arg0 > VSF_SPEC_CFG_LOOP_MAX_COUNT)) {
            if (err_reason != NULL) {
                *err_reason = "loop_count";
            }
            return false;
        }
    } else if (step->op == (uint8_t)VSF_SPEC_OP_LOOP_END) {
        if (step->flags != 0u) {
            if (err_reason != NULL) {
                *err_reason = "loop_flags";
            }
            return false;
        }
    }
    return true;
}

static uint64_t __vsf_spec_step_wait_ms(const vsf_spec_step_t *step, const uint32_t *pool, uint16_t pool_count)
{
    if (step == NULL) {
        return 0ULL;
    }
    if (step->op == (uint8_t)VSF_SPEC_OP_DELAY_MS) {
        if (((step->flags & VSF_SPEC_FLAG_ARG0_POOL) != 0u) && (pool != NULL) && (step->arg0 < pool_count)) {
            return (uint64_t)pool[step->arg0];
        }
        if ((step->flags & VSF_SPEC_FLAG_ARG0_REG) != 0u) {
            return 0ULL;
        }
        return (uint64_t)step->arg0;
    }
    if (step->op == (uint8_t)VSF_SPEC_OP_WAIT_CB) {
        uint32_t ms = step->arg0;
        if (((step->flags & VSF_SPEC_FLAG_ARG0_POOL) != 0u) && (pool != NULL) && (step->arg0 < pool_count)) {
            ms = pool[step->arg0];
        } else if ((step->flags & VSF_SPEC_FLAG_ARG0_REG) != 0u) {
            return 0ULL;
        }
        return (uint64_t)((ms > 0u) ? ms : 500u);
    }
    if (step->op == (uint8_t)VSF_SPEC_OP_WAIT_PEER) {
        uint32_t ms = step->arg1;
        if (((step->flags & VSF_SPEC_FLAG_ARG1_POOL) != 0u) && (pool != NULL) && (step->arg1 < pool_count)) {
            ms = pool[step->arg1];
        } else if ((step->flags & VSF_SPEC_FLAG_ARG1_REG) != 0u) {
            return 0ULL;
        }
        return (uint64_t)((ms > 0u) ? ms : VSF_SPEC_SYNC_DEFAULT_TIMEOUT_MS);
    }
    if (step->op == (uint8_t)VSF_SPEC_OP_SIGNAL_PEER) {
        uint32_t ms = step->arg1;
        if (((step->flags & VSF_SPEC_FLAG_ARG1_POOL) != 0u) && (pool != NULL) && (step->arg1 < pool_count)) {
            ms = pool[step->arg1];
        } else if ((step->flags & VSF_SPEC_FLAG_ARG1_REG) != 0u) {
            return 0ULL;
        }
        return (uint64_t)ms + (uint64_t)VSF_SPEC_SYNC_GUARD_MS;
    }
    return 0ULL;
}

bool vsf_spec_validate_steps(const vsf_spec_runner_t *runner, const vsf_spec_step_t *steps, uint16_t step_count,
                             const uint32_t *pool, uint16_t pool_count, const char **err_reason)
{
    if ((steps == NULL) || (step_count == 0u)) {
        if (err_reason != NULL) {
            *err_reason = "empty_steps";
        }
        return false;
    }
    uint64_t expanded_wait_ms = 0ULL;
    bool in_loop = false;
    uint32_t cur_mult = 1u;

    for (uint16_t i = 0u; i < step_count; i++) {
        if (!vsf_spec_validate_step(&steps[i], pool, pool_count, err_reason)) {
            return false;
        }
        if (steps[i].op == (uint8_t)VSF_SPEC_OP_LOOP_BEGIN) {
            if (in_loop) {
                if (err_reason != NULL) {
                    *err_reason = "nested_loop";
                }
                return false;
            }
            in_loop = true;
            cur_mult = (uint32_t)steps[i].arg0;
            continue;
        }
        if (steps[i].op == (uint8_t)VSF_SPEC_OP_LOOP_END) {
            if (!in_loop) {
                if (err_reason != NULL) {
                    *err_reason = "unpaired_loop_end";
                }
                return false;
            }
            in_loop = false;
            cur_mult = 1u;
            continue;
        }
        uint64_t step_wait = __vsf_spec_step_wait_ms(&steps[i], pool, pool_count);
        if (step_wait > 0ULL) {
            expanded_wait_ms += step_wait * (uint64_t)cur_mult;
        }
    }
    if (in_loop) {
        if (err_reason != NULL) {
            *err_reason = "unpaired_loop_begin";
        }
        return false;
    }
    uint32_t max_wait = (runner != NULL) ? runner->max_wait_budget_ms : VSF_SPEC_CFG_MAX_WAIT_BUDGET_MS;
    if (expanded_wait_ms > (uint64_t)max_wait) {
        if (err_reason != NULL) {
            *err_reason = "wait_budget";
        }
        return false;
    }
    if ((runner != NULL) && (runner->validate_ext != NULL)) {
        if (!runner->validate_ext(steps, step_count, pool, pool_count, runner->ext_ctx, err_reason)) {
            return false;
        }
    }
    return true;
}

bool vsf_spec_validate_case(const vsf_spec_runner_t *runner, const vsf_spec_case_t *spec_case, const char **err_reason)
{
    if (spec_case == NULL) {
        if (err_reason != NULL) {
            *err_reason = "null_case";
        }
        return false;
    }
    return vsf_spec_validate_steps(runner, spec_case->steps, spec_case->step_count, spec_case->pool,
                                   spec_case->pool_count, err_reason);
}

bool vsf_spec_resolve_step(const vsf_spec_step_t *step, const uint32_t *pool, uint16_t pool_count,
                           vsf_spec_state_t *state, vsf_spec_resolved_step_t *out)
{
    if ((out == NULL) || !__vsf_spec_validate_step_common(step, pool, pool_count, NULL)) {
        return false;
    }
    out->op = step->op;
    out->flags = step->flags;
    out->arg0 = (uint32_t)step->arg0;
    out->arg1 = step->arg1;

    if ((step->flags & VSF_SPEC_FLAG_ARG0_POOL) != 0u) {
        out->arg0 = pool[step->arg0];
    } else if ((step->flags & VSF_SPEC_FLAG_ARG0_REG) != 0u) {
        if (state == NULL) {
            return false;
        }
        out->arg0 = state->regs[step->arg0];
        state->prng_used = 1u;
    }

    if ((step->flags & VSF_SPEC_FLAG_ARG1_POOL) != 0u) {
        if (step->op != (uint8_t)VSF_SPEC_OP_RAND_RANGE) {
            out->arg1 = pool[step->arg1];
        }
    } else if ((step->flags & VSF_SPEC_FLAG_ARG1_REG) != 0u) {
        if (state == NULL) {
            return false;
        }
        out->arg1 = state->regs[step->arg1];
        state->prng_used = 1u;
    }
    return true;
}

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_CFG_SPEC_RUNNER == ENABLED */
