#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "utilities/vsf_utilities.h"
#include "utilities/template/vsf_bitmap.h"
#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)__optimal_bit_sz; i++) {
        if ((a & ((uintalu_t)1 << i)) == 0u) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)__optimal_bit_sz; i++) {
        if ((a & ((uintalu_t)1 << i)) != 0u) {
            return i;
        }
    }
    return -1;
}

dcl_vsf_bitmap(unit_test, 130)

static void __test_bitmap_range_and_macros(vsf_test_ctx_t *ctx)
{
    vsf_bitmap(unit_test) bmp = { 0 };
    const int_fast32_t total_bits = 130;

    vsf_bitmap_set_range(&bmp, 0, total_bits - 1);
    for (int_fast32_t b = 0; b < total_bits; b++) {
        VSF_TEST_ASSERT_NE_CTX(ctx, vsf_bitmap_get(&bmp, b), 0);
    }

    /* Clear a multi-word range [5, 70] and confirm surrounding bits stay intact. */
    vsf_bitmap_clear_range(&bmp, 5, 70);
    for (int_fast32_t b = 0; b < total_bits; b++) {
        if ((b >= 5) && (b <= 70)) {
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_bitmap_get(&bmp, b), 0);
        } else {
            VSF_TEST_ASSERT_NE_CTX(ctx, vsf_bitmap_get(&bmp, b), 0);
        }
    }

    /* Verify 3-arg vsf_bitmap_get (__vsf_bitmap_get1) normalizes high bits to 0/1. */
    uint8_t got = 0x5Au;
    vsf_bitmap_get(&bmp, 0, got);
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, 1u);
    vsf_bitmap_get(&bmp, 31, got);
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, 0u);
    vsf_bitmap_get(&bmp, 129, got);
    VSF_TEST_ASSERT_EQ_CTX(ctx, got, 1u);

    /* Verify vsf_bitmap_reset clears [0, bit_size) and preserves trailing bits in last word. */
    uintalu_t raw[3];
    memset(raw, 0xFF, sizeof(raw));
    vsf_bitmap_reset(raw, 0);
    for (size_t i = 0; i < 3; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, raw[i], ~(uintalu_t)0);
    }

    const int_fast32_t partial_bits = (int_fast32_t)__optimal_bit_sz + 5;
    vsf_bitmap_reset(raw, partial_bits);
    for (int_fast32_t b = 0; b < (int_fast32_t)(3 * __optimal_bit_sz); b++) {
        if (b < partial_bits) {
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_bitmap_get(raw, b), 0);
        } else {
            VSF_TEST_ASSERT_NE_CTX(ctx, vsf_bitmap_get(raw, b), 0);
        }
    }

    memset(raw, 0xFF, sizeof(raw));
    vsf_bitmap_reset(raw, __optimal_bit_sz);
    VSF_TEST_ASSERT_EQ_CTX(ctx, raw[0], (uintalu_t)0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, raw[1], ~(uintalu_t)0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, raw[2], ~(uintalu_t)0);
}

static void __vsf_test_utilities_bitmap_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)case_idx;
    (void)inst;
    (void)kv;
    __test_bitmap_range_and_macros(ctx);
}

const vsf_test_suite_t vsf_test_utilities_bitmap_suite = {
    .name          = "unit.utilities.bitmap",
    .tags          = "unit,utilities",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 1u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_utilities_bitmap_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_utilities_bitmap_suite);

#endif
