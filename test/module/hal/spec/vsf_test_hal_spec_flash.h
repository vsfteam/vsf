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

#ifndef __VSF_TEST_HAL_SPEC_FLASH_H__
#define __VSF_TEST_HAL_SPEC_FLASH_H__

/*============================ INCLUDES ======================================*/

#include "hal/driver/driver.h"
#include "component/test/vsf_test/vsf_spec_runner.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_SPEC_CFG_FLASH_MAX_ERASES_PER_CASE
#define VSF_SPEC_CFG_FLASH_MAX_ERASES_PER_CASE 16u
#endif

#ifndef VSF_SPEC_CFG_FLASH_MAX_ERASES_PER_SESSION
#define VSF_SPEC_CFG_FLASH_MAX_ERASES_PER_SESSION 64u
#endif

#define VSF_SPEC_FLASH_BITMAP_WORDS 32u
#define VSF_SPEC_FLASH_BITMAP_BITS  (VSF_SPEC_FLASH_BITMAP_WORDS * 32u)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_board_flash_test_region_t {
    uint32_t offset;
    uint32_t size;
} vsf_board_flash_test_region_t;

typedef struct vsf_spec_flash_ctx_t {
    const vsf_board_flash_test_region_t *region;
    uint32_t written_bits[VSF_SPEC_FLASH_BITMAP_WORDS];
    uint32_t case_erases;
    uint32_t session_erases;
    uint32_t max_case_erases;
    uint32_t max_session_erases;
} vsf_spec_flash_ctx_t;

/*============================ GLOBAL VARIABLES ==============================*/

#if VSF_HAL_USE_FLASH == ENABLED
#if VSF_TEST_CFG_SPEC_RUNNER == ENABLED
extern const vsf_spec_ops_t vsf_test_hal_spec_flash_ops;
#endif
extern const vsf_test_suite_t vsf_test_hal_spec_flash;
#endif

/*============================ PROTOTYPES ====================================*/

extern void vsf_spec_flash_init(vsf_spec_flash_ctx_t *ctx);
#if VSF_TEST_CFG_SPEC_RUNNER == ENABLED
extern void vsf_spec_flash_attach(vsf_spec_flash_ctx_t *ctx, vsf_spec_runner_t *runner);
#endif
extern void vsf_spec_flash_set_test_region(vsf_spec_flash_ctx_t *ctx, const vsf_board_flash_test_region_t *region);
extern const vsf_board_flash_test_region_t *vsf_board_get_flash_test_region(void);
extern const vsf_board_flash_test_region_t *vsf_spec_flash_get_region(const vsf_spec_flash_ctx_t *ctx);
extern void vsf_spec_flash_set_erase_budget(vsf_spec_flash_ctx_t *ctx, uint32_t max_per_case, uint32_t max_per_session);
extern void vsf_spec_flash_reset_erase_budget(vsf_spec_flash_ctx_t *ctx);
extern uint32_t vsf_spec_flash_get_session_erase_count(const vsf_spec_flash_ctx_t *ctx);
extern bool vsf_spec_flash_consume_erase(vsf_spec_flash_ctx_t *ctx);
extern bool vsf_spec_flash_validate_region(uint32_t offset, uint32_t len, uint32_t safe_offset, uint32_t safe_size,
                                           uint32_t align_size, uint32_t buf_cap);
extern bool vsf_spec_flash_validate_rel_region(uint32_t rel_offset, uint32_t len, uint32_t safe_offset,
                                               uint32_t safe_size, uint32_t align_size, uint32_t buf_cap);
extern bool vsf_spec_flash_check_written(const vsf_spec_flash_ctx_t *ctx, uint32_t rel_offset, uint32_t len,
                                         uint32_t granule);
extern void vsf_spec_flash_mark_written(vsf_spec_flash_ctx_t *ctx, uint32_t rel_offset, uint32_t len, uint32_t granule);
extern void vsf_spec_flash_clear_erased(vsf_spec_flash_ctx_t *ctx, uint32_t rel_offset, uint32_t erase_size,
                                        uint32_t granule);
#if VSF_TEST_CFG_SPEC_RUNNER == ENABLED
extern bool vsf_spec_flash_validate_steps_ext(const vsf_spec_step_t *steps, uint16_t step_count, const uint32_t *pool,
                                              uint16_t pool_count, void *ext_ctx, const char **err_reason);
#endif
extern void vsf_spec_flash_on_case_begin(void *ext_ctx);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_HAL_SPEC_FLASH_H__ */
