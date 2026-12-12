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

#include <stdio.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

void vsf_test_audio_dsp_parse_cfg(vsf_test_ctx_t *ctx, vsf_test_audio_dsp_cfg_t *cfg,
                                  uint32_t default_frames)
{
    if (cfg == NULL) {
        return;
    }

    long frames = vsf_test_param_get_int_ctx(ctx, "frames", (long)default_frames);
    long warmup = vsf_test_param_get_int_ctx(ctx, "warmup", (long)VSF_TEST_AUDIO_DSP_DEFAULT_WARMUP);
    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", (long)VSF_TEST_AUDIO_DSP_DEFAULT_CPU_MHZ);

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

void vsf_test_audio_dsp_emit_u64(vsf_test_ctx_t *ctx, const char *prefix,
                                 const char *suffix, uint64_t val)
{
    char key[96];
    char val_buf[24];
    char rev[24];
    size_t len = 0u;

    if (val == 0ULL) {
        val_buf[0] = '0';
        val_buf[1] = '\0';
    } else {
        while ((val > 0ULL) && (len < (sizeof(rev) - 1u))) {
            rev[len++] = (char)('0' + (val % 10ULL));
            val /= 10ULL;
        }
        for (size_t i = 0u; i < len; i++) {
            val_buf[i] = rev[len - 1u - i];
        }
        val_buf[len] = '\0';
    }

    snprintf(key, sizeof(key), "%s_%s", prefix, suffix);
    VSF_TEST_METRIC_CTX(ctx, key, "%s", val_buf);
}

#endif /* VSF_USE_TEST == ENABLED */
