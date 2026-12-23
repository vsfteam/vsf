#ifndef __VSF_DWCOTG_UNIT_CFG_H__
#define __VSF_DWCOTG_UNIT_CFG_H__

#include <stdbool.h>
#include <stdint.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void usb_unit_assert_fail(const char *expr, const char *file, int line);
extern bool dwcotg_test_dma_addr_is_valid(const void *addr);

#define VSF_ASSERT(expr)                                                \
    do {                                                                \
        if (!(expr)) {                                                  \
            usb_unit_assert_fail(#expr, __FILE__, __LINE__);            \
        }                                                               \
    } while (0)

#define VSF_USB_ASSERT(expr)                VSF_ASSERT(expr)
#define VSF_HAL_ASSERT(expr)                VSF_ASSERT(expr)

#define VSF_USE_KERNEL                      DISABLED
#define VSF_USE_HEAP                        DISABLED
#define VSF_USE_TRACE                       DISABLED
#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_USE_DCD_DWCOTG             ENABLED
#define VSF_DWCOTG_DCD_CFG_EP_NUM           4
#define VSF_DWCOTG_DCD_CFG_DMA_ADDR_IS_VALID(__ADDR)                    \
    dwcotg_test_dma_addr_is_valid((const void *)(__ADDR))

#endif
