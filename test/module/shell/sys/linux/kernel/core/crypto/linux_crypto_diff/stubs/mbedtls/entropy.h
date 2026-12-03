#ifndef __STUB_MBEDTLS_ENTROPY_H__
#define __STUB_MBEDTLS_ENTROPY_H__

#include <stddef.h>

typedef struct {
    int dummy;
} mbedtls_entropy_context;

static inline void mbedtls_entropy_init(mbedtls_entropy_context *ctx) { ctx->dummy = 0; }
static inline int mbedtls_entropy_func(void *data, unsigned char *output, size_t len) { (void)data; (void)output; (void)len; return 0; }

#endif
