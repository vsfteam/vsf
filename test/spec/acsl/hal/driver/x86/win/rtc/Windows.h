#ifndef VSF_ACSL_WIN_RTC_WINDOWS_H
#define VSF_ACSL_WIN_RTC_WINDOWS_H

#include <stdint.h>

typedef uint16_t WORD;

typedef struct _SYSTEMTIME {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME, *PSYSTEMTIME, *LPSYSTEMTIME;

/*@ ghost extern SYSTEMTIME vsf_acsl_win_systime; */

/*@ requires \valid(lpSystemTime);
    requires \separated(lpSystemTime, &vsf_acsl_win_systime);
    assigns *lpSystemTime \from vsf_acsl_win_systime;
    ensures lpSystemTime->wYear == vsf_acsl_win_systime.wYear;
    ensures lpSystemTime->wMonth == vsf_acsl_win_systime.wMonth;
    ensures lpSystemTime->wDayOfWeek == vsf_acsl_win_systime.wDayOfWeek;
    ensures lpSystemTime->wDay == vsf_acsl_win_systime.wDay;
    ensures lpSystemTime->wHour == vsf_acsl_win_systime.wHour;
    ensures lpSystemTime->wMinute == vsf_acsl_win_systime.wMinute;
    ensures lpSystemTime->wSecond == vsf_acsl_win_systime.wSecond;
    ensures lpSystemTime->wMilliseconds == vsf_acsl_win_systime.wMilliseconds;
*/
extern void GetLocalTime(LPSYSTEMTIME lpSystemTime);

#endif
