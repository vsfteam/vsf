#ifndef __VSF_TEST_RTC_SET_GET_H__
#define __VSF_TEST_RTC_SET_GET_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#if defined(__has_include)
#if __has_include("test_params_generated.h")
#include "test_params_generated.h"
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_RTC_SET_GET_ENABLE
#if defined(VSF_TEST_RTC_ENABLE) && (VSF_TEST_RTC_ENABLE == DISABLED)
#define VSF_TEST_RTC_SET_GET_ENABLE DISABLED
#elif defined(VSF_HAL_USE_RTC) && (VSF_HAL_USE_RTC == ENABLED)
#define VSF_TEST_RTC_SET_GET_ENABLE ENABLED
#else
#define VSF_TEST_RTC_SET_GET_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_RTC_SET_GET_CASE_COUNT
#define VSF_TEST_RTC_SET_GET_CASE_COUNT 1
#endif
#ifndef VSF_TEST_RTC_SET_GET_SUITE_TIMEOUT_MS
#define VSF_TEST_RTC_SET_GET_SUITE_TIMEOUT_MS 5000u
#endif
#ifndef VSF_TEST_RTC_SET_GET_TM_MON
#define VSF_TEST_RTC_SET_GET_TM_MON 1
#endif
#ifndef VSF_TEST_RTC_SET_GET_TM_HOUR
#define VSF_TEST_RTC_SET_GET_TM_HOUR 12
#endif
#ifndef VSF_TEST_RTC_SET_GET_TM_SEC
#define VSF_TEST_RTC_SET_GET_TM_SEC 0
#endif
#ifndef VSF_TEST_RTC_SET_GET_TM_MS
#define VSF_TEST_RTC_SET_GET_TM_MS 0
#endif
#ifndef VSF_TEST_RTC_SET_GET_TM_WDAY
#define VSF_TEST_RTC_SET_GET_TM_WDAY 1
#endif
#ifndef VSF_TEST_RTC_SET_GET_TM_YEAR
#define VSF_TEST_RTC_SET_GET_TM_YEAR 2024
#endif
#ifndef VSF_TEST_RTC_SET_GET_TM_MDAY
#define VSF_TEST_RTC_SET_GET_TM_MDAY 1
#endif
#ifndef VSF_TEST_RTC_SET_GET_TM_MIN
#define VSF_TEST_RTC_SET_GET_TM_MIN 0
#endif
#ifndef VSF_TEST_RTC_SET_GET_BUSY_WAIT_MS
#define VSF_TEST_RTC_SET_GET_BUSY_WAIT_MS 100
#endif
#ifndef VSF_TEST_RTC_SET_GET_PARAMS_INIT
#define VSF_TEST_RTC_SET_GET_PARAMS_INIT { .idx = 0, .rtc_idx = 0 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_rtc_set_get_params_t {
    uint8_t idx;
    uint8_t rtc_idx;
} vsf_test_rtc_set_get_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_rtc_set_get;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_rtc_set_get_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_RTC_SET_GET_H__ */
/* EOF */
