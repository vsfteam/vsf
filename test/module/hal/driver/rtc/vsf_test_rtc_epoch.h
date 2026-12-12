#ifndef __VSF_TEST_RTC_EPOCH_H__
#define __VSF_TEST_RTC_EPOCH_H__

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

#ifndef VSF_TEST_RTC_EPOCH_ENABLE
#if defined(VSF_TEST_RTC_ENABLE) && (VSF_TEST_RTC_ENABLE == DISABLED)
#define VSF_TEST_RTC_EPOCH_ENABLE DISABLED
#elif defined(VSF_HAL_USE_RTC) && (VSF_HAL_USE_RTC == ENABLED)
#define VSF_TEST_RTC_EPOCH_ENABLE ENABLED
#else
#define VSF_TEST_RTC_EPOCH_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_RTC_EPOCH_CASE_COUNT
#define VSF_TEST_RTC_EPOCH_CASE_COUNT 1
#endif
#ifndef VSF_TEST_RTC_EPOCH_SUITE_TIMEOUT_MS
#define VSF_TEST_RTC_EPOCH_SUITE_TIMEOUT_MS 5000u
#endif
#ifndef VSF_TEST_RTC_EPOCH_BUSY_WAIT_MS
#define VSF_TEST_RTC_EPOCH_BUSY_WAIT_MS 1100
#endif

#ifndef VSF_TEST_RTC_EPOCH_SET_SECONDS
#define VSF_TEST_RTC_EPOCH_SET_SECONDS 1700000000
#endif

#ifndef VSF_TEST_RTC_EPOCH_MS_IRRELEVANT
#define VSF_TEST_RTC_EPOCH_MS_IRRELEVANT 0xFF
#endif

#ifndef VSF_TEST_RTC_EPOCH_PARAMS_INIT
#define VSF_TEST_RTC_EPOCH_PARAMS_INIT { .idx = 0, .rtc_idx = 0 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_rtc_epoch_params_t {
    uint8_t idx;
    uint8_t rtc_idx;
} vsf_test_rtc_epoch_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_rtc_epoch;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_rtc_epoch_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_RTC_EPOCH_H__ */
/* EOF */
