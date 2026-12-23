#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
    CHECK(vsf_hw_rtc_init(&vsf_hw_rtc0, &cfg) == VSF_ERR_NONE);
    CHECK(vsf_hw_rtc_enable(&vsf_hw_rtc0) == fsm_rt_cpl);

    s_use_mock_time = true;
    /* 2026-12-20 (Sunday, wDayOfWeek=0) through 2026-12-26 (Saturday, wDayOfWeek=6) */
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
        CHECK(tm.tm_wday >= 1 && tm.tm_wday <= 7);
        CHECK((WORD)(tm.tm_wday - 1) == dow);
        CHECK(vsf_rtc_tm_is_valid(&tm));
        CHECK(vsf_rtc_tm_is_epoch_time(&tm));
        CHECK(tm.tm_year == 2026);
        CHECK(tm.tm_mon == 12);
        CHECK(tm.tm_mday == (uint8_t)(20 + dow));
        CHECK(tm.tm_hour == 12);
        CHECK(tm.tm_min == 34);
        CHECK(tm.tm_sec == 56);
        CHECK(tm.tm_ms == 789);

        /* Multi-class dispatch via vsf_hostos_rtc0 */
        memset(&tm, 0x5A, sizeof(tm));
        CHECK(vsf_rtc_get(&vsf_hostos_rtc0.vsf_rtc, &tm) == VSF_ERR_NONE);
        CHECK(tm.tm_wday == (uint8_t)(dow + 1));
        CHECK((WORD)(tm.tm_wday - 1) == dow);

        /* Remapped vsf_hw_rtc_get and multi-class dispatch via vsf_hw_rtc0 */
        memset(&tm, 0x3C, sizeof(tm));
        CHECK(vsf_hw_rtc_get(&vsf_hw_rtc0, &tm) == VSF_ERR_NONE);
        CHECK(tm.tm_wday == (uint8_t)(dow + 1));
        CHECK((WORD)(tm.tm_wday - 1) == dow);
        CHECK(vsf_rtc_tm_is_valid(&tm));

        memset(&tm, 0xC3, sizeof(tm));
        CHECK(vsf_rtc_get((vsf_rtc_t *)&vsf_hw_rtc0, &tm) == VSF_ERR_NONE);
        CHECK(tm.tm_wday == (uint8_t)(dow + 1));

        /* Round-trip through get_time (mktime) and localtime() */
        vsf_rtc_time_t sec = 0, ms = 0, hw_sec = 0, hw_ms = 0;
        CHECK(vsf_hostos_rtc_get_time(&vsf_hostos_rtc0, &sec, &ms) == VSF_ERR_NONE);
        CHECK(vsf_hw_rtc_get_time(&vsf_hw_rtc0, &hw_sec, &hw_ms) == VSF_ERR_NONE);
        CHECK(sec == hw_sec && ms == 789 && hw_ms == 789);

        time_t t_sec = (time_t)sec;
        struct tm *lt = localtime(&t_sec);
        CHECK(lt != NULL);
        CHECK(lt->tm_wday == (int)dow);
        CHECK((uint8_t)(lt->tm_wday + 1) == tm.tm_wday);
        CHECK((WORD)(tm.tm_wday - 1) == (WORD)lt->tm_wday);
    }

    s_use_mock_time = false;
    CHECK(vsf_hw_rtc_disable(&vsf_hw_rtc0) == fsm_rt_cpl);
    vsf_rtc_fini((vsf_rtc_t *)&vsf_hw_rtc0);
    return 0;
}

static int test_rtc_edge_and_lifecycle(void)
{
    vsf_rtc_cfg_t cfg = { 0 };
    CHECK(vsf_hostos_rtc_init(&vsf_hostos_rtc0, &cfg) == VSF_ERR_NONE);
    CHECK(!vsf_hostos_rtc0.is_enabled);

    /* NULL rtc_tm is accepted without dereferencing */
    s_use_mock_time = true;
    memset(&s_mock_systime, 0, sizeof(s_mock_systime));
    s_mock_systime.wYear = 2026;
    s_mock_systime.wMonth = 12;
    s_mock_systime.wDay = 20;
    s_mock_systime.wDayOfWeek = 0;
    CHECK(vsf_hostos_rtc_get(&vsf_hostos_rtc0, NULL) == VSF_ERR_NONE);

    /* Reading before enable still converts Sunday (0 -> 1) and Saturday (6 -> 7) */
    vsf_rtc_tm_t tm;
    memset(&tm, 0, sizeof(tm));
    CHECK(vsf_hostos_rtc_get(&vsf_hostos_rtc0, &tm) == VSF_ERR_NONE);
    CHECK(tm.tm_wday == 1);
    CHECK(vsf_rtc_tm_is_valid(&tm));

    s_mock_systime.wDay = 26;
    s_mock_systime.wDayOfWeek = 6;
    CHECK(vsf_hw_rtc_get(&vsf_hw_rtc0, &tm) == VSF_ERR_NONE);
    CHECK(tm.tm_wday == 7);
    CHECK(vsf_rtc_tm_is_valid(&tm));

    /* Set is unsupported on Windows hostos RTC */
    CHECK(vsf_hostos_rtc_set(&vsf_hostos_rtc0, &tm) == VSF_ERR_FAIL);
    CHECK(vsf_hw_rtc_set(&vsf_hw_rtc0, &tm) == VSF_ERR_FAIL);

    CHECK(vsf_hostos_rtc_enable(&vsf_hostos_rtc0) == fsm_rt_cpl);
    CHECK(vsf_hostos_rtc0.is_enabled);
    CHECK(vsf_hostos_rtc_disable(&vsf_hostos_rtc0) == fsm_rt_cpl);
    CHECK(!vsf_hostos_rtc0.is_enabled);
    vsf_hostos_rtc_fini(&vsf_hostos_rtc0);
    s_use_mock_time = false;
    return 0;
}

static int test_live_windows_rtc_get(void)
{
    vsf_rtc_cfg_t cfg = { 0 };
    CHECK(vsf_hw_rtc_init(&vsf_hw_rtc0, &cfg) == VSF_ERR_NONE);
    CHECK(vsf_hw_rtc_enable(&vsf_hw_rtc0) == fsm_rt_cpl);

    s_use_mock_time = false;
    SYSTEMTIME before_st, after_st;
    vsf_rtc_tm_t hostos_tm, hw_tm;
    vsf_rtc_time_t live_sec = 0, live_ms = 0;

    memset(&hostos_tm, 0, sizeof(hostos_tm));
    memset(&hw_tm, 0, sizeof(hw_tm));

    GetLocalTime(&before_st);
    CHECK(vsf_hostos_rtc_get(&vsf_hostos_rtc0, &hostos_tm) == VSF_ERR_NONE);
    CHECK(vsf_hw_rtc_get(&vsf_hw_rtc0, &hw_tm) == VSF_ERR_NONE);
    CHECK(vsf_hw_rtc_get_time(&vsf_hw_rtc0, &live_sec, &live_ms) == VSF_ERR_NONE);
    GetLocalTime(&after_st);

    uint8_t exp_before = (uint8_t)(before_st.wDayOfWeek + 1);
    uint8_t exp_after = (uint8_t)(after_st.wDayOfWeek + 1);

    CHECK(hostos_tm.tm_wday >= 1 && hostos_tm.tm_wday <= 7);
    CHECK(hw_tm.tm_wday >= 1 && hw_tm.tm_wday <= 7);
    CHECK(hostos_tm.tm_wday == exp_before || hostos_tm.tm_wday == exp_after);
    CHECK(hw_tm.tm_wday == exp_before || hw_tm.tm_wday == exp_after);
    CHECK((WORD)(hw_tm.tm_wday - 1) == before_st.wDayOfWeek ||
          (WORD)(hw_tm.tm_wday - 1) == after_st.wDayOfWeek);
    CHECK(vsf_rtc_tm_is_valid(&hostos_tm));
    CHECK(vsf_rtc_tm_is_valid(&hw_tm));
    CHECK(vsf_rtc_tm_is_epoch_time(&hw_tm));
    CHECK(live_ms <= 999);

    time_t live_t = (time_t)live_sec;
    struct tm *lt = localtime(&live_t);
    CHECK(lt != NULL);
    CHECK((uint8_t)(lt->tm_wday + 1) == exp_before ||
          (uint8_t)(lt->tm_wday + 1) == exp_after);

    CHECK(vsf_hw_rtc_disable(&vsf_hw_rtc0) == fsm_rt_cpl);
    vsf_rtc_fini((vsf_rtc_t *)&vsf_hw_rtc0);
    return 0;
}

int main(void)
{
    vsf_arch_init();
    if (test_wday_0_to_6_mapping() != 0) {
        return EXIT_FAILURE;
    }
    if (test_rtc_edge_and_lifecycle() != 0) {
        return EXIT_FAILURE;
    }
    if (test_live_windows_rtc_get() != 0) {
        return EXIT_FAILURE;
    }
    printf("PASS win_rtc_wday\n");
    return EXIT_SUCCESS;
}
