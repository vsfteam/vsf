#ifndef __MOCK_PSA_CRYPTO_H__
#define __MOCK_PSA_CRYPTO_H__

#include <stddef.h>
#include <stdint.h>

typedef int psa_status_t;
typedef uint32_t psa_algorithm_t;
typedef uint32_t psa_key_id_t;
typedef uint32_t psa_key_type_t;
typedef uint32_t psa_key_usage_t;

typedef struct psa_key_attributes_t {
    psa_key_usage_t usage;
    psa_algorithm_t alg;
    psa_key_type_t type;
} psa_key_attributes_t;

typedef struct psa_hash_operation_t { int id; } psa_hash_operation_t;
typedef struct psa_mac_operation_t { int id; } psa_mac_operation_t;

#define PSA_SUCCESS                     0
#define PSA_ERROR_NOT_SUPPORTED         -134

#define PSA_ALG_VENDOR_FLAG             0x80000000u
#define PSA_ALG_SHA_224                 0x02000008u
#define PSA_ALG_SHA_256                 0x02000009u
#define PSA_ALG_ECDH                    0x09020000u
#define PSA_ALG_HMAC(__h)               (0x03800000u | ((__h) & 0xFFu))
#define PSA_ALG_RSA_PKCS1V15_SIGN(__h)  (0x06000200u | ((__h) & 0xFFu))
#define PSA_ALG_RSA_PKCS1V15_CRYPT      0x07000200u
#define PSA_ALG_IS_HASH(__a)            (((__a) & 0xFF000000u) == 0x02000000u)
#define PSA_ALG_IS_HMAC(__a)            (((__a) & 0xFF000000u) == 0x03000000u || ((__a) & 0xFF800000u) == 0x03800000u)
#define PSA_ALG_IS_RSA_PKCS1V15_SIGN(__a) (((__a) & 0xFFFFFF00u) == 0x06000200u)

#define PSA_KEY_USAGE_SIGN_MESSAGE      0x00000400u
#define PSA_KEY_USAGE_ENCRYPT           0x00000100u
#define PSA_KEY_TYPE_HMAC               0x1100u
#define PSA_KEY_TYPE_RSA_PUBLIC_KEY     0x4001u

static inline psa_status_t psa_crypto_init(void) { return PSA_SUCCESS; }
static inline void psa_destroy_key(psa_key_id_t key) { (void)key; }
static inline void psa_set_key_usage_flags(psa_key_attributes_t *a, psa_key_usage_t u) { a->usage = u; }
static inline void psa_set_key_algorithm(psa_key_attributes_t *a, psa_algorithm_t alg) { a->alg = alg; }
static inline void psa_set_key_type(psa_key_attributes_t *a, psa_key_type_t t) { a->type = t; }
static inline psa_status_t psa_import_key(const psa_key_attributes_t *a, const uint8_t *d, size_t l, psa_key_id_t *k)
{
    (void)a; (void)d; (void)l; *k = 1; return PSA_SUCCESS;
}
static inline psa_status_t psa_hash_setup(psa_hash_operation_t *op, psa_algorithm_t alg) { (void)op; (void)alg; return PSA_SUCCESS; }
static inline psa_status_t psa_hash_clone(const psa_hash_operation_t *s, psa_hash_operation_t *t) { (void)s; (void)t; return PSA_SUCCESS; }
static inline psa_status_t psa_hash_update(psa_hash_operation_t *op, const uint8_t *i, size_t l) { (void)op; (void)i; (void)l; return PSA_SUCCESS; }
static inline psa_status_t psa_hash_finish(psa_hash_operation_t *op, uint8_t *o, size_t s, size_t *ol) { (void)op; (void)o; (void)s; *ol = 0; return PSA_SUCCESS; }
static inline psa_status_t psa_mac_sign_setup(psa_mac_operation_t *op, psa_key_id_t k, psa_algorithm_t a) { (void)op; (void)k; (void)a; return PSA_SUCCESS; }
static inline psa_status_t psa_mac_update(psa_mac_operation_t *op, const uint8_t *i, size_t l) { (void)op; (void)i; (void)l; return PSA_SUCCESS; }
static inline psa_status_t psa_mac_sign_finish(psa_mac_operation_t *op, uint8_t *o, size_t s, size_t *ol) { (void)op; (void)o; (void)s; *ol = 0; return PSA_SUCCESS; }
static inline psa_status_t psa_asymmetric_encrypt(psa_key_id_t k, psa_algorithm_t a, const uint8_t *in, size_t il,
                                                  const uint8_t *s, size_t sl, uint8_t *out, size_t os, size_t *ol)
{
    (void)k; (void)a; (void)in; (void)il; (void)s; (void)sl; (void)out; (void)os; *ol = 0; return PSA_SUCCESS;
}

#endif
