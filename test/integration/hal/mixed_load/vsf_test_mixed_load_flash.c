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

#include "vsf_test_mixed_load_common.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

bool __vsf_test_mixed_load_flash_setup(vsf_test_mixed_load_state_t *state)
{
#if VSF_HAL_USE_FLASH == ENABLED
    const vsf_test_inst_t *flash_inst = __vsf_test_mixed_load_find_inst(state->runner, "hal.flash");
    vsf_spec_runner_t *spec_runner = vsf_spec_runner_from_ctx(state->runner);
    vsf_spec_flash_ctx_t *fctx = (spec_runner != NULL) ? (vsf_spec_flash_ctx_t *)spec_runner->ext_ctx : NULL;
    const vsf_board_flash_test_region_t *region = vsf_spec_flash_get_region(fctx);
    if ((flash_inst == NULL) || (region == NULL) || (region->size == 0u)) {
        return false;
    }

    vsf_flash_t *flash = (vsf_flash_t *)flash_inst->handle;
    __vsf_test_mixed_load_hw_cfg(state->runner, flash_inst, true);
    vsf_flash_cfg_t fcfg = { 0 };
    if (vsf_flash_init(flash, &fcfg) != VSF_ERR_NONE) {
        __vsf_test_mixed_load_hw_cfg(state->runner, flash_inst, false);
        return false;
    }
    while (vsf_flash_enable(flash) != fsm_rt_cpl) {
    }

    vsf_flash_capability_t cap = vsf_flash_capability(flash);
    uint32_t align = 1u;
    if ((cap.none_sector_aligned_read == 0u) && (cap.write_sector_size > 0u)) {
        align = cap.write_sector_size;
    }
    uint32_t chunk_len = VSF_TEST_MIXED_LOAD_FLASH_CHUNK;
    if (align > chunk_len) {
        chunk_len = align;
    }
    if ((chunk_len > sizeof(state->flash_buf)) || (chunk_len > region->size)) {
        while (vsf_flash_disable(flash) != fsm_rt_cpl) {
        }
        vsf_flash_fini(flash);
        __vsf_test_mixed_load_hw_cfg(state->runner, flash_inst, false);
        return false;
    }

    uint32_t max_chunks = region->size / chunk_len;
    if (max_chunks > VSF_TEST_MIXED_LOAD_FLASH_CHUNKS) {
        max_chunks = VSF_TEST_MIXED_LOAD_FLASH_CHUNKS;
    }
    if (max_chunks == 0u) {
        max_chunks = 1u;
    }

    for (uint32_t i = 0u; i < max_chunks; i++) {
        uint32_t off = region->offset + (i * chunk_len);
        if (vsf_flash_read_multi_sector(flash, off, state->flash_buf, chunk_len) != VSF_ERR_NONE) {
            while (vsf_flash_disable(flash) != fsm_rt_cpl) {
            }
            vsf_flash_fini(flash);
            __vsf_test_mixed_load_hw_cfg(state->runner, flash_inst, false);
            return false;
        }
        state->flash_ref_crc[i] = __vsf_test_mixed_load_fnv1a(state->flash_buf, chunk_len);
    }

    state->flash_inst = flash_inst;
    state->flash_region = region;
    state->flash_chunk_len = chunk_len;
    state->flash_chunk_cnt = max_chunks;
    state->flash_inited = true;
    return true;
#else
    VSF_UNUSED_PARAM(state);
    return false;
#endif
}

void __vsf_test_mixed_load_flash_teardown(vsf_test_mixed_load_state_t *state)
{
#if VSF_HAL_USE_FLASH == ENABLED
    if (!state->flash_inited || (state->flash_inst == NULL)) {
        return;
    }
    vsf_flash_t *flash = (vsf_flash_t *)state->flash_inst->handle;
    while (vsf_flash_disable(flash) != fsm_rt_cpl) {
    }
    vsf_flash_fini(flash);
    __vsf_test_mixed_load_hw_cfg(state->runner, state->flash_inst, false);
    state->flash_inited = false;
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static void __vsf_test_mixed_load_flash_step(vsf_test_mixed_load_state_t *state)
{
#if VSF_HAL_USE_FLASH == ENABLED
    if (!state->flash_inited || (state->flash_inst == NULL) || (state->flash_region == NULL)) {
        return;
    }
    vsf_flash_t *flash = (vsf_flash_t *)state->flash_inst->handle;
    uint32_t idx = state->flash_reads % state->flash_chunk_cnt;
    uint32_t off = state->flash_region->offset + (idx * state->flash_chunk_len);

    if (vsf_flash_read_multi_sector(flash, off, state->flash_buf, state->flash_chunk_len) != VSF_ERR_NONE) {
        state->flash_err++;
    } else {
        uint32_t crc = __vsf_test_mixed_load_fnv1a(state->flash_buf, state->flash_chunk_len);
        if (crc != state->flash_ref_crc[idx]) {
            state->flash_err++;
        }
    }
    state->flash_reads++;
#else
    VSF_UNUSED_PARAM(state);
#endif
}

void __vsf_test_mixed_load_flash_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_mixed_load_state_t *state = &__vsf_test_mixed_load_state;

    if (evt == VSF_EVT_INIT) {
        __vsf_test_mixed_load_sample_stack(state);
        __vsf_test_mixed_load_flash_step(state);
        (void)vsf_teda_set_timer_ex(&state->flash_teda, vsf_systimer_ms_to_tick(VSF_TEST_MIXED_LOAD_FLASH_MS));
        return;
    }

    if (evt == VSF_TEST_MIXED_LOAD_EVT_STOP) {
        state->flash_stopping = true;
        (void)__vsf_teda_cancel_timer(&state->flash_teda);
        state->flash_stopped = true;
        (void)vsf_eda_post_evt(&state->timer_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_WKR_DONE);
        vsf_eda_return();
        return;
    }

    if (evt == VSF_EVT_TIMER) {
        if (state->flash_stopping) {
            state->flash_stopped = true;
            (void)vsf_eda_post_evt(&state->timer_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_WKR_DONE);
            vsf_eda_return();
            return;
        }
        __vsf_test_mixed_load_sample_stack(state);
        __vsf_test_mixed_load_flash_step(state);
        (void)vsf_teda_set_timer_ex(&state->flash_teda, vsf_systimer_ms_to_tick(VSF_TEST_MIXED_LOAD_FLASH_MS));
    }
}

#else

typedef int __vsf_test_mixed_load_flash_unused_t;

#endif /* (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == \
          ENABLED) */
