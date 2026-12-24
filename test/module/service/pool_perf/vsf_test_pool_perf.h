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

#ifndef __VSF_TEST_POOL_PERF_H__
#define __VSF_TEST_POOL_PERF_H__

/*============================ INCLUDES ======================================*/

#include "service/pool/vsf_pool.h"
#include "component/test/vsf_test/vsf_test.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_service_pool_perf;

/*============================ PROTOTYPES ====================================*/

extern uint32_t vsf_test_pool_prng_next(uint32_t *state);
extern uint8_t vsf_test_pool_pattern_byte(uint32_t tag, uint32_t offset);
extern void vsf_test_pool_fill_pattern(uint8_t *buf, uint32_t size, uint32_t tag);
extern bool vsf_test_pool_verify_pattern(const uint8_t *buf, uint32_t size, uint32_t tag);
extern void vsf_test_pool_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val);
extern uint16_t vsf_test_pool_used_cnt(const vsf_pool_t *obj_ptr);
extern const vsf_pool_info_t *vsf_test_pool_stat_info(const vsf_pool_t *obj_ptr);
extern void vsf_test_pool_run_mt_stress(vsf_test_ctx_t *ctx);
extern void *vsf_heap_malloc_aligned_imp(uint_fast32_t size, uint_fast32_t alignment);
extern void vsf_heap_free_imp(void *buffer);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_POOL_PERF_H__ */
