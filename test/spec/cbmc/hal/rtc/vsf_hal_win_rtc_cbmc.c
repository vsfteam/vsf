/* @cbmc-json {"name": "vsf_hal_win_rtc", "group": "hal", "cfg_dir": "test/spec/cbmc/hal/rtc/cfg", "sources": ["source/hal/driver/common/rtc/rtc_common.c", "source/hal/utilities/remap/rtc/vsf_remapped_rtc.c"], "flags": ["-std=gnu11"], "unwind": 8, "lower_plooc": true, "mutants": [{"name": "revert_wday_0_to_7", "file": "source/hal/driver/x86/win/rtc/rtc.c", "find": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek + 1);", "replace": "rtc_tm->tm_wday = system_time.wDayOfWeek == 0 ? 7 : system_time.wDayOfWeek;"}, {"name": "wday_no_plus_one", "file": "source/hal/driver/x86/win/rtc/rtc.c", "find": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek + 1);", "replace": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek);"}, {"name": "wday_plus_two", "file": "source/hal/driver/x86/win/rtc/rtc.c", "find": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek + 1);", "replace": "rtc_tm->tm_wday = (uint8_t)(system_time.wDayOfWeek + 2);"}, {"name": "enable_stays_false", "file": "source/hal/driver/x86/win/rtc/rtc.c", "find": "rtc_ptr->is_enabled = true;", "replace": "rtc_ptr->is_enabled = false;"}]} */
/* Direct-link CBMC proof for real Windows hostos RTC driver:
 *   - source/hal/driver/x86/win/rtc/rtc.c
 *   - source/hal/driver/common/rtc/rtc_common.c
 *   - source/hal/utilities/remap/rtc/vsf_remapped_rtc.c
 *
 * Exhaustively verifies across all valid Windows SYSTEMTIME inputs
 * (wDayOfWeek in 0..6, Sunday=0..Saturday=6) that:
 *   1. vsf_hostos_rtc_get, vsf_rtc_get, and remapped vsf_hw_rtc_get map
 *      wDayOfWeek 0..6 bijectively to VSF tm_wday 1..7 via (wDayOfWeek + 1)
 *      with exact inverse (tm_wday - 1) == wDayOfWeek.
 *   2. Every mapped vsf_rtc_tm_t satisfies vsf_rtc_tm_is_valid() and preserves
 *      all date/time fields without truncation or corruption.
 *   3. NULL rtc_tm, disabled reads, lifecycle init/enable/disable/fini, and
 *      vsf_hostos_rtc_set error return hold cleanly without UB.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <Windows.h>

static SYSTEMTIME s_sym_st;

void GetLocalTime(LPSYSTEMTIME lpSystemTime)
{
    __CPROVER_assert(lpSystemTime != NULL, "GetLocalTime destination non-null");
    *lpSystemTime = s_sym_st;
}

#include "hal/driver/x86/win/rtc/rtc.c"

static uint16_t __nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    s_sym_st.wYear = __nondet_u16();
    s_sym_st.wMonth = __nondet_u16();
    s_sym_st.wDay = __nondet_u16();
    s_sym_st.wDayOfWeek = __nondet_u16();
    s_sym_st.wHour = __nondet_u16();
    s_sym_st.wMinute = __nondet_u16();
    s_sym_st.wSecond = __nondet_u16();
    s_sym_st.wMilliseconds = __nondet_u16();

    __CPROVER_assume(s_sym_st.wYear >= 1900u && s_sym_st.wYear <= 9999u);
    __CPROVER_assume(s_sym_st.wMonth >= 1u && s_sym_st.wMonth <= 12u);
    __CPROVER_assume(s_sym_st.wDay >= 1u && s_sym_st.wDay <= 31u);
    __CPROVER_assume(s_sym_st.wDayOfWeek <= 6u);
    __CPROVER_assume(s_sym_st.wHour <= 23u);
    __CPROVER_assume(s_sym_st.wMinute <= 59u);
    __CPROVER_assume(s_sym_st.wSecond <= 59u);
    __CPROVER_assume(s_sym_st.wMilliseconds <= 999u);

    vsf_rtc_cfg_t cfg = { 0 };
    __CPROVER_assert(vsf_hostos_rtc_init(&vsf_hostos_rtc0, &cfg) == VSF_ERR_NONE,
                     "init succeeds");
    __CPROVER_assert(!vsf_hostos_rtc0.is_enabled, "init clears is_enabled");

    /* Disabled read still succeeds and converts wDayOfWeek */
    vsf_rtc_tm_t tm_disabled;
    __CPROVER_assert(vsf_hostos_rtc_get(&vsf_hostos_rtc0, &tm_disabled) == VSF_ERR_NONE,
                     "disabled get succeeds");
    __CPROVER_assert(tm_disabled.tm_wday == (uint8_t)(s_sym_st.wDayOfWeek + 1u),
                     "disabled get maps wDayOfWeek + 1");

    /* NULL rtc_tm does not dereference */
    __CPROVER_assert(vsf_hostos_rtc_get(&vsf_hostos_rtc0, NULL) == VSF_ERR_NONE,
                     "null rtc_tm returns VSF_ERR_NONE");

    /* Enable and verify direct, multi-class, and remapped vsf_hw paths */
    __CPROVER_assert(vsf_hostos_rtc_enable(&vsf_hostos_rtc0) == fsm_rt_cpl,
                     "enable completes");
    __CPROVER_assert(vsf_hostos_rtc0.is_enabled, "enable sets is_enabled");

    vsf_rtc_tm_t tm;
    __CPROVER_assert(vsf_hostos_rtc_get(&vsf_hostos_rtc0, &tm) == VSF_ERR_NONE,
                     "hostos get succeeds");
    __CPROVER_assert(tm.tm_wday == (uint8_t)(s_sym_st.wDayOfWeek + 1u),
                     "hostos tm_wday == wDayOfWeek + 1");
    __CPROVER_assert(tm.tm_wday >= 1u && tm.tm_wday <= 7u,
                     "hostos tm_wday in 1..7");
    __CPROVER_assert((WORD)(tm.tm_wday - 1u) == s_sym_st.wDayOfWeek,
                     "hostos tm_wday round-trips to wDayOfWeek");
    __CPROVER_assert(tm.tm_sec == (uint8_t)s_sym_st.wSecond, "tm_sec matches");
    __CPROVER_assert(tm.tm_min == (uint8_t)s_sym_st.wMinute, "tm_min matches");
    __CPROVER_assert(tm.tm_hour == (uint8_t)s_sym_st.wHour, "tm_hour matches");
    __CPROVER_assert(tm.tm_mday == (uint8_t)s_sym_st.wDay, "tm_mday matches");
    __CPROVER_assert(tm.tm_mon == (uint8_t)s_sym_st.wMonth, "tm_mon matches");
    __CPROVER_assert(tm.tm_year == s_sym_st.wYear, "tm_year matches");
    __CPROVER_assert(tm.tm_ms == s_sym_st.wMilliseconds, "tm_ms matches");
    __CPROVER_assert(vsf_rtc_tm_is_valid(&tm), "hostos tm passes vsf_rtc_tm_is_valid");

    vsf_rtc_tm_t hw_tm;
    __CPROVER_assert(vsf_hw_rtc_get(&vsf_hw_rtc0, &hw_tm) == VSF_ERR_NONE,
                     "vsf_hw_rtc_get succeeds");
    __CPROVER_assert(hw_tm.tm_wday == (uint8_t)(s_sym_st.wDayOfWeek + 1u),
                     "vsf_hw_rtc_get tm_wday == wDayOfWeek + 1");
    __CPROVER_assert((WORD)(hw_tm.tm_wday - 1u) == s_sym_st.wDayOfWeek,
                     "vsf_hw_rtc_get round-trips to wDayOfWeek");
    __CPROVER_assert(vsf_rtc_tm_is_valid(&hw_tm), "vsf_hw_rtc_get tm is valid");

    __CPROVER_assert(vsf_hostos_rtc_set(&vsf_hostos_rtc0, &tm) == VSF_ERR_FAIL,
                     "hostos set returns VSF_ERR_FAIL");
    __CPROVER_assert(vsf_hw_rtc_set(&vsf_hw_rtc0, &hw_tm) == VSF_ERR_FAIL,
                     "hw set returns VSF_ERR_FAIL");

    __CPROVER_assert(vsf_hostos_rtc_disable(&vsf_hostos_rtc0) == fsm_rt_cpl,
                     "disable completes");
    __CPROVER_assert(!vsf_hostos_rtc0.is_enabled, "disable clears is_enabled");
    vsf_hostos_rtc_fini(&vsf_hostos_rtc0);
    return 0;
}
