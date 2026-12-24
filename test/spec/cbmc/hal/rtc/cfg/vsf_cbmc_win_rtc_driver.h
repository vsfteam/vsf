#if !defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__) && !defined(__VSF_HAL_SHOW_VENDOR_INFO__)

#ifndef VSF_CBMC_WIN_RTC_DRIVER_H
#define VSF_CBMC_WIN_RTC_DRIVER_H

#include "hal/driver/common/template/vsf_template_rtc.h"

#define VSF_RTC_CFG_DEC_PREFIX          vsf_hostos
#define VSF_RTC_CFG_DEC_UPCASE_PREFIX   VSF_HOSTOS
#include "hal/driver/common/rtc/rtc_template.h"

#ifndef VSF_HOSTOS_RTC_PREFIX
#   define VSF_HOSTOS_RTC_PREFIX        vsf_hw
#   define VSF_HOSTOS_RTC_UPCASE_PREFIX VSF_HW
#   ifndef VSF_HW_RTC_COUNT
#       define VSF_HW_RTC_COUNT         VSF_HOSTOS_RTC_COUNT
#   endif
#endif

#define VSF_RTC_CFG_DEC_PREFIX          VSF_HOSTOS_RTC_PREFIX
#define VSF_RTC_CFG_DEC_UPCASE_PREFIX   VSF_HOSTOS_RTC_UPCASE_PREFIX
#define VSF_RTC_CFG_DEC_REMAP           ENABLED
#define VSF_RTC_CFG_DEC_REMAP_PREFIX    vsf_remapped
#include "hal/driver/common/rtc/rtc_template.h"

#endif

#endif
