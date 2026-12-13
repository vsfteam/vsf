#ifndef VSF_INPUT_HID_DIFF_CFG_H
#define VSF_INPUT_HID_DIFF_CFG_H

#include <stdint.h>

extern void input_hid_diff_assert_fail(const char *expr, const char *file, int line);
extern void * input_hid_diff_malloc(uint_fast32_t size);
extern void input_hid_diff_free(void *buffer);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            input_hid_diff_assert_fail(#expr, __FILE__, __LINE__);              \
        }                                                                       \
    } while (0)

#define VSF_INPUT_ASSERT(expr)                  VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_INPUT                           ENABLED
#define VSF_INPUT_USE_HID                       ENABLED
#define VSF_INPUT_CFG_REGISTRATION_MECHANISM    ENABLED
#define VSF_INPUT_CFG_PROTECT_LEVEL             none
#define VSF_HID_CFG_TRACE                       DISABLED

#define vsf_heap_malloc                         input_hid_diff_malloc
#define vsf_heap_free                           input_hid_diff_free

#endif
