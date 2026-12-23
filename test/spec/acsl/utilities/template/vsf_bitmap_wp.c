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
