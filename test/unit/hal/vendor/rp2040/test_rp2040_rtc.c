/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#include "hal/vsf_hal.h"
#include "rp2040_mock_vendor.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

rtc_hw_t g_mock_rp2040_rtc_hw;
resets_hw_t g_mock_rp2040_resets_hw;
int g_mock_rp2040_nvic_enable_calls = 0;
int g_mock_rp2040_nvic_disable_calls = 0;
int g_mock_rp2040_nvic_prio_calls = 0;

static void init_mock_rtc(void)
{
    memset(&g_mock_rp2040_rtc_hw, 0, sizeof(g_mock_rp2040_rtc_hw));
    memset(&g_mock_rp2040_resets_hw, 0, sizeof(g_mock_rp2040_resets_hw));
    g_mock_rp2040_resets_hw.reset = (1u << RESET_RTC);
    g_mock_rp2040_resets_hw.reset_done = (1u << RESET_RTC);
    g_mock_rp2040_nvic_enable_calls = 0;
    g_mock_rp2040_nvic_disable_calls = 0;
    g_mock_rp2040_nvic_prio_calls = 0;

    vsf_rtc_cfg_t cfg = { 0 };
    (void)vsf_hw_rtc_init(&vsf_hw_rtc0, &cfg);
}

static int test_dotw_get_mapping(void)
{
    init_mock_rtc();

    for (uint8_t hw_dotw = 0; hw_dotw <= 6; hw_dotw++) {
        g_mock_rp2040_rtc_hw.rtc_1 = (2026u << RTC_RTC_1_YEAR_LSB)
                                   | (12u   << RTC_RTC_1_MONTH_LSB)
                                   | (23u   << RTC_RTC_1_DAY_LSB);
        g_mock_rp2040_rtc_hw.rtc_0 = ((uint32_t)hw_dotw << RTC_RTC_0_DOTW_LSB)
                                   | (10u << RTC_RTC_0_HOUR_LSB)
                                   | (20u << RTC_RTC_0_MIN_LSB)
                                   | (30u << RTC_RTC_0_SEC_LSB);

        vsf_rtc_tm_t tm = { 0 };
        if (vsf_hw_rtc_get(&vsf_hw_rtc0, &tm) != VSF_ERR_NONE) {
            fprintf(stderr, "FAIL rp2040_rtc_dotw_get: get failed for hw_dotw=%u\n", hw_dotw);
            return 1;
        }
        if (tm.tm_wday != (uint8_t)(hw_dotw + 1u)) {
            fprintf(stderr, "FAIL rp2040_rtc_dotw_get: hw_dotw=%u -> tm_wday=%u (expected %u)\n",
                    hw_dotw, tm.tm_wday, (unsigned)(hw_dotw + 1u));
            return 1;
        }
    }

    printf("PASS rp2040_rtc_dotw_get\n");
    return 0;
}

static int test_dotw_roundtrip(void)
{
    init_mock_rtc();

    for (uint8_t wday = 1; wday <= 7; wday++) {
        vsf_rtc_tm_t set_tm = {
            .tm_year = 2026,
            .tm_mon  = 12,
            .tm_mday = 20 + wday,
            .tm_wday = wday,
            .tm_hour = 14,
            .tm_min  = 35,
            .tm_sec  = 42,
        };
        if (vsf_hw_rtc_set(&vsf_hw_rtc0, &set_tm) != VSF_ERR_NONE) {
            fprintf(stderr, "FAIL rp2040_rtc_dotw_roundtrip: set failed for wday=%u\n", wday);
            return 1;
        }

        uint8_t hw_setup_dotw = (uint8_t)((g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_DOTW_LSB) & 0x7u);
        if (hw_setup_dotw != (uint8_t)(wday - 1u)) {
            fprintf(stderr, "FAIL rp2040_rtc_dotw_roundtrip: wday=%u wrote hw_dotw=%u (expected %u)\n",
                    wday, hw_setup_dotw, (unsigned)(wday - 1u));
            return 1;
        }

        vsf_rtc_tm_t get_tm = { 0 };
        if (vsf_hw_rtc_get(&vsf_hw_rtc0, &get_tm) != VSF_ERR_NONE) {
            fprintf(stderr, "FAIL rp2040_rtc_dotw_roundtrip: get failed for wday=%u\n", wday);
            return 1;
        }
        if (get_tm.tm_wday != wday ||
            get_tm.tm_year != set_tm.tm_year ||
            get_tm.tm_mon  != set_tm.tm_mon  ||
            get_tm.tm_mday != set_tm.tm_mday ||
            get_tm.tm_hour != set_tm.tm_hour ||
            get_tm.tm_min  != set_tm.tm_min  ||
            get_tm.tm_sec  != set_tm.tm_sec) {
            fprintf(stderr, "FAIL rp2040_rtc_dotw_roundtrip: mismatch for wday=%u (got %u)\n",
                    wday, get_tm.tm_wday);
            return 1;
        }
    }

    /* Out-of-range tm_wday (0 and 8) must clamp hardware DOTW to 0 rather than underflow to 7 */
    vsf_rtc_tm_t oob_tm = {
        .tm_year = 2026,
        .tm_mon  = 1,
        .tm_mday = 1,
        .tm_wday = 0,
    };
    if (vsf_hw_rtc_set(&vsf_hw_rtc0, &oob_tm) != VSF_ERR_NONE ||
        ((g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_DOTW_LSB) & 0x7u) != 0u) {
        fprintf(stderr, "FAIL rp2040_rtc_dotw_roundtrip: tm_wday=0 did not clamp to hw_dotw=0\n");
        return 1;
    }

    oob_tm.tm_wday = 8;
    if (vsf_hw_rtc_set(&vsf_hw_rtc0, &oob_tm) != VSF_ERR_NONE ||
        ((g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_DOTW_LSB) & 0x7u) != 0u) {
        fprintf(stderr, "FAIL rp2040_rtc_dotw_roundtrip: tm_wday=8 did not clamp to hw_dotw=0\n");
        return 1;
    }

    printf("PASS rp2040_rtc_dotw_roundtrip\n");
    return 0;
}

static int test_epoch_and_alarm_dotw(void)
{
    init_mock_rtc();

    /* 1970-01-01 00:00:00 UTC is Thursday (hw DOTW=4, VSF tm_wday=5) */
    if (vsf_hw_rtc_set_time(&vsf_hw_rtc0, 0ULL, 0ULL) != VSF_ERR_NONE) {
        return 1;
    }
    uint8_t hw_thu = (uint8_t)((g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_DOTW_LSB) & 0x7u);
    vsf_rtc_tm_t tm = { 0 };
    if (vsf_hw_rtc_get(&vsf_hw_rtc0, &tm) != VSF_ERR_NONE ||
        hw_thu != 4u || tm.tm_wday != 5u ||
        tm.tm_year != 1970u || tm.tm_mon != 1u || tm.tm_mday != 1u) {
        fprintf(stderr, "FAIL rp2040_rtc_epoch_alarm: epoch 0 hw=%u wday=%u\n",
                hw_thu, tm.tm_wday);
        return 1;
    }

    /* 1970-01-04 00:00:00 UTC is Sunday (hw DOTW=0, VSF tm_wday=1) */
    if (vsf_hw_rtc_set_time(&vsf_hw_rtc0, 3ULL * 86400ULL, 0ULL) != VSF_ERR_NONE ||
        ((g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_DOTW_LSB) & 0x7u) != 0u ||
        vsf_hw_rtc_get(&vsf_hw_rtc0, &tm) != VSF_ERR_NONE ||
        tm.tm_wday != 1u) {
        fprintf(stderr, "FAIL rp2040_rtc_epoch_alarm: Sunday check failed\n");
        return 1;
    }

    /* Alarm ctrl must convert VSF 1..7 tm_wday to 0..6 hardware DOTW */
    for (uint8_t wday = 1; wday <= 7; wday++) {
        vsf_rtc_tm_t alarm_tm = {
            .tm_year = 2026,
            .tm_mon  = 12,
            .tm_mday = 23,
            .tm_wday = wday,
            .tm_hour = 8,
            .tm_min  = 0,
            .tm_sec  = 0,
        };
        if (vsf_hw_rtc_ctrl(&vsf_hw_rtc0, VSF_RTC_CTRL_SET_ALARM, &alarm_tm) != VSF_ERR_NONE) {
            return 1;
        }
        uint8_t alarm_dotw = (uint8_t)((g_mock_rp2040_rtc_hw.irq_setup_1 >> RTC_IRQ_SETUP_1_DOTW_LSB) & 0x7u);
        if (alarm_dotw != (uint8_t)(wday - 1u)) {
            fprintf(stderr, "FAIL rp2040_rtc_epoch_alarm: alarm wday=%u -> hw_dotw=%u\n",
                    wday, alarm_dotw);
            return 1;
        }
    }

    printf("PASS rp2040_rtc_epoch_alarm\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_dotw_get_mapping() | test_dotw_roundtrip() | test_epoch_and_alarm_dotw();
    }
    if (strcmp(argv[1], "dotw_get") == 0) {
        return test_dotw_get_mapping();
    }
    if (strcmp(argv[1], "dotw_roundtrip") == 0) {
        return test_dotw_roundtrip();
    }
    if (strcmp(argv[1], "epoch_and_alarm") == 0) {
        return test_epoch_and_alarm_dotw();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
