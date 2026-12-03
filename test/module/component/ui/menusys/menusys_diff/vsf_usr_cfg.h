#ifndef VSF_MENUSYS_DIFF_CFG_H
#define VSF_MENUSYS_DIFF_CFG_H

#include <stdint.h>

extern void menusys_diff_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            menusys_diff_assert_fail(#expr, __FILE__, __LINE__);                \
        }                                                                       \
    } while (0)

#define VSF_UI_ASSERT(expr)                     VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_UI                              ENABLED
#define VSF_USE_MENUSYS                         ENABLED
#define VSF_USE_TINY_GUI                        DISABLED
#define VSF_USE_DISP                            DISABLED
#define VSF_HAL_USE_FB                          DISABLED

#endif
