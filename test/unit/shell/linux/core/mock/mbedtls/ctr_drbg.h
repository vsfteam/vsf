#ifndef __MOCK_MBEDTLS_CTR_DRBG_H__
#define __MOCK_MBEDTLS_CTR_DRBG_H__

#include <stddef.h>

typedef struct mbedtls_ctr_drbg_context {
    int dummy;
} mbedtls_ctr_drbg_context;

static inline void mbedtls_ctr_drbg_init(mbedtls_ctr_drbg_context *ctx) { (void)ctx; }
static inline int mbedtls_ctr_drbg_seed(mbedtls_ctr_drbg_context *ctx,
                                        int (*f_entropy)(void *, unsigned char *, size_t),
                                        void *p_entropy,
                                        const unsigned char *custom,
                                        size_t len)
{
    (void)ctx;
    (void)f_entropy;
    (void)p_entropy;
    (void)custom;
    (void)len;
    return 0;
}
static inline int mbedtls_ctr_drbg_random(void *p_rng, unsigned char *output, size_t output_len)
{
    (void)p_rng;
    (void)output;
    (void)output_len;
    return 0;
}

#endif
