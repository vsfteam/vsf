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

#include "./vsf_test_audio_dsp_common.h"

#if VSF_USE_TEST == ENABLED

#ifndef VSF_TEST_DSP_USE_CMSIS_DSP
#define VSF_TEST_DSP_USE_CMSIS_DSP 0
#endif

#ifndef VSF_TEST_DSP_USE_ESP_DSP
#define VSF_TEST_DSP_USE_ESP_DSP 0
#endif

#if VSF_TEST_DSP_USE_CMSIS_DSP && VSF_TEST_DSP_USE_ESP_DSP
#error "VSF_TEST_DSP_USE_CMSIS_DSP and VSF_TEST_DSP_USE_ESP_DSP cannot both be enabled"
#endif

#if VSF_TEST_DSP_USE_CMSIS_DSP
#include "arm_math.h"
#elif VSF_TEST_DSP_USE_ESP_DSP
#include "dsps_biquad.h"
#include "dsps_fft2r.h"
#include "dsps_fir.h"
#endif

#include <math.h>
#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_DSP_SR_HZ          48000u
#define VSF_TEST_DSP_BLOCK_SAMPLES  480u
#define VSF_TEST_DSP_BLOCK_US       10000u
#define VSF_TEST_DSP_FIR_TAPS       64u
#define VSF_TEST_DSP_BIQUAD_STAGES  4u
#define VSF_TEST_DSP_FFT_LEN        256u
#define VSF_TEST_DSP_FFT_US         5333u
#define VSF_TEST_DSP_BIQUAD_SHIFT   1

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum dsp_case_id_t {
    DSP_CASE_FIR64_Q15 = 0,
    DSP_CASE_FIR64_F32,
    DSP_CASE_BIQUAD4_Q15,
    DSP_CASE_BIQUAD4_F32,
    DSP_CASE_FFT256_Q15,
    DSP_CASE_FFT256_F32,
} dsp_case_id_t;

typedef struct dsp_mode_t {
    const char *prefix;
    uint32_t samples;
    uint32_t frame_us;
} dsp_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_dsp_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const dsp_mode_t __c_dsp_modes[6] = {
    [DSP_CASE_FIR64_Q15] = {
        .prefix   = "fir64_q15",
        .samples  = VSF_TEST_DSP_BLOCK_SAMPLES,
        .frame_us = VSF_TEST_DSP_BLOCK_US,
    },
    [DSP_CASE_FIR64_F32] = {
        .prefix   = "fir64_f32",
        .samples  = VSF_TEST_DSP_BLOCK_SAMPLES,
        .frame_us = VSF_TEST_DSP_BLOCK_US,
    },
    [DSP_CASE_BIQUAD4_Q15] = {
        .prefix   = "biquad4_q15",
        .samples  = VSF_TEST_DSP_BLOCK_SAMPLES,
        .frame_us = VSF_TEST_DSP_BLOCK_US,
    },
    [DSP_CASE_BIQUAD4_F32] = {
        .prefix   = "biquad4_f32",
        .samples  = VSF_TEST_DSP_BLOCK_SAMPLES,
        .frame_us = VSF_TEST_DSP_BLOCK_US,
    },
    [DSP_CASE_FFT256_Q15] = {
        .prefix   = "fft256_q15",
        .samples  = VSF_TEST_DSP_FFT_LEN,
        .frame_us = VSF_TEST_DSP_FFT_US,
    },
    [DSP_CASE_FFT256_F32] = {
        .prefix   = "fft256_f32",
        .samples  = VSF_TEST_DSP_FFT_LEN,
        .frame_us = VSF_TEST_DSP_FFT_US,
    },
};

static int16_t __s_fir_coeffs_q15[VSF_TEST_DSP_FIR_TAPS];
static float __s_fir_coeffs_f32[VSF_TEST_DSP_FIR_TAPS];
static int16_t __s_fir_state_q15[VSF_TEST_DSP_FIR_TAPS + VSF_TEST_DSP_BLOCK_SAMPLES];
static float __s_fir_state_f32[VSF_TEST_DSP_FIR_TAPS + VSF_TEST_DSP_BLOCK_SAMPLES];

/* CMSIS-DSP Q15 layout: {b0, 0, b1, b2, a1, a2} per stage */
static int16_t __s_bq_coeffs_q15[VSF_TEST_DSP_BIQUAD_STAGES * 6u];
/* F32 layout: {b0, b1, b2, a1, a2} per stage (+ signs on a1, a2) */
static float __s_bq_coeffs_f32[VSF_TEST_DSP_BIQUAD_STAGES * 5u];
static int16_t __s_bq_state_q15[VSF_TEST_DSP_BIQUAD_STAGES * 4u];
static float __s_bq_state_f32[VSF_TEST_DSP_BIQUAD_STAGES * 4u];

static int16_t __s_tw_cos_q15[VSF_TEST_DSP_FFT_LEN / 2u];
static int16_t __s_tw_sin_q15[VSF_TEST_DSP_FFT_LEN / 2u];
static float __s_tw_cos_f32[VSF_TEST_DSP_FFT_LEN / 2u];
static float __s_tw_sin_f32[VSF_TEST_DSP_FFT_LEN / 2u];
static uint16_t __s_bitrev_idx[VSF_TEST_DSP_FFT_LEN];
static bool __s_tables_ready = false;

static int16_t __s_blk_in_q15[VSF_TEST_DSP_BLOCK_SAMPLES];
static int16_t __s_blk_out_q15[VSF_TEST_DSP_BLOCK_SAMPLES];
static float __s_blk_in_f32[VSF_TEST_DSP_BLOCK_SAMPLES];
static float __s_blk_out_f32[VSF_TEST_DSP_BLOCK_SAMPLES];

static int16_t __s_fft_ref_q15[VSF_TEST_DSP_FFT_LEN * 2u];
static int16_t __s_fft_work_q15[VSF_TEST_DSP_FFT_LEN * 2u];
static float __s_fft_ref_f32[VSF_TEST_DSP_FFT_LEN * 2u];
static float __s_fft_work_f32[VSF_TEST_DSP_FFT_LEN * 2u];

static vsf_test_perf_stats_t __s_dsp_stats;

#if VSF_TEST_DSP_USE_CMSIS_DSP
static arm_fir_instance_q15 __s_cmsis_fir_q15;
static arm_fir_instance_f32 __s_cmsis_fir_f32;
static arm_biquad_casd_df1_inst_q15 __s_cmsis_bq_q15;
static arm_biquad_casd_df1_inst_f32 __s_cmsis_bq_f32;
static arm_cfft_instance_q15 __s_cmsis_cfft_q15;
static arm_cfft_instance_f32 __s_cmsis_cfft_f32;
#elif VSF_TEST_DSP_USE_ESP_DSP
static fir_s16_t __s_esp_fir_q15;
static fir_f32_t __s_esp_fir_f32;
static float __s_esp_bq_coeffs_f32[VSF_TEST_DSP_BIQUAD_STAGES * 5u];
static float __s_esp_bq_state_f32[VSF_TEST_DSP_BIQUAD_STAGES * 2u];
#endif

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_audio_dsp = {
    .name          = "audio.perf.dsp",
    .tags          = "audio,perf,dsp,fir,biquad,fft",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 6u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_dsp_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_audio_dsp);

/*============================ IMPLEMENTATION ================================*/

static inline int16_t __dsp_sat16(int64_t v)
{
    if (v > 32767LL) {
        return 32767;
    }
    if (v < -32768LL) {
        return -32768;
    }
    return (int16_t)v;
}

static inline int16_t __dsp_round_q15(double x)
{
    double scaled = x * 32768.0;
    long v = (scaled >= 0.0) ? (long)(scaled + 0.5) : (long)(scaled - 0.5);
    return __dsp_sat16((int64_t)v);
}

static inline int16_t __dsp_round_q14(double x)
{
    double scaled = x * 16384.0;
    long v = (scaled >= 0.0) ? (long)(scaled + 0.5) : (long)(scaled - 0.5);
    return __dsp_sat16((int64_t)v);
}

static void __dsp_init_tables(void)
{
    if (__s_tables_ready) {
        return;
    }

    /* 64-tap symmetric Hamming-windowed sinc LPF (fc = 0.25 -> 6 kHz @ 48 kHz) */
    double raw_fir[VSF_TEST_DSP_FIR_TAPS];
    double fir_sum = 0.0;
    const double fc_norm = 0.25;

    for (uint32_t k = 0u; k < VSF_TEST_DSP_FIR_TAPS; k++) {
        double m = (double)k - (0.5 * (double)(VSF_TEST_DSP_FIR_TAPS - 1u));
        double h = sin(VSF_TEST_AUDIO_DSP_PI * fc_norm * m) / (VSF_TEST_AUDIO_DSP_PI * m);
        double w = 0.54 - 0.46 * cos((2.0 * VSF_TEST_AUDIO_DSP_PI * (double)k) /
                                     (double)(VSF_TEST_DSP_FIR_TAPS - 1u));
        raw_fir[k] = h * w;
        fir_sum += raw_fir[k];
    }

    int32_t q15_sum = 0;
    for (uint32_t k = 0u; k < VSF_TEST_DSP_FIR_TAPS; k++) {
        double norm_h = raw_fir[k] / fir_sum;
        __s_fir_coeffs_f32[k] = (float)norm_h;
        __s_fir_coeffs_q15[k] = __dsp_round_q15(norm_h);
        q15_sum += (int32_t)__s_fir_coeffs_q15[k];
    }
    /* Preserve tap symmetry while keeping DC sum near 32768 */
    int32_t half_adj = (32768 - q15_sum) / 2;
    __s_fir_coeffs_q15[(VSF_TEST_DSP_FIR_TAPS / 2u) - 1u] =
        (int16_t)(__s_fir_coeffs_q15[(VSF_TEST_DSP_FIR_TAPS / 2u) - 1u] + half_adj);
    __s_fir_coeffs_q15[VSF_TEST_DSP_FIR_TAPS / 2u] =
        (int16_t)(__s_fir_coeffs_q15[VSF_TEST_DSP_FIR_TAPS / 2u] + half_adj);

    /* 4-stage 8th-order Butterworth LPF (fc = 4 kHz @ 48 kHz) */
    double bw_k = tan(VSF_TEST_AUDIO_DSP_PI * 4000.0 / (double)VSF_TEST_DSP_SR_HZ);
    double bw_k2 = bw_k * bw_k;
    for (uint32_t s = 0u; s < VSF_TEST_DSP_BIQUAD_STAGES; s++) {
        double theta = (VSF_TEST_AUDIO_DSP_PI * (double)(2u * s + 1u)) /
                       (2.0 * (double)(VSF_TEST_DSP_BIQUAD_STAGES * 2u));
        double c = 2.0 * cos(theta);
        double norm = 1.0 / (1.0 + c * bw_k + bw_k2);
        double b0 = bw_k2 * norm;
        double b1 = 2.0 * b0;
        double b2 = b0;
        double a1 = 2.0 * (1.0 - bw_k2) * norm;
        double a2 = -(1.0 - c * bw_k + bw_k2) * norm;

        __s_bq_coeffs_f32[s * 5u + 0u] = (float)b0;
        __s_bq_coeffs_f32[s * 5u + 1u] = (float)b1;
        __s_bq_coeffs_f32[s * 5u + 2u] = (float)b2;
        __s_bq_coeffs_f32[s * 5u + 3u] = (float)a1;
        __s_bq_coeffs_f32[s * 5u + 4u] = (float)a2;

#if VSF_TEST_DSP_USE_ESP_DSP
        __s_esp_bq_coeffs_f32[s * 5u + 0u] = (float)b0;
        __s_esp_bq_coeffs_f32[s * 5u + 1u] = (float)b1;
        __s_esp_bq_coeffs_f32[s * 5u + 2u] = (float)b2;
        __s_esp_bq_coeffs_f32[s * 5u + 3u] = (float)(-a1);
        __s_esp_bq_coeffs_f32[s * 5u + 4u] = (float)(-a2);
#endif

        /* postShift = 1 -> Q14 coefficients (0.5 scale) */
        __s_bq_coeffs_q15[s * 6u + 0u] = __dsp_round_q14(b0);
        __s_bq_coeffs_q15[s * 6u + 1u] = 0;
        __s_bq_coeffs_q15[s * 6u + 2u] = __dsp_round_q14(b1);
        __s_bq_coeffs_q15[s * 6u + 3u] = __dsp_round_q14(b2);
        __s_bq_coeffs_q15[s * 6u + 4u] = __dsp_round_q14(a1);
        __s_bq_coeffs_q15[s * 6u + 5u] = __dsp_round_q14(a2);
    }

    /* 256-pt Radix-2 FFT twiddle and bit-reversal tables */
    for (uint32_t k = 0u; k < (VSF_TEST_DSP_FFT_LEN / 2u); k++) {
        double ang = (-2.0 * VSF_TEST_AUDIO_DSP_PI * (double)k) / (double)VSF_TEST_DSP_FFT_LEN;
        double cr = cos(ang);
        double ci = sin(ang);
        __s_tw_cos_f32[k] = (float)cr;
        __s_tw_sin_f32[k] = (float)ci;
        /* Clamp Q15 twiddle inside [-32767, 32767] */
        int16_t qr = __dsp_round_q15(cr * (32767.0 / 32768.0));
        int16_t qi = __dsp_round_q15(ci * (32767.0 / 32768.0));
        __s_tw_cos_q15[k] = qr;
        __s_tw_sin_q15[k] = qi;
    }

    for (uint32_t i = 0u; i < VSF_TEST_DSP_FFT_LEN; i++) {
        uint32_t x = i;
        uint32_t r = 0u;
        for (uint32_t b = 0u; b < 8u; b++) {
            r = (r << 1u) | (x & 1u);
            x >>= 1u;
        }
        __s_bitrev_idx[i] = (uint16_t)r;
    }

    __s_tables_ready = true;
}

/*---------- Portable C99 Baseline Kernels ----------*/

static void __portable_fir_q15(const int16_t *src, int16_t *dst, uint32_t block_len)
{
    int16_t *state = __s_fir_state_q15;
    const uint32_t hist = VSF_TEST_DSP_FIR_TAPS - 1u;

    memcpy(&state[hist], src, (size_t)block_len * sizeof(int16_t));
    for (uint32_t n = 0u; n < block_len; n++) {
        int64_t acc = 0;
        const int16_t *xp = &state[hist + n];
        for (uint32_t k = 0u; k < VSF_TEST_DSP_FIR_TAPS; k++) {
            acc += (int64_t)xp[-(int32_t)k] * (int64_t)__s_fir_coeffs_q15[k];
        }
        dst[n] = __dsp_sat16((acc + 16384LL) >> 15);
    }
    memmove(state, &state[block_len], (size_t)hist * sizeof(int16_t));
}

static void __portable_fir_f32(const float *src, float *dst, uint32_t block_len)
{
    float *state = __s_fir_state_f32;
    const uint32_t hist = VSF_TEST_DSP_FIR_TAPS - 1u;

    memcpy(&state[hist], src, (size_t)block_len * sizeof(float));
    for (uint32_t n = 0u; n < block_len; n++) {
        float acc = 0.0f;
        const float *xp = &state[hist + n];
        for (uint32_t k = 0u; k < VSF_TEST_DSP_FIR_TAPS; k++) {
            acc += xp[-(int32_t)k] * __s_fir_coeffs_f32[k];
        }
        dst[n] = acc;
    }
    memmove(state, &state[block_len], (size_t)hist * sizeof(float));
}

static void __portable_biquad4_q15(const int16_t *src, int16_t *dst, uint32_t block_len)
{
    for (uint32_t s = 0u; s < VSF_TEST_DSP_BIQUAD_STAGES; s++) {
        const int16_t *in_ptr = (s == 0u) ? src : dst;
        const int16_t *c = &__s_bq_coeffs_q15[s * 6u];
        int16_t *st = &__s_bq_state_q15[s * 4u];

        int32_t b0 = c[0];
        int32_t b1 = c[2];
        int32_t b2 = c[3];
        int32_t a1 = c[4];
        int32_t a2 = c[5];

        int32_t xn1 = st[0];
        int32_t xn2 = st[1];
        int32_t yn1 = st[2];
        int32_t yn2 = st[3];

        for (uint32_t n = 0u; n < block_len; n++) {
            int32_t xn = in_ptr[n];
            int64_t acc = (int64_t)b0 * (int64_t)xn +
                          (int64_t)b1 * (int64_t)xn1 +
                          (int64_t)b2 * (int64_t)xn2 +
                          (int64_t)a1 * (int64_t)yn1 +
                          (int64_t)a2 * (int64_t)yn2;
            int16_t yn = __dsp_sat16((acc + 8192LL) >> (15 - VSF_TEST_DSP_BIQUAD_SHIFT));

            xn2 = xn1;
            xn1 = xn;
            yn2 = yn1;
            yn1 = yn;
            dst[n] = yn;
        }

        st[0] = (int16_t)xn1;
        st[1] = (int16_t)xn2;
        st[2] = (int16_t)yn1;
        st[3] = (int16_t)yn2;
    }
}

static void __portable_biquad4_f32(const float *src, float *dst, uint32_t block_len)
{
    for (uint32_t s = 0u; s < VSF_TEST_DSP_BIQUAD_STAGES; s++) {
        const float *in_ptr = (s == 0u) ? src : dst;
        const float *c = &__s_bq_coeffs_f32[s * 5u];
        float *st = &__s_bq_state_f32[s * 4u];

        float b0 = c[0];
        float b1 = c[1];
        float b2 = c[2];
        float a1 = c[3];
        float a2 = c[4];

        float xn1 = st[0];
        float xn2 = st[1];
        float yn1 = st[2];
        float yn2 = st[3];

        for (uint32_t n = 0u; n < block_len; n++) {
            float xn = in_ptr[n];
            float yn = b0 * xn + b1 * xn1 + b2 * xn2 + a1 * yn1 + a2 * yn2;
            xn2 = xn1;
            xn1 = xn;
            yn2 = yn1;
            yn1 = yn;
            dst[n] = yn;
        }

        st[0] = xn1;
        st[1] = xn2;
        st[2] = yn1;
        st[3] = yn2;
    }
}

static void __portable_cfft256_q15(int16_t *data)
{
    for (uint32_t i = 0u; i < VSF_TEST_DSP_FFT_LEN; i++) {
        uint32_t j = __s_bitrev_idx[i];
        if (i < j) {
            int16_t tr = data[2u * i];
            int16_t ti = data[2u * i + 1u];
            data[2u * i] = data[2u * j];
            data[2u * i + 1u] = data[2u * j + 1u];
            data[2u * j] = tr;
            data[2u * j + 1u] = ti;
        }
    }

    for (uint32_t half = 1u; half < VSF_TEST_DSP_FFT_LEN; half <<= 1u) {
        uint32_t step = half << 1u;
        uint32_t tw_stride = VSF_TEST_DSP_FFT_LEN / step;

        for (uint32_t base = 0u; base < VSF_TEST_DSP_FFT_LEN; base += step) {
            for (uint32_t k = 0u; k < half; k++) {
                uint32_t tw_idx = k * tw_stride;
                int32_t wr = __s_tw_cos_q15[tw_idx];
                int32_t wi = __s_tw_sin_q15[tw_idx];

                uint32_t u = (base + k) * 2u;
                uint32_t v = (base + k + half) * 2u;

                int32_t ar = data[u];
                int32_t ai = data[u + 1u];
                int32_t br = data[v];
                int32_t bi = data[v + 1u];

                int64_t tr = ((int64_t)br * (int64_t)wr - (int64_t)bi * (int64_t)wi + 16384LL) >> 15;
                int64_t ti = ((int64_t)br * (int64_t)wi + (int64_t)bi * (int64_t)wr + 16384LL) >> 15;

                data[u] = __dsp_sat16(((int64_t)ar + tr) >> 1);
                data[u + 1u] = __dsp_sat16(((int64_t)ai + ti) >> 1);
                data[v] = __dsp_sat16(((int64_t)ar - tr) >> 1);
                data[v + 1u] = __dsp_sat16(((int64_t)ai - ti) >> 1);
            }
        }
    }
}

static void __portable_cfft256_f32(float *data)
{
    for (uint32_t i = 0u; i < VSF_TEST_DSP_FFT_LEN; i++) {
        uint32_t j = __s_bitrev_idx[i];
        if (i < j) {
            float tr = data[2u * i];
            float ti = data[2u * i + 1u];
            data[2u * i] = data[2u * j];
            data[2u * i + 1u] = data[2u * j + 1u];
            data[2u * j] = tr;
            data[2u * j + 1u] = ti;
        }
    }

    for (uint32_t half = 1u; half < VSF_TEST_DSP_FFT_LEN; half <<= 1u) {
        uint32_t step = half << 1u;
        uint32_t tw_stride = VSF_TEST_DSP_FFT_LEN / step;

        for (uint32_t base = 0u; base < VSF_TEST_DSP_FFT_LEN; base += step) {
            for (uint32_t k = 0u; k < half; k++) {
                uint32_t tw_idx = k * tw_stride;
                float wr = __s_tw_cos_f32[tw_idx];
                float wi = __s_tw_sin_f32[tw_idx];

                uint32_t u = (base + k) * 2u;
                uint32_t v = (base + k + half) * 2u;

                float ar = data[u];
                float ai = data[u + 1u];
                float br = data[v];
                float bi = data[v + 1u];

                float tr = br * wr - bi * wi;
                float ti = br * wi + bi * wr;

                data[u] = ar + tr;
                data[u + 1u] = ai + ti;
                data[v] = ar - tr;
                data[v + 1u] = ai - ti;
            }
        }
    }
}

/*---------- Backend Dispatch Hooks ----------*/

static void __dsp_fir64_q15_reset(void)
{
    memset(__s_fir_state_q15, 0, sizeof(__s_fir_state_q15));
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_fir_init_q15(&__s_cmsis_fir_q15, VSF_TEST_DSP_FIR_TAPS,
                     (const q15_t *)__s_fir_coeffs_q15, (q15_t *)__s_fir_state_q15,
                     VSF_TEST_DSP_BLOCK_SAMPLES);
#elif VSF_TEST_DSP_USE_ESP_DSP
    (void)dsps_fird_init_s16(&__s_esp_fir_q15, __s_fir_coeffs_q15, __s_fir_state_q15,
                             VSF_TEST_DSP_FIR_TAPS, 1, 0, 15);
#endif
}

static void __dsp_fir64_q15_exec(const int16_t *src, int16_t *dst, uint32_t block_len)
{
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_fir_q15(&__s_cmsis_fir_q15, (const q15_t *)src, (q15_t *)dst, block_len);
#elif VSF_TEST_DSP_USE_ESP_DSP
    (void)dsps_fird_s16(&__s_esp_fir_q15, src, dst, (int)block_len);
#else
    __portable_fir_q15(src, dst, block_len);
#endif
}

static void __dsp_fir64_f32_reset(void)
{
    memset(__s_fir_state_f32, 0, sizeof(__s_fir_state_f32));
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_fir_init_f32(&__s_cmsis_fir_f32, VSF_TEST_DSP_FIR_TAPS,
                     (const float32_t *)__s_fir_coeffs_f32, (float32_t *)__s_fir_state_f32,
                     VSF_TEST_DSP_BLOCK_SAMPLES);
#elif VSF_TEST_DSP_USE_ESP_DSP
    (void)dsps_fir_init_f32(&__s_esp_fir_f32, __s_fir_coeffs_f32, __s_fir_state_f32,
                            VSF_TEST_DSP_FIR_TAPS);
#endif
}

static void __dsp_fir64_f32_exec(const float *src, float *dst, uint32_t block_len)
{
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_fir_f32(&__s_cmsis_fir_f32, (const float32_t *)src, (float32_t *)dst, block_len);
#elif VSF_TEST_DSP_USE_ESP_DSP
    (void)dsps_fir_f32(&__s_esp_fir_f32, src, dst, (int)block_len);
#else
    __portable_fir_f32(src, dst, block_len);
#endif
}

static void __dsp_biquad4_q15_reset(void)
{
    memset(__s_bq_state_q15, 0, sizeof(__s_bq_state_q15));
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_biquad_cascade_df1_init_q15(&__s_cmsis_bq_q15, VSF_TEST_DSP_BIQUAD_STAGES,
                                    (const q15_t *)__s_bq_coeffs_q15, (q15_t *)__s_bq_state_q15,
                                    VSF_TEST_DSP_BIQUAD_SHIFT);
#endif
}

static void __dsp_biquad4_q15_exec(const int16_t *src, int16_t *dst, uint32_t block_len)
{
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_biquad_cascade_df1_q15(&__s_cmsis_bq_q15, (const q15_t *)src, (q15_t *)dst, block_len);
#else
    /* ESP-DSP provides f32 biquads without native s16 DF1 cascade; use portable C99 Q15 baseline */
    __portable_biquad4_q15(src, dst, block_len);
#endif
}

static void __dsp_biquad4_f32_reset(void)
{
    memset(__s_bq_state_f32, 0, sizeof(__s_bq_state_f32));
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_biquad_cascade_df1_init_f32(&__s_cmsis_bq_f32, VSF_TEST_DSP_BIQUAD_STAGES,
                                    (const float32_t *)__s_bq_coeffs_f32, (float32_t *)__s_bq_state_f32);
#elif VSF_TEST_DSP_USE_ESP_DSP
    memset(__s_esp_bq_state_f32, 0, sizeof(__s_esp_bq_state_f32));
#endif
}

static void __dsp_biquad4_f32_exec(const float *src, float *dst, uint32_t block_len)
{
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_biquad_cascade_df1_f32(&__s_cmsis_bq_f32, (const float32_t *)src, (float32_t *)dst, block_len);
#elif VSF_TEST_DSP_USE_ESP_DSP
    for (uint32_t s = 0u; s < VSF_TEST_DSP_BIQUAD_STAGES; s++) {
        const float *in_ptr = (s == 0u) ? src : dst;
        (void)dsps_biquad_f32(in_ptr, dst, (int)block_len,
                              &__s_esp_bq_coeffs_f32[s * 5u],
                              &__s_esp_bq_state_f32[s * 2u]);
    }
#else
    __portable_biquad4_f32(src, dst, block_len);
#endif
}

static void __dsp_fft256_q15_init(vsf_test_ctx_t *ctx)
{
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_status st = arm_cfft_init_q15(&__s_cmsis_cfft_q15, VSF_TEST_DSP_FFT_LEN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)st, (int)ARM_MATH_SUCCESS);
#elif VSF_TEST_DSP_USE_ESP_DSP
    esp_err_t err = dsps_fft2r_init_sc16(NULL, VSF_TEST_DSP_FFT_LEN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)err, 0);
#else
    VSF_UNUSED_PARAM(ctx);
#endif
}

static void __dsp_fft256_q15_exec(int16_t *data)
{
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_cfft_q15(&__s_cmsis_cfft_q15, (q15_t *)data, 0u, 1u);
#elif VSF_TEST_DSP_USE_ESP_DSP
    (void)dsps_fft2r_sc16(data, VSF_TEST_DSP_FFT_LEN);
    (void)dsps_bit_rev_sc16(data, VSF_TEST_DSP_FFT_LEN);
#else
    __portable_cfft256_q15(data);
#endif
}

static void __dsp_fft256_f32_init(vsf_test_ctx_t *ctx)
{
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_status st = arm_cfft_init_f32(&__s_cmsis_cfft_f32, VSF_TEST_DSP_FFT_LEN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)st, (int)ARM_MATH_SUCCESS);
#elif VSF_TEST_DSP_USE_ESP_DSP
    esp_err_t err = dsps_fft2r_init_fc32(NULL, VSF_TEST_DSP_FFT_LEN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int)err, 0);
#else
    VSF_UNUSED_PARAM(ctx);
#endif
}

static void __dsp_fft256_f32_exec(float *data)
{
#if VSF_TEST_DSP_USE_CMSIS_DSP
    arm_cfft_f32(&__s_cmsis_cfft_f32, (float32_t *)data, 0u, 1u);
#elif VSF_TEST_DSP_USE_ESP_DSP
    (void)dsps_fft2r_fc32(data, VSF_TEST_DSP_FFT_LEN);
    (void)dsps_bit_rev_fc32(data, VSF_TEST_DSP_FFT_LEN);
#else
    __portable_cfft256_f32(data);
#endif
}

/*---------- Signal Generators & Invariant Checks ----------*/

static void __dsp_gen_block_signal(uint32_t frame_idx)
{
    uint64_t base_n = (uint64_t)frame_idx * (uint64_t)VSF_TEST_DSP_BLOCK_SAMPLES;
    double step_lo = (2.0 * VSF_TEST_AUDIO_DSP_PI * 1000.0) / (double)VSF_TEST_DSP_SR_HZ;
    double step_hi = (2.0 * VSF_TEST_AUDIO_DSP_PI * 12000.0) / (double)VSF_TEST_DSP_SR_HZ;

    for (uint32_t i = 0u; i < VSF_TEST_DSP_BLOCK_SAMPLES; i++) {
        double n = (double)(base_n + (uint64_t)i);
        double v = 0.35 * sin(step_lo * n) + 0.15 * sin(step_hi * n);
        __s_blk_in_f32[i] = (float)v;
        __s_blk_in_q15[i] = __dsp_round_q15(v);
    }
}

static void __dsp_gen_fft_signal(void)
{
    double step1 = (2.0 * VSF_TEST_AUDIO_DSP_PI * 16.0) / (double)VSF_TEST_DSP_FFT_LEN;
    double step2 = (2.0 * VSF_TEST_AUDIO_DSP_PI * 43.0) / (double)VSF_TEST_DSP_FFT_LEN;

    for (uint32_t i = 0u; i < VSF_TEST_DSP_FFT_LEN; i++) {
        double re = 0.30 * cos(step1 * (double)i) + 0.20 * cos(step2 * (double)i);
        double im = 0.30 * sin(step1 * (double)i) + 0.20 * sin(step2 * (double)i);
        __s_fft_ref_f32[2u * i] = (float)re;
        __s_fft_ref_f32[2u * i + 1u] = (float)im;
        __s_fft_ref_q15[2u * i] = __dsp_round_q15(re);
        __s_fft_ref_q15[2u * i + 1u] = __dsp_round_q15(im);
    }
}

static void __dsp_verify_fir64_q15(vsf_test_ctx_t *ctx)
{
    /* 1. Impulse invariant */
    __dsp_fir64_q15_reset();
    memset(__s_blk_in_q15, 0, sizeof(__s_blk_in_q15));
    __s_blk_in_q15[0] = 16384;
    __dsp_fir64_q15_exec(__s_blk_in_q15, __s_blk_out_q15, VSF_TEST_DSP_BLOCK_SAMPLES);
    for (uint32_t k = 0u; k < VSF_TEST_DSP_FIR_TAPS; k++) {
        int32_t expect = (int32_t)__s_fir_coeffs_q15[k] / 2;
        int32_t diff = (int32_t)__s_blk_out_q15[k] - expect;
        VSF_TEST_ASSERT_RANGE_CTX(ctx, diff, -2, 2);
    }

    /* 2. DC steady-state invariant */
    __dsp_fir64_q15_reset();
    for (uint32_t i = 0u; i < VSF_TEST_DSP_BLOCK_SAMPLES; i++) {
        __s_blk_in_q15[i] = 16384;
    }
    __dsp_fir64_q15_exec(__s_blk_in_q15, __s_blk_out_q15, VSF_TEST_DSP_BLOCK_SAMPLES);
    int32_t dc_diff = (int32_t)__s_blk_out_q15[VSF_TEST_DSP_BLOCK_SAMPLES - 1u] - 16384;
    VSF_TEST_ASSERT_RANGE_CTX(ctx, dc_diff, -64, 64);
}

static void __dsp_verify_fir64_f32(vsf_test_ctx_t *ctx)
{
    /* 1. Impulse invariant */
    __dsp_fir64_f32_reset();
    memset(__s_blk_in_f32, 0, sizeof(__s_blk_in_f32));
    __s_blk_in_f32[0] = 1.0f;
    __dsp_fir64_f32_exec(__s_blk_in_f32, __s_blk_out_f32, VSF_TEST_DSP_BLOCK_SAMPLES);
    for (uint32_t k = 0u; k < VSF_TEST_DSP_FIR_TAPS; k++) {
        double err = fabs((double)__s_blk_out_f32[k] - (double)__s_fir_coeffs_f32[k]);
        VSF_TEST_ASSERT_CTX(ctx, err < 1e-5);
    }

    /* 2. DC steady-state invariant */
    __dsp_fir64_f32_reset();
    for (uint32_t i = 0u; i < VSF_TEST_DSP_BLOCK_SAMPLES; i++) {
        __s_blk_in_f32[i] = 0.5f;
    }
    __dsp_fir64_f32_exec(__s_blk_in_f32, __s_blk_out_f32, VSF_TEST_DSP_BLOCK_SAMPLES);
    double dc_err = fabs((double)__s_blk_out_f32[VSF_TEST_DSP_BLOCK_SAMPLES - 1u] - 0.5);
    VSF_TEST_ASSERT_CTX(ctx, dc_err < 1e-4);
}

static void __dsp_verify_biquad4_q15(vsf_test_ctx_t *ctx)
{
    /* 1. Impulse causal invariant */
    __dsp_biquad4_q15_reset();
    memset(__s_blk_in_q15, 0, sizeof(__s_blk_in_q15));
    __s_blk_in_q15[0] = 16384;
    __dsp_biquad4_q15_exec(__s_blk_in_q15, __s_blk_out_q15, VSF_TEST_DSP_BLOCK_SAMPLES);
    int64_t imp_energy = 0;
    for (uint32_t i = 0u; i < VSF_TEST_DSP_BLOCK_SAMPLES; i++) {
        int64_t y = (int64_t)__s_blk_out_q15[i];
        imp_energy += y * y;
    }
    VSF_TEST_ASSERT_CTX(ctx, imp_energy > 0LL);

    /* 2. DC convergence invariant */
    __dsp_biquad4_q15_reset();
    for (uint32_t i = 0u; i < VSF_TEST_DSP_BLOCK_SAMPLES; i++) {
        __s_blk_in_q15[i] = 16384;
    }
    __dsp_biquad4_q15_exec(__s_blk_in_q15, __s_blk_out_q15, VSF_TEST_DSP_BLOCK_SAMPLES);
    int32_t dc_diff = (int32_t)__s_blk_out_q15[VSF_TEST_DSP_BLOCK_SAMPLES - 1u] - 16384;
    VSF_TEST_ASSERT_RANGE_CTX(ctx, dc_diff, -512, 512);
}

static void __dsp_verify_biquad4_f32(vsf_test_ctx_t *ctx)
{
    /* 1. Impulse invariant: y[0] == prod(b0_s), tail decays to ~0 */
    __dsp_biquad4_f32_reset();
    memset(__s_blk_in_f32, 0, sizeof(__s_blk_in_f32));
    __s_blk_in_f32[0] = 1.0f;
    __dsp_biquad4_f32_exec(__s_blk_in_f32, __s_blk_out_f32, VSF_TEST_DSP_BLOCK_SAMPLES);
    double prod_b0 = 1.0;
    for (uint32_t s = 0u; s < VSF_TEST_DSP_BIQUAD_STAGES; s++) {
        prod_b0 *= (double)__s_bq_coeffs_f32[s * 5u];
    }
    VSF_TEST_ASSERT_CTX(ctx, fabs((double)__s_blk_out_f32[0] - prod_b0) < 1e-6);
    VSF_TEST_ASSERT_CTX(ctx, fabs((double)__s_blk_out_f32[VSF_TEST_DSP_BLOCK_SAMPLES - 1u]) < 1e-4);

    /* 2. DC convergence invariant */
    __dsp_biquad4_f32_reset();
    for (uint32_t i = 0u; i < VSF_TEST_DSP_BLOCK_SAMPLES; i++) {
        __s_blk_in_f32[i] = 0.5f;
    }
    __dsp_biquad4_f32_exec(__s_blk_in_f32, __s_blk_out_f32, VSF_TEST_DSP_BLOCK_SAMPLES);
    double dc_err = fabs((double)__s_blk_out_f32[VSF_TEST_DSP_BLOCK_SAMPLES - 1u] - 0.5);
    VSF_TEST_ASSERT_CTX(ctx, dc_err < 1e-4);
}

static void __dsp_verify_fft256_q15(vsf_test_ctx_t *ctx)
{
    /* 1. DC invariant (1/N scaling) */
    for (uint32_t i = 0u; i < VSF_TEST_DSP_FFT_LEN; i++) {
        __s_fft_work_q15[2u * i] = 16384;
        __s_fft_work_q15[2u * i + 1u] = 0;
    }
    __dsp_fft256_q15_exec(__s_fft_work_q15);
    int32_t dc_diff = (int32_t)__s_fft_work_q15[0] - 16384;
    VSF_TEST_ASSERT_RANGE_CTX(ctx, dc_diff, -64, 64);
    VSF_TEST_ASSERT_RANGE_CTX(ctx, (int32_t)__s_fft_work_q15[1], -64, 64);

    /* 2. Single-tone bin localization & Parseval energy invariant */
    double step = (2.0 * VSF_TEST_AUDIO_DSP_PI * 16.0) / (double)VSF_TEST_DSP_FFT_LEN;
    uint64_t time_energy = 0ULL;
    for (uint32_t i = 0u; i < VSF_TEST_DSP_FFT_LEN; i++) {
        int16_t re = __dsp_round_q15(0.5 * cos(step * (double)i));
        int16_t im = __dsp_round_q15(0.5 * sin(step * (double)i));
        __s_fft_work_q15[2u * i] = re;
        __s_fft_work_q15[2u * i + 1u] = im;
        time_energy += (uint64_t)((int64_t)re * (int64_t)re + (int64_t)im * (int64_t)im);
    }
    __dsp_fft256_q15_exec(__s_fft_work_q15);

    uint64_t freq_energy = 0ULL;
    uint64_t peak_mag2 = 0ULL;
    uint32_t peak_bin = 0u;
    for (uint32_t k = 0u; k < VSF_TEST_DSP_FFT_LEN; k++) {
        int64_t xr = (int64_t)__s_fft_work_q15[2u * k];
        int64_t xi = (int64_t)__s_fft_work_q15[2u * k + 1u];
        uint64_t mag2 = (uint64_t)(xr * xr + xi * xi);
        freq_energy += mag2;
        if (mag2 > peak_mag2) {
            peak_mag2 = mag2;
            peak_bin = k;
        }
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, peak_bin, 16u);
    /* With 1/N scaling, sum(|X[k]|^2) ~= time_energy / N */
    double expected_freq_e = (double)time_energy / (double)VSF_TEST_DSP_FFT_LEN;
    double ratio = (double)freq_energy / expected_freq_e;
    VSF_TEST_ASSERT_CTX(ctx, (ratio > 0.95) && (ratio < 1.05));
}

static void __dsp_verify_fft256_f32(vsf_test_ctx_t *ctx)
{
    /* 1. DC invariant (unscaled forward DFT) */
    for (uint32_t i = 0u; i < VSF_TEST_DSP_FFT_LEN; i++) {
        __s_fft_work_f32[2u * i] = 1.0f;
        __s_fft_work_f32[2u * i + 1u] = 0.0f;
    }
    __dsp_fft256_f32_exec(__s_fft_work_f32);
    VSF_TEST_ASSERT_CTX(ctx, fabs((double)__s_fft_work_f32[0] - (double)VSF_TEST_DSP_FFT_LEN) < 1e-2);
    VSF_TEST_ASSERT_CTX(ctx, fabs((double)__s_fft_work_f32[1]) < 1e-2);

    /* 2. Single-tone bin localization & Parseval energy invariant */
    double step = (2.0 * VSF_TEST_AUDIO_DSP_PI * 16.0) / (double)VSF_TEST_DSP_FFT_LEN;
    double time_energy = 0.0;
    for (uint32_t i = 0u; i < VSF_TEST_DSP_FFT_LEN; i++) {
        float re = (float)cos(step * (double)i);
        float im = (float)sin(step * (double)i);
        __s_fft_work_f32[2u * i] = re;
        __s_fft_work_f32[2u * i + 1u] = im;
        time_energy += (double)re * (double)re + (double)im * (double)im;
    }
    __dsp_fft256_f32_exec(__s_fft_work_f32);

    double freq_energy = 0.0;
    double peak_mag2 = -1.0;
    uint32_t peak_bin = 0u;
    for (uint32_t k = 0u; k < VSF_TEST_DSP_FFT_LEN; k++) {
        double xr = (double)__s_fft_work_f32[2u * k];
        double xi = (double)__s_fft_work_f32[2u * k + 1u];
        double mag2 = xr * xr + xi * xi;
        freq_energy += mag2;
        if (mag2 > peak_mag2) {
            peak_mag2 = mag2;
            peak_bin = k;
        }
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, peak_bin, 16u);
    double ratio = freq_energy / (time_energy * (double)VSF_TEST_DSP_FFT_LEN);
    VSF_TEST_ASSERT_CTX(ctx, (ratio > 0.999) && (ratio < 1.001));
}

static void __vsf_test_dsp_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_dsp_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    __dsp_init_tables();

    const dsp_mode_t *mode = &__c_dsp_modes[case_idx];
    vsf_test_audio_dsp_cfg_t cfg;
    vsf_test_audio_dsp_parse_cfg(ctx, &cfg, VSF_TEST_AUDIO_DSP_DEFAULT_FRAMES);

    vsf_test_perf_stats_reset(&__s_dsp_stats);
    uint32_t total_iters = cfg.warmup + cfg.frames;

    switch ((dsp_case_id_t)case_idx) {
    case DSP_CASE_FIR64_Q15:
        __dsp_verify_fir64_q15(ctx);
        __dsp_fir64_q15_reset();
        for (uint32_t i = 0u; i < total_iters; i++) {
            __dsp_gen_block_signal(i);
            uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
            __dsp_fir64_q15_exec(__s_blk_in_q15, __s_blk_out_q15, VSF_TEST_DSP_BLOCK_SAMPLES);
            uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);
            if (i >= cfg.warmup) {
                vsf_test_perf_stats_record(&__s_dsp_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            }
        }
        break;

    case DSP_CASE_FIR64_F32:
        __dsp_verify_fir64_f32(ctx);
        __dsp_fir64_f32_reset();
        for (uint32_t i = 0u; i < total_iters; i++) {
            __dsp_gen_block_signal(i);
            uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
            __dsp_fir64_f32_exec(__s_blk_in_f32, __s_blk_out_f32, VSF_TEST_DSP_BLOCK_SAMPLES);
            uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);
            if (i >= cfg.warmup) {
                vsf_test_perf_stats_record(&__s_dsp_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            }
        }
        break;

    case DSP_CASE_BIQUAD4_Q15:
        __dsp_verify_biquad4_q15(ctx);
        __dsp_biquad4_q15_reset();
        for (uint32_t i = 0u; i < total_iters; i++) {
            __dsp_gen_block_signal(i);
            uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
            __dsp_biquad4_q15_exec(__s_blk_in_q15, __s_blk_out_q15, VSF_TEST_DSP_BLOCK_SAMPLES);
            uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);
            if (i >= cfg.warmup) {
                vsf_test_perf_stats_record(&__s_dsp_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            }
        }
        break;

    case DSP_CASE_BIQUAD4_F32:
        __dsp_verify_biquad4_f32(ctx);
        __dsp_biquad4_f32_reset();
        for (uint32_t i = 0u; i < total_iters; i++) {
            __dsp_gen_block_signal(i);
            uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
            __dsp_biquad4_f32_exec(__s_blk_in_f32, __s_blk_out_f32, VSF_TEST_DSP_BLOCK_SAMPLES);
            uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);
            if (i >= cfg.warmup) {
                vsf_test_perf_stats_record(&__s_dsp_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            }
        }
        break;

    case DSP_CASE_FFT256_Q15:
        __dsp_fft256_q15_init(ctx);
        __dsp_verify_fft256_q15(ctx);
        __dsp_gen_fft_signal();
        for (uint32_t i = 0u; i < total_iters; i++) {
            memcpy(__s_fft_work_q15, __s_fft_ref_q15, sizeof(__s_fft_work_q15));
            uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
            __dsp_fft256_q15_exec(__s_fft_work_q15);
            uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);
            if (i >= cfg.warmup) {
                vsf_test_perf_stats_record(&__s_dsp_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            }
        }
        break;

    case DSP_CASE_FFT256_F32:
        __dsp_fft256_f32_init(ctx);
        __dsp_verify_fft256_f32(ctx);
        __dsp_gen_fft_signal();
        for (uint32_t i = 0u; i < total_iters; i++) {
            memcpy(__s_fft_work_f32, __s_fft_ref_f32, sizeof(__s_fft_work_f32));
            uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
            __dsp_fft256_f32_exec(__s_fft_work_f32);
            uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);
            if (i >= cfg.warmup) {
                vsf_test_perf_stats_record(&__s_dsp_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            }
        }
        break;

    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    vsf_test_perf_stats_emit(ctx, mode->prefix, &__s_dsp_stats, cfg.cpu_hz, mode->frame_us);

    if (__s_dsp_stats.count > 0ULL) {
        uint64_t avg_cycles = __s_dsp_stats.sum_cycles / __s_dsp_stats.count;
        uint64_t cps_x100 = (avg_cycles * 100ULL) / (uint64_t)mode->samples;
        vsf_test_audio_dsp_emit_u64(ctx, mode->prefix, "cycles_per_sample_x100", cps_x100);
    }
}

#endif /* VSF_USE_TEST == ENABLED */
