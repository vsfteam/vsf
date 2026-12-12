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

#include "./vsf_test_crypto_common.h"

#if VSF_USE_TEST == ENABLED

#include <stdio.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __crypto_fmt_u64(char *buf, size_t size, uint64_t val)
{
    char tmp[24];
    size_t pos = 0u;
    size_t out = 0u;

    if ((buf == NULL) || (size == 0u)) {
        return;
    }

    if (val == 0ULL) {
        if (size >= 2u) {
            buf[0] = '0';
            buf[1] = '\0';
        } else {
            buf[0] = '\0';
        }
        return;
    }

    while ((val > 0ULL) && (pos < sizeof(tmp))) {
        tmp[pos++] = (char)('0' + (val % 10ULL));
        val /= 10ULL;
    }

    while ((pos > 0u) && ((out + 1u) < size)) {
        buf[out++] = tmp[--pos];
    }
    buf[out] = '\0';
}

static uint64_t __crypto_mul_div_u64(uint64_t a, uint64_t b, uint64_t d)
{
    if ((d == 0ULL) || (a == 0ULL) || (b == 0ULL)) {
        return 0ULL;
    }
    while ((a > (UINT64_MAX / b)) && (d > 1ULL)) {
        a >>= 1u;
        d >>= 1u;
    }
    if (a > (UINT64_MAX / b)) {
        return UINT64_MAX;
    }
    return (a * b) / d;
}

void vsf_test_crypto_parse_cfg(vsf_test_ctx_t *ctx, vsf_test_crypto_cfg_t *cfg,
                               uint32_t def_iters, uint32_t def_warmup)
{
    if (cfg == NULL) {
        return;
    }

    long iters = vsf_test_param_get_int_ctx(ctx, "iters", (long)def_iters);
    long warmup = vsf_test_param_get_int_ctx(ctx, "warmup", (long)def_warmup);
    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", (long)VSF_TEST_CRYPTO_DEFAULT_CPU_MHZ);

    if (iters < 1L) {
        iters = 1L;
    } else if (iters > 10000L) {
        iters = 10000L;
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

    cfg->iters = (uint32_t)iters;
    cfg->warmup = (uint32_t)warmup;

    uint32_t req_hz = (uint32_t)cpu_mhz * 1000000u;
    (void)vsf_test_perf_init(&cfg->perf, req_hz);
    uint32_t eff_hz = vsf_test_perf_cpu_hz(&cfg->perf);
    cfg->cpu_hz = (eff_hz > 0u) ? eff_hz : req_hz;
}

void vsf_test_crypto_fill_pattern(uint8_t *buf, size_t len, uint32_t seed)
{
    uint32_t x = (seed == 0u) ? 0xA5A55A5Au : seed;
    if (buf == NULL) {
        return;
    }
    for (size_t i = 0u; i < len; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        buf[i] = (uint8_t)((x >> 16) ^ (uint32_t)i);
    }
}

int vsf_test_crypto_det_entropy(void *data, unsigned char *output, size_t len)
{
    vsf_test_crypto_drbg_seed_t *rng = (vsf_test_crypto_drbg_seed_t *)data;
    uint32_t s = (rng != NULL) ? rng->state : 0x13579BDFu;
    if (s == 0u) {
        s = 0x13579BDFu;
    }

    for (size_t i = 0u; i < len; i++) {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        output[i] = (unsigned char)(s & 0xFFu);
    }

    if (rng != NULL) {
        rng->state = s;
    }
    return 0;
}

void vsf_test_crypto_emit_u64(vsf_test_ctx_t *ctx, const char *prefix,
                              const char *suffix, uint64_t val)
{
    char key[96];
    char val_buf[24];
    const char *pfx = ((prefix != NULL) && (prefix[0] != '\0')) ? prefix : "crypto";

    snprintf(key, sizeof(key), "%s_%s", pfx, suffix);
    __crypto_fmt_u64(val_buf, sizeof(val_buf), val);
    VSF_TEST_METRIC_CTX(ctx, key, "%s", val_buf);
}

void vsf_test_crypto_emit_bw(vsf_test_ctx_t *ctx, const char *prefix,
                             const vsf_test_perf_stats_t *st,
                             uint32_t cpu_hz, uint32_t bytes_per_iter)
{
    if ((st == NULL) || (st->count == 0u) || (bytes_per_iter == 0u)) {
        return;
    }

    uint64_t avg_cycles = st->sum_cycles / st->count;
    uint64_t cpb_x100 = __crypto_mul_div_u64(avg_cycles, 100ULL, (uint64_t)bytes_per_iter);
    uint64_t kb_per_sec = 0ULL;

    if ((avg_cycles > 0ULL) && (cpu_hz > 0u)) {
        uint64_t bytes_per_sec = __crypto_mul_div_u64((uint64_t)bytes_per_iter, (uint64_t)cpu_hz, avg_cycles);
        kb_per_sec = bytes_per_sec / 1024ULL;
    }

    vsf_test_crypto_emit_u64(ctx, prefix, "cycles_per_byte_x100", cpb_x100);
    vsf_test_crypto_emit_u64(ctx, prefix, "kb_per_sec", kb_per_sec);
}

void vsf_test_crypto_emit_ops(vsf_test_ctx_t *ctx, const char *prefix,
                              const vsf_test_perf_stats_t *st, uint32_t cpu_hz)
{
    if ((st == NULL) || (st->count == 0u)) {
        return;
    }

    uint64_t avg_cycles = st->sum_cycles / st->count;
    uint64_t ops_x100 = 0ULL;

    if ((avg_cycles > 0ULL) && (cpu_hz > 0u)) {
        ops_x100 = __crypto_mul_div_u64((uint64_t)cpu_hz, 100ULL, avg_cycles);
    }

    vsf_test_crypto_emit_u64(ctx, prefix, "ops_per_sec_x100", ops_x100);
}

#endif /* VSF_USE_TEST == ENABLED */
