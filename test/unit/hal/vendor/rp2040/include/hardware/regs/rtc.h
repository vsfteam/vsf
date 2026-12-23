#ifndef _HARDWARE_REGS_RTC_H
#define _HARDWARE_REGS_RTC_H

#define RTC_CTRL_RTC_ENABLE_BITS            (1u << 0)
#define RTC_CTRL_RTC_ACTIVE_BITS            (1u << 1)
#define RTC_CTRL_LOAD_BITS                  (1u << 4)

#define RTC_SETUP_0_DAY_LSB                 0u
#define RTC_SETUP_0_MONTH_LSB               8u
#define RTC_SETUP_0_YEAR_LSB                12u

#define RTC_SETUP_1_SEC_LSB                 0u
#define RTC_SETUP_1_MIN_LSB                 8u
#define RTC_SETUP_1_HOUR_LSB                16u
#define RTC_SETUP_1_DOTW_LSB                24u

#define RTC_RTC_0_SEC_LSB                   0u
#define RTC_RTC_0_MIN_LSB                   8u
#define RTC_RTC_0_HOUR_LSB                  16u
#define RTC_RTC_0_DOTW_LSB                  24u

#define RTC_RTC_1_DAY_LSB                   0u
#define RTC_RTC_1_MONTH_LSB                 8u
#define RTC_RTC_1_YEAR_LSB                  12u

#define RTC_IRQ_SETUP_0_DAY_LSB             0u
#define RTC_IRQ_SETUP_0_MONTH_LSB           8u
#define RTC_IRQ_SETUP_0_YEAR_LSB            12u
#define RTC_IRQ_SETUP_0_DAY_ENA_BITS        (1u << 24)
#define RTC_IRQ_SETUP_0_MONTH_ENA_BITS      (1u << 25)
#define RTC_IRQ_SETUP_0_YEAR_ENA_BITS       (1u << 26)
#define RTC_IRQ_SETUP_0_MATCH_ENA_BITS      (1u << 28)

#define RTC_IRQ_SETUP_1_SEC_LSB             0u
#define RTC_IRQ_SETUP_1_MIN_LSB             8u
#define RTC_IRQ_SETUP_1_HOUR_LSB            16u
#define RTC_IRQ_SETUP_1_DOTW_LSB            24u
#define RTC_IRQ_SETUP_1_SEC_ENA_BITS        (1u << 28)
#define RTC_IRQ_SETUP_1_MIN_ENA_BITS        (1u << 29)
#define RTC_IRQ_SETUP_1_HOUR_ENA_BITS       (1u << 30)
#define RTC_IRQ_SETUP_1_DOTW_ENA_BITS       (1u << 31)

#define RTC_INTE_RTC_BITS                   (1u << 0)

#endif
