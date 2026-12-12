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

#if (VSF_USE_TEST == ENABLED) && VSF_TEST_AUDIO_HAS_OPUS

#include <opus.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_OPUS_MAX_FRAME_SAMPLES 960u
#define VSF_TEST_OPUS_MAX_CHANNELS      2u
#define VSF_TEST_OPUS_MAX_PKT_BYTES     1275u
#define VSF_TEST_OPUS_SNR_HIST_FRAMES   4u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct opus_mode_t {
    const char *prefix;
    uint32_t sample_rate_hz;
    uint32_t channels;
    uint32_t frame_us;
    uint32_t bitrate_bps;
    int application;
    int bandwidth;
    int complexity;
} opus_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_opus_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const opus_mode_t __c_opus_modes[8] = {
    {
        .prefix         = "opus_celt_48k_mono_2p5ms",
        .sample_rate_hz = 48000u,
        .channels       = 1u,
        .frame_us       = 2500u,
        .bitrate_bps    = 64000u,
        .application    = OPUS_APPLICATION_RESTRICTED_LOWDELAY,
        .bandwidth      = OPUS_BANDWIDTH_FULLBAND,
        .complexity     = 0,
    },
    {
        .prefix         = "opus_celt_48k_mono_5ms",
        .sample_rate_hz = 48000u,
        .channels       = 1u,
        .frame_us       = 5000u,
        .bitrate_bps    = 64000u,
        .application    = OPUS_APPLICATION_RESTRICTED_LOWDELAY,
        .bandwidth      = OPUS_BANDWIDTH_FULLBAND,
        .complexity     = 0,
    },
    {
        .prefix         = "opus_celt_48k_mono_10ms_56k8_c0",
        .sample_rate_hz = 48000u,
        .channels       = 1u,
        .frame_us       = 10000u,
        .bitrate_bps    = 56800u,
        .application    = OPUS_APPLICATION_RESTRICTED_LOWDELAY,
        .bandwidth      = OPUS_BANDWIDTH_SUPERWIDEBAND,
        .complexity     = 0,
    },
    {
        .prefix         = "opus_celt_48k_mono_10ms_64k_c5",
        .sample_rate_hz = 48000u,
        .channels       = 1u,
        .frame_us       = 10000u,
        .bitrate_bps    = 64000u,
        .application    = OPUS_APPLICATION_RESTRICTED_LOWDELAY,
        .bandwidth      = OPUS_BANDWIDTH_FULLBAND,
        .complexity     = 5,
    },
    {
        .prefix         = "opus_celt_48k_mono_20ms",
        .sample_rate_hz = 48000u,
        .channels       = 1u,
        .frame_us       = 20000u,
        .bitrate_bps    = 64000u,
        .application    = OPUS_APPLICATION_RESTRICTED_LOWDELAY,
        .bandwidth      = OPUS_BANDWIDTH_FULLBAND,
        .complexity     = 0,
    },
    {
        .prefix         = "opus_celt_48k_stereo_10ms_160k_c0",
        .sample_rate_hz = 48000u,
        .channels       = 2u,
        .frame_us       = 10000u,
        .bitrate_bps    = 160000u,
        .application    = OPUS_APPLICATION_AUDIO,
        .bandwidth      = OPUS_BANDWIDTH_FULLBAND,
        .complexity     = 0,
    },
    {
        .prefix         = "opus_celt_48k_stereo_10ms_128k_c5",
        .sample_rate_hz = 48000u,
        .channels       = 2u,
        .frame_us       = 10000u,
        .bitrate_bps    = 128000u,
        .application    = OPUS_APPLICATION_RESTRICTED_LOWDELAY,
        .bandwidth      = OPUS_BANDWIDTH_FULLBAND,
        .complexity     = 5,
    },
    {
        .prefix         = "opus_silk_16k_mono_20ms",
        .sample_rate_hz = 16000u,
        .channels       = 1u,
        .frame_us       = 20000u,
        .bitrate_bps    = 24000u,
        .application    = OPUS_APPLICATION_VOIP,
        .bandwidth      = OPUS_BANDWIDTH_WIDEBAND,
        .complexity     = 0,
    },
};

static int16_t __s_opus_pcm_in[VSF_TEST_OPUS_MAX_FRAME_SAMPLES * VSF_TEST_OPUS_MAX_CHANNELS];
static int16_t __s_opus_pcm_out[VSF_TEST_OPUS_MAX_FRAME_SAMPLES * VSF_TEST_OPUS_MAX_CHANNELS];
static uint8_t __s_opus_pkt[VSF_TEST_OPUS_MAX_PKT_BYTES];
static int16_t __s_opus_hist_ref[VSF_TEST_OPUS_SNR_HIST_FRAMES * VSF_TEST_OPUS_MAX_FRAME_SAMPLES *
                                 VSF_TEST_OPUS_MAX_CHANNELS];
static int16_t __s_opus_hist_deg[VSF_TEST_OPUS_MAX_FRAME_SAMPLES * VSF_TEST_OPUS_SNR_HIST_FRAMES *
                                 VSF_TEST_OPUS_MAX_CHANNELS];
static vsf_test_perf_stats_t __s_opus_enc_stats;
static vsf_test_perf_stats_t __s_opus_dec_stats;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_audio_opus = {
    .name          = "audio.perf.opus",
    .tags          = "audio,perf,opus,celt,silk",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 8u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_opus_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_audio_opus);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_opus_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_opus_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const opus_mode_t *mode = &__c_opus_modes[case_idx];
    vsf_test_audio_cfg_t cfg;
    vsf_test_audio_parse_cfg(ctx, &cfg);

    uint32_t enc_size = (uint32_t)opus_encoder_get_size((int)mode->channels);
    uint32_t dec_size = (uint32_t)opus_decoder_get_size((int)mode->channels);
    OpusEncoder *enc = (OpusEncoder *)malloc(enc_size);
    OpusDecoder *dec = (OpusDecoder *)malloc(dec_size);
    VSF_TEST_ASSERT_CTX(ctx, enc != NULL);
    VSF_TEST_ASSERT_CTX(ctx, dec != NULL);
    if ((enc == NULL) || (dec == NULL)) {
        free(enc);
        free(dec);
        return;
    }

    int err = opus_encoder_init(enc, (opus_int32)mode->sample_rate_hz, (int)mode->channels, mode->application);
    VSF_TEST_ASSERT_EQ_CTX(ctx, err, OPUS_OK);

    err = opus_decoder_init(dec, (opus_int32)mode->sample_rate_hz, (int)mode->channels);
    VSF_TEST_ASSERT_EQ_CTX(ctx, err, OPUS_OK);

    (void)opus_encoder_ctl(enc, OPUS_SET_BITRATE((opus_int32)mode->bitrate_bps));
    (void)opus_encoder_ctl(enc, OPUS_SET_VBR(0));
    (void)opus_encoder_ctl(enc, OPUS_SET_COMPLEXITY((opus_int32)mode->complexity));
    (void)opus_encoder_ctl(enc, OPUS_SET_MAX_BANDWIDTH((opus_int32)mode->bandwidth));
    (void)opus_encoder_ctl(enc, OPUS_SET_BANDWIDTH((opus_int32)mode->bandwidth));
    if (mode->application == OPUS_APPLICATION_VOIP) {
        (void)opus_encoder_ctl(enc, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    }

    opus_int32 lookahead = 0;
    (void)opus_encoder_ctl(enc, OPUS_GET_LOOKAHEAD(&lookahead));
    if (lookahead < 0) {
        lookahead = 0;
    }

    uint32_t samples_per_ch = (uint32_t)(((uint64_t)mode->sample_rate_hz * (uint64_t)mode->frame_us) / 1000000ULL);

    vsf_test_perf_stats_reset(&__s_opus_enc_stats);
    vsf_test_perf_stats_reset(&__s_opus_dec_stats);

    uint32_t total_iters = cfg.warmup + cfg.frames;
    uint32_t hist_count = 0u;
    uint32_t last_pkt_bytes = 0u;
    uint32_t decoded_samples = 0u;

    for (uint32_t i = 0u; i < total_iters; i++) {
        vsf_test_audio_gen_pcm(__s_opus_pcm_in, samples_per_ch, mode->channels, mode->sample_rate_hz, i);

        uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
        opus_int32 pkt_len = opus_encode(enc, __s_opus_pcm_in, (int)samples_per_ch, __s_opus_pkt,
                                         (opus_int32)sizeof(__s_opus_pkt));
        uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);
        VSF_TEST_ASSERT_RANGE_CTX(ctx, pkt_len, 1, (int64_t)sizeof(__s_opus_pkt));
        last_pkt_bytes = (uint32_t)pkt_len;

        uint64_t t2 = vsf_test_perf_cycles(&cfg.perf);
        int dec_samples = opus_decode(dec, __s_opus_pkt, pkt_len, __s_opus_pcm_out, (int)samples_per_ch, 0);
        uint64_t t3 = vsf_test_perf_cycles(&cfg.perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, dec_samples, (int)samples_per_ch);
        decoded_samples = (uint32_t)dec_samples * mode->channels;

        if (i >= cfg.warmup) {
            vsf_test_perf_stats_record(&__s_opus_enc_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            vsf_test_perf_stats_record(&__s_opus_dec_stats, vsf_test_perf_elapsed_cycles(t2, t3));

            if (hist_count < VSF_TEST_OPUS_SNR_HIST_FRAMES) {
                uint32_t off = hist_count * samples_per_ch * mode->channels;
                size_t copy_bytes = (size_t)samples_per_ch * mode->channels * sizeof(int16_t);
                memcpy(&__s_opus_hist_ref[off], __s_opus_pcm_in, copy_bytes);
                memcpy(&__s_opus_hist_deg[off], __s_opus_pcm_out, copy_bytes);
                hist_count++;
            }
        }
    }

    free(enc);
    free(dec);

    int32_t snr_x10 = (hist_count > 1u)
                          ? vsf_test_audio_calc_snr_aligned_db_x10(__s_opus_hist_ref, __s_opus_hist_deg,
                                                                   hist_count * samples_per_ch, mode->channels,
                                                                   (uint32_t)lookahead)
                          : 0;
    if (hist_count > 1u) {
        VSF_TEST_ASSERT_RANGE_CTX(ctx, snr_x10, 100, 999);
    }

    char enc_pfx[48];
    char dec_pfx[48];
    snprintf(enc_pfx, sizeof(enc_pfx), "%s_enc", mode->prefix);
    snprintf(dec_pfx, sizeof(dec_pfx), "%s_dec", mode->prefix);

    vsf_test_perf_stats_emit(ctx, enc_pfx, &__s_opus_enc_stats, cfg.cpu_hz, mode->frame_us);
    vsf_test_perf_stats_emit(ctx, dec_pfx, &__s_opus_dec_stats, cfg.cpu_hz, mode->frame_us);

    uint32_t bitrate_kbps = vsf_test_audio_calc_bitrate_kbps(last_pkt_bytes, mode->frame_us);
    vsf_test_audio_emit_codec_metrics(ctx, mode->prefix, last_pkt_bytes, bitrate_kbps,
                                      (hist_count > 1u) ? snr_x10 : -1, decoded_samples, enc_size + dec_size);
}

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_AUDIO_HAS_OPUS */
