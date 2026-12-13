#ifndef VSF_DWCOTG_DIFF_CFG_H
#define VSF_DWCOTG_DIFF_CFG_H

#include <stdbool.h>
#include <stdint.h>

extern void dwcotg_diff_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            dwcotg_diff_assert_fail(#expr, __FILE__, __LINE__);                 \
        }                                                                       \
    } while (0)

#define VSF_USB_ASSERT(expr)                    VSF_ASSERT(expr)
#define VSF_HAL_ASSERT(expr)                    VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_HAL_USE_USBD                        ENABLED
#define VSF_USE_USB_DEVICE                      ENABLED
#define VSF_USBD_USE_DCD_DWCOTG                 ENABLED
#define VSF_DWCOTG_DCD_CFG_EP_NUM               8

#endif
