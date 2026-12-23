#define VSF_RTC_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"
#include "rtc_eva_builtins.h"

#include "hal/driver/common/rtc/rtc_common.c"

static void __vsf_rtc_eva_check(int weekday)
{
    vsf_rtc_tm_t rtc = {
        .tm_year = 1970,
        .tm_mon = 1,
        .tm_mday = 3,
        .tm_wday = (uint8_t)weekday,
    };
    _Bool valid = vsf_rtc_tm_is_valid(&rtc);
    _Bool epoch_time = vsf_rtc_tm_is_epoch_time(&rtc);
    Frama_C_show_each_rtc_return(rtc.tm_wday, valid, epoch_time);
    if (valid) {
        Frama_C_show_each_rtc_valid_accept(rtc.tm_wday);
    } else {
        Frama_C_show_each_rtc_valid_reject(rtc.tm_wday);
    }
    if (epoch_time) {
        Frama_C_show_each_rtc_epoch_accept(rtc.tm_wday);
    } else {
        Frama_C_show_each_rtc_epoch_reject(rtc.tm_wday);
    }
}

int main(void)
{
    int weekday = Frama_C_interval(7, 8);
    if (weekday == 7) {
        __vsf_rtc_eva_check(weekday);
    } else {
        __vsf_rtc_eva_check(weekday);
    }
    return 0;
}
