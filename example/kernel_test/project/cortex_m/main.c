#include "utilities/template/vsf_list.h"

#if defined(VSF_EXPECT_CORTEX_M4) && !defined(__ARM_ARCH_7EM__)
#   error Expected an Armv7E-M target
#elif defined(VSF_EXPECT_CORTEX_M33) && !defined(__ARM_ARCH_8M_MAIN__)
#   error Expected an Armv8-M Mainline target
#endif

void vsf_compiler_probe(void)
{
    vsf_dlist_t list;
    volatile uint_fast16_t length;

    vsf_dlist_init(&list);
    length = vsf_dlist_get_length(&list);
    (void)length;
    for (;;) {
    }
}
