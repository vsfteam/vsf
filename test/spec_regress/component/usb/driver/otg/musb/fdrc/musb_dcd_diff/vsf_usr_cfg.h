#ifndef VSF_MUSB_DCD_DIFF_CFG_H
#define VSF_MUSB_DCD_DIFF_CFG_H

#include <stdbool.h>
#include <stdint.h>

extern void musb_test_assert_fail(const char *file, int line, const char *expr);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            musb_test_assert_fail(__FILE__, __LINE__, #expr);                   \
        }                                                                       \
    } while (0)

#define VSF_USB_ASSERT(expr)                VSF_ASSERT(expr)

#define VSF_USE_KERNEL                      DISABLED
#define VSF_USE_HEAP                        DISABLED
#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_USE_DCD_MUSB_FDRC          ENABLED
#define VSF_HAL_USE_USBD                    ENABLED
#define VSF_MUSB_FDRC_DCD_CFG_BGTRACE_SIZE  0
#define VSF_MUSB_FDRC_DYNAMIC_FIFO          1

#if !defined(MUSB_TEST_INDEX)
#   define VSF_MUSB_FDRC_NO_EP_IDX          1
#endif

#endif
