#ifndef __MOCK_MBEDTLS_ECDH_H__
#define __MOCK_MBEDTLS_ECDH_H__

#include <stddef.h>

typedef int mbedtls_ecp_group_id;
#define MBEDTLS_ECP_DP_SECP192R1 1
#define MBEDTLS_ECP_DP_SECP256R1 2
#define MBEDTLS_ECP_DP_SECP384R1 3

typedef struct mbedtls_ecp_group { int id; } mbedtls_ecp_group;
typedef struct mbedtls_mpi { int v; } mbedtls_mpi;
typedef struct mbedtls_ecp_point { int v; } mbedtls_ecp_point;

static inline void mbedtls_ecp_point_init(mbedtls_ecp_point *pt) { (void)pt; }
static inline void mbedtls_ecp_point_free(mbedtls_ecp_point *pt) { (void)pt; }
static inline void mbedtls_mpi_init(mbedtls_mpi *x) { (void)x; }
static inline void mbedtls_mpi_free(mbedtls_mpi *x) { (void)x; }
static inline void mbedtls_ecp_group_free(mbedtls_ecp_group *grp) { (void)grp; }
static inline int mbedtls_ecp_group_load(mbedtls_ecp_group *grp, mbedtls_ecp_group_id id)
{
    grp->id = id;
    return 0;
}
static inline int mbedtls_ecdh_gen_public(mbedtls_ecp_group *grp, mbedtls_mpi *d, mbedtls_ecp_point *Q,
                                          int (*f_rng)(void *, unsigned char *, size_t), void *p_rng)
{
    (void)grp; (void)d; (void)Q; (void)f_rng; (void)p_rng;
    return 0;
}
static inline int mbedtls_ecp_point_read_binary(const mbedtls_ecp_group *grp, mbedtls_ecp_point *pt,
                                                const unsigned char *buf, size_t ilen)
{
    (void)grp; (void)pt; (void)buf; (void)ilen;
    return 0;
}
static inline int mbedtls_ecdh_compute_shared(mbedtls_ecp_group *grp, mbedtls_mpi *z, const mbedtls_ecp_point *Q,
                                              const mbedtls_mpi *d, int (*f_rng)(void *, unsigned char *, size_t),
                                              void *p_rng)
{
    (void)grp; (void)z; (void)Q; (void)d; (void)f_rng; (void)p_rng;
    return 0;
}
static inline size_t mbedtls_mpi_size(const mbedtls_mpi *x) { (void)x; return 32; }
static inline int mbedtls_mpi_write_binary(const mbedtls_mpi *x, unsigned char *buf, size_t buflen)
{
    (void)x; (void)buf; (void)buflen;
    return 0;
}

#endif
