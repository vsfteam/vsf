/* @acsl-json {"unit": "system_rtc", "description": "RTC date/epoch validity WP/RTE + boundary mutants", "mode": "wp", "wp_args": ["-wp-rte"], "functions": ["_vsf_rtc_is_valid", "vsf_rtc_tm_is_valid", "vsf_rtc_tm_is_epoch_time"], "provers": "qed,alt-ergo", "timeout": 5, "mutants": [{"name": "weekday_6", "file": "source/hal/driver/common/rtc/rtc_common.c", "old": "rtc_tm->tm_wday > 7", "new": "rtc_tm->tm_wday > 6"}, {"name": "epoch_1900", "file": "source/hal/driver/common/rtc/rtc_common.c", "old": "rtc_tm->tm_year < 1970", "new": "rtc_tm->tm_year < 1900"}]} */
#define VSF_RTC_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"
#include "hal/driver/common/rtc/rtc_common.c"
