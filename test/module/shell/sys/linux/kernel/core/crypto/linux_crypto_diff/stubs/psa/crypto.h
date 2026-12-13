#ifndef __STUB_PSA_CRYPTO_H__
#define __STUB_PSA_CRYPTO_H__

#include <stdint.h>
#include <stddef.h>

typedef int32_t psa_status_t;
typedef uint32_t psa_algorithm_t;
typedef uint32_t psa_key_id_t;
typedef uint32_t psa_key_usage_t;
typedef uint16_t psa_key_type_t;

#define PSA_SUCCESS                             ((psa_status_t)0)
#define PSA_ALG_SHA_224                         ((psa_algorithm_t)0x02000008U)
#define PSA_ALG_SHA_256                         ((psa_algorithm_t)0x02000009U)
#define PSA_ALG_VENDOR_FLAG                     ((psa_algorithm_t)0x80000000U)
#define PSA_ALG_ECDH                            ((psa_algorithm_t)0x09020000U)
#define PSA_ALG_RSA_PKCS1V15_CRYPT              ((psa_algorithm_t)0x07000200U)
#define PSA_ALG_HMAC(alg)                       ((psa_algorithm_t)(0x03800000U | ((alg) & 0xFFU)))
#define PSA_ALG_RSA_PKCS1V15_SIGN(alg)          ((psa_algorithm_t)(0x06000200U | ((alg) & 0xFFU)))
#define PSA_ALG_IS_HASH(alg)                    (((alg) & 0x7F000000U) == 0x02000000U)
#define PSA_ALG_IS_HMAC(alg)                    (((alg) & 0x7F800000U) == 0x03800000U)
#define PSA_ALG_IS_RSA_PKCS1V15_SIGN(alg)       (((alg) & 0x7FFFFF00U) == 0x06000200U)

#define PSA_KEY_USAGE_SIGN_MESSAGE              ((psa_key_usage_t)0x00000400U)
#define PSA_KEY_USAGE_ENCRYPT                   ((psa_key_usage_t)0x00000100U)
#define PSA_KEY_TYPE_HMAC                       ((psa_key_type_t)0x1100U)
#define PSA_KEY_TYPE_RSA_PUBLIC_KEY             ((psa_key_type_t)0x4001U)

typedef struct {
    unsigned int id;
} psa_hash_operation_t;

typedef struct {
    unsigned int id;
} psa_mac_operation_t;

typedef struct {
    psa_key_usage_t usage;
    psa_algorithm_t alg;
    psa_key_type_t type;
} psa_key_attributes_t;

static inline psa_status_t psa_crypto_init(void) { return PSA_SUCCESS; }
static inline psa_status_t psa_destroy_key(psa_key_id_t key) { (void)key; return PSA_SUCCESS; }
static inline void psa_set_key_usage_flags(psa_key_attributes_t *a, psa_key_usage_t u) { a->usage = u; }
static inline void psa_set_key_algorithm(psa_key_attributes_t *a, psa_algorithm_t alg) { a->alg = alg; }
static inline void psa_set_key_type(psa_key_attributes_t *a, psa_key_type_t t) { a->type = t; }
static inline psa_status_t psa_import_key(const psa_key_attributes_t *a, const uint8_t *d, size_t l, psa_key_id_t *k) { (void)a; (void)d; (void)l; *k = 1; return PSA_SUCCESS; }
static inline psa_status_t psa_mac_sign_setup(psa_mac_operation_t *op, psa_key_id_t k, psa_algorithm_t a) { (void)op; (void)k; (void)a; return PSA_SUCCESS; }
static inline psa_status_t psa_mac_update(psa_mac_operation_t *op, const uint8_t *d, size_t l) { (void)op; (void)d; (void)l; return PSA_SUCCESS; }
static inline psa_status_t psa_mac_sign_finish(psa_mac_operation_t *op, uint8_t *m, size_t ms, size_t *ml) { (void)op; (void)m; (void)ms; *ml = 0; return PSA_SUCCESS; }
static inline psa_status_t psa_hash_setup(psa_hash_operation_t *op, psa_algorithm_t a) { (void)op; (void)a; return PSA_SUCCESS; }
static inline psa_status_t psa_hash_clone(const psa_hash_operation_t *s, psa_hash_operation_t *t) { *t = *s; return PSA_SUCCESS; }
static inline psa_status_t psa_hash_update(psa_hash_operation_t *op, const uint8_t *d, size_t l) { (void)op; (void)d; (void)l; return PSA_SUCCESS; }
static inline psa_status_t psa_hash_finish(psa_hash_operation_t *op, uint8_t *h, size_t hs, size_t *hl) { (void)op; (void)h; (void)hs; *hl = 0; return PSA_SUCCESS; }
static inline psa_status_t psa_asymmetric_encrypt(psa_key_id_t k, psa_algorithm_t a, const uint8_t *in, size_t inl, const uint8_t *s, size_t sl, uint8_t *o, size_t os, size_t *ol)
{
    (void)k; (void)a; (void)in; (void)inl; (void)s; (void)sl; (void)o; (void)os;
    *ol = 0;
    return PSA_SUCCESS;
}

#endif
