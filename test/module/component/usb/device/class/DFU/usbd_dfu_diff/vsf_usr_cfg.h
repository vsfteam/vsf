#ifndef VSF_USBD_DFU_DIFF_CFG_H
#define VSF_USBD_DFU_DIFF_CFG_H

#include <assert.h>

#define VSF_ASSERT(expr)                    assert(expr)
#define VSF_USE_KERNEL                      DISABLED
#define VSF_USE_HEAP                        DISABLED
#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_USE_DFU                    ENABLED
#define VSF_USBD_CFG_RAW_MODE               DISABLED
#define VSF_USBD_CFG_USE_EDA                DISABLED
#define VSF_USBD_CFG_STREAM_EN              DISABLED
#define VSF_USBD_CFG_AUTOSETUP              DISABLED
#define VSF_HAL_USE_USBD                    ENABLED

#endif
