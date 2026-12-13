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

#include "vsf_test_hal_spec_flash.h"

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

#if VSF_HAL_USE_FLASH == ENABLED
static void __vsf_test_hal_spec_flash_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                          const char *kv);
#endif

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_board_flash_test_region_t __vsf_spec_zero_flash_region = { 0u, 0u };

#if VSF_HAL_USE_FLASH == ENABLED
static const vsf_spec_step_t __steps_lifecycle_init_enable_disable_fini[] = {
    VSF_SPEC_STEP_INIT(0),        VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_BUSY(0), VSF_SPEC_STEP_DISABLE(), VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_erase_write_read_roundtrip[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_FLASH_IRQ_ERASE_MASK | VSF_FLASH_IRQ_WRITE_MASK | VSF_FLASH_IRQ_READ_MASK),
    VSF_SPEC_STEP_SET_PATTERN(0),
    VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_FLASH_IRQ_ERASE_MASK),
    VSF_SPEC_STEP_FLASH_WRITE_SYM(VSF_SPEC_LEN_MAX, 0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_FLASH_IRQ_WRITE_MASK),
    VSF_SPEC_STEP_FLASH_READ_SYM(VSF_SPEC_LEN_MAX, 0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_FLASH_IRQ_READ_MASK),
    VSF_SPEC_STEP_EXPECT_DATA_SYM(VSF_SPEC_LEN_MAX),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_cap_preinit_and_idle_irq_clear[] = {
    VSF_SPEC_STEP_CUSTOM(98, 0),
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_CUSTOM(99, VSF_FLASH_IRQ_ERASE_MASK | VSF_FLASH_IRQ_WRITE_MASK | VSF_FLASH_IRQ_READ_MASK),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_flash_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini,
      (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini) },
    { "erase_write_read_roundtrip", __steps_erase_write_read_roundtrip,
      (uint16_t)dimof(__steps_erase_write_read_roundtrip) },
    { "cap_preinit_and_idle_irq_clear", __steps_cap_preinit_and_idle_irq_clear,
      (uint16_t)dimof(__steps_cap_preinit_and_idle_irq_clear) },
};
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

void vsf_spec_flash_init(vsf_spec_flash_ctx_t *ctx)
{
    VSF_ASSERT(ctx != NULL);
    memset(ctx, 0, sizeof(*ctx));
    memset(ctx->written_bits, 0xFF, sizeof(ctx->written_bits));
    ctx->max_case_erases = VSF_SPEC_CFG_FLASH_MAX_ERASES_PER_CASE;
    ctx->max_session_erases = VSF_SPEC_CFG_FLASH_MAX_ERASES_PER_SESSION;
}

void vsf_spec_flash_attach(vsf_spec_flash_ctx_t *ctx, vsf_spec_runner_t *runner)
{
    VSF_ASSERT(ctx != NULL);
    VSF_ASSERT(runner != NULL);
    runner->validate_ext = vsf_spec_flash_validate_steps_ext;
    runner->on_case_begin = vsf_spec_flash_on_case_begin;
    runner->ext_ctx = ctx;
}

void vsf_spec_flash_set_test_region(vsf_spec_flash_ctx_t *ctx, const vsf_board_flash_test_region_t *region)
{
    VSF_ASSERT(ctx != NULL);
    ctx->region = region;
}

VSF_CAL_WEAK(vsf_board_get_flash_test_region)
const vsf_board_flash_test_region_t *vsf_board_get_flash_test_region(void)
{
    return &__vsf_spec_zero_flash_region;
}

const vsf_board_flash_test_region_t *vsf_spec_flash_get_region(const vsf_spec_flash_ctx_t *ctx)
{
    if ((ctx != NULL) && (ctx->region != NULL)) {
        return ctx->region;
    }
    return vsf_board_get_flash_test_region();
}

void vsf_spec_flash_set_erase_budget(vsf_spec_flash_ctx_t *ctx, uint32_t max_per_case, uint32_t max_per_session)
{
    VSF_ASSERT(ctx != NULL);
    ctx->max_case_erases = max_per_case;
    ctx->max_session_erases = max_per_session;
}

void vsf_spec_flash_reset_erase_budget(vsf_spec_flash_ctx_t *ctx)
{
    VSF_ASSERT(ctx != NULL);
    ctx->max_case_erases = VSF_SPEC_CFG_FLASH_MAX_ERASES_PER_CASE;
    ctx->max_session_erases = VSF_SPEC_CFG_FLASH_MAX_ERASES_PER_SESSION;
    ctx->case_erases = 0u;
    ctx->session_erases = 0u;
}

uint32_t vsf_spec_flash_get_session_erase_count(const vsf_spec_flash_ctx_t *ctx)
{
    VSF_ASSERT(ctx != NULL);
    return ctx->session_erases;
}

bool vsf_spec_flash_consume_erase(vsf_spec_flash_ctx_t *ctx)
{
    if (ctx == NULL) {
        return false;
    }
    if ((ctx->case_erases >= ctx->max_case_erases) || (ctx->session_erases >= ctx->max_session_erases)) {
        return false;
    }
    ctx->case_erases++;
    ctx->session_erases++;
    return true;
}

bool vsf_spec_flash_validate_region(uint32_t offset, uint32_t len, uint32_t safe_offset, uint32_t safe_size,
                                    uint32_t align_size, uint32_t buf_cap)
{
    if ((len == 0u) || (safe_size == 0u) || (len > buf_cap)) {
        return false;
    }
    if ((align_size > 1u) && (((offset % align_size) != 0u) || ((len % align_size) != 0u))) {
        return false;
    }
    if ((offset < safe_offset) || (len > safe_size) || ((offset - safe_offset) > (safe_size - len))) {
        return false;
    }
    return true;
}

bool vsf_spec_flash_validate_rel_region(uint32_t rel_offset, uint32_t len, uint32_t safe_offset, uint32_t safe_size,
                                        uint32_t align_size, uint32_t buf_cap)
{
    if ((len == 0u) || (safe_size == 0u) || (len > buf_cap) || (len > safe_size)) {
        return false;
    }
    if (rel_offset > (safe_size - len)) {
        return false;
    }
    if (rel_offset > (UINT32_MAX - safe_offset)) {
        return false;
    }
    uint32_t abs_offset = safe_offset + rel_offset;
    if (len > (UINT32_MAX - abs_offset)) {
        return false;
    }
    if ((align_size > 1u) && (((abs_offset % align_size) != 0u) || ((len % align_size) != 0u))) {
        return false;
    }
    return true;
}

bool vsf_spec_flash_check_written(const vsf_spec_flash_ctx_t *ctx, uint32_t rel_offset, uint32_t len, uint32_t granule)
{
    if ((ctx == NULL) || (len == 0u)) {
        return false;
    }
    uint32_t g = (granule > 0u) ? granule : 1u;
    uint32_t first_bit = rel_offset / g;
    uint32_t last_bit = (rel_offset + len - 1u) / g;
    if (last_bit >= VSF_SPEC_FLASH_BITMAP_BITS) {
        return false;
    }
    for (uint32_t b = first_bit; b <= last_bit; b++) {
        if ((ctx->written_bits[b >> 5u] & (1u << (b & 31u))) != 0u) {
            return false;
        }
    }
    return true;
}

void vsf_spec_flash_mark_written(vsf_spec_flash_ctx_t *ctx, uint32_t rel_offset, uint32_t len, uint32_t granule)
{
    if ((ctx == NULL) || (len == 0u)) {
        return;
    }
    uint32_t g = (granule > 0u) ? granule : 1u;
    uint32_t first_bit = rel_offset / g;
    uint32_t last_bit = (rel_offset + len - 1u) / g;
    if (first_bit >= VSF_SPEC_FLASH_BITMAP_BITS) {
        return;
    }
    if (last_bit >= VSF_SPEC_FLASH_BITMAP_BITS) {
        last_bit = VSF_SPEC_FLASH_BITMAP_BITS - 1u;
    }
    for (uint32_t b = first_bit; b <= last_bit; b++) {
        ctx->written_bits[b >> 5u] |= (1u << (b & 31u));
    }
}

void vsf_spec_flash_clear_erased(vsf_spec_flash_ctx_t *ctx, uint32_t rel_offset, uint32_t erase_size, uint32_t granule)
{
    if ((ctx == NULL) || (erase_size == 0u)) {
        return;
    }
    uint32_t g = (granule > 0u) ? granule : 1u;
    uint32_t first_bit = rel_offset / g;
    uint32_t last_bit = (rel_offset + erase_size - 1u) / g;
    if (first_bit >= VSF_SPEC_FLASH_BITMAP_BITS) {
        return;
    }
    if (last_bit >= VSF_SPEC_FLASH_BITMAP_BITS) {
        last_bit = VSF_SPEC_FLASH_BITMAP_BITS - 1u;
    }
    for (uint32_t b = first_bit; b <= last_bit; b++) {
        ctx->written_bits[b >> 5u] &= ~(1u << (b & 31u));
    }
}

bool vsf_spec_flash_validate_steps_ext(const vsf_spec_step_t *steps, uint16_t step_count, const uint32_t *pool,
                                       uint16_t pool_count, void *ext_ctx, const char **err_reason)
{
    VSF_UNUSED_PARAM(pool);
    VSF_UNUSED_PARAM(pool_count);
    const vsf_spec_flash_ctx_t *ctx = (const vsf_spec_flash_ctx_t *)ext_ctx;
    if ((ctx == NULL) || (steps == NULL)) {
        return true;
    }
    uint64_t erase_cnt = 0ULL;
    uint32_t cur_mult = 1u;
    for (uint16_t i = 0u; i < step_count; i++) {
        if (steps[i].op == (uint8_t)VSF_SPEC_OP_LOOP_BEGIN) {
            cur_mult = (uint32_t)steps[i].arg0;
        } else if (steps[i].op == (uint8_t)VSF_SPEC_OP_LOOP_END) {
            cur_mult = 1u;
        } else if (steps[i].op == (uint8_t)VSF_SPEC_OP_FLASH_ERASE_SECTOR) {
            erase_cnt += (uint64_t)cur_mult;
        }
    }
    if (erase_cnt > 0ULL) {
        if ((erase_cnt > (uint64_t)ctx->max_case_erases) || (erase_cnt > (uint64_t)ctx->max_session_erases) ||
            ((uint64_t)ctx->session_erases > ((uint64_t)ctx->max_session_erases - erase_cnt))) {
            if (err_reason != NULL) {
                *err_reason = "flash_erase_budget";
            }
            return false;
        }
    }
    return true;
}

void vsf_spec_flash_on_case_begin(void *ext_ctx)
{
    vsf_spec_flash_ctx_t *ctx = (vsf_spec_flash_ctx_t *)ext_ctx;
    if (ctx != NULL) {
        ctx->case_erases = 0u;
        memset(ctx->written_bits, 0xFF, sizeof(ctx->written_bits));
    }
}

#if VSF_HAL_USE_FLASH == ENABLED

static void __vsf_hal_spec_flash_isr(void *target_ptr, vsf_flash_t *dev_ptr, vsf_flash_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);
}

static const vsf_board_flash_test_region_t *__vsf_hal_spec_flash_safe_region(const vsf_spec_flash_ctx_t *fctx,
                                                                             const char **skip_reason)
{
    const vsf_board_flash_test_region_t *region = vsf_spec_flash_get_region(fctx);
    if ((region == NULL) || (region->size == 0u)) {
        *skip_reason = "flash_unsafe_region";
        return NULL;
    }
    return region;
}

static vsf_err_t __vsf_hal_spec_flash_exec(void *inst_ptr, vsf_spec_state_t *state,
                                           const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    vsf_flash_t *dev = (vsf_flash_t *)inst_ptr;
    vsf_spec_flash_ctx_t *fctx = (state->spec_runner != NULL) ? (vsf_spec_flash_ctx_t *)state->spec_runner->ext_ctx
                                                              : NULL;

    switch (step->op) {
    case VSF_SPEC_OP_INIT: {
        vsf_flash_cfg_t cfg = { .isr = { __vsf_hal_spec_flash_isr, state, vsf_arch_prio_0 } };
        return vsf_flash_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI:
        vsf_flash_fini(dev);
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE:
        return vsf_spec_map_fsm_rt((int32_t)vsf_flash_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE:
        return vsf_spec_map_fsm_rt((int32_t)vsf_flash_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: {
        vsf_flash_irq_mask_t m = (vsf_flash_irq_mask_t)step->arg1;
        if (step->arg1 == 0u) {
            vsf_flash_capability_t cap = vsf_flash_capability(dev);
            m = (vsf_flash_irq_mask_t)(cap.irq_mask &
                                       (VSF_FLASH_IRQ_ERASE_MASK | VSF_FLASH_IRQ_WRITE_MASK | VSF_FLASH_IRQ_READ_MASK));
            if ((uint32_t)m == 0u) {
                m = ((uint32_t)cap.irq_mask != 0u)
                        ? cap.irq_mask
                        : (VSF_FLASH_IRQ_ERASE_MASK | VSF_FLASH_IRQ_WRITE_MASK | VSF_FLASH_IRQ_READ_MASK);
            }
        }
        vsf_flash_irq_enable(dev, m);
        return VSF_ERR_NONE;
    }
    case VSF_SPEC_OP_IRQ_DISABLE:
        vsf_flash_irq_disable(dev, (vsf_flash_irq_mask_t)step->arg1);
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_FLASH_ERASE_SECTOR: {
        if ((fctx != NULL) && !vsf_spec_flash_consume_erase(fctx)) {
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }
        const vsf_board_flash_test_region_t *region = __vsf_hal_spec_flash_safe_region(fctx, skip_reason);
        if (region == NULL) {
            return VSF_ERR_NONE;
        }
        vsf_flash_capability_t cap = vsf_flash_capability(dev);
        uint32_t esz = (cap.erase_sector_size > 0u) ? cap.erase_sector_size : 4096u;
        uint32_t wsz = (cap.write_sector_size > 0u) ? cap.write_sector_size : 1u;
        uint32_t rel_off = step->arg1;
        if (!vsf_spec_flash_validate_rel_region(rel_off, esz, region->offset, region->size, esz, region->size)) {
            return VSF_ERR_INVALID_RANGE;
        }
        vsf_err_t err = vsf_flash_erase_one_sector(dev, region->offset + rel_off);
        if (err == VSF_ERR_NONE) {
            vsf_spec_flash_clear_erased(fctx, rel_off, esz, wsz);
        }
        return err;
    }
    case VSF_SPEC_OP_FLASH_WRITE: {
        const vsf_board_flash_test_region_t *region = __vsf_hal_spec_flash_safe_region(fctx, skip_reason);
        if (region == NULL) {
            return VSF_ERR_NONE;
        }
        uint32_t rel_off = step->arg1;
        if ((rel_off >= region->size) || (rel_off > (UINT32_MAX - region->offset))) {
            return VSF_ERR_INVALID_RANGE;
        }
        vsf_flash_capability_t cap = vsf_flash_capability(dev);
        uint32_t wsz = (cap.write_sector_size > 0u) ? cap.write_sector_size : 1u;
        uint32_t align = (cap.none_sector_aligned_write != 0u) ? 1u : wsz;
        uint32_t rem = region->size - rel_off;
        uint32_t len = vsf_spec_resolve_sym_len(step->arg0, step->flags, align, align, rem);
        if (!vsf_spec_flash_validate_rel_region(rel_off, len, region->offset, region->size, align, VSF_SPEC_BUF_SIZE)) {
            return VSF_ERR_INVALID_RANGE;
        }
        if (!vsf_spec_flash_check_written(fctx, rel_off, len, wsz)) {
            return VSF_ERR_FAIL;
        }
        uint32_t cb_before = state->cb_cnt;
        state->tx_len = len;
        vsf_err_t err = (len > wsz) ? vsf_flash_write_multi_sector(dev, region->offset + rel_off, state->tx_buf, len)
                                    : vsf_flash_write_one_sector(dev, region->offset + rel_off, state->tx_buf, len);
        if ((err == VSF_ERR_NONE) && (state->allow_sync_cb == 0u) && (state->cb_cnt != cb_before)) {
            return VSF_ERR_FAIL;
        }
        if (err == VSF_ERR_NONE) {
            vsf_spec_flash_mark_written(fctx, rel_off, len, wsz);
        }
        return err;
    }
    case VSF_SPEC_OP_FLASH_READ: {
        const vsf_board_flash_test_region_t *region = __vsf_hal_spec_flash_safe_region(fctx, skip_reason);
        if (region == NULL) {
            return VSF_ERR_NONE;
        }
        uint32_t rel_off = step->arg1;
        if ((rel_off >= region->size) || (rel_off > (UINT32_MAX - region->offset))) {
            return VSF_ERR_INVALID_RANGE;
        }
        vsf_flash_capability_t cap = vsf_flash_capability(dev);
        uint32_t wsz = (cap.write_sector_size > 0u) ? cap.write_sector_size : 1u;
        uint32_t ralign = (cap.none_sector_aligned_read != 0u) ? 1u : wsz;
        uint32_t rem = region->size - rel_off;
        uint32_t rlen = vsf_spec_resolve_sym_len(step->arg0, step->flags, ralign, ralign, rem);
        if (!vsf_spec_flash_validate_rel_region(rel_off, rlen, region->offset, region->size, ralign,
                                                VSF_SPEC_BUF_SIZE)) {
            return VSF_ERR_INVALID_RANGE;
        }
        memset(state->rx_buf, 0, rlen);
        uint32_t cb_before = state->cb_cnt;
        vsf_err_t err = (rlen > wsz) ? vsf_flash_read_multi_sector(dev, region->offset + rel_off, state->rx_buf, rlen)
                                     : vsf_flash_read_one_sector(dev, region->offset + rel_off, state->rx_buf, rlen);
        if ((err == VSF_ERR_NONE) && (state->allow_sync_cb == 0u) && (state->cb_cnt != cb_before)) {
            return VSF_ERR_FAIL;
        }
        if (err == VSF_ERR_NONE) {
            state->rx_len = rlen;
            state->last_read_len = rlen;
        }
        return err;
    }
    case VSF_SPEC_OP_EXPECT_BUSY:
        state->busy = (uint8_t)vsf_flash_status(dev).is_busy;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CUSTOM:
        if (step->arg0 == 98u) {
            vsf_flash_capability_t cap = vsf_flash_capability(dev);
            return ((cap.max_size > 0u) && (cap.erase_sector_size > 0u) && (cap.write_sector_size > 0u))
                       ? VSF_ERR_NONE
                       : VSF_ERR_FAIL;
        } else if (step->arg0 == 99u) {
            return (vsf_flash_irq_clear(dev, (vsf_flash_irq_mask_t)step->arg1) == 0u) ? VSF_ERR_NONE : VSF_ERR_FAIL;
        }
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_flash_ops = {
    .periph_name = "flash",
    .exec_step = __vsf_hal_spec_flash_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_flash = {
    .name = "hal_spec_flash",
    .tags = "module,hal,spec,flash",
    .cap_req = "hal.flash",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_flash_cases),
    .run_fn = __vsf_test_hal_spec_flash_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_flash);

static void __vsf_test_hal_spec_flash_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                          const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL)) ? vt_inst->handle
                                                                 : vsf_spec_find_inst(runner, "hal.flash", 0u);
    if (dev == NULL) {
        return;
    }
    vsf_spec_runner_t *spec_runner = vsf_spec_runner_from_ctx(runner);
    VSF_TEST_ASSERT_CTX(runner, spec_runner != NULL);
    VSF_TEST_ASSERT_CTX(runner, case_idx < dimof(__vsf_hal_spec_flash_cases));
    if (runner->finished) {
        return;
    }
    vsf_spec_flash_ctx_t local_flash;
    bool attached_local = false;
    if (spec_runner->ext_ctx == NULL) {
        vsf_spec_flash_init(&local_flash);
        vsf_spec_flash_attach(&local_flash, spec_runner);
        attached_local = true;
    }
    vsf_spec_run_case(spec_runner, runner, &vsf_test_hal_spec_flash_ops, dev, &__vsf_hal_spec_flash_cases[case_idx]);
    if (attached_local) {
        spec_runner->validate_ext = NULL;
        spec_runner->on_case_begin = NULL;
        spec_runner->ext_ctx = NULL;
    }
}

#endif /* VSF_HAL_USE_FLASH == ENABLED */
