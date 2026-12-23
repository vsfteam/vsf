#ifdef __VSF_HEADER_ONLY_SHOW_ARCH_INFO__

#   ifdef __LINUX__
#       define VSF_ARCH_PRI_NUM         1
#       define VSF_ARCH_PRI_BIT         1
#   else
#       define VSF_ARCH_PRI_NUM         16
#       define VSF_ARCH_PRI_BIT         4
#   endif
#   define VSF_DEV_SWI_NUM              9

#elif !defined(__VSF_HAL_SHOW_VENDOR_INFO__)
#ifndef __M480_MOCK_DRIVER_H__
#define __M480_MOCK_DRIVER_H__

#include "hal/driver/Nuvoton/M480/M484/device.h"
#include "hal/driver/Nuvoton/M480/common/usart/usart.h"

#endif /* __M480_MOCK_DRIVER_H__ */
#endif
