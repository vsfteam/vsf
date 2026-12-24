/* @acsl-json {"unit": "hal_win_rtc", "description": "Windows hostos RTC wDayOfWeek (0..6) to VSF tm_wday (1..7) bijection WP/RTE + revert/shift mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/hal/driver/x86/win/rtc", "-DVSF_USE_TRACE=DISABLED", "-DVSF_USE_KERNEL=DISABLED", "-DVSF_USE_HEAP=DISABLED", "-DVSF_USE_POOL=DISABLED", "-DVSF_USE_FIFO=DISABLED", "-DVSF_USE_STREAM=DISABLED", "-DVSF_USE_SIMPLE_STREAM=DISABLED"], "wp_args": ["-acsl-import", "test/spec/acsl/hal/driver/x86/win/rtc/win_rtc_contracts.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["vsf_hostos_rtc_init", "vsf_hostos_rtc_fini", "vsf_hostos_rtc_enable", "vsf_hostos_rtc_disable", "vsf_hostos_rtc_get", "vsf_hostos_rtc_set"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "revert_wday_0_to_7", "file": "source/hal/driver/x86/win/rtc/rtc.c", "old": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek + 1);", "new": "rtc_tm->tm_wday = system_time.wDayOfWeek == 0 ? 7 : system_time.wDayOfWeek;"}, {"name": "wday_no_plus_one", "file": "source/hal/driver/x86/win/rtc/rtc.c", "old": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek + 1);", "new": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek);"}, {"name": "wday_plus_two", "file": "source/hal/driver/x86/win/rtc/rtc.c", "old": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek + 1);", "new": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek + 2);"}, {"name": "enable_stays_false", "file": "source/hal/driver/x86/win/rtc/rtc.c", "old": "rtc_ptr->is_enabled = true;", "new": "rtc_ptr->is_enabled = false;"}]} */
#include "hal/vsf_hal.h"

#define VSF_HOSTOS_RTC_COUNT                    1
#define VSF_HOSTOS_RTC_PREFIX                   vsf_hw
#define VSF_HOSTOS_RTC_UPCASE_PREFIX            VSF_HW
#define VSF_HW_RTC_COUNT                        1

#define VSF_RTC_CFG_DEC_PREFIX                  vsf_hostos
#define VSF_RTC_CFG_DEC_UPCASE_PREFIX           VSF_HOSTOS
#include "hal/driver/common/rtc/rtc_template.h"

#define VSF_RTC_CFG_DEC_PREFIX                  VSF_HOSTOS_RTC_PREFIX
#define VSF_RTC_CFG_DEC_UPCASE_PREFIX           VSF_HOSTOS_RTC_UPCASE_PREFIX
#define VSF_RTC_CFG_DEC_REMAP                   ENABLED
#define VSF_RTC_CFG_DEC_REMAP_PREFIX            vsf_remapped
#include "hal/driver/common/rtc/rtc_template.h"

#include "hal/driver/x86/win/rtc/rtc.c"
