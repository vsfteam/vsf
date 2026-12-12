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

#ifndef __VSF_TEST_AUDIO_CODEC_COMMON_H__
#define __VSF_TEST_AUDIO_CODEC_COMMON_H__

/*============================ INCLUDES ======================================*/

#if !defined(VSF_TEST_CFG_STANDALONE) || (VSF_TEST_CFG_STANDALONE != 1)
#include "vsf.h"
#endif

#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

#include "component/test/vsf_test/vsf_test_perf.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_AUDIO_DEFAULT_FRAMES
#define VSF_TEST_AUDIO_DEFAULT_FRAMES 100u
#endif

#ifndef VSF_TEST_AUDIO_DEFAULT_WARMUP
#define VSF_TEST_AUDIO_DEFAULT_WARMUP 5u
#endif

#ifndef VSF_TEST_AUDIO_DEFAULT_CPU_MHZ
#define VSF_TEST_AUDIO_DEFAULT_CPU_MHZ 0u
#endif

#ifndef VSF_TEST_AUDIO_HAS_SBC
#define VSF_TEST_AUDIO_HAS_SBC 0
#endif

#ifndef VSF_TEST_AUDIO_HAS_LC3
#define VSF_TEST_AUDIO_HAS_LC3 0
#endif

#ifndef VSF_TEST_AUDIO_HAS_OPUS
#define VSF_TEST_AUDIO_HAS_OPUS 0
#endif

#ifndef VSF_TEST_AUDIO_HAS_MINIMP3
#define VSF_TEST_AUDIO_HAS_MINIMP3 0
#endif

#ifndef VSF_TEST_AUDIO_HAS_DR_FLAC
#define VSF_TEST_AUDIO_HAS_DR_FLAC 0
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_audio_cfg_t {
    uint32_t frames;
    uint32_t warmup;
    uint32_t cpu_hz;
    vsf_test_perf_t perf;
} vsf_test_audio_cfg_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_audio_adpcm;

#if VSF_TEST_AUDIO_HAS_SBC
extern const vsf_test_suite_t vsf_test_audio_sbc;
#endif

#if VSF_TEST_AUDIO_HAS_LC3
extern const vsf_test_suite_t vsf_test_audio_lc3;
#endif

#if VSF_TEST_AUDIO_HAS_OPUS
extern const vsf_test_suite_t vsf_test_audio_opus;
#endif

#if VSF_TEST_AUDIO_HAS_MINIMP3
extern const vsf_test_suite_t vsf_test_audio_minimp3;
#endif

#if VSF_TEST_AUDIO_HAS_DR_FLAC
extern const vsf_test_suite_t vsf_test_audio_dr_flac;
#endif

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_audio_parse_cfg(vsf_test_ctx_t *ctx, vsf_test_audio_cfg_t *cfg);
extern void vsf_test_audio_gen_pcm(int16_t *pcm, uint32_t samples_per_ch, uint32_t channels,
                                   uint32_t sample_rate_hz, uint32_t frame_index);
extern int32_t vsf_test_audio_calc_snr_db_x10(const int16_t *ref, const int16_t *deg, uint32_t sample_count);
extern int32_t vsf_test_audio_calc_snr_aligned_db_x10(const int16_t *ref, const int16_t *deg,
                                                      uint32_t total_samples_per_ch, uint32_t channels,
                                                      uint32_t delay_samples);
extern uint32_t vsf_test_audio_calc_bitrate_kbps(uint32_t frame_bytes, uint32_t frame_duration_us);
extern void vsf_test_audio_emit_codec_metrics(vsf_test_ctx_t *ctx, const char *prefix,
                                              uint32_t frame_bytes, uint32_t bitrate_kbps,
                                              int32_t snr_db_x10, uint32_t decoded_samples,
                                              uint32_t state_bytes);

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED */
#endif /* __VSF_TEST_AUDIO_CODEC_COMMON_H__ */
