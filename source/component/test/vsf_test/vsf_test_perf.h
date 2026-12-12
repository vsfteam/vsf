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

#ifndef __VSF_TEST_PERF_H__
#define __VSF_TEST_PERF_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_test.h"

#if VSF_USE_TEST == ENABLED

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_perf_t {
    uint32_t cpu_hz;
    uint32_t last_raw32;
    uint64_t high_word;
    uint64_t last_tsc;
    bool has_cycles;
    bool initialized;
} vsf_test_perf_t;

typedef struct vsf_test_perf_stats_t {
    uint64_t count;
    uint64_t sum_cycles;
    uint64_t min_cycles;
    uint64_t max_cycles;
    uint32_t samples[64]; /* reservoir / ring for P50/P95/P99 */
    uint32_t sample_count;
} vsf_test_perf_stats_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

/* Initialize cycle counter hardware (e.g. Cortex-M DWT->CYCCNT). Returns true if hardware cycle counter is active. */
extern bool vsf_test_perf_init(vsf_test_perf_t *perf, uint32_t cpu_hz);
extern bool vsf_test_perf_has_cycles(const vsf_test_perf_t *perf);
extern uint32_t vsf_test_perf_cpu_hz(const vsf_test_perf_t *perf);
/* Returns monotonic 64-bit cycle count (handles 32-bit wrap via software high word or 64-bit counter). */
extern uint64_t vsf_test_perf_cycles(vsf_test_perf_t *perf);
/* Returns cycles elapsed between start and end (wrap-safe). */
extern uint64_t vsf_test_perf_elapsed_cycles(uint64_t start, uint64_t end);
/* Convert cycles to microseconds using cpu_hz (returns 0 if cpu_hz == 0). */
extern uint64_t vsf_test_perf_cycles_to_us(uint64_t cycles, uint32_t cpu_hz);

extern void vsf_test_perf_stats_reset(vsf_test_perf_stats_t *st);
extern void vsf_test_perf_stats_record(vsf_test_perf_stats_t *st, uint64_t cycles);
/* Emit standardized metrics via VSF_TEST_METRIC_CTX:
 * <prefix>_cycles_avg, <prefix>_cycles_p95, <prefix>_cycles_max,
 * <prefix>_us_avg, <prefix>_mcps_x100, <prefix>_cpu_pct_x10, <prefix>_rtf_x100
 * (mcps/cpu_pct/rtf emitted when cpu_hz > 0 and frame_duration_us > 0). */
extern void vsf_test_perf_stats_emit(vsf_test_ctx_t *tc, const char *prefix, const vsf_test_perf_stats_t *st,
                                     uint32_t cpu_hz, uint32_t frame_duration_us);

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED */
#endif /* __VSF_TEST_PERF_H__ */
