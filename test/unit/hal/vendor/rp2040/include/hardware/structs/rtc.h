#ifndef _HARDWARE_STRUCTS_RTC_H
#define _HARDWARE_STRUCTS_RTC_H

#include <stdint.h>

typedef struct rtc_hw {
    volatile uint32_t clkdiv_m1;
    volatile uint32_t setup_0;
    volatile uint32_t setup_1;
    volatile uint32_t ctrl;
    volatile uint32_t irq_setup_0;
    volatile uint32_t irq_setup_1;
    volatile uint32_t rtc_1;
    volatile uint32_t rtc_0;
    volatile uint32_t intr;
    volatile uint32_t inte;
    volatile uint32_t intf;
    volatile uint32_t ints;
} rtc_hw_t;

extern rtc_hw_t g_mock_rp2040_rtc_hw;

#endif
