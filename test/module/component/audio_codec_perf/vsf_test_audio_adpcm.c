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

#if VSF_USE_TEST == ENABLED

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_ADPCM_SR_HZ        48000u
#define VSF_TEST_ADPCM_FRAME_US     10000u
#define VSF_TEST_ADPCM_FRAME_SAMPLES 480u
#define VSF_TEST_ADPCM_MAX_CH       2u
#define VSF_TEST_ADPCM_HDR_PER_CH   4u
#define VSF_TEST_ADPCM_MAX_PKT_BYTES \
    (VSF_TEST_ADPCM_MAX_CH * (VSF_TEST_ADPCM_HDR_PER_CH + (VSF_TEST_ADPCM_FRAME_SAMPLES / 2u)))

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct adpcm_ch_state_t {
    int16_t valpred;
    uint8_t index;
    uint8_t reserved;
} adpcm_ch_state_t;

typedef struct adpcm_mode_t {
    const char *prefix;
    uint32_t channels;
} adpcm_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_adpcm_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const int8_t __c_ima_index_table[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8,
};

static const uint16_t __c_ima_stepsize_table[89] = {
        7,     8,     9,    10,    11,    12,    13,    14,    16,    17,
       19,    21,    23,    25,    28,    31,    34,    37,    41,    45,
       50,    55,    60,    66,    73,    80,    88,    97,   107,   118,
      130,   143,   157,   173,   190,   209,   230,   253,   279,   307,
      337,   371,   408,   449,   494,   544,   598,   658,   724,   796,
      876,   963,  1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
     2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,
     5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};

static const adpcm_mode_t __c_adpcm_modes[2] = {
    { .prefix = "adpcm_48k_mono",   .channels = 1u },
    { .prefix = "adpcm_48k_stereo", .channels = 2u },
};

static int16_t __s_pcm_in[VSF_TEST_ADPCM_FRAME_SAMPLES * VSF_TEST_ADPCM_MAX_CH];
static int16_t __s_pcm_out[VSF_TEST_ADPCM_FRAME_SAMPLES * VSF_TEST_ADPCM_MAX_CH];
static uint8_t __s_pkt_buf[VSF_TEST_ADPCM_MAX_PKT_BYTES];
static vsf_test_perf_stats_t __s_enc_stats;
static vsf_test_perf_stats_t __s_dec_stats;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_audio_adpcm = {
    .name          = "audio.perf.adpcm",
    .tags          = "audio,perf,adpcm,baseline",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_adpcm_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_audio_adpcm);

/*============================ IMPLEMENTATION ================================*/

static inline uint8_t __ima_encode_sample(int16_t sample, adpcm_ch_state_t *st)
{
    int32_t valpred = st->valpred;
    int32_t index = st->index;
    int32_t step = __c_ima_stepsize_table[index];
    int32_t diff = (int32_t)sample - valpred;
    uint8_t delta = 0u;

    if (diff < 0) {
        delta = 8u;
        diff = -diff;
    }

    int32_t vpdiff = step >> 3;
    if (diff >= step) {
        delta |= 4u;
        diff -= step;
        vpdiff += step;
    }
    step >>= 1;
    if (diff >= step) {
        delta |= 2u;
        diff -= step;
        vpdiff += step;
    }
    step >>= 1;
    if (diff >= step) {
        delta |= 1u;
        vpdiff += step;
    }

    if ((delta & 8u) != 0u) {
        valpred -= vpdiff;
    } else {
        valpred += vpdiff;
    }
    if (valpred > 32767) {
        valpred = 32767;
    } else if (valpred < -32768) {
        valpred = -32768;
    }

    index += __c_ima_index_table[delta & 0x0Fu];
    if (index < 0) {
        index = 0;
    } else if (index > 88) {
        index = 88;
    }

    st->valpred = (int16_t)valpred;
    st->index = (uint8_t)index;
    return delta & 0x0Fu;
}

static inline int16_t __ima_decode_nibble(uint8_t delta, adpcm_ch_state_t *st)
{
    int32_t valpred = st->valpred;
    int32_t index = st->index;
    int32_t step = __c_ima_stepsize_table[index];

    int32_t vpdiff = step >> 3;
    if ((delta & 4u) != 0u) {
        vpdiff += step;
    }
    if ((delta & 2u) != 0u) {
        vpdiff += step >> 1;
    }
    if ((delta & 1u) != 0u) {
        vpdiff += step >> 2;
    }

    if ((delta & 8u) != 0u) {
        valpred -= vpdiff;
    } else {
        valpred += vpdiff;
    }
    if (valpred > 32767) {
        valpred = 32767;
    } else if (valpred < -32768) {
        valpred = -32768;
    }

    index += __c_ima_index_table[delta & 0x0Fu];
    if (index < 0) {
        index = 0;
    } else if (index > 88) {
        index = 88;
    }

    st->valpred = (int16_t)valpred;
    st->index = (uint8_t)index;
    return (int16_t)valpred;
}

static uint32_t __adpcm_encode_frame(adpcm_ch_state_t *states, uint32_t channels,
                                     const int16_t *pcm, uint32_t samples_per_ch, uint8_t *out)
{
    uint32_t pos = 0u;
    for (uint32_t ch = 0u; ch < channels; ch++) {
        out[pos++] = (uint8_t)((uint16_t)states[ch].valpred & 0xFFu);
        out[pos++] = (uint8_t)(((uint16_t)states[ch].valpred >> 8) & 0xFFu);
        out[pos++] = states[ch].index;
        out[pos++] = 0u;
    }

    if (channels == 1u) {
        for (uint32_t i = 0u; i < samples_per_ch; i += 2u) {
            uint8_t n0 = __ima_encode_sample(pcm[i], &states[0]);
            uint8_t n1 = __ima_encode_sample(pcm[i + 1u], &states[0]);
            out[pos++] = (uint8_t)(n0 | (n1 << 4));
        }
    } else {
        for (uint32_t i = 0u; i < samples_per_ch; i++) {
            uint8_t n0 = __ima_encode_sample(pcm[i * 2u], &states[0]);
            uint8_t n1 = __ima_encode_sample(pcm[i * 2u + 1u], &states[1]);
            out[pos++] = (uint8_t)(n0 | (n1 << 4));
        }
    }
    return pos;
}

static uint32_t __adpcm_decode_frame(const uint8_t *in, uint32_t channels,
                                     int16_t *pcm, uint32_t samples_per_ch)
{
    adpcm_ch_state_t states[VSF_TEST_ADPCM_MAX_CH];
    uint32_t pos = 0u;
    for (uint32_t ch = 0u; ch < channels; ch++) {
        uint16_t lo = in[pos++];
        uint16_t hi = in[pos++];
        states[ch].valpred = (int16_t)(lo | (hi << 8));
        states[ch].index = in[pos++];
        if (states[ch].index > 88u) {
            states[ch].index = 88u;
        }
        states[ch].reserved = in[pos++];
    }

    if (channels == 1u) {
        for (uint32_t i = 0u; i < samples_per_ch; i += 2u) {
            uint8_t b = in[pos++];
            pcm[i] = __ima_decode_nibble(b & 0x0Fu, &states[0]);
            pcm[i + 1u] = __ima_decode_nibble((b >> 4) & 0x0Fu, &states[0]);
        }
    } else {
        for (uint32_t i = 0u; i < samples_per_ch; i++) {
            uint8_t b = in[pos++];
            pcm[i * 2u] = __ima_decode_nibble(b & 0x0Fu, &states[0]);
            pcm[i * 2u + 1u] = __ima_decode_nibble((b >> 4) & 0x0Fu, &states[1]);
        }
    }
    return samples_per_ch * channels;
}

static void __vsf_test_adpcm_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_adpcm_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const adpcm_mode_t *mode = &__c_adpcm_modes[case_idx];
    vsf_test_audio_cfg_t cfg;
    vsf_test_audio_parse_cfg(ctx, &cfg);

    adpcm_ch_state_t enc_state[VSF_TEST_ADPCM_MAX_CH];
    memset(enc_state, 0, sizeof(enc_state));

    vsf_test_perf_stats_reset(&__s_enc_stats);
    vsf_test_perf_stats_reset(&__s_dec_stats);

    uint32_t frame_bytes = 0u;
    uint32_t decoded_samples = 0u;
    int32_t last_snr_x10 = 0;
    uint32_t total_iters = cfg.warmup + cfg.frames;

    for (uint32_t i = 0u; i < total_iters; i++) {
        vsf_test_audio_gen_pcm(__s_pcm_in, VSF_TEST_ADPCM_FRAME_SAMPLES, mode->channels,
                               VSF_TEST_ADPCM_SR_HZ, i);

        uint64_t t0 = vsf_test_perf_cycles(&cfg.perf);
        frame_bytes = __adpcm_encode_frame(enc_state, mode->channels, __s_pcm_in,
                                           VSF_TEST_ADPCM_FRAME_SAMPLES, __s_pkt_buf);
        uint64_t t1 = vsf_test_perf_cycles(&cfg.perf);

        uint64_t t2 = vsf_test_perf_cycles(&cfg.perf);
        decoded_samples = __adpcm_decode_frame(__s_pkt_buf, mode->channels, __s_pcm_out,
                                               VSF_TEST_ADPCM_FRAME_SAMPLES);
        uint64_t t3 = vsf_test_perf_cycles(&cfg.perf);

        if (i >= cfg.warmup) {
            vsf_test_perf_stats_record(&__s_enc_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            vsf_test_perf_stats_record(&__s_dec_stats, vsf_test_perf_elapsed_cycles(t2, t3));
        }
        last_snr_x10 = vsf_test_audio_calc_snr_db_x10(__s_pcm_in, __s_pcm_out, decoded_samples);
    }

    VSF_TEST_ASSERT_EQ_CTX(ctx, decoded_samples, VSF_TEST_ADPCM_FRAME_SAMPLES * mode->channels);
    VSF_TEST_ASSERT_RANGE_CTX(ctx, last_snr_x10, 150, 999);

    char enc_pfx[48];
    char dec_pfx[48];
    snprintf(enc_pfx, sizeof(enc_pfx), "%s_enc", mode->prefix);
    snprintf(dec_pfx, sizeof(dec_pfx), "%s_dec", mode->prefix);

    vsf_test_perf_stats_emit(ctx, enc_pfx, &__s_enc_stats, cfg.cpu_hz, VSF_TEST_ADPCM_FRAME_US);
    vsf_test_perf_stats_emit(ctx, dec_pfx, &__s_dec_stats, cfg.cpu_hz, VSF_TEST_ADPCM_FRAME_US);

    uint32_t bitrate_kbps = vsf_test_audio_calc_bitrate_kbps(frame_bytes, VSF_TEST_ADPCM_FRAME_US);
    vsf_test_audio_emit_codec_metrics(ctx, mode->prefix, frame_bytes, bitrate_kbps, last_snr_x10,
                                      decoded_samples, (uint32_t)(sizeof(enc_state)));
}

#endif /* VSF_USE_TEST == ENABLED */
