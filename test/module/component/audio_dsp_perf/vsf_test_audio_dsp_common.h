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

#ifndef __VSF_TEST_AUDIO_DSP_COMMON_H__
#define __VSF_TEST_AUDIO_DSP_COMMON_H__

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

#define VSF_TEST_AUDIO_DSP_PI 3.14159265358979323846

#ifndef VSF_TEST_AUDIO_DSP_DEFAULT_FRAMES
#define VSF_TEST_AUDIO_DSP_DEFAULT_FRAMES 100u
#endif

#ifndef VSF_TEST_AUDIO_RESAMP_DEFAULT_FRAMES
#define VSF_TEST_AUDIO_RESAMP_DEFAULT_FRAMES 50u
#endif

#ifndef VSF_TEST_AUDIO_DSP_DEFAULT_WARMUP
#define VSF_TEST_AUDIO_DSP_DEFAULT_WARMUP 5u
#endif

#ifndef VSF_TEST_AUDIO_DSP_DEFAULT_CPU_MHZ
#define VSF_TEST_AUDIO_DSP_DEFAULT_CPU_MHZ 0u
#endif

#ifndef VSF_TEST_AUDIO_HAS_SPEEXDSP
#define VSF_TEST_AUDIO_HAS_SPEEXDSP 0
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_audio_dsp_cfg_t {
    uint32_t frames;
    uint32_t warmup;
    uint32_t cpu_hz;
    vsf_test_perf_t perf;
} vsf_test_audio_dsp_cfg_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_audio_dsp;

#if VSF_TEST_AUDIO_HAS_SPEEXDSP
extern const vsf_test_suite_t vsf_test_audio_resampler;
#endif

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_audio_dsp_parse_cfg(vsf_test_ctx_t *ctx, vsf_test_audio_dsp_cfg_t *cfg,
                                         uint32_t default_frames);
extern void vsf_test_audio_dsp_emit_u64(vsf_test_ctx_t *ctx, const char *prefix,
                                        const char *suffix, uint64_t val);

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED */
#endif /* __VSF_TEST_AUDIO_DSP_COMMON_H__ */
