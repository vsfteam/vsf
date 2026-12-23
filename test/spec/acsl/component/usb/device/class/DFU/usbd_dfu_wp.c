#define VSF_USE_USB_DEVICE                  ENABLED
#define VSF_USBD_CFG_RAW_MODE               DISABLED
#define VSF_USBD_CFG_AUTOSETUP              ENABLED
#define VSF_USBD_CFG_STREAM_EN              DISABLED
#define VSF_USBD_CFG_USE_EDA                DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL          none
#define VSF_USBD_CFG_TRACE                  DISABLED
#define VSF_USBD_CFG_TRACE_SETUP            DISABLED
#define VSF_USBD_CFG_TRACE_EVT              DISABLED
#define VSF_USBD_USE_DFU                    ENABLED

#include "vsf_acsl_usb_cfg.h"
#include "component/usb/device/class/DFU/vsf_usbd_DFU.c"
