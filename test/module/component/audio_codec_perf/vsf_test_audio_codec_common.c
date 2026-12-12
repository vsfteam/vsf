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

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ==============================*/

/* Quarter-wave Q15 sine lookup table: round(32767 * sin(i * pi / 128)), i = 0..64 */
static const int16_t __c_sin_q15_lut[65] = {
        0,   804,  1608,  2410,  3212,  4011,  4808,  5602,
     6393,  7179,  7962,  8739,  9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530,
    18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790,
    27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971,
    32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767,
};

/* Q8 log2(1 + k/16) lookup table, k = 0..16 */
static const uint16_t __c_log2_q8_lut[17] = {
      0u,  22u,  43u,  63u,  82u, 100u, 118u, 134u,
    150u, 165u, 179u, 193u, 207u, 220u, 232u, 244u,
    256u,
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static int32_t __vsf_test_audio_sin_q15(uint32_t phase_q32)
{
    uint32_t quad = phase_q32 >> 30;
    uint32_t rem = phase_q32 & 0x3FFFFFFFu;
    if ((quad & 1u) != 0u) {
        rem = 0x40000000u - rem;
    }

    uint32_t idx = rem >> 24;
    uint32_t frac = (rem >> 16) & 0xFFu;
    int32_t v0 = __c_sin_q15_lut[idx];
    int32_t v1 = (idx < 64u) ? __c_sin_q15_lut[idx + 1u] : __c_sin_q15_lut[64u];
    int32_t val = v0 + (((v1 - v0) * (int32_t)frac) >> 8);

    return ((quad & 2u) != 0u) ? -val : val;
}

static int32_t __vsf_test_audio_log2_q8(uint64_t val)
{
    if (val == 0u) {
        return 0;
    }
    int32_t msb = 63;
    while ((msb > 0) && (((val >> msb) & 1ULL) == 0ULL)) {
        msb--;
    }

    uint32_t mant = 0u;
    if (msb >= 8) {
        mant = (uint32_t)((val >> (msb - 8)) & 0xFFu);
    } else {
        mant = (uint32_t)((val << (8 - msb)) & 0xFFu);
    }

    uint32_t idx = mant >> 4;
    uint32_t frac = mant & 0x0Fu;
    uint32_t l0 = __c_log2_q8_lut[idx];
    uint32_t l1 = __c_log2_q8_lut[idx + 1u];
    uint32_t frac_log2 = l0 + (((l1 - l0) * frac) >> 4);

    return (msb << 8) + (int32_t)frac_log2;
}

void vsf_test_audio_parse_cfg(vsf_test_ctx_t *ctx, vsf_test_audio_cfg_t *cfg)
{
    if (cfg == NULL) {
        return;
    }

    long frames = vsf_test_param_get_int_ctx(ctx, "frames", (long)VSF_TEST_AUDIO_DEFAULT_FRAMES);
    long warmup = vsf_test_param_get_int_ctx(ctx, "warmup", (long)VSF_TEST_AUDIO_DEFAULT_WARMUP);
    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", (long)VSF_TEST_AUDIO_DEFAULT_CPU_MHZ);

    if (frames < 1L) {
        frames = 1L;
    } else if (frames > 10000L) {
        frames = 10000L;
    }
    if (warmup < 0L) {
        warmup = 0L;
    } else if (warmup > 1000L) {
        warmup = 1000L;
    }
    if (cpu_mhz < 0L) {
        cpu_mhz = 0L;
    } else if (cpu_mhz > 4000L) {
        cpu_mhz = 4000L;
    }

    cfg->frames = (uint32_t)frames;
    cfg->warmup = (uint32_t)warmup;

    uint32_t req_hz = (uint32_t)cpu_mhz * 1000000u;
    (void)vsf_test_perf_init(&cfg->perf, req_hz);
    uint32_t eff_hz = vsf_test_perf_cpu_hz(&cfg->perf);
    cfg->cpu_hz = (eff_hz > 0u) ? eff_hz : req_hz;
}

void vsf_test_audio_gen_pcm(int16_t *pcm, uint32_t samples_per_ch, uint32_t channels,
                            uint32_t sample_rate_hz, uint32_t frame_index)
{
    if ((pcm == NULL) || (samples_per_ch == 0u) || (channels == 0u) || (sample_rate_hz == 0u)) {
        return;
    }

    uint32_t f1_hz = (sample_rate_hz >= 32000u) ? 997u : 697u;
    uint32_t f2_hz = (sample_rate_hz >= 32000u) ? 2111u : 1397u;
    uint32_t chirp_f0 = 300u;
    uint32_t chirp_span = (sample_rate_hz / 5u) - chirp_f0;
    uint64_t chirp_period = (uint64_t)sample_rate_hz * 2ULL;

    uint32_t inc1 = (uint32_t)(((uint64_t)f1_hz << 32) / sample_rate_hz);
    uint32_t inc2 = (uint32_t)(((uint64_t)f2_hz << 32) / sample_rate_hz);
    uint64_t base_n = (uint64_t)frame_index * (uint64_t)samples_per_ch;

    for (uint32_t i = 0u; i < samples_per_ch; i++) {
        uint64_t n = base_n + (uint64_t)i;
        uint32_t p1 = (uint32_t)(n * (uint64_t)inc1);
        uint32_t p2 = (uint32_t)(n * (uint64_t)inc2);

        uint64_t nc = n % chirp_period;
        uint64_t chirp_cycles_num = (uint64_t)chirp_f0 * nc +
                                    (((uint64_t)chirp_span * nc * nc) / (2ULL * chirp_period));
        uint32_t pc = (uint32_t)(((chirp_cycles_num % sample_rate_hz) << 32) / sample_rate_hz);

        for (uint32_t ch = 0u; ch < channels; ch++) {
            uint32_t ch_off1 = (ch == 0u) ? 0u : 0x20000000u;
            uint32_t ch_off2 = (ch == 0u) ? 0u : 0x60000000u;

            int32_t s1 = (__vsf_test_audio_sin_q15(p1 + ch_off1) * 8000) >> 15;
            int32_t s2 = (__vsf_test_audio_sin_q15(p2 + ch_off2) * 4500) >> 15;
            int32_t s3 = (__vsf_test_audio_sin_q15(pc + ch_off1) * 3500) >> 15;
            int32_t sum = s1 + s2 + s3;

            if (sum > 32767) {
                sum = 32767;
            } else if (sum < -32768) {
                sum = -32768;
            }
            pcm[i * channels + ch] = (int16_t)sum;
        }
    }
}

int32_t vsf_test_audio_calc_snr_db_x10(const int16_t *ref, const int16_t *deg, uint32_t sample_count)
{
    if ((ref == NULL) || (deg == NULL) || (sample_count == 0u)) {
        return 0;
    }

    uint64_t sig_e = 0ULL;
    uint64_t err_e = 0ULL;
    for (uint32_t i = 0u; i < sample_count; i++) {
        int64_t r = (int64_t)ref[i];
        int64_t d = (int64_t)deg[i] - r;
        sig_e += (uint64_t)(r * r);
        err_e += (uint64_t)(d * d);
    }

    if (sig_e == 0ULL) {
        return 0;
    }
    if (err_e == 0ULL) {
        return 999;
    }

    int32_t diff_q8 = __vsf_test_audio_log2_q8(sig_e) - __vsf_test_audio_log2_q8(err_e);
    /* 10 * log10(2) * 10 = 30.103 -> (diff_q8 * 7706) >> 16 */
    int32_t snr_x10 = (diff_q8 * 7706) >> 16;
    return snr_x10;
}

int32_t vsf_test_audio_calc_snr_aligned_db_x10(const int16_t *ref, const int16_t *deg,
                                               uint32_t total_samples_per_ch, uint32_t channels,
                                               uint32_t delay_samples)
{
    if ((ref == NULL) || (deg == NULL) || (channels == 0u) || (total_samples_per_ch <= delay_samples)) {
        return 0;
    }

    uint32_t cmp_frames = total_samples_per_ch - delay_samples;
    return vsf_test_audio_calc_snr_db_x10(ref, deg + (delay_samples * channels), cmp_frames * channels);
}

uint32_t vsf_test_audio_calc_bitrate_kbps(uint32_t frame_bytes, uint32_t frame_duration_us)
{
    if ((frame_bytes == 0u) || (frame_duration_us == 0u)) {
        return 0u;
    }
    uint64_t bits_per_sec = ((uint64_t)frame_bytes * 8ULL * 1000000ULL) / (uint64_t)frame_duration_us;
    return (uint32_t)((bits_per_sec + 500ULL) / 1000ULL);
}

void vsf_test_audio_emit_codec_metrics(vsf_test_ctx_t *ctx, const char *prefix,
                                       uint32_t frame_bytes, uint32_t bitrate_kbps,
                                       int32_t snr_db_x10, uint32_t decoded_samples,
                                       uint32_t state_bytes)
{
    const char *pfx = ((prefix != NULL) && (prefix[0] != '\0')) ? prefix : "codec";
    char key[96];

    snprintf(key, sizeof(key), "%s_frame_bytes", pfx);
    VSF_TEST_METRIC_CTX(ctx, key, "%lu", (unsigned long)frame_bytes);

    snprintf(key, sizeof(key), "%s_bitrate_kbps", pfx);
    VSF_TEST_METRIC_CTX(ctx, key, "%lu", (unsigned long)bitrate_kbps);

    if (snr_db_x10 >= 0) {
        snprintf(key, sizeof(key), "%s_snr_db_x10", pfx);
        VSF_TEST_METRIC_CTX(ctx, key, "%ld", (long)snr_db_x10);
    }

    snprintf(key, sizeof(key), "%s_decoded_samples", pfx);
    VSF_TEST_METRIC_CTX(ctx, key, "%lu", (unsigned long)decoded_samples);

    snprintf(key, sizeof(key), "%s_state_bytes", pfx);
    VSF_TEST_METRIC_CTX(ctx, key, "%lu", (unsigned long)state_bytes);
}

#endif /* VSF_USE_TEST == ENABLED */
