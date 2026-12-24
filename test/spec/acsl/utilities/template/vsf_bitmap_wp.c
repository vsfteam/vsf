/* @acsl-json {"unit": "utilities_bitmap", "description": "Bitmap range_assign, ffz, ffs WP/RTE + off-by-one mutants", "mode": "wp", "cpp_args": ["-Isource/utilities/template"], "wp_args": ["-acsl-import", "test/spec/acsl/utilities/template/vsf_bitmap_proof.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["__vsf_bitmap_range_assign", "__vsf_bitmap_ffz", "__vsf_bitmap_ffs", "vsf_bitmap_get1_u8_proof", "vsf_bitmap_reset_partial_proof"], "provers": "qed,alt-ergo,z3", "timeout": 30, "mutants": [{"name": "range_off_by_one", "file": "source/utilities/template/vsf_bitmap.c", "old": "int_fast32_t bits = end_bit + 1 - begin_bit, maxbits_per_round = __optimal_bit_sz;", "new": "int_fast32_t bits = end_bit - begin_bit, maxbits_per_round = __optimal_bit_sz;"}, {"name": "ffz_off_by_one", "file": "source/utilities/template/vsf_bitmap.c", "old": "            index += temp;\n            return index >= bit_size ? -1 : index;\n        }\n        index += __optimal_bit_sz;\n    }\n    return -1;\n}\n\nint_fast32_t __vsf_bitmap_ffs(", "new": "            index += temp;\n            return index > bit_size ? -1 : index;\n        }\n        index += __optimal_bit_sz;\n    }\n    return -1;\n}\n\nint_fast32_t __vsf_bitmap_ffs("}]} */
#include "utilities/compiler/compiler.h"
#include "utilities/template/vsf_bitmap.h"

/*@ assigns \nothing;
    ensures a == ~(uintalu_t)0 ==> \result == -1;
    ensures a != ~(uintalu_t)0 ==>
        (0 <= \result < (8 * sizeof(uintalu_t)) &&
         ((a & ((uintalu_t)1 << \result)) == 0) &&
         (\forall integer k; 0 <= k < \result ==> (a & ((uintalu_t)1 << k)) != 0));
*/
extern int_fast8_t __vsf_arch_ffz(uintalu_t a);

/*@ assigns \nothing;
    ensures a == 0 ==> \result == -1;
    ensures a != 0 ==>
        (0 <= \result < (8 * sizeof(uintalu_t)) &&
         ((a & ((uintalu_t)1 << \result)) != 0) &&
         (\forall integer k; 0 <= k < \result ==> (a & ((uintalu_t)1 << k)) == 0));
*/
extern int_fast8_t __vsf_arch_ffs(uintalu_t a);

#include "utilities/template/vsf_bitmap.c"

uint8_t vsf_bitmap_get1_u8_proof(uintalu_t *bitmap_ptr, int_fast32_t bit)
{
    uint8_t val = 0x5Au;
    __vsf_bitmap_get1(bitmap_ptr, bit, val);
    return val;
}

void vsf_bitmap_reset_partial_proof(uintalu_t *bitmap_ptr, int_fast32_t bit_size)
{
    vsf_bitmap_reset(bitmap_ptr, bit_size);
}
