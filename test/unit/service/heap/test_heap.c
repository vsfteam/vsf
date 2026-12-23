#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "service/heap/vsf_heap.h"

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

int_fast8_t vsf_msb32(uint_fast32_t value)
{
    int_fast8_t bit = -1;
    while (value != 0) {
        value >>= 1;
        bit++;
    }
    return bit;
}

void *vsf_arch_heap_malloc(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)size;
    (void)alignment;
    return NULL;
}

void *vsf_arch_heap_realloc(void *buffer, uint_fast32_t size)
{
    (void)buffer;
    (void)size;
    return NULL;
}

void vsf_arch_heap_free(void *buffer)
{
    (void)buffer;
}

uint_fast32_t vsf_arch_heap_size(void *buffer)
{
    (void)buffer;
    return 0;
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #cond);  \
            return 1;                                                           \
        }                                                                       \
    } while (0)

typedef union aligned_pool_16k_t {
    uint64_t align_u64;
    uint8_t bytes[16384];
} aligned_pool_16k_t;

typedef union aligned_pool_4k_t {
    uint64_t align_u64;
    uint8_t bytes[4096];
} aligned_pool_4k_t;

typedef union aligned_pool_2k_t {
    uint64_t align_u64;
    uint8_t bytes[2048];
} aligned_pool_2k_t;

static void init_fresh_heap(uint8_t *pool, size_t pool_size)
{
    memset(pool, 0, pool_size);
    vsf_heap_init();
    vsf_heap_add_buffer(pool, (uint_fast32_t)pool_size);
}

static uint32_t probe_max_single_alloc(uint32_t upper_bound)
{
    uint32_t lo = 1u;
    uint32_t hi = upper_bound;
    uint32_t best = 0u;
    while (lo <= hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        void *p = vsf_heap_malloc(mid);
        if (p != NULL) {
            best = mid;
            vsf_heap_free(p);
            lo = mid + 1u;
        } else {
            hi = mid - 1u;
        }
    }
    return best;
}

static void fill_tag_pattern(uint8_t *buf, size_t len, uint32_t tag)
{
    for (size_t i = 0; i < len; i++) {
        buf[i] = (uint8_t)((tag * 37u + i * 13u) & 0xFFu);
    }
}

static int verify_tag_pattern(const uint8_t *buf, size_t len, uint32_t tag)
{
    for (size_t i = 0; i < len; i++) {
        uint8_t expect = (uint8_t)((tag * 37u + i * 13u) & 0xFFu);
        if (buf[i] != expect) {
            return 1;
        }
    }
    return 0;
}

static int test_boundary_and_overflow_protection(void)
{
    static aligned_pool_4k_t pool;
    init_fresh_heap(pool.bytes, sizeof(pool.bytes));

    vsf_heap_statistics_t init_stats = { 0 };
    vsf_heap_statistics(&init_stats);

    const uint_fast32_t max_u = ~(uint_fast32_t)0;
    CHECK(NULL == vsf_heap_malloc_aligned(max_u, 16));
    CHECK(NULL == vsf_heap_malloc_aligned(max_u - 8u, 64));
    CHECK(NULL == vsf_heap_malloc_aligned(max_u - 40u, 64));
    CHECK(NULL == vsf_heap_malloc_aligned(max_u / 2u, (uint_fast32_t)1u << 30));
    CHECK(NULL == vsf_heap_malloc(max_u));
    CHECK(NULL == vsf_heap_malloc((uint_fast32_t)SIZE_MAX));

    void *z = vsf_heap_malloc(0);
    CHECK(z != NULL);
    CHECK(vsf_heap_realloc(z, 0) == NULL);
    CHECK(vsf_heap_realloc(NULL, 0) == NULL);

    static const uint_fast32_t aligns[] = { 0, 1, 2, 4, 8, 16, 32, 64, 128, 256 };
    for (size_t i = 0; i < sizeof(aligns) / sizeof(aligns[0]); i++) {
        uint_fast32_t al = aligns[i];
        void *p = vsf_heap_malloc_aligned(64, al);
        CHECK(p != NULL);
        if (al > 1u) {
            CHECK(((uintptr_t)p & (al - 1u)) == 0);
        }
        vsf_heap_free(p);
    }

    vsf_heap_statistics_t end_stats = { 0 };
    vsf_heap_statistics(&end_stats);
    CHECK(end_stats.used_size == 0u);
    CHECK(end_stats.largest_free_block == init_stats.largest_free_block);
    return 0;
}

static int test_checkerboard_fallback_and_coalesce_metrics(void)
{
    static aligned_pool_16k_t pool;
    static uint8_t *blocks[256];
    init_fresh_heap(pool.bytes, sizeof(pool.bytes));

    vsf_heap_statistics_t init_stats = { 0 };
    vsf_heap_statistics(&init_stats);
    uint32_t init_max_single = probe_max_single_alloc(init_stats.all_size);
    CHECK(init_max_single >= 15000u);

    const uint32_t blk_req = 128u;
    uint32_t count = 0u;
    while (count < 256u) {
        uint8_t *p = (uint8_t *)vsf_heap_malloc(blk_req);
        if (p == NULL) {
            break;
        }
        fill_tag_pattern(p, blk_req, count + 1u);
        blocks[count++] = p;
    }
    CHECK(count >= 64u);

    uint32_t odd_freed = 0u;
    for (uint32_t i = 1u; i < count; i += 2u) {
        vsf_heap_free(blocks[i]);
        blocks[i] = NULL;
        odd_freed++;
    }

    vsf_heap_statistics_t frag_stats = { 0 };
    vsf_heap_statistics(&frag_stats);
    uint32_t total_free = frag_stats.all_size - frag_stats.used_size;
    uint32_t ext_frag_bps = (uint32_t)(((uint64_t)(total_free - frag_stats.largest_free_block) * 10000ull) / total_free);
    CHECK(total_free > frag_stats.largest_free_block * 20u);
    CHECK(ext_frag_bps >= 9500u);

    /* Aligned 120-byte requests have fast bucket > block size, exercising smaller-bucket fallback. */
    uint32_t fallback_ok = 0u;
    for (uint32_t i = 1u; i < count; i += 2u) {
        uint8_t *p = (uint8_t *)vsf_heap_malloc_aligned(120u, 16u);
        CHECK(p != NULL);
        CHECK(((uintptr_t)p & 15u) == 0u);
        fill_tag_pattern(p, 120u, 1000u + i);
        blocks[i] = p;
        fallback_ok++;
    }
    CHECK(fallback_ok == odd_freed);

    for (uint32_t i = 0u; i < count; i++) {
        uint32_t tag = (i % 2u == 0u) ? (i + 1u) : (1000u + i);
        uint32_t sz = (i % 2u == 0u) ? blk_req : 120u;
        CHECK(verify_tag_pattern(blocks[i], sz, tag) == 0);
    }

    for (uint32_t i = 1u; i < count; i += 2u) {
        vsf_heap_free(blocks[i]);
        blocks[i] = NULL;
    }
    for (uint32_t i = 0u; i < count; i += 2u) {
        vsf_heap_free(blocks[i]);
        blocks[i] = NULL;
    }

    vsf_heap_statistics_t post_stats = { 0 };
    vsf_heap_statistics(&post_stats);
    CHECK(post_stats.used_size == 0u);
    CHECK(post_stats.largest_free_block == init_stats.largest_free_block);

    uint32_t post_max_single = probe_max_single_alloc(init_stats.all_size);
    CHECK(post_max_single == init_max_single);

    printf("[METRIC] checkerboard: blocks=%u odd_freed=%u fallback_ok=%u/%u total_free=%u largest_free=%u ext_frag_bps=%u init_max=%u post_max=%u\n",
           count, odd_freed, fallback_ok, odd_freed, total_free,
           frag_stats.largest_free_block, ext_frag_bps, init_max_single, post_max_single);
    return 0;
}

static int test_realloc_stress_and_oom_under_fragmentation(void)
{
    static aligned_pool_4k_t pool;
    static uint8_t *slots[32];
    init_fresh_heap(pool.bytes, sizeof(pool.bytes));

    vsf_heap_statistics_t init_stats = { 0 };
    vsf_heap_statistics(&init_stats);

    const uint32_t blk_req = 128u;
    uint32_t count = 0u;
    while (count < 32u) {
        uint8_t *p = (uint8_t *)vsf_heap_malloc(blk_req);
        if (p == NULL) {
            break;
        }
        fill_tag_pattern(p, blk_req, count + 10u);
        slots[count++] = p;
    }
    CHECK(count >= 16u);

    /* Create checkerboard: keep slot[1] live to block slot[0] in-place grow, free remaining odd slots. */
    for (uint32_t i = 3u; i < count; i += 2u) {
        vsf_heap_free(slots[i]);
        slots[i] = NULL;
    }

    vsf_heap_statistics_t frag_before = { 0 };
    vsf_heap_statistics(&frag_before);

    /* 1. Shrink even slot[2] next to free slot[3]: must coalesce tail + slot[3]. */
    uint8_t *shrunk = (uint8_t *)vsf_heap_realloc(slots[2], 32u);
    CHECK(shrunk == slots[2]);
    CHECK(verify_tag_pattern(shrunk, 32u, 12u) == 0);
    slots[2] = shrunk;

    vsf_heap_statistics_t after_shrink = { 0 };
    vsf_heap_statistics(&after_shrink);
    CHECK(after_shrink.largest_free_block > frag_before.largest_free_block);

    /* Allocate 192 bytes (> single 128-byte slot) into the newly coalesced gap. */
    uint8_t *coalesced_blk = (uint8_t *)vsf_heap_malloc(192u);
    CHECK(coalesced_blk != NULL);
    fill_tag_pattern(coalesced_blk, 192u, 555u);
    vsf_heap_free(coalesced_blk);

    /* 2. Grow-in-place: expand even slot[4] into adjacent free slot[5]. */
    uint8_t *grown = (uint8_t *)vsf_heap_realloc(slots[4], 192u);
    CHECK(grown == slots[4]);
    CHECK(verify_tag_pattern(grown, blk_req, 14u) == 0);
    fill_tag_pattern(grown, 192u, 214u);
    slots[4] = grown;

    /* 3. Move: slot[0] is blocked by live slot[1], so realloc(192) must allocate in coalesced slot[3] and free slot[0]. */
    uint8_t *moved = (uint8_t *)vsf_heap_realloc(slots[0], 192u);
    CHECK(moved != NULL);
    CHECK(moved != slots[0]);
    CHECK(verify_tag_pattern(moved, blk_req, 10u) == 0);
    slots[0] = moved;

    /* 4. OOM rollback under fragmentation: impossible realloc preserves data & used_size. */
    vsf_heap_statistics_t before_oom = { 0 };
    vsf_heap_statistics(&before_oom);
    CHECK(NULL == vsf_heap_realloc(slots[4], before_oom.all_size * 2u));
    CHECK(NULL == vsf_heap_realloc(slots[4], before_oom.largest_free_block + 256u));

    vsf_heap_statistics_t after_oom = { 0 };
    vsf_heap_statistics(&after_oom);
    CHECK(after_oom.used_size == before_oom.used_size);
    CHECK(after_oom.largest_free_block == before_oom.largest_free_block);
    CHECK(verify_tag_pattern(slots[4], 192u, 214u) == 0);

    for (uint32_t i = 0u; i < count; i++) {
        if (slots[i] != NULL) {
            vsf_heap_free(slots[i]);
            slots[i] = NULL;
        }
    }

    vsf_heap_statistics_t final_stats = { 0 };
    vsf_heap_statistics(&final_stats);
    CHECK(final_stats.used_size == 0u);
    CHECK(final_stats.largest_free_block == init_stats.largest_free_block);
    printf("[METRIC] realloc_frag: pre_largest=%u post_shrink_largest=%u oom_used=%u final_largest=%u\n",
           frag_before.largest_free_block, after_shrink.largest_free_block,
           after_oom.used_size, final_stats.largest_free_block);
    return 0;
}

static int test_realloc_oom_preserves_original_block(void)
{
    static aligned_pool_2k_t pool;
    init_fresh_heap(pool.bytes, sizeof(pool.bytes));

    uint8_t *p = vsf_heap_malloc(128);
    CHECK(p != NULL);
    for (size_t i = 0; i < 128; i++) {
        p[i] = (uint8_t)(0x30u + i);
    }

    vsf_heap_statistics_t before = { 0 };
    vsf_heap_statistics(&before);

    void *grown = vsf_heap_realloc(p, 4096);
    CHECK(grown == NULL);

    vsf_heap_statistics_t after = { 0 };
    vsf_heap_statistics(&after);
    CHECK(after.used_size == before.used_size);

    for (size_t i = 0; i < 128; i++) {
        CHECK(p[i] == (uint8_t)(0x30u + i));
    }

    vsf_heap_free(p);
    vsf_heap_statistics(&after);
    CHECK(after.used_size == 0);
    return 0;
}

static int test_realloc_shrink_coalesces_with_next_free_block(void)
{
    static aligned_pool_4k_t pool;
    init_fresh_heap(pool.bytes, sizeof(pool.bytes));

    uint8_t *a = vsf_heap_malloc(512);
    uint8_t *b = vsf_heap_malloc(512);
    uint8_t *guard = vsf_heap_malloc(64);
    CHECK((a != NULL) && (b != NULL) && (guard != NULL));
    memset(a, 0xA5, 512);
    memset(guard, 0x5A, 64);

    vsf_heap_free(b);

    uint8_t *a_shrunk = vsf_heap_realloc(a, 64);
    CHECK(a_shrunk == a);
    for (size_t i = 0; i < 64; i++) {
        CHECK(a_shrunk[i] == 0xA5);
    }

    uint8_t *big = vsf_heap_malloc(800);
    CHECK(big != NULL);
    memset(big, 0xCC, 800);

    for (size_t i = 0; i < 64; i++) {
        CHECK(guard[i] == 0x5A);
    }

    vsf_heap_free(big);
    vsf_heap_free(a_shrunk);
    vsf_heap_free(guard);

    vsf_heap_statistics_t stats = { 0 };
    vsf_heap_statistics(&stats);
    CHECK(stats.used_size == 0);
    return 0;
}

static int test_realloc_inplace_expand_then_free(void)
{
    static aligned_pool_4k_t pool;
    init_fresh_heap(pool.bytes, sizeof(pool.bytes));

    uint8_t *a = vsf_heap_malloc(128);
    uint8_t *b = vsf_heap_malloc(256);
    uint8_t *c = vsf_heap_malloc(128);
    CHECK((a != NULL) && (b != NULL) && (c != NULL));
    memset(a, 0x11, 128);
    memset(c, 0x33, 128);

    vsf_heap_free(b);

    uint8_t *expanded = vsf_heap_realloc(a, 300);
    CHECK(expanded == a);
    for (size_t i = 0; i < 128; i++) {
        CHECK(expanded[i] == 0x11);
    }
    memset(expanded + 128, 0x22, 172);
    for (size_t i = 0; i < 128; i++) {
        CHECK(c[i] == 0x33);
    }

    vsf_heap_free(expanded);
    vsf_heap_free(c);

    vsf_heap_statistics_t stats = { 0 };
    vsf_heap_statistics(&stats);
    CHECK(stats.used_size == 0);
    return 0;
}

int main(void)
{
    if (test_boundary_and_overflow_protection() != 0) {
        return EXIT_FAILURE;
    }
    if (test_checkerboard_fallback_and_coalesce_metrics() != 0) {
        return EXIT_FAILURE;
    }
    if (test_realloc_stress_and_oom_under_fragmentation() != 0) {
        return EXIT_FAILURE;
    }
    if (test_realloc_oom_preserves_original_block() != 0) {
        return EXIT_FAILURE;
    }
    if (test_realloc_shrink_coalesces_with_next_free_block() != 0) {
        return EXIT_FAILURE;
    }
    if (test_realloc_inplace_expand_then_free() != 0) {
        return EXIT_FAILURE;
    }
    puts("vsf_heap_unit: ALL PASS");
    return EXIT_SUCCESS;
}
