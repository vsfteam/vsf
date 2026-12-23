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

static void init_fresh_heap(uint8_t *pool, size_t pool_size)
{
    memset(pool, 0, pool_size);
    vsf_heap_init();
    vsf_heap_add_buffer(pool, (uint_fast32_t)pool_size);
}

static int test_malloc_aligned_overflow_returns_null(void)
{
    static uint8_t pool[4096];
    init_fresh_heap(pool, sizeof(pool));

    CHECK(NULL == vsf_heap_malloc_aligned(~(uint_fast32_t)0, 16));
    CHECK(NULL == vsf_heap_malloc_aligned(~(uint_fast32_t)0 - 8, 64));

    void *p = vsf_heap_malloc_aligned(64, 16);
    CHECK(p != NULL);
    CHECK(((uintptr_t)p & 15u) == 0);
    vsf_heap_free(p);
    return 0;
}

static int test_realloc_oom_preserves_original_block(void)
{
    static uint8_t pool[2048];
    init_fresh_heap(pool, sizeof(pool));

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
    static uint8_t pool[4096];
    init_fresh_heap(pool, sizeof(pool));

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
    static uint8_t pool[4096];
    init_fresh_heap(pool, sizeof(pool));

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
    if (test_malloc_aligned_overflow_returns_null() != 0) {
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
