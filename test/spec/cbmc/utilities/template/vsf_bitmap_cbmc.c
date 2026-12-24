/* @cbmc cfg=core unwind=34 sources=source/utilities/template/vsf_bitmap.c,source/hal/arch/vsf_arch_abstraction.c */
/* Direct-link CBMC proof for real VSF utilities/template/vsf_bitmap.c
 * + hal/arch/vsf_arch_abstraction.c (__vsf_arch_ffs / __vsf_arch_ffz). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "utilities/template/vsf_bitmap.h"

enum {
    VSF_CBMC_BMP_BITS = 70,
    VSF_CBMC_BMP_WORDS = 3,
};

dcl_vsf_bitmap(cbmc_test, VSF_CBMC_BMP_BITS)

    static uint32_t __nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static bool __ref_get_bit(const uintalu_t *words, int_fast32_t bit)
{
    return (words[bit / __optimal_bit_sz] & ((uintalu_t)1u << (bit & __optimal_bit_msk))) != 0u;
}

int main(void)
{
    vsf_bitmap(cbmc_test) bmp = { 0 };
    _Static_assert(sizeof(bmp) == VSF_CBMC_BMP_WORDS * sizeof(uintalu_t), "70-bit bitmap spans 3 words");

    uint32_t w0 = __nondet_u32();
    uint32_t w1 = __nondet_u32();
    uint32_t w2 = __nondet_u32();
    bmp[0] = (uintalu_t)w0;
    bmp[1] = (uintalu_t)w1;
    bmp[2] = (uintalu_t)w2;

    int_fast32_t ffs = vsf_bitmap_ffs(&bmp, VSF_CBMC_BMP_BITS);
    int_fast32_t ffz = vsf_bitmap_ffz(&bmp, VSF_CBMC_BMP_BITS);

    __CPROVER_assert(ffs >= -1 && ffs < VSF_CBMC_BMP_BITS, "ffs within [-1, bit_size)");
    __CPROVER_assert(ffz >= -1 && ffz < VSF_CBMC_BMP_BITS, "ffz within [-1, bit_size)");

    uint8_t probe = __nondet_u8();
    __CPROVER_assume(probe < VSF_CBMC_BMP_BITS);

    if (ffs == -1) {
        __CPROVER_assert(!__ref_get_bit(bmp, probe), "ffs == -1 implies every bit < bit_size is 0");
    } else {
        __CPROVER_assert(__ref_get_bit(bmp, ffs), "ffs bit is set");
        if (probe < ffs) {
            __CPROVER_assert(!__ref_get_bit(bmp, probe), "all bits below ffs are 0");
        }
    }

    if (ffz == -1) {
        __CPROVER_assert(__ref_get_bit(bmp, probe), "ffz == -1 implies every bit < bit_size is 1");
    } else {
        __CPROVER_assert(!__ref_get_bit(bmp, ffz), "ffz bit is clear");
        if (probe < ffz) {
            __CPROVER_assert(__ref_get_bit(bmp, probe), "all bits below ffz are 1");
        }
    }

    /* Verify single-bit set/clear + cross-word set_range on a clean bitmap. */
    vsf_bitmap(cbmc_test) bmp2 = { 0 };
    uint8_t begin_bit = __nondet_u8();
    uint8_t end_bit = __nondet_u8();
    __CPROVER_assume(begin_bit < VSF_CBMC_BMP_BITS);
    __CPROVER_assume(end_bit >= begin_bit && end_bit < VSF_CBMC_BMP_BITS);

    vsf_bitmap_set_range(&bmp2, begin_bit, end_bit);
    if (probe >= begin_bit && probe <= end_bit) {
        __CPROVER_assert(__vsf_bitmap_get0(&bmp2, probe) != 0u, "set_range sets every bit in [begin, end]");
    } else {
        __CPROVER_assert(__vsf_bitmap_get0(&bmp2, probe) == 0u, "set_range preserves bits outside [begin, end]");
    }

    int_fast32_t ffs2 = vsf_bitmap_ffs(&bmp2, VSF_CBMC_BMP_BITS);
    __CPROVER_assert(ffs2 == (int_fast32_t)begin_bit, "ffs after set_range equals begin_bit");

    vsf_bitmap_clear(&bmp2, begin_bit);
    __CPROVER_assert(__vsf_bitmap_get0(&bmp2, begin_bit) == 0u, "clear resets begin_bit");
    vsf_bitmap_set(&bmp2, begin_bit);
    __CPROVER_assert(__vsf_bitmap_get0(&bmp2, begin_bit) != 0u, "set restores begin_bit");

    bool got_bit = false;
    __vsf_bitmap_get1(&bmp2, begin_bit, got_bit);
    __CPROVER_assert(got_bit == true, "__vsf_bitmap_get1 normalizes set bit to 1");

    uint8_t got_bit_u8 = 0x5Au;
    __vsf_bitmap_get1(&bmp2, begin_bit, got_bit_u8);
    __CPROVER_assert(got_bit_u8 == 1u, "__vsf_bitmap_get1 normalizes high bit to 1 in uint8_t");

    vsf_bitmap_clear_range(&bmp2, begin_bit, end_bit);
    __CPROVER_assert(__vsf_bitmap_get0(&bmp2, probe) == 0u, "clear_range clears every bit in [begin, end]");

    vsf_bitmap_set_range(&bmp2, 0, VSF_CBMC_BMP_BITS - 1);
    vsf_bitmap_clear_range(&bmp2, begin_bit, end_bit);
    if (probe >= begin_bit && probe <= end_bit) {
        __CPROVER_assert(__vsf_bitmap_get0(&bmp2, probe) == 0u, "clear_range clears bits inside [begin, end]");
    } else {
        __CPROVER_assert(__vsf_bitmap_get0(&bmp2, probe) != 0u, "clear_range preserves bits outside [begin, end]");
    }

    vsf_bitmap_set_range(&bmp2, 0, VSF_CBMC_BMP_BITS - 1);
    vsf_bitmap_reset(&bmp2, 65u);
    if (probe < 65u) {
        __CPROVER_assert(__vsf_bitmap_get0(&bmp2, probe) == 0u, "reset(65) clears bits [0, 65)");
    } else {
        __CPROVER_assert(__vsf_bitmap_get0(&bmp2, probe) != 0u, "reset(65) preserves trailing bits [65, 70)");
    }

    vsf_bitmap_reset(&bmp2, VSF_CBMC_BMP_BITS);
    __CPROVER_assert(__vsf_bitmap_get0(&bmp2, probe) == 0u, "reset(bit_size) clears entire bitmap");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(ffs == -1);
    __CPROVER_cover(ffs >= 64);
    __CPROVER_cover(ffz == -1);
    __CPROVER_cover(ffz >= 64);
    __CPROVER_cover(begin_bit < 32u && end_bit >= 64u);
    __CPROVER_cover(begin_bit == end_bit);
#endif
    return 0;
}
