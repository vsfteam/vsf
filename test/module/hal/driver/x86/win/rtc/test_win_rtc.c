#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/vsf_hal.h"
#include "service/vsf_service.h"
#include <Windows.h>

static SYSTEMTIME s_mock_systime;
static bool s_use_mock_time = false;

static void WINAPI test_mock_get_local_time(LPSYSTEMTIME lpSystemTime)
{
    if (s_use_mock_time) {
        *lpSystemTime = s_mock_systime;
    } else {
        GetLocalTime(lpSystemTime);
    }
}

#define GetLocalTime test_mock_get_local_time
#include "hal/driver/x86/win/rtc/rtc.c"
#undef GetLocalTime

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #cond);  \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static int test_wday_0_to_6_mapping(void)
{
    vsf_rtc_cfg_t cfg = { 0 };
    CHECK(vsf_hostos_rtc_init(&vsf_hostos_rtc0, &cfg) == VSF_ERR_NONE);
    CHECK(vsf_hostos_rtc_enable(&vsf_hostos_rtc0) == fsm_rt_cpl);

    s_use_mock_time = true;
    for (WORD dow = 0; dow <= 6; dow++) {
        memset(&s_mock_systime, 0, sizeof(s_mock_systime));
        s_mock_systime.wYear = 2026;
        s_mock_systime.wMonth = 12;
        s_mock_systime.wDay = (WORD)(20 + dow);
        s_mock_systime.wDayOfWeek = dow;
        s_mock_systime.wHour = 12;
        s_mock_systime.wMinute = 34;
        s_mock_systime.wSecond = 56;
        s_mock_systime.wMilliseconds = 789;

        vsf_rtc_tm_t tm;
        memset(&tm, 0xA5, sizeof(tm));
        CHECK(vsf_hostos_rtc_get(&vsf_hostos_rtc0, &tm) == VSF_ERR_NONE);
        CHECK(tm.tm_wday == (uint8_t)(dow + 1));
        CHECK(vsf_rtc_tm_is_valid(&tm));
        CHECK(tm.tm_year == 2026);
        CHECK(tm.tm_mon == 12);
        CHECK(tm.tm_mday == (uint8_t)(20 + dow));
        CHECK(tm.tm_hour == 12);
        CHECK(tm.tm_min == 34);
        CHECK(tm.tm_sec == 56);
        CHECK(tm.tm_ms == 789);

        memset(&tm, 0x5A, sizeof(tm));
        CHECK(vsf_rtc_get(&vsf_hostos_rtc0.vsf_rtc, &tm) == VSF_ERR_NONE);
        CHECK(tm.tm_wday == (uint8_t)(dow + 1));
    }

    s_use_mock_time = false;
    SYSTEMTIME live_st;
    GetLocalTime(&live_st);
    vsf_rtc_tm_t live_tm;
    memset(&live_tm, 0, sizeof(live_tm));
    CHECK(vsf_hostos_rtc_get(&vsf_hostos_rtc0, &live_tm) == VSF_ERR_NONE);
    CHECK(live_tm.tm_wday >= 1 && live_tm.tm_wday <= 7);
    CHECK(live_tm.tm_wday == (uint8_t)(live_st.wDayOfWeek + 1) ||
          live_st.wHour == 23);
    CHECK(vsf_rtc_tm_is_valid(&live_tm));

    CHECK(vsf_hostos_rtc_disable(&vsf_hostos_rtc0) == fsm_rt_cpl);
    vsf_hostos_rtc_fini(&vsf_hostos_rtc0);
    return 0;
}

int main(void)
{
    vsf_arch_init();
    if (test_wday_0_to_6_mapping() != 0) {
        return EXIT_FAILURE;
    }
    printf("PASS win_rtc_wday\n");
    return EXIT_SUCCESS;
}
