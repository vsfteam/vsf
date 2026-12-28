#ifndef __MOCK_MBEDTLS_ENTROPY_H__
#define __MOCK_MBEDTLS_ENTROPY_H__

typedef struct mbedtls_entropy_context {
    int dummy;
} mbedtls_entropy_context;

static inline void mbedtls_entropy_init(mbedtls_entropy_context *ctx) { (void)ctx; }
static inline int mbedtls_entropy_func(void *data, unsigned char *output, size_t len)
{
    (void)data;
    if (output != NULL) {
        for (size_t i = 0; i < len; i++) {
            output[i] = (unsigned char)i;
        }
    }
    return 0;
}

#endif
