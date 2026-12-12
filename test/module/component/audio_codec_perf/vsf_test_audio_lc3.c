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

#include "./vsf_test_audio_codec_common.h"

#if (VSF_USE_TEST == ENABLED) && VSF_TEST_AUDIO_HAS_LC3

#include "lc3.h"

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_LC3_SR_HZ           48000u
#define VSF_TEST_LC3_MAX_SAMPLES     480u
#define VSF_TEST_LC3_MAX_PKT_BYTES   400u
#define VSF_TEST_LC3_SNR_HIST_FRAMES 4u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct lc3_mode_t {
    const char *prefix;
    uint32_t frame_us;
    uint32_t bitrate_bps;
} lc3_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_lc3_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const lc3_mode_t __c_lc3_modes[4] = {
    { .prefix = "lc3_48k_mono_10ms",  .frame_us = 10000u, .bitrate_bps =  96000u },
    { .prefix = "lc3_48k_mono_7p5ms", .frame_us =  7500u, .bitrate_bps =  96000u },
    { .prefix = "lc3_48k_mono_5ms",   .frame_us =  5000u, .bitrate_bps =  96000u },
    { .prefix = "lc3_48k_mono_2p5ms", .frame_us =  2500u, .bitrate_bps = 128000u },
};

static lc3_encoder_mem_48k_t __s_lc3_enc_mem;
static lc3_decoder_mem_48k_t __s_lc3_dec_mem;
static int16_t __s_lc3_pcm_in[VSF_TEST_LC3_MAX_SAMPLES];
static int16_t __s_lc3_pcm_out[VSF_TEST_LC3_MAX_SAMPLES];
static uint8_t __s_lc3_pkt[VSF_TEST_LC3_MAX_PKT_BYTES];
static int16_t __s_lc3_hist_ref[VSF_TEST_LC3_SNR_HIST_FRAMES * VSF_TEST_LC3_MAX_SAMPLES];
static int16_t __s_lc3_hist_deg[VSF_TEST_LC3_SNR_HIST_FRAMES * VSF_TEST_LC3_MAX_SAMPLES];
static vsf_test_perf_stats_t __s_lc3_enc_stats;
static vsf_test_perf_stats_t __s_lc3_dec_stats;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_audio_lc3 = {
    .name          = "audio.perf.lc3",
    .tags          = "audio,perf,lc3",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 4u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_lc3_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_audio_lc3);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_lc3_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_lc3_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const lc3_mode_t *mode = &__c_lc3_modes[case_idx];
    vsf_test_audio_cfg_t cfg;
    vsf_test_audio_parse_cfg(ctx, &cfg);

    int nsamples = lc3_frame_samples((int)mode->frame_us, (int)VSF_TEST_LC3_SR_HZ);
    int nbytes = lc3_frame_bytes((int)mode->frame_us, (int)mode->bitrate_bps);
    int delay = lc3_delay_samples((int)mode->frame_us, (int)VSF_TEST_LC3_SR_HZ);
    unsigned enc_sz = lc3_encoder_size((int)mode->frame_us, (int)VSF_TEST_LC3_SR_HZ);
    unsigned dec_sz = lc3_decoder_size((int)mode->frame_us, (int)VSF_TEST_LC3_SR_HZ);

    VSF_TEST_ASSERT_RANGE_CTX(ctx, nsamples, 1, (int64_t)VSF_TEST_LC3_MAX_SAMPLES);
    VSF_TEST_ASSERT_RANGE_CTX(ctx, nbytes, LC3_MIN_FRAME_BYTES, (int64_t)VSF_TEST_LC3_MAX_PKT_BYTES);
    VSF_TEST_ASSERT_RANGE_CTX(ctx, delay, 0, nsamples * 2);

    lc3_encoder_t enc = lc3_setup_encoder((int)mode->frame_us, (int)VSF_TEST_LC3_SR_HZ, 0, &__s_lc3_enc_mem);
    lc3_decoder_t dec = lc3_setup_decoder((int)mode->frame_us, (int)VSF_TEST_LC3_SR_HZ, 0, &__s_lc3_dec_mem);
    VSF_TEST_ASSERT_CTX(ctx, enc != NULL);
    VSF_TEST_ASSERT_CTX(ctx, dec != NULL);

    vsf_test_perf_stats_reset(&__s_lc3_enc_stats);
    vsf_test_perf_stats_reset(&__s_lc3_dec_stats);

    uint32_t total_iters = cfg.warmup + cfg.frames;
    uint32_t hist_count = 0u;
    uint32_t samples_u32 = (uint32_t)nsamples;

    for (uint32_t i = 0u; i < total_iters; i++) {
        vsf_test_audio_gen_pcm(__s_lc3_pcm_in, samples_u32, 1u, VSF_TEST_LC3_SR_HZ, i);

        uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
        int enc_rc = lc3_encode(enc, LC3_PCM_FORMAT_S16, __s_lc3_pcm_in, 1, nbytes, __s_lc3_pkt);
        uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);

        uint64_t t2 = vsf_test_perf_cycles(&cfg.perf);
        int dec_rc = lc3_decode(dec, __s_lc3_pkt, nbytes, LC3_PCM_FORMAT_S16, __s_lc3_pcm_out, 1);
        uint64_t t3 = vsf_test_perf_cycles(&cfg.perf);

        VSF_TEST_ASSERT_EQ_CTX(ctx, enc_rc, 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, dec_rc, 0);

        if (i >= cfg.warmup) {
            vsf_test_perf_stats_record(&__s_lc3_enc_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            vsf_test_perf_stats_record(&__s_lc3_dec_stats, vsf_test_perf_elapsed_cycles(t2, t3));

            if (hist_count < VSF_TEST_LC3_SNR_HIST_FRAMES) {
                uint32_t off = hist_count * samples_u32;
                memcpy(&__s_lc3_hist_ref[off], __s_lc3_pcm_in, samples_u32 * sizeof(int16_t));
                memcpy(&__s_lc3_hist_deg[off], __s_lc3_pcm_out, samples_u32 * sizeof(int16_t));
                hist_count++;
            }
        }
    }

    int32_t snr_x10 = (hist_count > 1u)
                          ? vsf_test_audio_calc_snr_aligned_db_x10(__s_lc3_hist_ref, __s_lc3_hist_deg,
                                                                   hist_count * samples_u32, 1u, (uint32_t)delay)
                          : 0;
    if (hist_count > 1u) {
        VSF_TEST_ASSERT_RANGE_CTX(ctx, snr_x10, 150, 999);
    }

    char enc_pfx[48];
    char dec_pfx[48];
    snprintf(enc_pfx, sizeof(enc_pfx), "%s_enc", mode->prefix);
    snprintf(dec_pfx, sizeof(dec_pfx), "%s_dec", mode->prefix);

    vsf_test_perf_stats_emit(ctx, enc_pfx, &__s_lc3_enc_stats, cfg.cpu_hz, mode->frame_us);
    vsf_test_perf_stats_emit(ctx, dec_pfx, &__s_lc3_dec_stats, cfg.cpu_hz, mode->frame_us);

    uint32_t bitrate_kbps = vsf_test_audio_calc_bitrate_kbps((uint32_t)nbytes, mode->frame_us);
    vsf_test_audio_emit_codec_metrics(ctx, mode->prefix, (uint32_t)nbytes, bitrate_kbps,
                                      (hist_count > 1u) ? snr_x10 : -1, samples_u32,
                                      (uint32_t)(enc_sz + dec_sz));
}

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_AUDIO_HAS_LC3 */
