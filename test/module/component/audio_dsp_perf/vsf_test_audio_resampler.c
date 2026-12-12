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

#if (VSF_USE_TEST == ENABLED) && VSF_TEST_AUDIO_HAS_SPEEXDSP

#ifndef OUTSIDE_SPEEX
#define OUTSIDE_SPEEX
#endif
#ifndef RANDOM_PREFIX
#define RANDOM_PREFIX vsf_speex
#endif
#ifndef FIXED_POINT
#define FIXED_POINT
#endif

#include "speex/speex_resampler.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_RESAMP_FRAME_US   10000u
#define VSF_TEST_RESAMP_TONE_HZ    1000.0
#define VSF_TEST_RESAMP_AMP_Q15    16000.0
#define VSF_TEST_RESAMP_MAX_IN     480u
#define VSF_TEST_RESAMP_OUT_CAP    512u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct resamp_mode_t {
    const char *prefix;
    uint32_t in_rate;
    uint32_t out_rate;
    int quality;
    uint32_t in_samples;
    uint32_t out_samples;
} resamp_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_resampler_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const resamp_mode_t __c_resamp_modes[4] = {
    {
        .prefix      = "speex_48k_to_44k1_q3",
        .in_rate     = 48000u,
        .out_rate    = 44100u,
        .quality     = 3,
        .in_samples  = 480u,
        .out_samples = 441u,
    },
    {
        .prefix      = "speex_48k_to_45k_q3",
        .in_rate     = 48000u,
        .out_rate    = 45000u,
        .quality     = 3,
        .in_samples  = 480u,
        .out_samples = 450u,
    },
    {
        .prefix      = "speex_48k_to_16k_q3",
        .in_rate     = 48000u,
        .out_rate    = 16000u,
        .quality     = 3,
        .in_samples  = 480u,
        .out_samples = 160u,
    },
    {
        .prefix      = "speex_16k_to_48k_q5",
        .in_rate     = 16000u,
        .out_rate    = 48000u,
        .quality     = 5,
        .in_samples  = 160u,
        .out_samples = 480u,
    },
};

static spx_int16_t __s_resamp_in[VSF_TEST_RESAMP_MAX_IN];
static spx_int16_t __s_resamp_out[VSF_TEST_RESAMP_OUT_CAP];
static vsf_test_perf_stats_t __s_resamp_stats;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_audio_resampler = {
    .name          = "audio.perf.resampler",
    .tags          = "audio,perf,resampler,speexdsp",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 4u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_resampler_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_audio_resampler);

/*============================ IMPLEMENTATION ================================*/

static void __resamp_gen_sine_1khz(spx_int16_t *pcm, uint32_t sample_count,
                                   uint32_t sample_rate_hz, uint32_t frame_idx)
{
    uint64_t base_n = (uint64_t)frame_idx * (uint64_t)sample_count;
    double step = (2.0 * VSF_TEST_AUDIO_DSP_PI * VSF_TEST_RESAMP_TONE_HZ) / (double)sample_rate_hz;

    for (uint32_t i = 0u; i < sample_count; i++) {
        double val = VSF_TEST_RESAMP_AMP_Q15 * sin(step * (double)(base_n + (uint64_t)i));
        long s = (val >= 0.0) ? (long)(val + 0.5) : (long)(val - 0.5);
        if (s > 32767L) {
            s = 32767L;
        } else if (s < -32768L) {
            s = -32768L;
        }
        pcm[i] = (spx_int16_t)s;
    }
}

static void __vsf_test_resampler_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_resamp_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const resamp_mode_t *mode = &__c_resamp_modes[case_idx];
    vsf_test_audio_dsp_cfg_t cfg;
    vsf_test_audio_dsp_parse_cfg(ctx, &cfg, VSF_TEST_AUDIO_RESAMP_DEFAULT_FRAMES);

    int err = RESAMPLER_ERR_SUCCESS;
    SpeexResamplerState *st = speex_resampler_init(1u, (spx_uint32_t)mode->in_rate,
                                                   (spx_uint32_t)mode->out_rate,
                                                   mode->quality, &err);
    VSF_TEST_ASSERT_CTX(ctx, st != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, err, RESAMPLER_ERR_SUCCESS);
    if (st == NULL) {
        return;
    }

    vsf_test_perf_stats_reset(&__s_resamp_stats);

    uint32_t total_iters = cfg.warmup + cfg.frames;
    uint64_t total_out_energy = 0ULL;

    for (uint32_t i = 0u; i < total_iters; i++) {
        __resamp_gen_sine_1khz(__s_resamp_in, mode->in_samples, mode->in_rate, i);
        memset(__s_resamp_out, 0, sizeof(__s_resamp_out));

        spx_uint32_t in_len = (spx_uint32_t)mode->in_samples;
        spx_uint32_t out_len = (spx_uint32_t)VSF_TEST_RESAMP_OUT_CAP;

        uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
        err = speex_resampler_process_int(st, 0u, __s_resamp_in, &in_len, __s_resamp_out, &out_len);
        uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);

        VSF_TEST_ASSERT_EQ_CTX(ctx, err, RESAMPLER_ERR_SUCCESS);
        VSF_TEST_ASSERT_EQ_CTX(ctx, (uint32_t)in_len, mode->in_samples);
        VSF_TEST_ASSERT_EQ_CTX(ctx, (uint32_t)out_len, mode->out_samples);

        if (i >= cfg.warmup) {
            vsf_test_perf_stats_record(&__s_resamp_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            for (uint32_t k = 0u; k < (uint32_t)out_len; k++) {
                int64_t s = (int64_t)__s_resamp_out[k];
                total_out_energy += (uint64_t)(s * s);
            }
        }
    }

    speex_resampler_destroy(st);

    VSF_TEST_ASSERT_CTX(ctx, total_out_energy > 0ULL);

    vsf_test_perf_stats_emit(ctx, mode->prefix, &__s_resamp_stats, cfg.cpu_hz, VSF_TEST_RESAMP_FRAME_US);
    vsf_test_audio_dsp_emit_u64(ctx, mode->prefix, "in_samples", (uint64_t)mode->in_samples);
    vsf_test_audio_dsp_emit_u64(ctx, mode->prefix, "out_samples", (uint64_t)mode->out_samples);
}

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_AUDIO_HAS_SPEEXDSP */
