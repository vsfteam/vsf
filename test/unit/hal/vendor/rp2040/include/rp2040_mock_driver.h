#ifdef __VSF_HEADER_ONLY_SHOW_ARCH_INFO__

#   ifdef __LINUX__
#       define VSF_ARCH_PRI_NUM         1
#       define VSF_ARCH_PRI_BIT         1
#   else
#       define VSF_ARCH_PRI_NUM         4
#       define VSF_ARCH_PRI_BIT         2
#   endif
#   define VSF_DEV_SWI_NUM              3

#elif !defined(__VSF_HAL_SHOW_VENDOR_INFO__)
#ifndef __RP2040_MOCK_DRIVER_H__
#define __RP2040_MOCK_DRIVER_H__

#include "rp2040_mock_vendor.h"
#include "hal/driver/RaspberryPi/RP2040/rtc/rtc.h"
#include "hal/driver/common/template/vsf_template_rtc.h"

#define VSF_RTC_CFG_DEC_PREFIX          vsf_hw
#define VSF_RTC_CFG_DEC_UPCASE_PREFIX   VSF_HW
#include "hal/driver/common/rtc/rtc_template.h"

#endif /* __RP2040_MOCK_DRIVER_H__ */
#endif
