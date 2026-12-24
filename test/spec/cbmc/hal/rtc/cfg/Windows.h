#ifndef VSF_CBMC_WIN_RTC_WINDOWS_H
#define VSF_CBMC_WIN_RTC_WINDOWS_H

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

extern void GetLocalTime(LPSYSTEMTIME lpSystemTime);

#endif
