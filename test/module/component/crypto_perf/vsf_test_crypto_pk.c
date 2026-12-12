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

#include "mbedtls/ctr_drbg.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/md.h"
#include "mbedtls/rsa.h"

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum crypto_pk_kind_t {
    CRYPTO_PK_ECDSA_P256 = 0,
    CRYPTO_PK_RSA2048_VERIFY,
} crypto_pk_kind_t;

typedef struct crypto_pk_mode_t {
    const char *prefix;
    crypto_pk_kind_t kind;
} crypto_pk_mode_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_crypto_pk_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const crypto_pk_mode_t __c_pk_modes[2] = {
    { .prefix = "ecdsa_p256",     .kind = CRYPTO_PK_ECDSA_P256     },
    { .prefix = "rsa2048_verify", .kind = CRYPTO_PK_RSA2048_VERIFY },
};

/* Deterministic 2048-bit RSA modulus (derived from Mbed TLS RSA test vector primes) with e=65537 */
static const uint8_t __c_rsa2048_n[256] = {
    0xB3u, 0x8Au, 0xC6u, 0x5Cu, 0x81u, 0x41u, 0xF7u, 0xF5u, 0xC9u, 0x6Eu, 0x14u, 0x47u, 0x0Eu, 0x85u, 0x19u, 0x36u,
    0xA6u, 0x7Bu, 0xF9u, 0x4Cu, 0xC6u, 0x82u, 0x1Au, 0x39u, 0xACu, 0x12u, 0xC0u, 0x5Fu, 0x7Cu, 0x0Bu, 0x06u, 0xD9u,
    0xE6u, 0xDDu, 0xBAu, 0x22u, 0x24u, 0x70u, 0x3Bu, 0x02u, 0xE2u, 0x5Fu, 0x31u, 0x45u, 0x2Fu, 0x9Cu, 0x4Au, 0x84u,
    0x17u, 0xB6u, 0x26u, 0x75u, 0xFDu, 0xC6u, 0xDFu, 0x46u, 0xB9u, 0x48u, 0x13u, 0xBCu, 0x7Bu, 0x97u, 0x69u, 0xA8u,
    0x92u, 0xC4u, 0x82u, 0xB8u, 0x30u, 0xBFu, 0xE0u, 0xADu, 0x42u, 0xE4u, 0x66u, 0x68u, 0xACu, 0xE6u, 0x89u, 0x03u,
    0x61u, 0x7Fu, 0xAFu, 0x66u, 0x81u, 0xF4u, 0xBAu, 0xBFu, 0x1Cu, 0xC8u, 0xE4u, 0xB0u, 0x42u, 0x0Du, 0x3Cu, 0x7Fu,
    0x61u, 0xDCu, 0x45u, 0x43u, 0x4Cu, 0x6Bu, 0x54u, 0xE2u, 0xC3u, 0xEEu, 0x0Fu, 0xC0u, 0x79u, 0x08u, 0x50u, 0x9Du,
    0x79u, 0xC9u, 0x82u, 0x6Eu, 0x67u, 0x3Bu, 0xF8u, 0x36u, 0x32u, 0x55u, 0xADu, 0xB0u, 0xADu, 0xD2u, 0x40u, 0x10u,
    0x39u, 0xA7u, 0xBCu, 0xD1u, 0xB4u, 0xECu, 0xF0u, 0xFBu, 0xE6u, 0xECu, 0x83u, 0x69u, 0xD2u, 0xDAu, 0x48u, 0x6Eu,
    0xECu, 0x59u, 0x55u, 0x9Du, 0xD1u, 0xD5u, 0x4Cu, 0x9Bu, 0x24u, 0x19u, 0x09u, 0x65u, 0xEAu, 0xFBu, 0xDAu, 0xB2u,
    0x03u, 0xB3u, 0x52u, 0x55u, 0x76u, 0x52u, 0x61u, 0xCDu, 0x09u, 0x09u, 0xACu, 0xF9u, 0x3Cu, 0x3Bu, 0x8Bu, 0x84u,
    0x28u, 0xCBu, 0xB4u, 0x48u, 0xDEu, 0x47u, 0x15u, 0xD1u, 0xB8u, 0x13u, 0xD0u, 0xC9u, 0x48u, 0x29u, 0xC2u, 0x29u,
    0x54u, 0x3Du, 0x39u, 0x1Cu, 0xE0u, 0xADu, 0xABu, 0x53u, 0x51u, 0xF9u, 0x7Au, 0x38u, 0x10u, 0xC1u, 0xF7u, 0x3Du,
    0x7Bu, 0x14u, 0x58u, 0xB9u, 0x7Du, 0xAEu, 0xD4u, 0x20u, 0x9Cu, 0x50u, 0xE1u, 0x6Du, 0x06u, 0x4Du, 0x2Du, 0x5Bu,
    0xFDu, 0xA8u, 0xC2u, 0x38u, 0x93u, 0xD7u, 0x55u, 0x22u, 0x27u, 0x93u, 0x14u, 0x6Du, 0x0Au, 0x78u, 0xC3u, 0xD6u,
    0x4Fu, 0x35u, 0x54u, 0x91u, 0x41u, 0x48u, 0x6Cu, 0x3Bu, 0x09u, 0x61u, 0xA7u, 0xB4u, 0xC1u, 0xA2u, 0x03u, 0x4Fu,
};

static const uint8_t __c_rsa2048_e[3] = { 0x01u, 0x00u, 0x01u };

/* SHA-256("VSF crypto perf RSA-2048 test vector") */
static const uint8_t __c_rsa2048_hash[32] = {
    0x63u, 0xDEu, 0xE0u, 0xCEu, 0x9Cu, 0x00u, 0x0Au, 0x54u,
    0xC7u, 0x49u, 0xE5u, 0x8Au, 0xFEu, 0xA5u, 0x62u, 0xF0u,
    0xE6u, 0x7Du, 0x64u, 0x26u, 0x33u, 0x94u, 0x77u, 0xE4u,
    0x52u, 0xD3u, 0x3Cu, 0x2Au, 0x07u, 0xA3u, 0x98u, 0x0Du,
};

/* PKCS#1 v1.5 SHA-256 signature over __c_rsa2048_hash */
static const uint8_t __c_rsa2048_sig[256] = {
    0x93u, 0x74u, 0x9Bu, 0xF0u, 0xD3u, 0x56u, 0x02u, 0xACu, 0xC0u, 0x73u, 0x47u, 0x57u, 0x6Au, 0x23u, 0x60u, 0x24u,
    0xE3u, 0x43u, 0x85u, 0x45u, 0x03u, 0x54u, 0x94u, 0xDCu, 0xD1u, 0xE0u, 0x13u, 0x1Au, 0xC4u, 0xBEu, 0x8Du, 0x03u,
    0x02u, 0xEDu, 0x11u, 0x7Cu, 0x66u, 0x6Du, 0x56u, 0x8Bu, 0x82u, 0x17u, 0x5Du, 0x90u, 0x3Cu, 0x9Fu, 0x2Cu, 0x2Cu,
    0xB4u, 0xA5u, 0x8Au, 0xCDu, 0x3Cu, 0xFDu, 0xD3u, 0xFCu, 0x30u, 0x5Fu, 0xFEu, 0xAFu, 0x60u, 0xF7u, 0xF3u, 0xCCu,
    0x6Du, 0x8Fu, 0x95u, 0xBCu, 0xD4u, 0x33u, 0x68u, 0xA7u, 0x9Fu, 0xACu, 0x74u, 0xA9u, 0x1Du, 0xC6u, 0x14u, 0x7Au,
    0xADu, 0x41u, 0x80u, 0xE8u, 0x9Bu, 0xD5u, 0x6Eu, 0xB9u, 0x8Bu, 0xF9u, 0xA1u, 0x42u, 0x9Cu, 0x48u, 0xE0u, 0x75u,
    0xB0u, 0xA1u, 0x67u, 0x20u, 0x7Eu, 0x93u, 0x95u, 0xCCu, 0x13u, 0x41u, 0x75u, 0xA2u, 0x70u, 0xA2u, 0x72u, 0x58u,
    0x6Bu, 0xB6u, 0x79u, 0x3Eu, 0x8Bu, 0x87u, 0x9Bu, 0xB1u, 0x6Du, 0xE9u, 0x00u, 0xDAu, 0x92u, 0x88u, 0xD4u, 0x5Fu,
    0x3Fu, 0x84u, 0x51u, 0x12u, 0x8Bu, 0x0Du, 0x8Cu, 0xFAu, 0x90u, 0x23u, 0xCCu, 0xD5u, 0x8Cu, 0x10u, 0x31u, 0x17u,
    0xDBu, 0xD8u, 0x4Du, 0xF9u, 0x77u, 0x2Eu, 0xB8u, 0x1Fu, 0x6Du, 0xCAu, 0xDBu, 0xCBu, 0x57u, 0xE2u, 0xDAu, 0xABu,
    0x80u, 0x07u, 0x16u, 0xB1u, 0xEDu, 0x9Eu, 0xF2u, 0x90u, 0x6Du, 0xCAu, 0x7Du, 0xA0u, 0x4Eu, 0xA0u, 0xA3u, 0xF3u,
    0xCEu, 0x1Au, 0x6Fu, 0x8Du, 0x0Au, 0xCEu, 0x3Fu, 0xE9u, 0xA9u, 0x56u, 0x41u, 0xFAu, 0x94u, 0x8Bu, 0x58u, 0xF6u,
    0xD0u, 0x18u, 0xDCu, 0xECu, 0xF9u, 0x55u, 0xBFu, 0x07u, 0xA8u, 0x34u, 0x3Bu, 0xADu, 0x63u, 0xE7u, 0x0Au, 0xACu,
    0x59u, 0xF6u, 0x7Bu, 0x47u, 0xB3u, 0x14u, 0x58u, 0x62u, 0x05u, 0xC4u, 0xBAu, 0xF8u, 0x2Cu, 0x8Bu, 0x07u, 0x37u,
    0xECu, 0x6Eu, 0x90u, 0xE8u, 0xB8u, 0xFAu, 0x30u, 0x83u, 0x31u, 0xC4u, 0xD3u, 0x8Du, 0x63u, 0xE6u, 0xEFu, 0xFEu,
    0x3Eu, 0x8Du, 0xEFu, 0xD5u, 0xF8u, 0x43u, 0xFBu, 0x29u, 0x81u, 0x52u, 0x40u, 0xB1u, 0xFBu, 0xFBu, 0x64u, 0xABu,
};

static vsf_test_perf_stats_t __s_sign_stats;
static vsf_test_perf_stats_t __s_verify_stats;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_crypto_pk = {
    .name          = "crypto.perf.pk",
    .tags          = "crypto,perf,pk",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_crypto_pk_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_crypto_pk);

/*============================ IMPLEMENTATION ================================*/

static void __run_ecdsa_p256(vsf_test_ctx_t *ctx, const vsf_test_crypto_cfg_t *cfg, vsf_test_perf_t *perf)
{
    static const unsigned char pers[] = "vsf_crypto_perf_ecdsa";
    vsf_test_crypto_drbg_seed_t seed = { .state = 0x20261212u };
    mbedtls_ctr_drbg_context drbg;
    mbedtls_ecdsa_context ecdsa;

    mbedtls_ctr_drbg_init(&drbg);
    mbedtls_ecdsa_init(&ecdsa);

    int ret = mbedtls_ctr_drbg_seed(&drbg, vsf_test_crypto_det_entropy, &seed,
                                    pers, sizeof(pers) - 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    ret = mbedtls_ecdsa_genkey(&ecdsa, MBEDTLS_ECP_DP_SECP256R1,
                               mbedtls_ctr_drbg_random, &drbg);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    uint8_t hash[32];
    uint8_t sig[MBEDTLS_ECDSA_MAX_LEN];
    size_t sig_len = 0u;
    vsf_test_crypto_fill_pattern(hash, sizeof(hash), 0x31415926u);

    vsf_test_perf_stats_reset(&__s_sign_stats);
    vsf_test_perf_stats_reset(&__s_verify_stats);

    uint32_t total = cfg->warmup + cfg->iters;
    for (uint32_t i = 0u; i < total; i++) {
        hash[0] = (uint8_t)(i & 0xFFu);
        sig_len = 0u;

        uint64_t t0 = vsf_test_perf_cycles(perf);
        ret = mbedtls_ecdsa_write_signature(&ecdsa, MBEDTLS_MD_SHA256, hash, sizeof(hash),
                                            sig, &sig_len, mbedtls_ctr_drbg_random, &drbg);
        uint64_t t1 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);
        VSF_TEST_ASSERT_RANGE_CTX(ctx, (int64_t)sig_len, 64, (int64_t)sizeof(sig));

        uint64_t t2 = vsf_test_perf_cycles(perf);
        ret = mbedtls_ecdsa_read_signature(&ecdsa, hash, sizeof(hash), sig, sig_len);
        uint64_t t3 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

        if (i >= cfg->warmup) {
            vsf_test_perf_stats_record(&__s_sign_stats, vsf_test_perf_elapsed_cycles(t0, t1));
            vsf_test_perf_stats_record(&__s_verify_stats, vsf_test_perf_elapsed_cycles(t2, t3));
        }
    }

    /* Negative verification check: tampered signature must fail */
    sig[sig_len - 1u] ^= 0x01u;
    ret = mbedtls_ecdsa_read_signature(&ecdsa, hash, sizeof(hash), sig, sig_len);
    VSF_TEST_ASSERT_NE_CTX(ctx, ret, 0);

    mbedtls_ecdsa_free(&ecdsa);
    mbedtls_ctr_drbg_free(&drbg);

    vsf_test_perf_stats_emit(ctx, "ecdsa_p256_sign", &__s_sign_stats, cfg->cpu_hz, 0u);
    vsf_test_crypto_emit_ops(ctx, "ecdsa_p256_sign", &__s_sign_stats, cfg->cpu_hz);

    vsf_test_perf_stats_emit(ctx, "ecdsa_p256_verify", &__s_verify_stats, cfg->cpu_hz, 0u);
    vsf_test_crypto_emit_ops(ctx, "ecdsa_p256_verify", &__s_verify_stats, cfg->cpu_hz);
}

static void __run_rsa2048_verify(vsf_test_ctx_t *ctx, const vsf_test_crypto_cfg_t *cfg, vsf_test_perf_t *perf)
{
    mbedtls_rsa_context rsa;
    mbedtls_rsa_init(&rsa, MBEDTLS_RSA_PKCS_V15, 0);

    int ret = mbedtls_rsa_import_raw(&rsa,
                                     __c_rsa2048_n, sizeof(__c_rsa2048_n),
                                     NULL, 0u, NULL, 0u, NULL, 0u,
                                     __c_rsa2048_e, sizeof(__c_rsa2048_e));
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    ret = mbedtls_rsa_complete(&rsa);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    ret = mbedtls_rsa_check_pubkey(&rsa);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

    vsf_test_perf_stats_reset(&__s_verify_stats);

    uint32_t total = cfg->warmup + cfg->iters;
    for (uint32_t i = 0u; i < total; i++) {
        uint64_t t0 = vsf_test_perf_cycles(perf);
        ret = mbedtls_rsa_pkcs1_verify(&rsa, NULL, NULL, MBEDTLS_RSA_PUBLIC,
                                       MBEDTLS_MD_SHA256, (unsigned int)sizeof(__c_rsa2048_hash),
                                       __c_rsa2048_hash, __c_rsa2048_sig);
        uint64_t t1 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ret, 0);

        if (i >= cfg->warmup) {
            vsf_test_perf_stats_record(&__s_verify_stats, vsf_test_perf_elapsed_cycles(t0, t1));
        }
    }

    /* Negative verification check: tampered signature must fail */
    uint8_t bad_sig[sizeof(__c_rsa2048_sig)];
    memcpy(bad_sig, __c_rsa2048_sig, sizeof(bad_sig));
    bad_sig[sizeof(bad_sig) - 1u] ^= 0x01u;
    ret = mbedtls_rsa_pkcs1_verify(&rsa, NULL, NULL, MBEDTLS_RSA_PUBLIC,
                                   MBEDTLS_MD_SHA256, (unsigned int)sizeof(__c_rsa2048_hash),
                                   __c_rsa2048_hash, bad_sig);
    VSF_TEST_ASSERT_NE_CTX(ctx, ret, 0);

    mbedtls_rsa_free(&rsa);

    vsf_test_perf_stats_emit(ctx, "rsa2048_verify", &__s_verify_stats, cfg->cpu_hz, 0u);
    vsf_test_crypto_emit_ops(ctx, "rsa2048_verify", &__s_verify_stats, cfg->cpu_hz);
}

static void __vsf_test_crypto_pk_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= (uint16_t)dimof(__c_pk_modes)) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    const crypto_pk_mode_t *mode = &__c_pk_modes[case_idx];
    vsf_test_crypto_cfg_t cfg;
    vsf_test_crypto_parse_cfg(ctx, &cfg, VSF_TEST_CRYPTO_PK_DEFAULT_ITERS, VSF_TEST_CRYPTO_PK_DEFAULT_WARMUP);

    switch (mode->kind) {
    case CRYPTO_PK_ECDSA_P256:
        __run_ecdsa_p256(ctx, &cfg, &cfg.perf);
        break;
    case CRYPTO_PK_RSA2048_VERIFY:
        __run_rsa2048_verify(ctx, &cfg, &cfg.perf);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#endif /* (VSF_USE_TEST == ENABLED) && VSF_TEST_CRYPTO_HAS_MBEDTLS */
