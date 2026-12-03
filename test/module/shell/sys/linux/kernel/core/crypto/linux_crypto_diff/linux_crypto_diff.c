#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shell/sys/linux/vsf_linux_cfg.h"
#include <linux/crypto.h>
#include <crypto/internal.h>
#include <crypto/hash.h>
#include <crypto/akcipher.h>
#include <crypto/kpp.h>

extern int crypto_register_alg(struct crypto_alg *alg);
extern void crypto_unregister_alg(struct crypto_alg *alg);
extern struct crypto_alg *crypto_find_alg(const char *alg_name, const struct crypto_type *frontend, u32 type, u32 mask);

extern int crypto_register_shash(struct shash_alg *alg);
extern void crypto_unregister_shash(struct shash_alg *alg);
extern int crypto_register_shashes(struct shash_alg *algs, int count);

extern int crypto_register_akcipher(struct akcipher_alg *alg);
extern void crypto_unregister_akcipher(struct akcipher_alg *alg);
extern int crypto_register_akciphers(struct akcipher_alg *algs, int count);

extern int crypto_register_kpp(struct kpp_alg *alg);
extern void crypto_unregister_kpp(struct kpp_alg *alg);
extern int crypto_register_kpps(struct kpp_alg *algs, int count);

#define POOL_PER_FAMILY 4
#define TOTAL_POOL      (POOL_PER_FAMILY * 3)

typedef struct {
    struct crypto_alg *alg;
    const char *name;
    bool present;
} ref_slot_t;

static struct shash_alg g_shash_pool[POOL_PER_FAMILY];
static struct akcipher_alg g_akcipher_pool[POOL_PER_FAMILY];
static struct kpp_alg g_kpp_pool[POOL_PER_FAMILY];

static const char *g_shash_names[POOL_PER_FAMILY] = {
    "test-shash-0", "test-shash-1", "test-shash-2", "test-shash-3"
};
static const char *g_akcipher_names[POOL_PER_FAMILY] = {
    "test-akcipher-0", "test-akcipher-1", "test-akcipher-2", "test-akcipher-3"
};
static const char *g_kpp_names[POOL_PER_FAMILY] = {
    "test-kpp-0", "test-kpp-1", "test-kpp-2", "test-kpp-3"
};

static ref_slot_t g_ref[TOTAL_POOL];
static int g_fails = 0;

static void init_pools(void)
{
    memset(g_shash_pool, 0, sizeof(g_shash_pool));
    memset(g_akcipher_pool, 0, sizeof(g_akcipher_pool));
    memset(g_kpp_pool, 0, sizeof(g_kpp_pool));

    for (int i = 0; i < POOL_PER_FAMILY; i++) {
        g_shash_pool[i].base.cra_name = g_shash_names[i];
        g_ref[i].alg = &g_shash_pool[i].base;
        g_ref[i].name = g_shash_names[i];
        g_ref[i].present = false;

        g_akcipher_pool[i].base.cra_name = g_akcipher_names[i];
        g_ref[POOL_PER_FAMILY + i].alg = &g_akcipher_pool[i].base;
        g_ref[POOL_PER_FAMILY + i].name = g_akcipher_names[i];
        g_ref[POOL_PER_FAMILY + i].present = false;

        g_kpp_pool[i].base.cra_name = g_kpp_names[i];
        g_ref[POOL_PER_FAMILY * 2 + i].alg = &g_kpp_pool[i].base;
        g_ref[POOL_PER_FAMILY * 2 + i].name = g_kpp_names[i];
        g_ref[POOL_PER_FAMILY * 2 + i].present = false;
    }
}

static void check_registry_matches(const char *tag)
{
    for (int i = 0; i < TOTAL_POOL; i++) {
        struct crypto_alg *found = crypto_find_alg(g_ref[i].name, NULL, 0, 0);
        if (g_ref[i].present) {
            if (IS_ERR(found) || found != g_ref[i].alg) {
                printf("FAIL [%s] expected %s registered, got %p (err=%ld)\n",
                       tag, g_ref[i].name, (void *)found, IS_ERR(found) ? PTR_ERR(found) : 0L);
                g_fails++;
            }
        } else {
            if (!IS_ERR(found)) {
                printf("FAIL [%s] expected %s absent, but found %p\n",
                       tag, g_ref[i].name, (void *)found);
                g_fails++;
            }
        }
    }
}

static int ref_apply_batch(int base_idx, int offset, int count)
{
    for (int i = 0; i < count; i++) {
        if (g_ref[base_idx + offset + i].present) {
            return -EEXIST;
        }
    }
    for (int i = 0; i < count; i++) {
        g_ref[base_idx + offset + i].present = true;
    }
    return 0;
}

static void check_ret(const char *tag, int got, int expect)
{
    if (got != expect) {
        printf("FAIL [%s] ret got=%d expect=%d\n", tag, got, expect);
        g_fails++;
    }
}

static void unregister_all_test_algs(void)
{
    for (int i = 0; i < POOL_PER_FAMILY; i++) {
        crypto_unregister_shash(&g_shash_pool[i]);
        g_ref[i].present = false;
        crypto_unregister_akcipher(&g_akcipher_pool[i]);
        g_ref[POOL_PER_FAMILY + i].present = false;
        crypto_unregister_kpp(&g_kpp_pool[i]);
        g_ref[POOL_PER_FAMILY * 2 + i].present = false;
    }
}

static void run_directed_tests(void)
{
    int ret;

    ret = crypto_register_shashes(g_shash_pool, 3);
    check_ret("shash_batch_ok", ret, ref_apply_batch(0, 0, 3));
    check_registry_matches("shash_batch_ok");
    unregister_all_test_algs();
    check_registry_matches("shash_batch_cleanup");

    ret = crypto_register_shash(&g_shash_pool[2]);
    check_ret("shash_prereg_tail", ret, 0);
    g_ref[2].present = true;
    ret = crypto_register_shashes(g_shash_pool, 3);
    check_ret("shash_partial_eexist", ret, ref_apply_batch(0, 0, 3));
    check_registry_matches("shash_partial_eexist");

    ret = crypto_register_shashes(g_shash_pool, 2);
    check_ret("shash_rereg_prefix", ret, ref_apply_batch(0, 0, 2));
    check_registry_matches("shash_rereg_prefix");

    ret = crypto_register_shashes(g_shash_pool, 3);
    check_ret("shash_head_eexist", ret, ref_apply_batch(0, 0, 3));
    check_registry_matches("shash_head_eexist");

    ret = crypto_register_akcipher(&g_akcipher_pool[2]);
    check_ret("akcipher_prereg_tail", ret, 0);
    g_ref[POOL_PER_FAMILY + 2].present = true;
    ret = crypto_register_akciphers(g_akcipher_pool, 3);
    check_ret("akcipher_partial_eexist", ret, ref_apply_batch(POOL_PER_FAMILY, 0, 3));
    check_registry_matches("akcipher_partial_eexist");

    ret = crypto_register_akciphers(g_akcipher_pool, 2);
    check_ret("akcipher_rereg_prefix", ret, ref_apply_batch(POOL_PER_FAMILY, 0, 2));
    check_registry_matches("akcipher_rereg_prefix");

    ret = crypto_register_kpp(&g_kpp_pool[2]);
    check_ret("kpp_prereg_tail", ret, 0);
    g_ref[POOL_PER_FAMILY * 2 + 2].present = true;
    ret = crypto_register_kpps(g_kpp_pool, 3);
    check_ret("kpp_partial_eexist", ret, ref_apply_batch(POOL_PER_FAMILY * 2, 0, 3));
    check_registry_matches("kpp_partial_eexist");

    ret = crypto_register_kpps(g_kpp_pool, 2);
    check_ret("kpp_rereg_prefix", ret, ref_apply_batch(POOL_PER_FAMILY * 2, 0, 2));
    check_registry_matches("kpp_rereg_prefix");

    ret = crypto_register_shashes(g_shash_pool, 0);
    check_ret("shash_empty_batch", ret, 0);
    ret = crypto_register_akciphers(g_akcipher_pool, 0);
    check_ret("akcipher_empty_batch", ret, 0);
    ret = crypto_register_kpps(g_kpp_pool, 0);
    check_ret("kpp_empty_batch", ret, 0);
    check_registry_matches("empty_batches");

    unregister_all_test_algs();
    check_registry_matches("directed_end");
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void run_random_diff(int steps)
{
    uint32_t rng = 0x17618201U;
    int partial_eexist_hits = 0;

    for (int s = 0; s < steps; s++) {
        uint32_t op = xorshift32(&rng) % 5U;
        int fam = (int)(xorshift32(&rng) % 3U);
        int base = fam * POOL_PER_FAMILY;

        if (op == 0U) {
            int idx = (int)(xorshift32(&rng) % POOL_PER_FAMILY);
            int expect = g_ref[base + idx].present ? -EEXIST : 0;
            int got = 0;
            if (fam == 0) {
                got = crypto_register_shash(&g_shash_pool[idx]);
            } else if (fam == 1) {
                got = crypto_register_akcipher(&g_akcipher_pool[idx]);
            } else {
                got = crypto_register_kpp(&g_kpp_pool[idx]);
            }
            if (expect == 0) {
                g_ref[base + idx].present = true;
            }
            check_ret("rand_single_reg", got, expect);
        } else if (op == 1U) {
            int idx = (int)(xorshift32(&rng) % POOL_PER_FAMILY);
            if (fam == 0) {
                crypto_unregister_shash(&g_shash_pool[idx]);
            } else if (fam == 1) {
                crypto_unregister_akcipher(&g_akcipher_pool[idx]);
            } else {
                crypto_unregister_kpp(&g_kpp_pool[idx]);
            }
            g_ref[base + idx].present = false;
        } else {
            int offset = (int)(xorshift32(&rng) % POOL_PER_FAMILY);
            int max_cnt = POOL_PER_FAMILY - offset;
            int count = 1 + (int)(xorshift32(&rng) % (uint32_t)max_cnt);

            bool first_ok = !g_ref[base + offset].present;
            int expect = ref_apply_batch(base, offset, count);
            if (first_ok && expect == -EEXIST) {
                partial_eexist_hits++;
            }

            int got = 0;
            if (fam == 0) {
                got = crypto_register_shashes(&g_shash_pool[offset], count);
            } else if (fam == 1) {
                got = crypto_register_akciphers(&g_akcipher_pool[offset], count);
            } else {
                got = crypto_register_kpps(&g_kpp_pool[offset], count);
            }
            check_ret("rand_batch_reg", got, expect);
        }

        check_registry_matches("rand_step");
        if (g_fails > 20) {
            break;
        }
    }

    if (partial_eexist_hits == 0) {
        printf("FAIL [rand] expected partial EEXIST hits > 0\n");
        g_fails++;
    }
    unregister_all_test_algs();
    check_registry_matches("rand_end");
}

int main(void)
{
    int init_ret = vsf_linux_crypto_init();
    if (init_ret != 0) {
        printf("FAIL vsf_linux_crypto_init ret=%d\n", init_ret);
        return 1;
    }

    init_pools();
    run_directed_tests();
    run_random_diff(5000);

    printf("LINUX_CRYPTO_DIFF steps=5000 fails=%d VERDICT=%s\n",
           g_fails, g_fails == 0 ? "PASS" : "FAIL");
    return g_fails == 0 ? 0 : 1;
}
