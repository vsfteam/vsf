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

#include "./vsf_test_coremark.h"

#if VSF_TEST_COREMARK_ENABLE == ENABLED

#include "component/test/vsf_test/vsf_test_perf.h"
#include "coremark.h"

#include <string.h>

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_COREMARK_AUTOCAL_PROBE_MIN_US
#define VSF_TEST_COREMARK_AUTOCAL_PROBE_MIN_US 50000ULL
#endif

#ifndef VSF_TEST_COREMARK_AUTOCAL_TARGET_US
#define VSF_TEST_COREMARK_AUTOCAL_TARGET_US 1000000ULL
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct __vsf_coremark_crcfinal_entry_t {
    uint32_t iterations;
    ee_u16 crcfinal;
} __vsf_coremark_crcfinal_entry_t;

typedef struct __vsf_coremark_run_result_t {
    uint32_t iterations;
    uint64_t elapsed_us;
    uint64_t cycles_total;
    ee_u16 seedcrc;
    ee_u16 crclist;
    ee_u16 crcmatrix;
    ee_u16 crcstate;
    ee_u16 crcfinal;
    bool crc_valid;
    bool types_ok;
    bool list_size_ok;
} __vsf_coremark_run_result_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_coremark_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val);
static void __vsf_coremark_init_results(core_results *res, void *memblock, ee_u32 total_size, ee_u32 iterations);
static void __vsf_coremark_iterate(core_results *res);
static uint64_t __vsf_coremark_measure_us(vsf_test_t *eng, const vsf_test_perf_t *perf, uint32_t cpu_hz,
                                          uint64_t t0_us, uint64_t t1_us, uint64_t cycles_total);
static uint32_t __vsf_coremark_autocalibrate(vsf_test_t *eng, vsf_test_perf_t *perf, uint32_t cpu_hz, void *memblock);
static bool __vsf_coremark_verify_crcs(const core_results *res, ee_u16 seedcrc, uint32_t iterations);

/*============================ LOCAL VARIABLES ===============================*/

static const uint32_t __s_coremark_autocal_ladder[] = {
    100u, 1000u, 2000u, 5000u, 10000u, 20000u, 50000u, 100000u, 500000u,
};

/* Golden final CRCs for 2K performance run (seed1=0, seed2=0, seed3=0x66, size=666). */
static const __vsf_coremark_crcfinal_entry_t __s_coremark_2k_perf_crcfinal[] = {
    { 1u, (ee_u16)0xe714u },     { 10u, (ee_u16)0xfcafu },    { 100u, (ee_u16)0x988cu },
    { 1000u, (ee_u16)0xd340u },  { 2000u, (ee_u16)0x4983u },  { 5000u, (ee_u16)0xbd59u },
    { 10000u, (ee_u16)0x988cu }, { 20000u, (ee_u16)0x382fu }, { 50000u, (ee_u16)0xa14cu },
    { 100000u, (ee_u16)0xd340u }, { 500000u, (ee_u16)0xbd59u },
};

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_coremark_suite = {
    .name = "coremark",
    .tags = "component,perf,benchmark,coremark",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .params_stride = 0u,
    .timeout_ms = VSF_TEST_COREMARK_SUITE_TIMEOUT_MS,
    .params_table = NULL,
    .setup = NULL,
    .run_fn = vsf_test_coremark_run,
    .teardown = NULL,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_coremark_suite);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_coremark_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    size_t pos = sizeof(buf) - 1u;
    buf[pos] = '\0';
    if (val == 0ULL) {
        buf[--pos] = '0';
    } else {
        while ((val > 0ULL) && (pos > 0u)) {
            buf[--pos] = (char)('0' + (val % 10ULL));
            val /= 10ULL;
        }
    }
    VSF_TEST_METRIC_CTX(ctx, key, "%s", &buf[pos]);
}

static void __vsf_coremark_init_results(core_results *res, void *memblock, ee_u32 total_size, ee_u32 iterations)
{
    memset(res, 0, sizeof(*res));
    res->seed1 = 0;
    res->seed2 = 0;
    res->seed3 = 0x66;
    res->iterations = iterations;
    res->execs = ALL_ALGORITHMS_MASK;
    res->size = total_size / (ee_u32)NUM_ALGORITHMS;
    res->memblock[0] = memblock;
    res->memblock[1] = (ee_u8 *)memblock;
    res->memblock[2] = (ee_u8 *)memblock + res->size;
    res->memblock[3] = (ee_u8 *)memblock + (res->size * 2u);
    res->err = 0;

    res->list = core_list_init(res->size, (list_head *)res->memblock[1], res->seed1);
    core_init_matrix(res->size, res->memblock[2],
                     (ee_s32)res->seed1 | (((ee_s32)res->seed2) << 16), &res->mat);
    core_init_state(res->size, res->seed1, (ee_u8 *)res->memblock[3]);
}

static void __vsf_coremark_iterate(core_results *res)
{
    ee_u32 i;
    ee_u16 crc;
    ee_u32 iterations = res->iterations;

    res->crc = 0;
    res->crclist = 0;
    res->crcmatrix = 0;
    res->crcstate = 0;

    for (i = 0u; i < iterations; i++) {
        crc = core_bench_list(res, 1);
        res->crc = crcu16(crc, res->crc);
        crc = core_bench_list(res, -1);
        res->crc = crcu16(crc, res->crc);
        if (i == 0u) {
            res->crclist = res->crc;
        }
    }
}

static uint64_t __vsf_coremark_measure_us(vsf_test_t *eng, const vsf_test_perf_t *perf, uint32_t cpu_hz,
                                          uint64_t t0_us, uint64_t t1_us, uint64_t cycles_total)
{
    uint64_t elapsed_us = 0ULL;
    if ((eng != NULL) && vsf_test_has_uptime_ctx(eng) && (t1_us >= t0_us)) {
        elapsed_us = t1_us - t0_us;
    }
    if ((elapsed_us == 0ULL) && vsf_test_perf_has_cycles(perf) && (cpu_hz > 0u)) {
        elapsed_us = vsf_test_perf_cycles_to_us(cycles_total, cpu_hz);
    }
    return elapsed_us;
}

static uint32_t __vsf_coremark_autocalibrate(vsf_test_t *eng, vsf_test_perf_t *perf, uint32_t cpu_hz, void *memblock)
{
    static const uint32_t probe_steps[] = { 10u, 100u, 1000u, 10000u, 100000u };
    bool has_cycles = vsf_test_perf_has_cycles(perf);
    bool has_uptime = (eng != NULL) && vsf_test_has_uptime_ctx(eng);

    uint32_t measured_iters = 100u;
    uint64_t measured_us = 0ULL;

    for (size_t i = 0u; i < (sizeof(probe_steps) / sizeof(probe_steps[0])); i++) {
        core_results probe_res;
        __vsf_coremark_init_results(&probe_res, memblock, (ee_u32)TOTAL_DATA_SIZE, (ee_u32)probe_steps[i]);

        uint64_t t0_us = has_uptime ? vsf_test_uptime_us_ctx(eng) : 0ULL;
        uint64_t c0 = has_cycles ? vsf_test_perf_cycles(perf) : 0ULL;
        __vsf_coremark_iterate(&probe_res);
        uint64_t c1 = has_cycles ? vsf_test_perf_cycles(perf) : 0ULL;
        uint64_t t1_us = has_uptime ? vsf_test_uptime_us_ctx(eng) : 0ULL;

        uint64_t cyc = has_cycles ? vsf_test_perf_elapsed_cycles(c0, c1) : 0ULL;
        uint64_t us = __vsf_coremark_measure_us(eng, perf, cpu_hz, t0_us, t1_us, cyc);

        measured_iters = probe_steps[i];
        measured_us = us;
        if (us >= VSF_TEST_COREMARK_AUTOCAL_PROBE_MIN_US) {
            break;
        }
    }

    if (measured_us == 0ULL) {
        return VSF_TEST_COREMARK_DEFAULT_ITERS;
    }

    uint64_t target_iters = ((uint64_t)measured_iters * VSF_TEST_COREMARK_AUTOCAL_TARGET_US) / measured_us;
    size_t ladder_len = sizeof(__s_coremark_autocal_ladder) / sizeof(__s_coremark_autocal_ladder[0]);
    for (size_t i = 0u; i < ladder_len; i++) {
        if ((uint64_t)__s_coremark_autocal_ladder[i] >= target_iters) {
            return __s_coremark_autocal_ladder[i];
        }
    }
    return __s_coremark_autocal_ladder[ladder_len - 1u];
}

static bool __vsf_coremark_verify_crcs(const core_results *res, ee_u16 seedcrc, uint32_t iterations)
{
    ee_u16 exp_list = 0u;
    ee_u16 exp_matrix = 0u;
    ee_u16 exp_state = 0u;
    bool known_seed = true;

    switch (seedcrc) {
    case 0x8a02u: /* 6K performance run (2000 per algorithm) */
        exp_list = 0xd4b0u;
        exp_matrix = 0xbe52u;
        exp_state = 0x5e47u;
        break;
    case 0x4eafu: /* Profile run (400 per algorithm) */
        exp_list = 0x6a79u;
        exp_matrix = 0x5608u;
        exp_state = 0xe5a4u;
        break;
    case 0xe9f5u: /* 2K performance run (666 per algorithm) */
        exp_list = 0xe714u;
        exp_matrix = 0x1fd7u;
        exp_state = 0x8e3au;
        break;
    default:
        known_seed = false;
        break;
    }

    if (!known_seed) {
        return false;
    }
    if ((res->crclist != exp_list) || (res->crcmatrix != exp_matrix) || (res->crcstate != exp_state)) {
        return false;
    }

    if (iterations == 1u) {
        return (res->crc == exp_list);
    }
    if (seedcrc == 0xe9f5u) {
        size_t n = sizeof(__s_coremark_2k_perf_crcfinal) / sizeof(__s_coremark_2k_perf_crcfinal[0]);
        for (size_t i = 0u; i < n; i++) {
            if (__s_coremark_2k_perf_crcfinal[i].iterations == iterations) {
                return (res->crc == __s_coremark_2k_perf_crcfinal[i].crcfinal);
            }
        }
    }
    return (res->crc != 0u);
}

void vsf_test_coremark_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx != 0u) {
        VSF_TEST_SKIP_CTX(ctx, "unsupported coremark case");
        return;
    }

    vsf_test_t *eng = ((ctx != NULL) && (ctx->engine != NULL)) ? ctx->engine : vsf_test_active();

    long iters_kv = vsf_test_param_get_int_ctx(ctx, "iters", -1L);
    long cpu_mhz_kv = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", 0L);

    VSF_TEST_ASSERT_CTX(ctx, (iters_kv == -1L) || (iters_kv >= 0L));
    VSF_TEST_ASSERT_CTX(ctx, cpu_mhz_kv >= 0L);

    vsf_test_perf_t perf;
    uint32_t req_cpu_hz = (cpu_mhz_kv > 0L) ? (uint32_t)((uint64_t)cpu_mhz_kv * 1000000ULL) : 0u;
    (void)vsf_test_perf_init(&perf, req_cpu_hz);
    uint32_t eff_cpu_hz = vsf_test_perf_cpu_hz(&perf);

    uint32_t cpu_mhz = 0u;
    if (cpu_mhz_kv > 0L) {
        cpu_mhz = (uint32_t)cpu_mhz_kv;
    } else if (eff_cpu_hz >= 1000000u) {
        cpu_mhz = eff_cpu_hz / 1000000u;
    }

#if (MEM_METHOD == MEM_MALLOC)
    void *memblock = portable_malloc((ee_size_t)TOTAL_DATA_SIZE);
    VSF_TEST_ASSERT_CTX(ctx, memblock != NULL);
#else
    static ee_u8 s_coremark_static_mem[TOTAL_DATA_SIZE];
    void *memblock = (void *)s_coremark_static_mem;
#endif

    __vsf_coremark_run_result_t run_out;
    memset(&run_out, 0, sizeof(run_out));
    run_out.list_size_ok = (sizeof(struct list_head_s) <= 128u);
    run_out.types_ok = (check_data_types() == 0u);

    if (run_out.list_size_ok && run_out.types_ok) {
        uint32_t iters = (iters_kv < 0L) ? (uint32_t)VSF_TEST_COREMARK_DEFAULT_ITERS : (uint32_t)iters_kv;
        if (iters == 0u) {
            iters = __vsf_coremark_autocalibrate(eng, &perf, eff_cpu_hz, memblock);
        }
        run_out.iterations = iters;

        core_results res;
        __vsf_coremark_init_results(&res, memblock, (ee_u32)TOTAL_DATA_SIZE, (ee_u32)iters);

        bool has_cycles = vsf_test_perf_has_cycles(&perf);
        bool has_uptime = (eng != NULL) && vsf_test_has_uptime_ctx(eng);

        uint64_t t0_us = has_uptime ? vsf_test_uptime_us_ctx(eng) : 0ULL;
        uint64_t c0 = has_cycles ? vsf_test_perf_cycles(&perf) : 0ULL;
        __vsf_coremark_iterate(&res);
        uint64_t c1 = has_cycles ? vsf_test_perf_cycles(&perf) : 0ULL;
        uint64_t t1_us = has_uptime ? vsf_test_uptime_us_ctx(eng) : 0ULL;

        run_out.cycles_total = has_cycles ? vsf_test_perf_elapsed_cycles(c0, c1) : 0ULL;
        run_out.elapsed_us = __vsf_coremark_measure_us(eng, &perf, eff_cpu_hz, t0_us, t1_us, run_out.cycles_total);

        ee_u16 seedcrc = 0u;
        seedcrc = crc16(res.seed1, seedcrc);
        seedcrc = crc16(res.seed2, seedcrc);
        seedcrc = crc16(res.seed3, seedcrc);
        seedcrc = crc16((ee_s16)res.size, seedcrc);

        run_out.seedcrc = seedcrc;
        run_out.crclist = res.crclist;
        run_out.crcmatrix = res.crcmatrix;
        run_out.crcstate = res.crcstate;
        run_out.crcfinal = res.crc;
        run_out.crc_valid = __vsf_coremark_verify_crcs(&res, seedcrc, iters);
    }

#if (MEM_METHOD == MEM_MALLOC)
    portable_free(memblock);
#endif

    VSF_TEST_ASSERT_CTX(ctx, run_out.list_size_ok);
    VSF_TEST_ASSERT_CTX(ctx, run_out.types_ok);

    uint64_t elapsed_ms = (run_out.elapsed_us + 500ULL) / 1000ULL;
    uint64_t coremark_x100 = 0ULL;
    if (run_out.elapsed_us > 0ULL) {
        coremark_x100 = ((uint64_t)run_out.iterations * 100000000ULL + (run_out.elapsed_us / 2ULL)) /
                        run_out.elapsed_us;
    }

    __vsf_coremark_emit_u64(ctx, "iterations", (uint64_t)run_out.iterations);
    __vsf_coremark_emit_u64(ctx, "elapsed_ms", elapsed_ms);
    __vsf_coremark_emit_u64(ctx, "cycles_total", run_out.cycles_total);
    __vsf_coremark_emit_u64(ctx, "coremark_x100", coremark_x100);
    if (cpu_mhz > 0u) {
        uint64_t coremark_per_mhz_x100 = (coremark_x100 + ((uint64_t)cpu_mhz / 2ULL)) / (uint64_t)cpu_mhz;
        __vsf_coremark_emit_u64(ctx, "coremark_per_mhz_x100", coremark_per_mhz_x100);
    }
    VSF_TEST_METRIC_CTX(ctx, "crc_valid", "%u", run_out.crc_valid ? 1u : 0u);

    VSF_TEST_TRACE_INFO("coremark: iters=%lu elapsed_us=%llu seedcrc=0x%04x list=0x%04x matrix=0x%04x state=0x%04x "
                        "final=0x%04x crc_valid=%u" VSF_TEST_CFG_LINEEND,
                        (unsigned long)run_out.iterations, (unsigned long long)run_out.elapsed_us,
                        (unsigned)run_out.seedcrc, (unsigned)run_out.crclist, (unsigned)run_out.crcmatrix,
                        (unsigned)run_out.crcstate, (unsigned)run_out.crcfinal, run_out.crc_valid ? 1u : 0u);

    VSF_TEST_ASSERT_EQ_CTX(ctx, run_out.crc_valid ? 1u : 0u, 1u);
    VSF_TEST_ASSERT_CTX(ctx, run_out.elapsed_us > 0ULL);
    VSF_TEST_ASSERT_CTX(ctx, coremark_x100 > 0ULL);
}

#endif /* VSF_TEST_COREMARK_ENABLE == ENABLED */
/* EOF */
