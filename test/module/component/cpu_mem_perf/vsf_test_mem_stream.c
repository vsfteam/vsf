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

#include "./vsf_test_cpu_mem_common.h"

#if VSF_USE_TEST == ENABLED

#include <stdio.h>

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_MEM_STREAM_ARRAY_LEN
#define VSF_TEST_MEM_STREAM_ARRAY_LEN 2048u
#endif

#ifndef VSF_TEST_MEM_STREAM_DEFAULT_ITERS
#define VSF_TEST_MEM_STREAM_DEFAULT_ITERS 200u
#endif

#ifndef VSF_TEST_MEM_STREAM_DEFAULT_WARMUP
#define VSF_TEST_MEM_STREAM_DEFAULT_WARMUP 5u
#endif

#define VSF_TEST_MEM_STREAM_SCALAR 3u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef void (*stream_kernel_fn_t)(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar);

typedef struct stream_op_desc_t {
    const char *op_name;
    uint32_t accesses_per_elem;
    stream_kernel_fn_t kernel;
} stream_op_desc_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_mem_stream_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

static void __stream_kernel_copy(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar);
static void __stream_kernel_scale(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar);
static void __stream_kernel_add(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar);
static void __stream_kernel_triad(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar);

/*============================ LOCAL VARIABLES ==============================*/

static uint32_t __s_stream_a[VSF_TEST_MEM_STREAM_ARRAY_LEN];
static uint32_t __s_stream_b[VSF_TEST_MEM_STREAM_ARRAY_LEN];
static uint32_t __s_stream_c[VSF_TEST_MEM_STREAM_ARRAY_LEN];
static vsf_test_perf_stats_t __s_stream_stats;
static volatile uint32_t __s_stream_sink;

static const stream_op_desc_t __c_stream_ops[4] = {
    { .op_name = "copy",  .accesses_per_elem = 2u, .kernel = __stream_kernel_copy  },
    { .op_name = "scale", .accesses_per_elem = 2u, .kernel = __stream_kernel_scale },
    { .op_name = "add",   .accesses_per_elem = 3u, .kernel = __stream_kernel_add   },
    { .op_name = "triad", .accesses_per_elem = 3u, .kernel = __stream_kernel_triad },
};

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_mem_stream = {
    .name          = "mem.perf.stream",
    .tags          = "mem,perf,stream,bandwidth",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 4u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_mem_stream_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_mem_stream);

/*============================ IMPLEMENTATION ================================*/

static void __stream_kernel_copy(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar)
{
    VSF_UNUSED_PARAM(b);
    VSF_UNUSED_PARAM(scalar);
    for (uint32_t i = 0u; i < len; i++) {
        c[i] = a[i];
    }
}

static void __stream_kernel_scale(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar)
{
    VSF_UNUSED_PARAM(a);
    for (uint32_t i = 0u; i < len; i++) {
        b[i] = scalar * c[i];
    }
}

static void __stream_kernel_add(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar)
{
    VSF_UNUSED_PARAM(scalar);
    for (uint32_t i = 0u; i < len; i++) {
        c[i] = a[i] + b[i];
    }
}

static void __stream_kernel_triad(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t len, uint32_t scalar)
{
    for (uint32_t i = 0u; i < len; i++) {
        a[i] = b[i] + scalar * c[i];
    }
}

static void __stream_init_arrays(uint32_t len)
{
    for (uint32_t i = 0u; i < len; i++) {
        __s_stream_a[i] = (i % 251u) + 1u;
        __s_stream_b[i] = ((i * 3u) % 251u) + 2u;
        __s_stream_c[i] = ((i * 5u) % 251u) + 3u;
    }
}

static void __stream_verify_checksum(vsf_test_ctx_t *ctx, uint16_t case_idx, uint32_t len, uint32_t scalar)
{
    uint64_t actual_sum = 0ULL;
    uint64_t expected_sum = 0ULL;

    for (uint32_t i = 0u; i < len; i++) {
        uint32_t init_a = (i % 251u) + 1u;
        uint32_t init_b = ((i * 3u) % 251u) + 2u;
        uint32_t init_c = ((i * 5u) % 251u) + 3u;
        uint32_t actual = 0u;
        uint32_t expect = 0u;

        switch (case_idx) {
        case 0u:
            actual = __s_stream_c[i];
            expect = init_a;
            break;
        case 1u:
            actual = __s_stream_b[i];
            expect = scalar * init_c;
            break;
        case 2u:
            actual = __s_stream_c[i];
            expect = init_a + init_b;
            break;
        case 3u:
        default:
            actual = __s_stream_a[i];
            expect = init_b + (scalar * init_c);
            break;
        }

        VSF_TEST_ASSERT_EQ_CTX(ctx, actual, expect);
        actual_sum += (uint64_t)actual;
        expected_sum += (uint64_t)expect;
    }

    VSF_TEST_ASSERT_EQ_CTX(ctx, actual_sum, expected_sum);
}

static void __vsf_test_mem_stream_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_stream_ops)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const stream_op_desc_t *op = &__c_stream_ops[case_idx];
    long iters_cfg = vsf_test_param_get_int_ctx(ctx, "iters", (long)VSF_TEST_MEM_STREAM_DEFAULT_ITERS);
    long warmup_cfg = vsf_test_param_get_int_ctx(ctx, "warmup", (long)VSF_TEST_MEM_STREAM_DEFAULT_WARMUP);
    iters_cfg = vsf_test_cpu_mem_clamp_long(iters_cfg, 1L, 100000L);
    warmup_cfg = vsf_test_cpu_mem_clamp_long(warmup_cfg, 0L, 1000L);

    uint32_t iters = (uint32_t)iters_cfg;
    uint32_t warmup = (uint32_t)warmup_cfg;
    uint32_t total_iters = warmup + iters;
    uint32_t len = (uint32_t)VSF_TEST_MEM_STREAM_ARRAY_LEN;
    uint32_t scalar = (uint32_t)VSF_TEST_MEM_STREAM_SCALAR;

    vsf_test_cpu_mem_perf_cfg_t perf_cfg;
    vsf_test_cpu_mem_perf_setup(ctx, &perf_cfg);

    __stream_init_arrays(len);
    vsf_test_perf_stats_reset(&__s_stream_stats);

    volatile stream_kernel_fn_t kernel_fn = op->kernel;

    for (uint32_t i = 0u; i < total_iters; i++) {
        uint64_t t0 = vsf_test_perf_cycles(&perf_cfg.perf);
        kernel_fn(__s_stream_a, __s_stream_b, __s_stream_c, len, scalar);
        uint64_t t1 = vsf_test_perf_cycles(&perf_cfg.perf);

        if (i >= warmup) {
            vsf_test_perf_stats_record(&__s_stream_stats, vsf_test_perf_elapsed_cycles(t0, t1));
        }

        uint32_t probe_idx = i % len;
        __s_stream_sink = __s_stream_a[probe_idx] ^ __s_stream_b[probe_idx] ^ __s_stream_c[probe_idx];
    }

    __stream_verify_checksum(ctx, case_idx, len, scalar);

    char prefix[48];
    snprintf(prefix, sizeof(prefix), "stream_%s", op->op_name);
    vsf_test_perf_stats_emit(ctx, prefix, &__s_stream_stats, perf_cfg.cpu_hz, 0u);

    uint64_t bytes_per_iter = (uint64_t)op->accesses_per_elem * (uint64_t)len * (uint64_t)sizeof(uint32_t);
    uint64_t total_bytes = bytes_per_iter * __s_stream_stats.count;
    uint64_t mb_s_x10 = 0u;

    if ((perf_cfg.cpu_hz > 0u) && (__s_stream_stats.sum_cycles > 0u)) {
        /* MB/s * 10 = (total_bytes * cpu_hz) / (100000 * sum_cycles) */
        mb_s_x10 = vsf_test_cpu_mem_mul_div_u64(total_bytes, (uint64_t)perf_cfg.cpu_hz,
                                                100000ULL * __s_stream_stats.sum_cycles);
    }

    char bw_key[64];
    snprintf(bw_key, sizeof(bw_key), "%s_mb_s_x10", prefix);
    vsf_test_cpu_mem_emit_u64(ctx, bw_key, mb_s_x10);
}

#endif /* VSF_USE_TEST == ENABLED */
