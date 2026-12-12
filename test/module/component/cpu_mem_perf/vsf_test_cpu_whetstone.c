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

#include <math.h>

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_CPU_WHETSTONE_DEFAULT_LOOPS
#define VSF_TEST_CPU_WHETSTONE_DEFAULT_LOOPS 10u
#endif

#define VSF_TEST_WHET_T_DP  0.499975
#define VSF_TEST_WHET_T1_DP 0.50025
#define VSF_TEST_WHET_T2_DP 2.0

#define VSF_TEST_WHET_T_SP  0.499975f
#define VSF_TEST_WHET_T1_SP 0.50025f
#define VSF_TEST_WHET_T2_SP 2.0f

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct whet_result_t {
    double e1[5];
    double x;
    double y;
    double z;
    double checksum;
    int32_t j_n3;
    int32_t j;
    int32_t k;
    int32_t l;
} whet_result_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_whetstone_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static volatile float __s_whet_sink_sp;
static volatile double __s_whet_sink_dp;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_cpu_whetstone = {
    .name          = "cpu.perf.whetstone",
    .tags          = "cpu,perf,whetstone,fpu",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_whetstone_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_cpu_whetstone);

/*============================ IMPLEMENTATION ================================*/

static void __whet_pa_sp(float e[5])
{
    uint32_t j = 0u;
    do {
        e[1] = ( e[1] + e[2] + e[3] - e[4]) * VSF_TEST_WHET_T_SP;
        e[2] = ( e[1] + e[2] - e[3] + e[4]) * VSF_TEST_WHET_T_SP;
        e[3] = ( e[1] - e[2] + e[3] + e[4]) * VSF_TEST_WHET_T_SP;
        e[4] = (-e[1] + e[2] + e[3] + e[4]) / VSF_TEST_WHET_T2_SP;
        j++;
    } while (j < 6u);
}

static void __whet_p3_sp(float x, float y, float *z)
{
    float x1 = VSF_TEST_WHET_T_SP * (x + y);
    float y1 = VSF_TEST_WHET_T_SP * (x1 + y);
    *z = (x1 + y1) / VSF_TEST_WHET_T2_SP;
}

static void __whet_p0_sp(float e1[5], int32_t j, int32_t k, int32_t l)
{
    e1[j] = e1[k];
    e1[k] = e1[l];
    e1[l] = e1[j];
}

static void __whet_pa_dp(double e[5])
{
    uint32_t j = 0u;
    do {
        e[1] = ( e[1] + e[2] + e[3] - e[4]) * VSF_TEST_WHET_T_DP;
        e[2] = ( e[1] + e[2] - e[3] + e[4]) * VSF_TEST_WHET_T_DP;
        e[3] = ( e[1] - e[2] + e[3] + e[4]) * VSF_TEST_WHET_T_DP;
        e[4] = (-e[1] + e[2] + e[3] + e[4]) / VSF_TEST_WHET_T2_DP;
        j++;
    } while (j < 6u);
}

static void __whet_p3_dp(double x, double y, double *z)
{
    double x1 = VSF_TEST_WHET_T_DP * (x + y);
    double y1 = VSF_TEST_WHET_T_DP * (x1 + y);
    *z = (x1 + y1) / VSF_TEST_WHET_T2_DP;
}

static void __whet_p0_dp(double e1[5], int32_t j, int32_t k, int32_t l)
{
    e1[j] = e1[k];
    e1[k] = e1[l];
    e1[l] = e1[j];
}

static void __whet_run_sp(uint32_t loops, whet_result_t *out)
{
    void (* volatile pa_fn)(float *) = __whet_pa_sp;
    void (* volatile p3_fn)(float, float, float *) = __whet_p3_sp;
    void (* volatile p0_fn)(float *, int32_t, int32_t, int32_t) = __whet_p0_sp;

    uint32_t n1 = 12u * loops;
    uint32_t n2 = 14u * loops;
    uint32_t n3 = 345u * loops;
    uint32_t n4 = 210u * loops;
    uint32_t n5 = 32u * loops;
    uint32_t n6 = 899u * loops;
    uint32_t n7 = 616u * loops;
    uint32_t n8 = 93u * loops;

    float e1[5] = { 0.0f, 1.0f, -1.0f, -1.0f, -1.0f };

    /* Module N1: Array elements */
    for (uint32_t i = 0u; i < n1; i++) {
        e1[1] = ( e1[1] + e1[2] + e1[3] - e1[4]) * VSF_TEST_WHET_T_SP;
        e1[2] = ( e1[1] + e1[2] - e1[3] + e1[4]) * VSF_TEST_WHET_T_SP;
        e1[3] = ( e1[1] - e1[2] + e1[3] + e1[4]) * VSF_TEST_WHET_T_SP;
        e1[4] = (-e1[1] + e1[2] + e1[3] + e1[4]) * VSF_TEST_WHET_T_SP;
    }

    /* Module N2: Array as parameter */
    for (uint32_t i = 0u; i < n2; i++) {
        pa_fn(e1);
    }

    /* Module N3: Conditional jumps */
    int32_t j = 1;
    for (uint32_t i = 0u; i < n3; i++) {
        if (j == 1) {
            j = 2;
        } else {
            j = 3;
        }
        if (j > 2) {
            j = 0;
        } else {
            j = 1;
        }
        if (j < 1) {
            j = 1;
        } else {
            j = 0;
        }
    }
    int32_t j_n3 = j;

    /* Module N4: Integer arithmetic */
    j = 1;
    int32_t k = 2;
    int32_t l = 3;
    for (uint32_t i = 0u; i < n4; i++) {
        j = j * (k - j) * (l - k);
        k = l * k - (l - j) * k;
        l = (l - k) * (k + j);
        e1[l - 1] = (float)(j + k + l);
        e1[k - 1] = (float)(j * k * l);
    }

    /* Module N5: Trigonometric functions */
    float x = 0.5f;
    float y = 0.5f;
    for (uint32_t i = 0u; i < n5; i++) {
        x = VSF_TEST_WHET_T_SP * atanf(VSF_TEST_WHET_T2_SP * sinf(x) * cosf(x) / (cosf(x + y) + cosf(x - y) - 1.0f));
        y = VSF_TEST_WHET_T_SP * atanf(VSF_TEST_WHET_T2_SP * sinf(y) * cosf(y) / (cosf(x + y) + cosf(x - y) - 1.0f));
    }

    /* Module N6: Procedure calls */
    float xp = 1.0f;
    float yp = 1.0f;
    float z = 1.0f;
    for (uint32_t i = 0u; i < n6; i++) {
        p3_fn(xp, yp, &z);
    }

    /* Module N7: Array references */
    j = 1;
    k = 2;
    l = 3;
    for (uint32_t i = 0u; i < n7; i++) {
        p0_fn(e1, j, k, l);
    }

    /* Module N8: Standard functions */
    float xs = 0.75f;
    for (uint32_t i = 0u; i < n8; i++) {
        xs = sqrtf(expf(logf(xs) / VSF_TEST_WHET_T1_SP));
    }

    float sum = e1[1] + e1[2] + e1[3] + e1[4] + x + y + z + xs;
    __s_whet_sink_sp = sum;

    out->e1[0] = (double)e1[0];
    out->e1[1] = (double)e1[1];
    out->e1[2] = (double)e1[2];
    out->e1[3] = (double)e1[3];
    out->e1[4] = (double)e1[4];
    out->x = (double)xs;
    out->y = (double)y;
    out->z = (double)z;
    out->checksum = (double)sum;
    out->j_n3 = j_n3;
    out->j = j;
    out->k = k;
    out->l = l;
}

static void __whet_run_dp(uint32_t loops, whet_result_t *out)
{
    void (* volatile pa_fn)(double *) = __whet_pa_dp;
    void (* volatile p3_fn)(double, double, double *) = __whet_p3_dp;
    void (* volatile p0_fn)(double *, int32_t, int32_t, int32_t) = __whet_p0_dp;

    uint32_t n1 = 12u * loops;
    uint32_t n2 = 14u * loops;
    uint32_t n3 = 345u * loops;
    uint32_t n4 = 210u * loops;
    uint32_t n5 = 32u * loops;
    uint32_t n6 = 899u * loops;
    uint32_t n7 = 616u * loops;
    uint32_t n8 = 93u * loops;

    double e1[5] = { 0.0, 1.0, -1.0, -1.0, -1.0 };

    /* Module N1: Array elements */
    for (uint32_t i = 0u; i < n1; i++) {
        e1[1] = ( e1[1] + e1[2] + e1[3] - e1[4]) * VSF_TEST_WHET_T_DP;
        e1[2] = ( e1[1] + e1[2] - e1[3] + e1[4]) * VSF_TEST_WHET_T_DP;
        e1[3] = ( e1[1] - e1[2] + e1[3] + e1[4]) * VSF_TEST_WHET_T_DP;
        e1[4] = (-e1[1] + e1[2] + e1[3] + e1[4]) * VSF_TEST_WHET_T_DP;
    }

    /* Module N2: Array as parameter */
    for (uint32_t i = 0u; i < n2; i++) {
        pa_fn(e1);
    }

    /* Module N3: Conditional jumps */
    int32_t j = 1;
    for (uint32_t i = 0u; i < n3; i++) {
        if (j == 1) {
            j = 2;
        } else {
            j = 3;
        }
        if (j > 2) {
            j = 0;
        } else {
            j = 1;
        }
        if (j < 1) {
            j = 1;
        } else {
            j = 0;
        }
    }
    int32_t j_n3 = j;

    /* Module N4: Integer arithmetic */
    j = 1;
    int32_t k = 2;
    int32_t l = 3;
    for (uint32_t i = 0u; i < n4; i++) {
        j = j * (k - j) * (l - k);
        k = l * k - (l - j) * k;
        l = (l - k) * (k + j);
        e1[l - 1] = (double)(j + k + l);
        e1[k - 1] = (double)(j * k * l);
    }

    /* Module N5: Trigonometric functions */
    double x = 0.5;
    double y = 0.5;
    for (uint32_t i = 0u; i < n5; i++) {
        x = VSF_TEST_WHET_T_DP * atan(VSF_TEST_WHET_T2_DP * sin(x) * cos(x) / (cos(x + y) + cos(x - y) - 1.0));
        y = VSF_TEST_WHET_T_DP * atan(VSF_TEST_WHET_T2_DP * sin(y) * cos(y) / (cos(x + y) + cos(x - y) - 1.0));
    }

    /* Module N6: Procedure calls */
    double xp = 1.0;
    double yp = 1.0;
    double z = 1.0;
    for (uint32_t i = 0u; i < n6; i++) {
        p3_fn(xp, yp, &z);
    }

    /* Module N7: Array references */
    j = 1;
    k = 2;
    l = 3;
    for (uint32_t i = 0u; i < n7; i++) {
        p0_fn(e1, j, k, l);
    }

    /* Module N8: Standard functions */
    double xs = 0.75;
    for (uint32_t i = 0u; i < n8; i++) {
        xs = sqrt(exp(log(xs) / VSF_TEST_WHET_T1_DP));
    }

    double sum = e1[1] + e1[2] + e1[3] + e1[4] + x + y + z + xs;
    __s_whet_sink_dp = sum;

    out->e1[0] = e1[0];
    out->e1[1] = e1[1];
    out->e1[2] = e1[2];
    out->e1[3] = e1[3];
    out->e1[4] = e1[4];
    out->x = xs;
    out->y = y;
    out->z = z;
    out->checksum = sum;
    out->j_n3 = j_n3;
    out->j = j;
    out->k = k;
    out->l = l;
}

static void __vsf_test_whetstone_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= 2u) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    long loops_cfg = vsf_test_param_get_int_ctx(ctx, "loops", (long)VSF_TEST_CPU_WHETSTONE_DEFAULT_LOOPS);
    loops_cfg = vsf_test_cpu_mem_clamp_long(loops_cfg, 1L, 100000L);
    uint32_t loops = (uint32_t)loops_cfg;

    vsf_test_cpu_mem_perf_cfg_t perf_cfg;
    vsf_test_cpu_mem_perf_setup(ctx, &perf_cfg);

    whet_result_t res;
    uint64_t t0 = vsf_test_perf_cycles(&perf_cfg.perf);
    if (case_idx == 0u) {
        __whet_run_sp(loops, &res);
    } else {
        __whet_run_dp(loops, &res);
    }
    uint64_t t1 = vsf_test_perf_cycles(&perf_cfg.perf);

    /* Verify numerical result invariants across all 8 Whetstone modules */
    int32_t expected_j_n3 = (((345u * loops) & 1u) != 0u) ? 0 : 1;
    VSF_TEST_ASSERT_EQ_CTX(ctx, res.j_n3, expected_j_n3);
    VSF_TEST_ASSERT_EQ_CTX(ctx, res.j, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, res.k, 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, res.l, 3);

    VSF_TEST_ASSERT_CTX(ctx, isfinite(res.e1[1]) && isfinite(res.e1[2]) && isfinite(res.e1[3]) && isfinite(res.e1[4]));
    VSF_TEST_ASSERT_CTX(ctx, fabs(res.e1[1] - res.e1[3]) < 1e-6);
    VSF_TEST_ASSERT_CTX(ctx, isfinite(res.y) && (res.y > 0.0) && (res.y < 0.6));
    VSF_TEST_ASSERT_CTX(ctx, isfinite(res.z) && (fabs(res.z - 0.9999375) < 1e-3));
    VSF_TEST_ASSERT_CTX(ctx, isfinite(res.x) && (res.x >= 0.749) && (res.x <= 1.001));
    VSF_TEST_ASSERT_CTX(ctx, isfinite(res.checksum));

    uint64_t cycles_total = vsf_test_perf_elapsed_cycles(t0, t1);
    uint64_t elapsed_us = vsf_test_perf_cycles_to_us(cycles_total, perf_cfg.cpu_hz);

    /* 1 Whetstone loop unit = 100 KWI (100,000 Whetstone instructions) */
    uint64_t total_kwi = 100ULL * (uint64_t)loops;
    uint64_t kwips_x100 = 0u;
    uint64_t kwips_per_mhz_x100 = 0u;

    if (cycles_total > 0u) {
        kwips_per_mhz_x100 = vsf_test_cpu_mem_mul_div_u64(total_kwi, 100000000ULL, cycles_total);
        if (perf_cfg.cpu_hz > 0u) {
            kwips_x100 = vsf_test_cpu_mem_mul_div_u64(total_kwi * 100ULL, (uint64_t)perf_cfg.cpu_hz, cycles_total);
        }
    }

    const char *kwips_key = (case_idx == 0u) ? "whetstone_sp_kwips_x100" : "whetstone_dp_kwips_x100";
    vsf_test_cpu_mem_emit_u64(ctx, kwips_key, kwips_x100);
    vsf_test_cpu_mem_emit_u64(ctx, "cycles_total", cycles_total);
    vsf_test_cpu_mem_emit_u64(ctx, "elapsed_us", elapsed_us);
    vsf_test_cpu_mem_emit_u64(ctx, "kwips_per_mhz_x100", kwips_per_mhz_x100);
}

#endif /* VSF_USE_TEST == ENABLED */
