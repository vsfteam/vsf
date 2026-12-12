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

/*
 * Implemented capabilities (AT32F43X ERTC):
 * - init/fini, get_configuration, enable/disable, capability
 * - get/set calendar date & time (24-hour BCD format, year 2000..2099)
 * - get_time/set_time (Unix epoch seconds + sub-second ms via ERTC->sbs)
 *
 * Unimplemented / not supported:
 * - Alarm IRQ (ERTCAlarm_IRQn is owned by EXTI line 17), tamper, timestamp,
 *   wakeup timer, and ctrl commands (VSF_ERR_NOT_SUPPORT)
 */

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_RTC == ENABLED

#include "hal/vsf_hal.h"

// HW
#include "hal/driver/vendor_driver.h"
// HW end

/*============================ MACROS ========================================*/

#ifndef VSF_HW_RTC_CFG_MULTI_CLASS
#   define VSF_HW_RTC_CFG_MULTI_CLASS           VSF_RTC_CFG_MULTI_CLASS
#endif

#define VSF_RTC_CFG_IMP_PREFIX                  vsf_hw
#define VSF_RTC_CFG_IMP_UPCASE_PREFIX           VSF_HW

/* AT32F43X ERTC clock & write-protect constants */
#define __VSF_HW_RTC_WP_KEY1                    0xCAU
#define __VSF_HW_RTC_WP_KEY2                    0x53U
#define __VSF_HW_RTC_WP_LOCK                    0xFFU
#define __VSF_HW_RTC_BPDC_ERTCSEL_LICK          2U
#define __VSF_HW_RTC_DIVA_LICK                  124U        /* 40000 / 125 = 320 Hz */
#define __VSF_HW_RTC_DIVB_LICK                  319U        /* 320 / 320 = 1 Hz */
#define __VSF_HW_RTC_DIVA_SHIFT                 16U
#define __VSF_HW_RTC_STS_UPDF_BIT               (1UL << 5)
#define __VSF_HW_RTC_STS_IMEN_SHIFT             7U
#define __VSF_HW_RTC_STS_IMEN_BIT               (1UL << __VSF_HW_RTC_STS_IMEN_SHIFT)
#define __VSF_HW_RTC_SPIN_LIMIT                 2000000U
#define __VSF_HW_RTC_BASE_YEAR                  2000U
#define __VSF_HW_RTC_BCD_HIGH_SHIFT             4U
#define __VSF_HW_RTC_DATE_MON_SHIFT             8U
#define __VSF_HW_RTC_DATE_WK_SHIFT              13U
#define __VSF_HW_RTC_DATE_YEAR_SHIFT            16U
#define __VSF_HW_RTC_TIME_MIN_SHIFT             8U
#define __VSF_HW_RTC_TIME_HOUR_SHIFT            16U

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) {
#if VSF_HW_RTC_CFG_MULTI_CLASS == ENABLED
    vsf_rtc_t                                   vsf_rtc;
#endif
    struct {
        ertc_type                               *reg;
    } hw;
    struct {
        vsf_rtc_isr_t                           isr;
    } irq;
} VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static uint8_t __vsf_hw_rtc_bin_to_bcd(uint8_t val)
{
    return (uint8_t)(((val / 10U) << __VSF_HW_RTC_BCD_HIGH_SHIFT) | (val % 10U));
}

static uint8_t __vsf_hw_rtc_bcd_to_bin(uint8_t bcd)
{
    return (uint8_t)(((bcd >> __VSF_HW_RTC_BCD_HIGH_SHIFT) * 10U) + (bcd & 0x0FU));
}

static bool __vsf_hw_rtc_enter_init(ertc_type *reg)
{
    if (reg->sts_bit.imf == 0U) {
        reg->sts = 0xFFFFFFFFUL;
        uint32_t spin = __VSF_HW_RTC_SPIN_LIMIT;
        // Spin-wait: ERTC init mode entry takes up to 2 ERTC_CLK (~50 us)
        while ((reg->sts_bit.imf == 0U) && (spin > 0U)) {
            spin--;
        }
        return reg->sts_bit.imf != 0U;
    }
    return true;
}

static void __vsf_hw_rtc_exit_init(ertc_type *reg)
{
    reg->sts = ~__VSF_HW_RTC_STS_IMEN_BIT;
}

static bool __vsf_hw_rtc_wait_update(ertc_type *reg)
{
    reg->sts = ~(__VSF_HW_RTC_STS_UPDF_BIT | __VSF_HW_RTC_STS_IMEN_BIT) |
               ((uint32_t)reg->sts_bit.imen << __VSF_HW_RTC_STS_IMEN_SHIFT);
    uint32_t spin = __VSF_HW_RTC_SPIN_LIMIT;
    // Spin-wait: ERTC shadow register sync takes up to 2 RTCCLK cycles (~50 us)
    while ((reg->sts_bit.updf == 0U) && (spin > 0U)) {
        spin--;
    }
    return reg->sts_bit.updf != 0U;
}

static void __vsf_hw_rtc_epoch_to_tm(uint64_t seconds, vsf_rtc_tm_t *rtc_tm)
{
    uint64_t days = seconds / 86400ULL;
    uint32_t secs_of_day = (uint32_t)(seconds % 86400ULL);

    rtc_tm->tm_hour = (uint8_t)(secs_of_day / 3600U);
    rtc_tm->tm_min  = (uint8_t)((secs_of_day % 3600U) / 60U);
    rtc_tm->tm_sec  = (uint8_t)(secs_of_day % 60U);
    /* 1970-01-01 is Thursday (5 in Sunday=1..Saturday=7) */
    rtc_tm->tm_wday = (uint8_t)(((days + 4ULL) % 7ULL) + 1ULL);

    int64_t z = (int64_t)days + 719468LL;
    int64_t era = (z >= 0 ? z : (z - 146096LL)) / 146097LL;
    uint64_t doe = (uint64_t)(z - era * 146097LL);
    uint64_t yoe = (doe - doe / 1460ULL + doe / 36524ULL - doe / 146096ULL) / 365ULL;
    int64_t y = (int64_t)yoe + era * 400LL;
    uint64_t doy = doe - (365ULL * yoe + yoe / 4ULL - yoe / 100ULL);
    uint32_t mp = (uint32_t)((5ULL * doy + 2ULL) / 153ULL);
    rtc_tm->tm_mday = (uint8_t)(doy - (153ULL * mp + 2ULL) / 5ULL + 1ULL);
    rtc_tm->tm_mon  = (uint8_t)(mp < 10U ? mp + 3U : mp - 9U);
    rtc_tm->tm_year = (uint16_t)(y + (rtc_tm->tm_mon <= 2U ? 1LL : 0LL));
    rtc_tm->tm_ms   = 0U;
}

static uint64_t __vsf_hw_rtc_tm_to_epoch(const vsf_rtc_tm_t *rtc_tm)
{
    int64_t y = (int64_t)rtc_tm->tm_year - ((rtc_tm->tm_mon <= 2U) ? 1LL : 0LL);
    int64_t era = (y >= 0 ? y : (y - 399LL)) / 400LL;
    uint64_t yoe = (uint64_t)(y - era * 400LL);
    uint32_t m_adj = (rtc_tm->tm_mon > 2U) ? (uint32_t)(rtc_tm->tm_mon - 3U) : (uint32_t)(rtc_tm->tm_mon + 9U);
    uint64_t doy = (153ULL * m_adj + 2ULL) / 5ULL + rtc_tm->tm_mday - 1ULL;
    uint64_t doe = yoe * 365ULL + yoe / 4ULL - yoe / 100ULL + doy;
    int64_t days = era * 146097LL + (int64_t)doe - 719468LL;
    if (days < 0) {
        days = 0;
    }
    return ((uint64_t)days * 86400ULL) +
           ((uint64_t)rtc_tm->tm_hour * 3600ULL) +
           ((uint64_t)rtc_tm->tm_min * 60ULL) +
           (uint64_t)rtc_tm->tm_sec;
}

static vsf_err_t __vsf_hw_rtc_write_calendar(ertc_type *reg, const vsf_rtc_tm_t *rtc_tm)
{
    if ((rtc_tm->tm_year < __VSF_HW_RTC_BASE_YEAR) || (rtc_tm->tm_year > (__VSF_HW_RTC_BASE_YEAR + 99U))) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    uint8_t wk = (rtc_tm->tm_wday >= 1U && rtc_tm->tm_wday <= 7U) ? rtc_tm->tm_wday : 1U;
    uint32_t time_reg = ((uint32_t)__vsf_hw_rtc_bin_to_bcd(rtc_tm->tm_sec)) |
                        ((uint32_t)__vsf_hw_rtc_bin_to_bcd(rtc_tm->tm_min) << __VSF_HW_RTC_TIME_MIN_SHIFT) |
                        ((uint32_t)__vsf_hw_rtc_bin_to_bcd(rtc_tm->tm_hour) << __VSF_HW_RTC_TIME_HOUR_SHIFT);
    uint32_t date_reg = ((uint32_t)__vsf_hw_rtc_bin_to_bcd(rtc_tm->tm_mday)) |
                        ((uint32_t)__vsf_hw_rtc_bin_to_bcd(rtc_tm->tm_mon) << __VSF_HW_RTC_DATE_MON_SHIFT) |
                        ((uint32_t)wk << __VSF_HW_RTC_DATE_WK_SHIFT) |
                        ((uint32_t)__vsf_hw_rtc_bin_to_bcd((uint8_t)(rtc_tm->tm_year - __VSF_HW_RTC_BASE_YEAR))
                         << __VSF_HW_RTC_DATE_YEAR_SHIFT);

    reg->wp = __VSF_HW_RTC_WP_KEY1;
    reg->wp = __VSF_HW_RTC_WP_KEY2;
    if (!__vsf_hw_rtc_enter_init(reg)) {
        reg->wp = __VSF_HW_RTC_WP_LOCK;
        return VSF_ERR_FAIL;
    }
    reg->time = time_reg;
    reg->date = date_reg;
    __vsf_hw_rtc_exit_init(reg);
    if (reg->ctrl_bit.dren == 0U) {
        (void)__vsf_hw_rtc_wait_update(reg);
    }
    reg->wp = __VSF_HW_RTC_WP_LOCK;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_init)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr,
    vsf_rtc_cfg_t *cfg_ptr
) {
    // no reset: resetting CRM->bpdc wipes backup domain; configure clock and prescalers directly
    VSF_HAL_ASSERT(rtc_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    vsf_hw_peripheral_enable(VSF_HW_EN_PWC);
    PWC->ctrl_bit.bpwen = 1U;

    CRM->ctrlsts_bit.licken = 1U;
    uint32_t spin = __VSF_HW_RTC_SPIN_LIMIT;
    // Spin-wait: LICK internal 40 kHz RC startup takes < 200 us
    while ((CRM->ctrlsts_bit.lickstbl == 0U) && (spin > 0U)) {
        spin--;
    }

    if (CRM->bpdc_bit.ertcsel != __VSF_HW_RTC_BPDC_ERTCSEL_LICK) {
        CRM->bpdc_bit.ertcsel = __VSF_HW_RTC_BPDC_ERTCSEL_LICK;
    }
    CRM->bpdc_bit.ertcen = 1U;

    ertc_type *reg = rtc_ptr->hw.reg;
    reg->wp = __VSF_HW_RTC_WP_KEY1;
    reg->wp = __VSF_HW_RTC_WP_KEY2;
    if (!__vsf_hw_rtc_enter_init(reg)) {
        reg->wp = __VSF_HW_RTC_WP_LOCK;
        return VSF_ERR_FAIL;
    }
    reg->ctrl_bit.hm = 0U;
    reg->div = ((uint32_t)__VSF_HW_RTC_DIVA_LICK << __VSF_HW_RTC_DIVA_SHIFT) | __VSF_HW_RTC_DIVB_LICK;
    __vsf_hw_rtc_exit_init(reg);
    reg->wp = __VSF_HW_RTC_WP_LOCK;

    rtc_ptr->irq.isr = cfg_ptr->isr;

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_fini)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_get_configuration)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr,
    vsf_rtc_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    cfg_ptr->isr = rtc_ptr->irq.isr;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_enable)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);

    CRM->bpdc_bit.ertcen = 1U;
    if (rtc_ptr->hw.reg->ctrl_bit.dren == 0U) {
        (void)__vsf_hw_rtc_wait_update(rtc_ptr->hw.reg);
    }
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_disable)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);

    return fsm_rt_cpl;
}

vsf_rtc_capability_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_capability)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);
    return (vsf_rtc_capability_t) {
        .irq_mask = 0,
    };
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_get)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr,
    vsf_rtc_tm_t *rtc_tm
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);
    VSF_HAL_ASSERT(rtc_tm != NULL);

    ertc_type *reg = rtc_ptr->hw.reg;
    uint32_t sbs = reg->sbs_bit.sbs;
    uint32_t time_val = reg->time;
    uint32_t date_val = reg->date;
    ertc_reg_time_type tm_reg = { .time = time_val };
    ertc_reg_date_type dt_reg = { .date = date_val };

    rtc_tm->tm_sec  = __vsf_hw_rtc_bcd_to_bin((uint8_t)tm_reg.time_bit.s);
    rtc_tm->tm_min  = __vsf_hw_rtc_bcd_to_bin((uint8_t)tm_reg.time_bit.m);
    rtc_tm->tm_hour = __vsf_hw_rtc_bcd_to_bin((uint8_t)tm_reg.time_bit.h);
    rtc_tm->tm_mday = __vsf_hw_rtc_bcd_to_bin((uint8_t)dt_reg.date_bit.d);
    rtc_tm->tm_mon  = __vsf_hw_rtc_bcd_to_bin((uint8_t)dt_reg.date_bit.m);
    rtc_tm->tm_wday = (uint8_t)((dt_reg.date_bit.wk >= 1U && dt_reg.date_bit.wk <= 7U)
                                ? dt_reg.date_bit.wk : 1U);
    rtc_tm->tm_year = (uint16_t)(__VSF_HW_RTC_BASE_YEAR + __vsf_hw_rtc_bcd_to_bin((uint8_t)dt_reg.date_bit.y));
    rtc_tm->tm_ms   = (sbs <= __VSF_HW_RTC_DIVB_LICK)
                          ? (uint16_t)(((__VSF_HW_RTC_DIVB_LICK - sbs) * 1000U) / (__VSF_HW_RTC_DIVB_LICK + 1U))
                          : 0U;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_set)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr,
    const vsf_rtc_tm_t *rtc_tm
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);
    VSF_HAL_ASSERT(rtc_tm != NULL);

    if (!vsf_rtc_tm_is_epoch_time(rtc_tm)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    return __vsf_hw_rtc_write_calendar(rtc_ptr->hw.reg, rtc_tm);
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_get_time)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr,
    vsf_rtc_time_t *second_ptr,
    vsf_rtc_time_t *millisecond_ptr
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);

    vsf_rtc_tm_t rtc_tm;
    vsf_err_t err = VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_get)(rtc_ptr, &rtc_tm);
    if (err != VSF_ERR_NONE) {
        return err;
    }
    if (second_ptr != NULL) {
        *second_ptr = (vsf_rtc_time_t)__vsf_hw_rtc_tm_to_epoch(&rtc_tm);
    }
    if (millisecond_ptr != NULL) {
        *millisecond_ptr = (vsf_rtc_time_t)rtc_tm.tm_ms;
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_set_time)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr,
    vsf_rtc_time_t seconds,
    vsf_rtc_time_t milliseconds
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);
    VSF_UNUSED_PARAM(milliseconds);

    vsf_rtc_tm_t rtc_tm;
    __vsf_hw_rtc_epoch_to_tm((uint64_t)seconds, &rtc_tm);
    return __vsf_hw_rtc_write_calendar(rtc_ptr->hw.reg, &rtc_tm);
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_ctrl)(
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) *rtc_ptr,
    vsf_rtc_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(rtc_ptr != NULL);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

/*============================ INCLUDES ======================================*/

#define VSF_RTC_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_RTC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_RTC_CFG_REIMPLEMENT_API_CTRL              ENABLED

#define VSF_RTC_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t)                                \
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc, __IDX) = {                       \
        .hw = {                                                                 \
            .reg = VSF_MCONNECT(VSF_RTC_CFG_IMP_UPCASE_PREFIX, _RTC, __IDX,     \
                                _REG),                                          \
        },                                                                      \
        __HAL_OP};
#include "hal/driver/common/rtc/rtc_template.inc"

#endif /* VSF_HAL_USE_RTC == ENABLED */
/* EOF */
