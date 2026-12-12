#ifndef __VSF_TEST_WDT_BASIC_H__
#define __VSF_TEST_WDT_BASIC_H__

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

#ifndef VSF_TEST_WDT_BASIC_ENABLE
#if defined(VSF_TEST_WDT_ENABLE) && (VSF_TEST_WDT_ENABLE == DISABLED)
#define VSF_TEST_WDT_BASIC_ENABLE DISABLED
#elif defined(VSF_HAL_USE_WDT) && (VSF_HAL_USE_WDT == ENABLED)
#define VSF_TEST_WDT_BASIC_ENABLE ENABLED
#else
#define VSF_TEST_WDT_BASIC_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_WDT_BASIC_CASE_COUNT
#define VSF_TEST_WDT_BASIC_CASE_COUNT 1
#endif
#ifndef VSF_TEST_WDT_BASIC_SUITE_TIMEOUT_MS
#define VSF_TEST_WDT_BASIC_SUITE_TIMEOUT_MS 5000u
#endif
#ifndef VSF_TEST_WDT_BASIC_BUSY_WAIT_MS
#define VSF_TEST_WDT_BASIC_BUSY_WAIT_MS 10
#endif

#ifndef VSF_TEST_WDT_BASIC_SUPPORT_RESET_SOC
#define VSF_TEST_WDT_BASIC_SUPPORT_RESET_SOC 1
#endif

#ifndef VSF_TEST_WDT_BASIC_SUPPORT_DISABLE
#define VSF_TEST_WDT_BASIC_SUPPORT_DISABLE 0
#endif

#ifndef VSF_TEST_WDT_BASIC_MODE
#define VSF_TEST_WDT_BASIC_MODE (VSF_WDT_MODE_NO_EARLY_WAKEUP | VSF_WDT_MODE_RESET_SOC)
#endif

#ifndef VSF_TEST_WDT_BASIC_PARAMS_INIT
#define VSF_TEST_WDT_BASIC_PARAMS_INIT { .idx = 0, .timeout_ms = 500, .feed_count = 2, .feed_interval_ms = 10 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_wdt_basic_params_t {
    uint8_t idx;
    uint16_t timeout_ms;
    uint8_t feed_count;
    uint16_t feed_interval_ms;
} vsf_test_wdt_basic_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_wdt_basic;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_wdt_basic_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_WDT_BASIC_H__ */
/* EOF */
