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

#ifndef __VSF_TEST_CRYPTO_COMMON_H__
#define __VSF_TEST_CRYPTO_COMMON_H__

/*============================ INCLUDES ======================================*/

#if !defined(VSF_TEST_CFG_STANDALONE) || (VSF_TEST_CFG_STANDALONE != 1)
#include "vsf.h"
#endif

#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

#include "component/test/vsf_test/vsf_test_perf.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_CRYPTO_BUF_SIZE
#define VSF_TEST_CRYPTO_BUF_SIZE 1024u
#endif

#ifndef VSF_TEST_CRYPTO_DEFAULT_ITERS
#define VSF_TEST_CRYPTO_DEFAULT_ITERS 100u
#endif

#ifndef VSF_TEST_CRYPTO_DEFAULT_WARMUP
#define VSF_TEST_CRYPTO_DEFAULT_WARMUP 5u
#endif

#ifndef VSF_TEST_CRYPTO_PK_DEFAULT_ITERS
#define VSF_TEST_CRYPTO_PK_DEFAULT_ITERS 5u
#endif

#ifndef VSF_TEST_CRYPTO_PK_DEFAULT_WARMUP
#define VSF_TEST_CRYPTO_PK_DEFAULT_WARMUP 1u
#endif

#ifndef VSF_TEST_CRYPTO_DEFAULT_CPU_MHZ
#define VSF_TEST_CRYPTO_DEFAULT_CPU_MHZ 0u
#endif

#ifndef VSF_TEST_CRYPTO_HAS_MBEDTLS
#define VSF_TEST_CRYPTO_HAS_MBEDTLS 0
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_crypto_cfg_t {
    uint32_t iters;
    uint32_t warmup;
    uint32_t cpu_hz;
    vsf_test_perf_t perf;
} vsf_test_crypto_cfg_t;

typedef struct vsf_test_crypto_drbg_seed_t {
    uint32_t state;
} vsf_test_crypto_drbg_seed_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_crypto_hash;

#if VSF_TEST_CRYPTO_HAS_MBEDTLS
extern const vsf_test_suite_t vsf_test_crypto_cipher;
extern const vsf_test_suite_t vsf_test_crypto_pk;
#endif

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_crypto_parse_cfg(vsf_test_ctx_t *ctx, vsf_test_crypto_cfg_t *cfg,
                                      uint32_t def_iters, uint32_t def_warmup);
extern void vsf_test_crypto_fill_pattern(uint8_t *buf, size_t len, uint32_t seed);
extern int vsf_test_crypto_det_entropy(void *data, unsigned char *output, size_t len);
extern void vsf_test_crypto_emit_u64(vsf_test_ctx_t *ctx, const char *prefix,
                                     const char *suffix, uint64_t val);
extern void vsf_test_crypto_emit_bw(vsf_test_ctx_t *ctx, const char *prefix,
                                    const vsf_test_perf_stats_t *st,
                                    uint32_t cpu_hz, uint32_t bytes_per_iter);
extern void vsf_test_crypto_emit_ops(vsf_test_ctx_t *ctx, const char *prefix,
                                     const vsf_test_perf_stats_t *st, uint32_t cpu_hz);

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED */
#endif /* __VSF_TEST_CRYPTO_COMMON_H__ */
