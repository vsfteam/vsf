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

#if (VSF_USE_TEST == ENABLED) && VSF_TEST_AUDIO_HAS_SBC

#include "sbc_encoder.h"
#include "oi_codec_sbc.h"

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_SBC_MAX_SAMPLES_PER_CH 128u
#define VSF_TEST_SBC_MAX_CHANNELS       2u
#define VSF_TEST_SBC_MAX_PKT_BYTES      256u
#define VSF_TEST_SBC_SNR_HIST_FRAMES    8u
#define VSF_TEST_SBC_DECODER_DATA_WORDS                                                                                \
    ((SBC_MAX_CHANNELS * SBC_MAX_BLOCKS * SBC_MAX_BANDS * 4u +                                                         \
      SBC_CODEC_MIN_FILTER_BUFFERS * SBC_MAX_BANDS * SBC_MAX_CHANNELS * 2u + 3u) /                                     \
     4u)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct sbc_mode_t {
    const char *prefix;
    uint32_t sample_rate_hz;
    uint32_t channels;
    uint32_t blocks;
    uint32_t subbands;
    uint32_t bitpool;
    int16_t channel_mode;
    uint8_t msbc_enabled;
} sbc_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_sbc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const sbc_mode_t __c_sbc_modes[3] = {
    {
        .prefix         = "sbc_48k_js",
        .sample_rate_hz = 48000u,
        .channels       = 2u,
        .blocks         = 16u,
        .subbands       = 8u,
        .bitpool        = 53u,
        .channel_mode   = SBC_JOINT_STEREO,
        .msbc_enabled   = 0u,
    },
    {
        .prefix         = "sbc_32k_stereo",
        .sample_rate_hz = 32000u,
        .channels       = 2u,
        .blocks         = 16u,
        .subbands       = 8u,
        .bitpool        = 53u,
        .channel_mode   = SBC_STEREO,
        .msbc_enabled   = 0u,
    },
    {
        .prefix         = "msbc_16k_mono",
        .sample_rate_hz = 16000u,
        .channels       = 1u,
        .blocks         = 15u,
        .subbands       = 8u,
        .bitpool        = 26u,
        .channel_mode   = SBC_MONO,
        .msbc_enabled   = 1u,
    },
};

static SBC_ENC_PARAMS __s_sbc_enc;
static OI_CODEC_SBC_DECODER_CONTEXT __s_sbc_dec;
static OI_UINT32 __s_sbc_dec_data[VSF_TEST_SBC_DECODER_DATA_WORDS];
static int16_t __s_sbc_pcm_in[VSF_TEST_SBC_MAX_SAMPLES_PER_CH * VSF_TEST_SBC_MAX_CHANNELS];
static int16_t __s_sbc_pcm_out[VSF_TEST_SBC_MAX_SAMPLES_PER_CH * VSF_TEST_SBC_MAX_CHANNELS];
static uint8_t __s_sbc_pkt[VSF_TEST_SBC_MAX_PKT_BYTES];
static int16_t __s_sbc_hist_ref[VSF_TEST_SBC_SNR_HIST_FRAMES * VSF_TEST_SBC_MAX_SAMPLES_PER_CH *
                                VSF_TEST_SBC_MAX_CHANNELS];
static int16_t __s_sbc_hist_deg[VSF_TEST_SBC_SNR_HIST_FRAMES * VSF_TEST_SBC_MAX_SAMPLES_PER_CH *
                                VSF_TEST_SBC_MAX_CHANNELS];
static vsf_test_perf_stats_t __s_sbc_enc_stats;
static vsf_test_perf_stats_t __s_sbc_dec_stats;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_audio_sbc = {
    .name          = "audio.perf.sbc",
    .tags          = "audio,perf,sbc,msbc",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_sbc_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_audio_sbc);

/*============================ IMPLEMENTATION ================================*/

static int32_t __sbc_best_aligned_snr_x10(const int16_t *ref, const int16_t *deg,
                                          uint32_t total_frames, uint32_t channels)
{
    int32_t best = -1000;
    for (uint32_t d = 0u; d <= 96u; d++) {
        if (d >= total_frames) {
            break;
        }
        int32_t snr = vsf_test_audio_calc_snr_aligned_db_x10(ref, deg, total_frames, channels, d);
        if (snr > best) {
            best = snr;
        }
    }
    return best;
}

static void __vsf_test_sbc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_sbc_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const sbc_mode_t *mode = &__c_sbc_modes[case_idx];
    vsf_test_audio_cfg_t cfg;
    vsf_test_audio_parse_cfg(ctx, &cfg);

    memset(&__s_sbc_enc, 0, sizeof(__s_sbc_enc));
    __s_sbc_enc.s16NumOfBlocks = (SINT16)mode->blocks;
    __s_sbc_enc.s16NumOfSubBands = (SINT16)mode->subbands;
    __s_sbc_enc.s16AllocationMethod = SBC_LOUDNESS;
    __s_sbc_enc.s16BitPool = (SINT16)mode->bitpool;
    __s_sbc_enc.s16ChannelMode = mode->channel_mode;
    __s_sbc_enc.s16NumOfChannels = (SINT16)mode->channels;
    __s_sbc_enc.mSBCEnabled = mode->msbc_enabled;
    __s_sbc_enc.s16SamplingFreq = (mode->sample_rate_hz == 16000u)
                                      ? SBC_sf16000
                                      : ((mode->sample_rate_hz == 32000u) ? SBC_sf32000 : SBC_sf48000);
    __s_sbc_enc.pu8Packet = __s_sbc_pkt;
    SBC_Encoder_Init(&__s_sbc_enc);

    OI_STATUS st;
    if (mode->msbc_enabled != 0u) {
        st = OI_CODEC_mSBC_DecoderReset(&__s_sbc_dec, __s_sbc_dec_data, sizeof(__s_sbc_dec_data));
    } else {
        st = OI_CODEC_SBC_DecoderReset(&__s_sbc_dec, __s_sbc_dec_data, sizeof(__s_sbc_dec_data), 2u, 2u, FALSE);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int32_t)st, (int32_t)OI_OK);

    uint32_t samples_per_ch = mode->blocks * mode->subbands;
    uint32_t frame_duration_us = (uint32_t)(((uint64_t)samples_per_ch * 1000000ULL + (mode->sample_rate_hz / 2u)) /
                                            mode->sample_rate_hz);
    uint32_t expected_pcm_bytes = samples_per_ch * mode->channels * (uint32_t)sizeof(int16_t);

    vsf_test_perf_stats_reset(&__s_sbc_enc_stats);
    vsf_test_perf_stats_reset(&__s_sbc_dec_stats);

    uint32_t total_iters = cfg.warmup + cfg.frames;
    uint32_t hist_count = 0u;
    uint32_t frame_bytes = 0u;
    uint32_t decoded_samples = 0u;

    for (uint32_t i = 0u; i < total_iters; i++) {
        vsf_test_audio_gen_pcm(__s_sbc_pcm_in, samples_per_ch, mode->channels, mode->sample_rate_hz, i);

        uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
        __s_sbc_enc.ps16PcmBuffer = __s_sbc_pcm_in;
        if (mode->msbc_enabled != 0u) {
            __s_sbc_pkt[0] = 0xADu;
        }
        SBC_Encoder(&__s_sbc_enc);
        uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);

        frame_bytes = (uint32_t)__s_sbc_enc.u16PacketLength;
        const OI_BYTE *in_ptr = __s_sbc_pkt;
        OI_UINT32 in_len = frame_bytes;
        OI_UINT32 out_bytes = sizeof(__s_sbc_pcm_out);

        uint64_t t2 = vsf_test_perf_cycles(&cfg.perf);
        st = OI_CODEC_SBC_DecodeFrame(&__s_sbc_dec, &in_ptr, &in_len, __s_sbc_pcm_out, &out_bytes);
        uint64_t t3 = vsf_test_perf_cycles(&cfg.perf);

        VSF_TEST_ASSERT_EQ_CTX(ctx, (int32_t)st, (int32_t)OI_OK);
        VSF_TEST_ASSERT_EQ_CTX(ctx, out_bytes, expected_pcm_bytes);
        decoded_samples = out_bytes / (uint32_t)sizeof(int16_t);

        if (i >= cfg.warmup) {
            vsf_test_perf_stats_record(&__s_sbc_enc_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            vsf_test_perf_stats_record(&__s_sbc_dec_stats, vsf_test_perf_elapsed_cycles(t2, t3));

            if (hist_count < VSF_TEST_SBC_SNR_HIST_FRAMES) {
                uint32_t off = hist_count * samples_per_ch * mode->channels;
                memcpy(&__s_sbc_hist_ref[off], __s_sbc_pcm_in, expected_pcm_bytes);
                memcpy(&__s_sbc_hist_deg[off], __s_sbc_pcm_out, expected_pcm_bytes);
                hist_count++;
            }
        }
    }

    int32_t snr_x10 = (hist_count > 1u)
                          ? __sbc_best_aligned_snr_x10(__s_sbc_hist_ref, __s_sbc_hist_deg,
                                                       hist_count * samples_per_ch, mode->channels)
                          : 0;
    if (hist_count > 1u) {
        VSF_TEST_ASSERT_RANGE_CTX(ctx, snr_x10, 150, 999);
    }

    char enc_pfx[48];
    char dec_pfx[48];
    snprintf(enc_pfx, sizeof(enc_pfx), "%s_enc", mode->prefix);
    snprintf(dec_pfx, sizeof(dec_pfx), "%s_dec", mode->prefix);

    vsf_test_perf_stats_emit(ctx, enc_pfx, &__s_sbc_enc_stats, cfg.cpu_hz, frame_duration_us);
    vsf_test_perf_stats_emit(ctx, dec_pfx, &__s_sbc_dec_stats, cfg.cpu_hz, frame_duration_us);

    uint32_t bitrate_kbps = vsf_test_audio_calc_bitrate_kbps(frame_bytes, frame_duration_us);
    vsf_test_audio_emit_codec_metrics(ctx, mode->prefix, frame_bytes, bitrate_kbps,
                                      (hist_count > 1u) ? snr_x10 : -1, decoded_samples,
                                      (uint32_t)(sizeof(__s_sbc_enc) + sizeof(__s_sbc_dec) + sizeof(__s_sbc_dec_data)));
}

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_AUDIO_HAS_SBC */
