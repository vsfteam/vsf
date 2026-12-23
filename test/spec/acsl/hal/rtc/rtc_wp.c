#define VSF_RTC_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

/*@ predicate rtc_range{L}(vsf_rtc_tm_t *tm, integer first_year) =
      0 <= tm->tm_sec <= 59 &&
      0 <= tm->tm_min <= 59 &&
      0 <= tm->tm_hour <= 23 &&
      1 <= tm->tm_mday <= 31 &&
      1 <= tm->tm_wday <= 7 &&
      1 <= tm->tm_mon <= 12 &&
      first_year <= tm->tm_year;

    predicate rtc_fields_initialized{L}(vsf_rtc_tm_t *tm) =
      \initialized(&tm->tm_sec) && \initialized(&tm->tm_min) &&
      \initialized(&tm->tm_hour) && \initialized(&tm->tm_mday) &&
      \initialized(&tm->tm_wday) && \initialized(&tm->tm_mon) &&
      \initialized(&tm->tm_year);
*/

/*@ requires \valid_read(rtc_tm);
    requires rtc_fields_initialized(rtc_tm);
    assigns \nothing;
    ensures range: \result <==> rtc_range(rtc_tm, 1900);
*/
static bool _vsf_rtc_is_valid(const vsf_rtc_tm_t *rtc_tm);

/*@ requires \valid_read(rtc_tm);
    requires rtc_fields_initialized(rtc_tm);
    assigns \nothing;
    ensures range: \result <==> rtc_range(rtc_tm, 1900);
*/
bool vsf_rtc_tm_is_valid(const vsf_rtc_tm_t *rtc_tm);

/*@ requires \valid_read(rtc_tm);
    requires rtc_fields_initialized(rtc_tm);
    assigns \nothing;
    ensures range: \result <==> rtc_range(rtc_tm, 1970);
*/
bool vsf_rtc_tm_is_epoch_time(const vsf_rtc_tm_t *rtc_tm);

#include "hal/driver/common/rtc/rtc_common.c"
