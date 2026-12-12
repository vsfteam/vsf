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

#if VSF_TEST_CRYPTO_HAS_MBEDTLS
#include "mbedtls/md.h"
#include "mbedtls/sha256.h"
#endif

#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_CRYPTO_CRC32_POLY 0xEDB88320u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum crypto_hash_kind_t {
    CRYPTO_HASH_CRC32 = 0,
    CRYPTO_HASH_SHA256,
    CRYPTO_HASH_HMAC_SHA256,
} crypto_hash_kind_t;

typedef struct crypto_hash_mode_t {
    const char *prefix;
    crypto_hash_kind_t kind;
} crypto_hash_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_crypto_hash_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const crypto_hash_mode_t __c_hash_modes[3] = {
    { .prefix = "crc32_1k",       .kind = CRYPTO_HASH_CRC32       },
    { .prefix = "sha256_1k",      .kind = CRYPTO_HASH_SHA256      },
    { .prefix = "hmac_sha256_1k", .kind = CRYPTO_HASH_HMAC_SHA256 },
};

#if VSF_TEST_CRYPTO_HAS_MBEDTLS
/* NIST FIPS 180-4 SHA-256("abc") */
static const uint8_t __c_kat_sha256_abc[32] = {
    0xBAu, 0x78u, 0x16u, 0xBFu, 0x8Fu, 0x01u, 0xCFu, 0xEAu,
    0x41u, 0x41u, 0x40u, 0xDEu, 0x5Du, 0xAEu, 0x22u, 0x23u,
    0xB0u, 0x03u, 0x61u, 0xA3u, 0x96u, 0x17u, 0x7Au, 0x9Cu,
    0xB4u, 0x10u, 0xFFu, 0x61u, 0xF2u, 0x00u, 0x15u, 0xADu,
};

/* RFC 4231 Test Case 1: Key = 0x0b * 20, Data = "Hi There" */
static const uint8_t __c_kat_hmac_key[20] = {
    0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu,
    0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu, 0x0Bu,
};
static const uint8_t __c_kat_hmac_data[8] = {
    0x48u, 0x69u, 0x20u, 0x54u, 0x68u, 0x65u, 0x72u, 0x65u,
};
static const uint8_t __c_kat_hmac_sha256[32] = {
    0xB0u, 0x34u, 0x4Cu, 0x61u, 0xD8u, 0xDBu, 0x38u, 0x53u,
    0x5Cu, 0xA8u, 0xAFu, 0xCEu, 0xAFu, 0x0Bu, 0xF1u, 0x2Bu,
    0x88u, 0x1Du, 0xC2u, 0x00u, 0xC9u, 0x83u, 0x3Du, 0xA7u,
    0x26u, 0xE9u, 0x37u, 0x6Cu, 0x2Eu, 0x32u, 0xCFu, 0xF7u,
};
#endif

static uint32_t __s_crc32_table[256];
static bool __s_crc32_table_ready = false;
static uint8_t __s_hash_buf[VSF_TEST_CRYPTO_BUF_SIZE];
static vsf_test_perf_stats_t __s_hash_stats;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_crypto_hash = {
    .name          = "crypto.perf.hash",
    .tags          = "crypto,perf,hash",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_crypto_hash_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_crypto_hash);

/*============================ IMPLEMENTATION ================================*/

static void __crc32_init_table(void)
{
    if (__s_crc32_table_ready) {
        return;
    }
    for (uint32_t i = 0u; i < 256u; i++) {
        uint32_t c = i;
        for (uint32_t k = 0u; k < 8u; k++) {
            if ((c & 1u) != 0u) {
                c = VSF_TEST_CRYPTO_CRC32_POLY ^ (c >> 1);
            } else {
                c >>= 1;
            }
        }
        __s_crc32_table[i] = c;
    }
    __s_crc32_table_ready = true;
}

static uint32_t __crc32_ieee(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; i++) {
        crc = __s_crc32_table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

static void __run_crc32(vsf_test_ctx_t *ctx, const vsf_test_crypto_cfg_t *cfg,
                        vsf_test_perf_t *perf, const char *prefix)
{
    __crc32_init_table();

    /* Known-answer vector: IEEE CRC32("123456789") == 0xCBF43926 */
    static const uint8_t kat_in[9] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    uint32_t kat_crc = __crc32_ieee(kat_in, sizeof(kat_in));
    VSF_TEST_ASSERT_HEX_EQ_CTX(ctx, kat_crc, 0xCBF43926u);

    vsf_test_crypto_fill_pattern(__s_hash_buf, sizeof(__s_hash_buf), 0x11223344u);
    vsf_test_perf_stats_reset(&__s_hash_stats);

    volatile uint32_t sink = 0u;
    uint32_t total = cfg->warmup + cfg->iters;
    for (uint32_t i = 0u; i < total; i++) {
        __s_hash_buf[0] = (uint8_t)(i & 0xFFu);

        uint64_t t0 = vsf_test_perf_cycles(perf);
        uint32_t crc = __crc32_ieee(__s_hash_buf, sizeof(__s_hash_buf));
        uint64_t t1 = vsf_test_perf_cycles(perf);

        sink ^= crc;
        if (i >= cfg->warmup) {
            vsf_test_perf_stats_record(&__s_hash_stats, vsf_test_perf_elapsed_cycles(t0, t1));
        }
    }
    (void)sink;

    vsf_test_perf_stats_emit(ctx, prefix, &__s_hash_stats, cfg->cpu_hz, 0u);
    vsf_test_crypto_emit_bw(ctx, prefix, &__s_hash_stats, cfg->cpu_hz, (uint32_t)sizeof(__s_hash_buf));
}

#if VSF_TEST_CRYPTO_HAS_MBEDTLS
static void __run_sha256(vsf_test_ctx_t *ctx, const vsf_test_crypto_cfg_t *cfg,
                         vsf_test_perf_t *perf, const char *prefix)
{
    static const uint8_t kat_abc[3] = { 'a', 'b', 'c' };
    uint8_t digest[32];
    int ret = mbedtls_sha256_ret(kat_abc, sizeof(kat_abc), digest, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, digest, __c_kat_sha256_abc, sizeof(digest));

    vsf_test_crypto_fill_pattern(__s_hash_buf, sizeof(__s_hash_buf), 0x55667788u);
    vsf_test_perf_stats_reset(&__s_hash_stats);

    volatile uint8_t sink = 0u;
    uint32_t total = cfg->warmup + cfg->iters;
    for (uint32_t i = 0u; i < total; i++) {
        __s_hash_buf[0] = (uint8_t)(i & 0xFFu);

        uint64_t t0 = vsf_test_perf_cycles(perf);
        ret = mbedtls_sha256_ret(__s_hash_buf, sizeof(__s_hash_buf), digest, 0);
        uint64_t t1 = vsf_test_perf_cycles(perf);

        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);
        sink ^= digest[0];
        if (i >= cfg->warmup) {
            vsf_test_perf_stats_record(&__s_hash_stats, vsf_test_perf_elapsed_cycles(t0, t1));
        }
    }
    (void)sink;

    vsf_test_perf_stats_emit(ctx, prefix, &__s_hash_stats, cfg->cpu_hz, 0u);
    vsf_test_crypto_emit_bw(ctx, prefix, &__s_hash_stats, cfg->cpu_hz, (uint32_t)sizeof(__s_hash_buf));
}

static void __run_hmac_sha256(vsf_test_ctx_t *ctx, const vsf_test_crypto_cfg_t *cfg,
                              vsf_test_perf_t *perf, const char *prefix)
{
    const mbedtls_md_info_t *md_info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    VSF_TEST_ASSERT_CTX(ctx, md_info != NULL);

    uint8_t mac[32];
    int ret = mbedtls_md_hmac(md_info, __c_kat_hmac_key, sizeof(__c_kat_hmac_key),
                              __c_kat_hmac_data, sizeof(__c_kat_hmac_data), mac);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, mac, __c_kat_hmac_sha256, sizeof(mac));

    uint8_t bench_key[32];
    vsf_test_crypto_fill_pattern(bench_key, sizeof(bench_key), 0x99AABBCCu);
    vsf_test_crypto_fill_pattern(__s_hash_buf, sizeof(__s_hash_buf), 0xDDEEFF00u);

    mbedtls_md_context_t md_ctx;
    mbedtls_md_init(&md_ctx);
    ret = mbedtls_md_setup(&md_ctx, md_info, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);
    ret = mbedtls_md_hmac_starts(&md_ctx, bench_key, sizeof(bench_key));
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    vsf_test_perf_stats_reset(&__s_hash_stats);

    volatile uint8_t sink = 0u;
    uint32_t total = cfg->warmup + cfg->iters;
    for (uint32_t i = 0u; i < total; i++) {
        __s_hash_buf[0] = (uint8_t)(i & 0xFFu);

        uint64_t t0 = vsf_test_perf_cycles(perf);
        ret = mbedtls_md_hmac_reset(&md_ctx);
        if (ret == 0) {
            ret = mbedtls_md_hmac_update(&md_ctx, __s_hash_buf, sizeof(__s_hash_buf));
        }
        if (ret == 0) {
            ret = mbedtls_md_hmac_finish(&md_ctx, mac);
        }
        uint64_t t1 = vsf_test_perf_cycles(perf);

        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);
        sink ^= mac[0];
        if (i >= cfg->warmup) {
            vsf_test_perf_stats_record(&__s_hash_stats, vsf_test_perf_elapsed_cycles(t0, t1));
        }
    }
    (void)sink;

    mbedtls_md_free(&md_ctx);

    vsf_test_perf_stats_emit(ctx, prefix, &__s_hash_stats, cfg->cpu_hz, 0u);
    vsf_test_crypto_emit_bw(ctx, prefix, &__s_hash_stats, cfg->cpu_hz, (uint32_t)sizeof(__s_hash_buf));
}
#endif

static void __vsf_test_crypto_hash_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_hash_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const crypto_hash_mode_t *mode = &__c_hash_modes[case_idx];
    vsf_test_crypto_cfg_t cfg;
    vsf_test_crypto_parse_cfg(ctx, &cfg, VSF_TEST_CRYPTO_DEFAULT_ITERS, VSF_TEST_CRYPTO_DEFAULT_WARMUP);

    switch (mode->kind) {
    case CRYPTO_HASH_CRC32:
        __run_crc32(ctx, &cfg, &cfg.perf, mode->prefix);
        break;
    case CRYPTO_HASH_SHA256:
#if VSF_TEST_CRYPTO_HAS_MBEDTLS
        __run_sha256(ctx, &cfg, &cfg.perf, mode->prefix);
#else
        VSF_TEST_SKIP_CTX(ctx, "no_mbedtls");
#endif
        break;
    case CRYPTO_HASH_HMAC_SHA256:
#if VSF_TEST_CRYPTO_HAS_MBEDTLS
        __run_hmac_sha256(ctx, &cfg, &cfg.perf, mode->prefix);
#else
        VSF_TEST_SKIP_CTX(ctx, "no_mbedtls");
#endif
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#endif /* VSF_USE_TEST == ENABLED */
