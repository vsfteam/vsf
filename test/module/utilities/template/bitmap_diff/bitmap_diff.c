#include "utilities/vsf_utilities_cfg.h"
#include "utilities/compiler/compiler.h"
#include "utilities/language_extension/language_extension.h"
#include "utilities/template/vsf_bitmap.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
#ifdef __VSF64__
    return (int_fast8_t)(__builtin_ffsll((long long)a) - 1);
#else
    return (int_fast8_t)(__builtin_ffs((int)a) - 1);
#endif
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

static int_fast32_t oracle_ffz(const uint8_t *ref, int_fast32_t bit_size)
{
    for (int_fast32_t i = 0; i < bit_size; i++) {
        if (!ref[i]) {
            return i;
        }
    }
    return -1;
}

static int_fast32_t oracle_ffs(const uint8_t *ref, int_fast32_t bit_size)
{
    for (int_fast32_t i = 0; i < bit_size; i++) {
        if (ref[i]) {
            return i;
        }
    }
    return -1;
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

static void check_bitmap_matches_oracle(uintalu_t *bmp, const uint8_t *ref, int_fast32_t bit_size)
{
    for (int_fast32_t b = 0; b < bit_size; b++) {
        bool got = vsf_bitmap_get(bmp, b) != 0;
        CHECK(got == (ref[b] != 0));
    }
    CHECK(vsf_bitmap_ffz(bmp, bit_size) == oracle_ffz(ref, bit_size));
    CHECK(vsf_bitmap_ffs(bmp, bit_size) == oracle_ffs(ref, bit_size));
}

static void test_width_differential(int_fast32_t bit_size, bool dirty_tail, uint32_t seed)
{
    const int_fast32_t word_bits = (int_fast32_t)__optimal_bit_sz;
    const int_fast32_t word_count = (bit_size + word_bits - 1) / word_bits;
    uintalu_t *bmp = (uintalu_t *)calloc((size_t)word_count, sizeof(uintalu_t));
    uint8_t *ref = (uint8_t *)calloc((size_t)bit_size, sizeof(uint8_t));
    CHECK(bmp != NULL && ref != NULL);

    if (dirty_tail) {
        int_fast32_t tail_start = bit_size % word_bits;
        if (tail_start != 0) {
            for (int_fast32_t b = tail_start; b < word_bits; b++) {
                bmp[word_count - 1] |= ((uintalu_t)1 << b);
            }
        }
    }

    check_bitmap_matches_oracle(bmp, ref, bit_size);

    for (int_fast32_t b = 0; b < bit_size; b++) {
        vsf_bitmap_set(bmp, b);
        ref[b] = 1;
    }
    check_bitmap_matches_oracle(bmp, ref, bit_size);
    CHECK(vsf_bitmap_ffz(bmp, bit_size) == -1);
    CHECK(vsf_bitmap_ffs(bmp, bit_size) == 0);

    for (int_fast32_t b = 0; b < bit_size; b++) {
        vsf_bitmap_clear(bmp, b);
        ref[b] = 0;
    }
    check_bitmap_matches_oracle(bmp, ref, bit_size);
    CHECK(vsf_bitmap_ffz(bmp, bit_size) == 0);
    CHECK(vsf_bitmap_ffs(bmp, bit_size) == -1);

    uint32_t rng = seed;
    for (unsigned step = 0; step < 500; step++) {
        uint32_t r = xorshift32(&rng);
        unsigned op = r % 4;
        if (op == 0) {
            int_fast32_t b = (int_fast32_t)((r >> 2) % (uint32_t)bit_size);
            vsf_bitmap_set(bmp, b);
            ref[b] = 1;
        } else if (op == 1) {
            int_fast32_t b = (int_fast32_t)((r >> 2) % (uint32_t)bit_size);
            vsf_bitmap_clear(bmp, b);
            ref[b] = 0;
        } else if (op == 2) {
            int_fast32_t a = (int_fast32_t)((r >> 2) % (uint32_t)bit_size);
            int_fast32_t b = (int_fast32_t)((r >> 12) % (uint32_t)bit_size);
            if (a > b) {
                int_fast32_t tmp = a; a = b; b = tmp;
            }
            vsf_bitmap_set_range(bmp, a, b);
            for (int_fast32_t k = a; k <= b; k++) {
                ref[k] = 1;
            }
        } else {
            int_fast32_t idx = vsf_bitmap_ffs(bmp, bit_size);
            CHECK(idx == oracle_ffs(ref, bit_size));
            if (idx >= 0) {
                vsf_bitmap_clear(bmp, idx);
                ref[idx] = 0;
            }
        }
        check_bitmap_matches_oracle(bmp, ref, bit_size);
    }

    free(ref);
    free(bmp);
}

static void test_clear_range_and_get1(void)
{
    dcl_vsf_bitmap(test_bmp, 100);
    vsf_bitmap(test_bmp) bmp;
    memset(&bmp, 0, sizeof(bmp));

    vsf_bitmap_set_range(&bmp, 0, 99);
    CHECK(vsf_bitmap_ffz(&bmp, 100) == -1);

    vsf_bitmap_clear_range(&bmp, 5, 70);
    for (int b = 0; b < 100; b++) {
        uintalu_t v = 0;
        vsf_bitmap_get(&bmp, b, v);
        bool expected = (b < 5) || (b > 70);
        CHECK(v == (uintalu_t)(expected ? 1 : 0));
    }
    CHECK(vsf_bitmap_ffz(&bmp, 100) == 5);
}

static void test_reset_full_word(void)
{
    dcl_vsf_bitmap(small_bmp, 9);
    vsf_bitmap(small_bmp) bmp;
    memset(&bmp, 0xFF, sizeof(bmp));

    vsf_bitmap_reset(&bmp, 9);
    CHECK(vsf_bitmap_ffs(&bmp, 9) == -1);
    CHECK(bmp[0] == ~(((uintalu_t)1 << 9) - 1));
}

int main(void)
{
    const int_fast32_t widths[] = {
        1, 7, 8, 9, 15, 31, 32, 33, 63, 64, 65, 95, 96, 97, 127, 128, 129, 200
    };
    const size_t nwidths = sizeof(widths) / sizeof(widths[0]);

    for (size_t i = 0; i < nwidths; i++) {
        test_width_differential(widths[i], false, 0x1000u + (uint32_t)i);
        test_width_differential(widths[i], true, 0x2000u + (uint32_t)i);
    }

    test_clear_range_and_get1();
    test_reset_full_word();
    printf("bitmap_diff PASS (word_bits=%zu)\n", (size_t)__optimal_bit_sz);
    return 0;
}
