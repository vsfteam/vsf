#ifndef __RP2040_MOCK_VENDOR_H__
#define __RP2040_MOCK_VENDOR_H__

#include <stdint.h>
#include "hardware/structs/rtc.h"
#include "hardware/regs/rtc.h"
#include "hardware/structs/resets.h"
#include "hardware/regs/resets.h"

typedef int32_t IRQn_Type;

#define RTC_IRQ_IRQn    25

extern int g_mock_rp2040_nvic_enable_calls;
extern int g_mock_rp2040_nvic_disable_calls;
extern int g_mock_rp2040_nvic_prio_calls;

static inline void NVIC_SetPriority(IRQn_Type irqn, uint32_t prio)
{
    (void)irqn;
    (void)prio;
    g_mock_rp2040_nvic_prio_calls++;
}

static inline void NVIC_EnableIRQ(IRQn_Type irqn)
{
    (void)irqn;
    g_mock_rp2040_nvic_enable_calls++;
}

static inline void NVIC_DisableIRQ(IRQn_Type irqn)
{
    (void)irqn;
    g_mock_rp2040_nvic_disable_calls++;
}

static inline void tight_loop_contents(void)
{
    if (g_mock_rp2040_rtc_hw.ctrl & RTC_CTRL_LOAD_BITS) {
        uint32_t year  = (g_mock_rp2040_rtc_hw.setup_0 >> RTC_SETUP_0_YEAR_LSB)  & 0xFFFu;
        uint32_t month = (g_mock_rp2040_rtc_hw.setup_0 >> RTC_SETUP_0_MONTH_LSB) & 0xFu;
        uint32_t day   = (g_mock_rp2040_rtc_hw.setup_0 >> RTC_SETUP_0_DAY_LSB)   & 0x1Fu;
        uint32_t dotw  = (g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_DOTW_LSB)  & 0x7u;
        uint32_t hour  = (g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_HOUR_LSB)  & 0x1Fu;
        uint32_t min   = (g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_MIN_LSB)   & 0x3Fu;
        uint32_t sec   = (g_mock_rp2040_rtc_hw.setup_1 >> RTC_SETUP_1_SEC_LSB)   & 0x3Fu;

        g_mock_rp2040_rtc_hw.rtc_1 = (year  << RTC_RTC_1_YEAR_LSB)
                                   | (month << RTC_RTC_1_MONTH_LSB)
                                   | (day   << RTC_RTC_1_DAY_LSB);
        g_mock_rp2040_rtc_hw.rtc_0 = (dotw  << RTC_RTC_0_DOTW_LSB)
                                   | (hour  << RTC_RTC_0_HOUR_LSB)
                                   | (min   << RTC_RTC_0_MIN_LSB)
                                   | (sec   << RTC_RTC_0_SEC_LSB);
        g_mock_rp2040_rtc_hw.ctrl &= ~RTC_CTRL_LOAD_BITS;
    }

    if (g_mock_rp2040_rtc_hw.ctrl & RTC_CTRL_RTC_ENABLE_BITS) {
        g_mock_rp2040_rtc_hw.ctrl |= RTC_CTRL_RTC_ACTIVE_BITS;
    } else {
        g_mock_rp2040_rtc_hw.ctrl &= ~RTC_CTRL_RTC_ACTIVE_BITS;
    }
}

#endif /* __RP2040_MOCK_VENDOR_H__ */
