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

#if (VSF_USE_TEST == ENABLED) && VSF_TEST_CRYPTO_HAS_MBEDTLS

#include "mbedtls/aes.h"
#include "mbedtls/ccm.h"
#include "mbedtls/gcm.h"

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_CRYPTO_AEAD_IV_LEN  12u
#define VSF_TEST_CRYPTO_AEAD_AAD_LEN 16u
#define VSF_TEST_CRYPTO_AEAD_TAG_LEN 16u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum crypto_cipher_kind_t {
    CRYPTO_CIPHER_AES128_CBC = 0,
    CRYPTO_CIPHER_AES128_GCM,
    CRYPTO_CIPHER_AES128_CCM,
    CRYPTO_CIPHER_AES256_GCM,
} crypto_cipher_kind_t;

typedef struct crypto_cipher_mode_t {
    const char *prefix;
    crypto_cipher_kind_t kind;
    uint32_t key_bits;
} crypto_cipher_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_crypto_cipher_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const crypto_cipher_mode_t __c_cipher_modes[4] = {
    { .prefix = "aes128_cbc_1k", .kind = CRYPTO_CIPHER_AES128_CBC, .key_bits = 128u },
    { .prefix = "aes128_gcm_1k", .kind = CRYPTO_CIPHER_AES128_GCM, .key_bits = 128u },
    { .prefix = "aes128_ccm_1k", .kind = CRYPTO_CIPHER_AES128_CCM, .key_bits = 128u },
    { .prefix = "aes256_gcm_1k", .kind = CRYPTO_CIPHER_AES256_GCM, .key_bits = 256u },
};

static uint8_t __s_pt_buf[VSF_TEST_CRYPTO_BUF_SIZE];
static uint8_t __s_ct_buf[VSF_TEST_CRYPTO_BUF_SIZE];
static uint8_t __s_dec_buf[VSF_TEST_CRYPTO_BUF_SIZE];
static vsf_test_perf_stats_t __s_enc_stats;
static vsf_test_perf_stats_t __s_dec_stats;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_crypto_cipher = {
    .name          = "crypto.perf.cipher",
    .tags          = "crypto,perf,cipher",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 4u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_crypto_cipher_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_crypto_cipher);

/*============================ IMPLEMENTATION ================================*/

static void __emit_enc_dec_metrics(vsf_test_ctx_t *ctx, const char *prefix, uint32_t cpu_hz)
{
    char enc_pfx[48];
    char dec_pfx[48];
    snprintf(enc_pfx, sizeof(enc_pfx), "%s_enc", prefix);
    snprintf(dec_pfx, sizeof(dec_pfx), "%s_dec", prefix);

    vsf_test_perf_stats_emit(ctx, enc_pfx, &__s_enc_stats, cpu_hz, 0u);
    vsf_test_crypto_emit_bw(ctx, enc_pfx, &__s_enc_stats, cpu_hz, (uint32_t)sizeof(__s_pt_buf));

    vsf_test_perf_stats_emit(ctx, dec_pfx, &__s_dec_stats, cpu_hz, 0u);
    vsf_test_crypto_emit_bw(ctx, dec_pfx, &__s_dec_stats, cpu_hz, (uint32_t)sizeof(__s_pt_buf));
}

static void __run_aes_cbc(vsf_test_ctx_t *ctx, const vsf_test_crypto_cfg_t *cfg,
                          vsf_test_perf_t *perf, const crypto_cipher_mode_t *mode)
{
    uint8_t key[32];
    uint8_t base_iv[16];
    uint8_t iv_enc[16];
    uint8_t iv_dec[16];

    vsf_test_crypto_fill_pattern(key, sizeof(key), 0x2468ACE0u);
    vsf_test_crypto_fill_pattern(base_iv, sizeof(base_iv), 0x13579BDFu);
    vsf_test_crypto_fill_pattern(__s_pt_buf, sizeof(__s_pt_buf), 0xCAFEBABEu);

    mbedtls_aes_context enc_ctx;
    mbedtls_aes_context dec_ctx;
    mbedtls_aes_init(&enc_ctx);
    mbedtls_aes_init(&dec_ctx);

    int ret = mbedtls_aes_setkey_enc(&enc_ctx, key, mode->key_bits);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);
    ret = mbedtls_aes_setkey_dec(&dec_ctx, key, mode->key_bits);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    vsf_test_perf_stats_reset(&__s_enc_stats);
    vsf_test_perf_stats_reset(&__s_dec_stats);

    uint32_t total = cfg->warmup + cfg->iters;
    for (uint32_t i = 0u; i < total; i++) {
        __s_pt_buf[0] = (uint8_t)(i & 0xFFu);
        memcpy(iv_enc, base_iv, sizeof(base_iv));
        memcpy(iv_dec, base_iv, sizeof(base_iv));

        uint64_t t0 = vsf_test_perf_cycles(perf);
        ret = mbedtls_aes_crypt_cbc(&enc_ctx, MBEDTLS_AES_ENCRYPT, sizeof(__s_pt_buf),
                                    iv_enc, __s_pt_buf, __s_ct_buf);
        uint64_t t1 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

        uint64_t t2 = vsf_test_perf_cycles(perf);
        ret = mbedtls_aes_crypt_cbc(&dec_ctx, MBEDTLS_AES_DECRYPT, sizeof(__s_ct_buf),
                                    iv_dec, __s_ct_buf, __s_dec_buf);
        uint64_t t3 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

        VSF_TEST_ASSERT_CTX(ctx, memcmp(__s_ct_buf, __s_pt_buf, sizeof(__s_pt_buf)) != 0);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, __s_dec_buf, __s_pt_buf, sizeof(__s_pt_buf));

        if (i >= cfg->warmup) {
            vsf_test_perf_stats_record(&__s_enc_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            vsf_test_perf_stats_record(&__s_dec_stats, vsf_test_perf_elapsed_cycles(t2, t3));
        }
    }

    mbedtls_aes_free(&enc_ctx);
    mbedtls_aes_free(&dec_ctx);

    __emit_enc_dec_metrics(ctx, mode->prefix, cfg->cpu_hz);
}

static void __run_aes_gcm(vsf_test_ctx_t *ctx, const vsf_test_crypto_cfg_t *cfg,
                          vsf_test_perf_t *perf, const crypto_cipher_mode_t *mode)
{
    uint8_t key[32];
    uint8_t iv[VSF_TEST_CRYPTO_AEAD_IV_LEN];
    uint8_t aad[VSF_TEST_CRYPTO_AEAD_AAD_LEN];
    uint8_t tag[VSF_TEST_CRYPTO_AEAD_TAG_LEN];

    vsf_test_crypto_fill_pattern(key, sizeof(key), 0x10203040u ^ mode->key_bits);
    vsf_test_crypto_fill_pattern(iv, sizeof(iv), 0x50607080u);
    vsf_test_crypto_fill_pattern(aad, sizeof(aad), 0x90A0B0C0u);
    vsf_test_crypto_fill_pattern(__s_pt_buf, sizeof(__s_pt_buf), 0xDEADBEEFu);

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    int ret = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, mode->key_bits);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    vsf_test_perf_stats_reset(&__s_enc_stats);
    vsf_test_perf_stats_reset(&__s_dec_stats);

    uint32_t total = cfg->warmup + cfg->iters;
    for (uint32_t i = 0u; i < total; i++) {
        __s_pt_buf[0] = (uint8_t)(i & 0xFFu);
        iv[0] = (uint8_t)(i & 0xFFu);

        uint64_t t0 = vsf_test_perf_cycles(perf);
        ret = mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, sizeof(__s_pt_buf),
                                        iv, sizeof(iv), aad, sizeof(aad),
                                        __s_pt_buf, __s_ct_buf, sizeof(tag), tag);
        uint64_t t1 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

        uint64_t t2 = vsf_test_perf_cycles(perf);
        ret = mbedtls_gcm_auth_decrypt(&gcm, sizeof(__s_ct_buf),
                                       iv, sizeof(iv), aad, sizeof(aad),
                                       tag, sizeof(tag), __s_ct_buf, __s_dec_buf);
        uint64_t t3 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

        VSF_TEST_ASSERT_CTX(ctx, memcmp(__s_ct_buf, __s_pt_buf, sizeof(__s_pt_buf)) != 0);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, __s_dec_buf, __s_pt_buf, sizeof(__s_pt_buf));

        if (i >= cfg->warmup) {
            vsf_test_perf_stats_record(&__s_enc_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            vsf_test_perf_stats_record(&__s_dec_stats, vsf_test_perf_elapsed_cycles(t2, t3));
        }
    }

    mbedtls_gcm_free(&gcm);

    __emit_enc_dec_metrics(ctx, mode->prefix, cfg->cpu_hz);
}

static void __run_aes_ccm(vsf_test_ctx_t *ctx, const vsf_test_crypto_cfg_t *cfg,
                          vsf_test_perf_t *perf, const crypto_cipher_mode_t *mode)
{
    uint8_t key[32];
    uint8_t iv[VSF_TEST_CRYPTO_AEAD_IV_LEN];
    uint8_t aad[VSF_TEST_CRYPTO_AEAD_AAD_LEN];
    uint8_t tag[VSF_TEST_CRYPTO_AEAD_TAG_LEN];

    vsf_test_crypto_fill_pattern(key, sizeof(key), 0x0F1E2D3Cu);
    vsf_test_crypto_fill_pattern(iv, sizeof(iv), 0x4B5A6978u);
    vsf_test_crypto_fill_pattern(aad, sizeof(aad), 0x8796A5B4u);
    vsf_test_crypto_fill_pattern(__s_pt_buf, sizeof(__s_pt_buf), 0xFEEDFACEu);

    mbedtls_ccm_context ccm;
    mbedtls_ccm_init(&ccm);
    int ret = mbedtls_ccm_setkey(&ccm, MBEDTLS_CIPHER_ID_AES, key, mode->key_bits);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    vsf_test_perf_stats_reset(&__s_enc_stats);
    vsf_test_perf_stats_reset(&__s_dec_stats);

    uint32_t total = cfg->warmup + cfg->iters;
    for (uint32_t i = 0u; i < total; i++) {
        __s_pt_buf[0] = (uint8_t)(i & 0xFFu);
        iv[0] = (uint8_t)(i & 0xFFu);

        uint64_t t0 = vsf_test_perf_cycles(perf);
        ret = mbedtls_ccm_encrypt_and_tag(&ccm, sizeof(__s_pt_buf),
                                          iv, sizeof(iv), aad, sizeof(aad),
                                          __s_pt_buf, __s_ct_buf, tag, sizeof(tag));
        uint64_t t1 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

        uint64_t t2 = vsf_test_perf_cycles(perf);
        ret = mbedtls_ccm_auth_decrypt(&ccm, sizeof(__s_ct_buf),
                                       iv, sizeof(iv), aad, sizeof(aad),
                                       __s_ct_buf, __s_dec_buf, tag, sizeof(tag));
        uint64_t t3 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

        VSF_TEST_ASSERT_CTX(ctx, memcmp(__s_ct_buf, __s_pt_buf, sizeof(__s_pt_buf)) != 0);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, __s_dec_buf, __s_pt_buf, sizeof(__s_pt_buf));

        if (i >= cfg->warmup) {
            vsf_test_perf_stats_record(&__s_enc_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            vsf_test_perf_stats_record(&__s_dec_stats, vsf_test_perf_elapsed_cycles(t2, t3));
        }
    }

    mbedtls_ccm_free(&ccm);

    __emit_enc_dec_metrics(ctx, mode->prefix, cfg->cpu_hz);
}

static void __vsf_test_crypto_cipher_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_cipher_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const crypto_cipher_mode_t *mode = &__c_cipher_modes[case_idx];
    vsf_test_crypto_cfg_t cfg;
    vsf_test_crypto_parse_cfg(ctx, &cfg, VSF_TEST_CRYPTO_DEFAULT_ITERS, VSF_TEST_CRYPTO_DEFAULT_WARMUP);

    switch (mode->kind) {
    case CRYPTO_CIPHER_AES128_CBC:
        __run_aes_cbc(ctx, &cfg, &cfg.perf, mode);
        break;
    case CRYPTO_CIPHER_AES128_GCM:
    case CRYPTO_CIPHER_AES256_GCM:
        __run_aes_gcm(ctx, &cfg, &cfg.perf, mode);
        break;
    case CRYPTO_CIPHER_AES128_CCM:
        __run_aes_ccm(ctx, &cfg, &cfg.perf, mode);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#endif /* (VSF_USE_TEST == ENABLED) && VSF_TEST_CRYPTO_HAS_MBEDTLS */
