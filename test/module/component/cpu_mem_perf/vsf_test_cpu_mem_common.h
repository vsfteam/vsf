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

#ifndef __VSF_TEST_CPU_MEM_COMMON_H__
#define __VSF_TEST_CPU_MEM_COMMON_H__

/*============================ INCLUDES ======================================*/

#if !defined(VSF_TEST_CFG_STANDALONE) || (VSF_TEST_CFG_STANDALONE != 1)
#include "vsf.h"
#endif

#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

#include "component/test/vsf_test/vsf_test_perf.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_CPU_MEM_DEFAULT_CPU_MHZ
#define VSF_TEST_CPU_MEM_DEFAULT_CPU_MHZ 0u
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_cpu_mem_perf_cfg_t {
    uint32_t cpu_hz;
    vsf_test_perf_t perf;
} vsf_test_cpu_mem_perf_cfg_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_cpu_whetstone;
extern const vsf_test_suite_t vsf_test_mem_stream;

/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static inline long vsf_test_cpu_mem_clamp_long(long val, long lo, long hi)
{
    if (val < lo) {
        return lo;
    }
    if (val > hi) {
        return hi;
    }
    return val;
}

static inline void vsf_test_cpu_mem_perf_setup(vsf_test_ctx_t *ctx, vsf_test_cpu_mem_perf_cfg_t *cfg)
{
    if (cfg == NULL) {
        return;
    }

    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", (long)VSF_TEST_CPU_MEM_DEFAULT_CPU_MHZ);
    cpu_mhz = vsf_test_cpu_mem_clamp_long(cpu_mhz, 0L, 4000L);

    uint32_t req_hz = (uint32_t)cpu_mhz * 1000000u;
    (void)vsf_test_perf_init(&cfg->perf, req_hz);
    uint32_t eff_hz = vsf_test_perf_cpu_hz(&cfg->perf);
    cfg->cpu_hz = (eff_hz > 0u) ? eff_hz : req_hz;
}

static inline uint64_t vsf_test_cpu_mem_mul_div_u64(uint64_t a, uint64_t b, uint64_t d)
{
    if ((d == 0u) || (a == 0u) || (b == 0u)) {
        return 0u;
    }
    while ((a > (UINT64_MAX / b)) && (d > 1u)) {
        if (a >= b) {
            a >>= 1u;
        } else {
            b >>= 1u;
        }
        d >>= 1u;
    }
    if (a > (UINT64_MAX / b)) {
        return UINT64_MAX;
    }
    return (a * b) / d;
}

static inline void vsf_test_cpu_mem_fmt_u64(char *buf, size_t size, uint64_t val)
{
    char tmp[24];
    size_t len = 0u;

    if ((buf == NULL) || (size == 0u)) {
        return;
    }

    do {
        tmp[len++] = (char)('0' + (char)(val % 10ULL));
        val /= 10ULL;
    } while ((val > 0ULL) && (len < sizeof(tmp)));

    size_t pos = 0u;
    while ((len > 0u) && ((pos + 1u) < size)) {
        buf[pos++] = tmp[--len];
    }
    buf[pos] = '\0';
}

static inline void vsf_test_cpu_mem_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char val_buf[24];
    vsf_test_cpu_mem_fmt_u64(val_buf, sizeof(val_buf), val);
    VSF_TEST_METRIC_CTX(ctx, key, "%s", val_buf);
}

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED */
#endif /* __VSF_TEST_CPU_MEM_COMMON_H__ */
