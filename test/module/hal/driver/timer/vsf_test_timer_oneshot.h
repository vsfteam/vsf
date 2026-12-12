#ifndef __VSF_TEST_TIMER_ONESHOT_H__
#define __VSF_TEST_TIMER_ONESHOT_H__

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

#ifndef VSF_TEST_TIMER_ONESHOT_ENABLE
#if defined(VSF_TEST_TIMER_ENABLE) && (VSF_TEST_TIMER_ENABLE == DISABLED)
#define VSF_TEST_TIMER_ONESHOT_ENABLE DISABLED
#elif defined(VSF_HAL_USE_TIMER) && (VSF_HAL_USE_TIMER == ENABLED)
#define VSF_TEST_TIMER_ONESHOT_ENABLE ENABLED
#else
#define VSF_TEST_TIMER_ONESHOT_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_TIMER_ONESHOT_CASE_COUNT
#define VSF_TEST_TIMER_ONESHOT_CASE_COUNT 1
#endif
#ifndef VSF_TEST_TIMER_ONESHOT_SUITE_TIMEOUT_MS
#define VSF_TEST_TIMER_ONESHOT_SUITE_TIMEOUT_MS 5000u
#endif
#ifndef VSF_TEST_TIMER_ONESHOT_TIMEOUT_MS
#define VSF_TEST_TIMER_ONESHOT_TIMEOUT_MS 150
#endif

#ifndef VSF_TEST_TIMER_ONESHOT_EXPECTED_BITLEN
#define VSF_TEST_TIMER_ONESHOT_EXPECTED_BITLEN 32
#endif

#ifndef VSF_TEST_TIMER_ONESHOT_MIN_CHANNEL_COUNT
#define VSF_TEST_TIMER_ONESHOT_MIN_CHANNEL_COUNT 1
#endif

#ifndef VSF_TEST_TIMER_ONESHOT_PRIO
#define VSF_TEST_TIMER_ONESHOT_PRIO vsf_arch_prio_1
#endif

#ifndef VSF_TEST_TIMER_ONESHOT_MODE
#define VSF_TEST_TIMER_ONESHOT_MODE (VSF_TIMER_CHANNEL_MODE_BASE | VSF_TIMER_BASE_ONESHOT)
#endif

#ifndef VSF_TEST_TIMER_ONESHOT_PERIOD_US
#define VSF_TEST_TIMER_ONESHOT_PERIOD_US 50000
#endif

#ifndef VSF_TEST_TIMER_ONESHOT_PARAMS_INIT
#define VSF_TEST_TIMER_ONESHOT_PARAMS_INIT { .idx = 0, .timer_idx = 0, .channel = 0, .period_us = 50000 }
#endif

/*============================ TYPES =========================================*/

#if (VSF_TEST_TIMER_ONESHOT_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED)
typedef struct vsf_test_timer_oneshot_data_t {
    volatile bool fired;
} vsf_test_timer_oneshot_data_t;
#endif

typedef struct vsf_test_timer_oneshot_params_t {
    uint8_t idx;
    uint8_t timer_idx;
    uint8_t channel;
    uint32_t period_us;
} vsf_test_timer_oneshot_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_timer_oneshot;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_timer_oneshot_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_TIMER_ONESHOT_H__ */
/* EOF */
