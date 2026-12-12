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

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_RTC == ENABLED

#include "hal/vsf_hal.h"
#include "esp_timer.h"
#include <sys/time.h>
#include <time.h>

/*
 * Hardware Capabilities:
 * - ESP-IDF RTC wall-clock backed by hardware RTC slow-clock timer and newlib
 *   gettimeofday/settimeofday with microsecond resolution.
 * Implemented Scope:
 * - init, fini, get_configuration, enable, disable, capability, get, set,
 *   get_time, set_time, and VSF_RTC_IRQ_MASK_ALARM callback via esp_timer.
 * TODO Gaps:
 * - No dedicated alarm-match timestamp setter in vsf_template_rtc.h; alarm
 *   callback fires one-shot via esp_timer after enable when ISR is registered.
 */

/*============================ MACROS ========================================*/

#ifndef VSF_HW_RTC_CFG_MULTI_CLASS
#define VSF_HW_RTC_CFG_MULTI_CLASS VSF_RTC_CFG_MULTI_CLASS
#endif

#define VSF_RTC_CFG_IMP_PREFIX        vsf_hw
#define VSF_RTC_CFG_IMP_UPCASE_PREFIX VSF_HW

#define __VSF_HW_RTC_ALARM_DELAY_US   5000ULL

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) {
#if VSF_HW_RTC_CFG_MULTI_CLASS == ENABLED
    vsf_rtc_t vsf_rtc;
#endif
    vsf_rtc_cfg_t cfg;
    esp_timer_handle_t alarm_timer;
    struct {
        bool is_initialized;
        bool is_enabled;
    } state;
} VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t);

/*============================ PROTOTYPES ====================================*/

static void __vsf_hw_rtc_alarm_cb(void *arg);
static void __vsf_hw_rtc_teardown(vsf_hw_rtc_t *rtc_ptr);
static int64_t __vsf_hw_rtc_days_from_civil(int year, unsigned month, unsigned day);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_rtc_alarm_cb(void *arg)
{
    vsf_hw_rtc_t *rtc_ptr = (vsf_hw_rtc_t *)arg;
    if ((rtc_ptr == NULL) || !rtc_ptr->state.is_enabled) {
        return;
    }
    if (rtc_ptr->cfg.isr.handler_fn != NULL) {
        rtc_ptr->cfg.isr.handler_fn(rtc_ptr->cfg.isr.target_ptr, (vsf_rtc_t *)rtc_ptr, VSF_RTC_IRQ_MASK_ALARM);
    }
}

static void __vsf_hw_rtc_teardown(vsf_hw_rtc_t *rtc_ptr)
{
    if (rtc_ptr->alarm_timer != NULL) {
        (void)esp_timer_stop(rtc_ptr->alarm_timer);
        (void)esp_timer_delete(rtc_ptr->alarm_timer);
        rtc_ptr->alarm_timer = NULL;
    }
    rtc_ptr->state.is_enabled = false;
    rtc_ptr->state.is_initialized = false;
}

/* Howard Hinnant's civil-to-days algorithm (UTC, avoids local TZ dependence). */
static int64_t __vsf_hw_rtc_days_from_civil(int year, unsigned month, unsigned day)
{
    year -= (month <= 2u) ? 1 : 0;
    int64_t era = ((year >= 0) ? year : (year - 399)) / 400;
    unsigned yoe = (unsigned)(year - (int)(era * 400));
    unsigned doy = (153u * (month + ((month > 2u) ? (unsigned)(-3) : 9u)) + 2u) / 5u + day - 1u;
    unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097LL + (int64_t)doe - 719468LL;
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_init)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr,
                                                          vsf_rtc_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    __vsf_hw_rtc_teardown(rtc_ptr);

    const esp_timer_create_args_t timer_args = {
        .callback = __vsf_hw_rtc_alarm_cb,
        .arg = rtc_ptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "vsf_rtc",
        .skip_unhandled_events = false,
    };
    if (esp_timer_create(&timer_args, &rtc_ptr->alarm_timer) != ESP_OK) {
        rtc_ptr->alarm_timer = NULL;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    rtc_ptr->cfg = *cfg_ptr;
    rtc_ptr->state.is_initialized = true;
    rtc_ptr->state.is_enabled = false;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_fini)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    __vsf_hw_rtc_teardown(rtc_ptr);
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX,
                       _rtc_get_configuration)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr,
                                               vsf_rtc_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = rtc_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_enable)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    if (!rtc_ptr->state.is_initialized) {
        return fsm_rt_err;
    }
    rtc_ptr->state.is_enabled = true;
    if ((rtc_ptr->alarm_timer != NULL) && (rtc_ptr->cfg.isr.handler_fn != NULL)) {
        (void)esp_timer_stop(rtc_ptr->alarm_timer);
        (void)esp_timer_start_once(rtc_ptr->alarm_timer, __VSF_HW_RTC_ALARM_DELAY_US);
    }
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_disable)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    rtc_ptr->state.is_enabled = false;
    if (rtc_ptr->alarm_timer != NULL) {
        (void)esp_timer_stop(rtc_ptr->alarm_timer);
    }
    return fsm_rt_cpl;
}

vsf_rtc_capability_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX,
                                  _rtc_capability)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    return (vsf_rtc_capability_t){
        .irq_mask = VSF_RTC_IRQ_MASK_ALARM,
    };
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_get)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr,
                                                         vsf_rtc_tm_t *rtc_tm_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    VSF_HAL_ASSERT(NULL != rtc_tm_ptr);

    struct timeval tv;
    if (gettimeofday(&tv, NULL) != 0) {
        return VSF_ERR_FAIL;
    }

    time_t sec = tv.tv_sec;
    struct tm tm_utc;
    if (gmtime_r(&sec, &tm_utc) == NULL) {
        return VSF_ERR_FAIL;
    }

    rtc_tm_ptr->tm_sec = (uint8_t)tm_utc.tm_sec;
    rtc_tm_ptr->tm_min = (uint8_t)tm_utc.tm_min;
    rtc_tm_ptr->tm_hour = (uint8_t)tm_utc.tm_hour;
    rtc_tm_ptr->tm_mday = (uint8_t)tm_utc.tm_mday;
    rtc_tm_ptr->tm_wday = (uint8_t)(tm_utc.tm_wday + 1);
    rtc_tm_ptr->tm_mon = (uint8_t)(tm_utc.tm_mon + 1);
    rtc_tm_ptr->tm_year = (uint16_t)(tm_utc.tm_year + 1900);
    rtc_tm_ptr->tm_ms = (uint16_t)(tv.tv_usec / 1000);
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_set)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr,
                                                         const vsf_rtc_tm_t *rtc_tm_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    VSF_HAL_ASSERT(NULL != rtc_tm_ptr);

    if ((rtc_tm_ptr->tm_mon < 1u) || (rtc_tm_ptr->tm_mon > 12u) || (rtc_tm_ptr->tm_mday < 1u) ||
        (rtc_tm_ptr->tm_mday > 31u) || (rtc_tm_ptr->tm_hour > 23u) || (rtc_tm_ptr->tm_min > 59u) ||
        (rtc_tm_ptr->tm_sec > 59u) || (rtc_tm_ptr->tm_ms > 999u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    int64_t days = __vsf_hw_rtc_days_from_civil((int)rtc_tm_ptr->tm_year, (unsigned)rtc_tm_ptr->tm_mon,
                                                (unsigned)rtc_tm_ptr->tm_mday);
    int64_t sec = days * 86400LL + (int64_t)rtc_tm_ptr->tm_hour * 3600LL + (int64_t)rtc_tm_ptr->tm_min * 60LL +
                  (int64_t)rtc_tm_ptr->tm_sec;

    struct timeval tv = {
        .tv_sec = (time_t)sec,
        .tv_usec = (suseconds_t)((uint32_t)rtc_tm_ptr->tm_ms * 1000u),
    };
    return (settimeofday(&tv, NULL) == 0) ? VSF_ERR_NONE : VSF_ERR_FAIL;
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_get_time)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr,
                                                              vsf_rtc_time_t *second_ptr,
                                                              vsf_rtc_time_t *millisecond_ptr)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    VSF_HAL_ASSERT((NULL != second_ptr) || (NULL != millisecond_ptr));

    struct timeval tv;
    if (gettimeofday(&tv, NULL) != 0) {
        return VSF_ERR_FAIL;
    }
    if (second_ptr != NULL) {
        *second_ptr = (vsf_rtc_time_t)tv.tv_sec;
    }
    if (millisecond_ptr != NULL) {
        *millisecond_ptr = (vsf_rtc_time_t)(tv.tv_usec / 1000);
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_set_time)(VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t) * rtc_ptr,
                                                              vsf_rtc_time_t seconds, vsf_rtc_time_t milliseconds)
{
    VSF_HAL_ASSERT(NULL != rtc_ptr);
    if (milliseconds >= 1000u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    struct timeval tv = {
        .tv_sec = (time_t)seconds,
        .tv_usec = (suseconds_t)(milliseconds * 1000u),
    };
    return (settimeofday(&tv, NULL) == 0) ? VSF_ERR_NONE : VSF_ERR_FAIL;
}

/*============================ INCLUDES ======================================*/

#define VSF_RTC_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_RTC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED

// clang-format off
#define VSF_RTC_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc_t)                                \
    VSF_MCONNECT(VSF_RTC_CFG_IMP_PREFIX, _rtc, __IDX) = {                       \
        __HAL_OP};
// clang-format on

#include "hal/driver/common/rtc/rtc_template.inc"

#endif  // VSF_HAL_USE_RTC
/* EOF */
