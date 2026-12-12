#ifndef __VSF_TEST_TIMER_ASYNC_H__
#define __VSF_TEST_TIMER_ASYNC_H__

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

#ifndef VSF_TEST_TIMER_ASYNC_ENABLE
#if defined(VSF_TEST_TIMER_ENABLE) && (VSF_TEST_TIMER_ENABLE == DISABLED)
#define VSF_TEST_TIMER_ASYNC_ENABLE DISABLED
#elif defined(VSF_HAL_USE_TIMER) && (VSF_HAL_USE_TIMER == ENABLED)
#define VSF_TEST_TIMER_ASYNC_ENABLE ENABLED
#else
#define VSF_TEST_TIMER_ASYNC_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_TIMER_ASYNC_CASE_COUNT
#define VSF_TEST_TIMER_ASYNC_CASE_COUNT 1
#endif
#ifndef VSF_TEST_TIMER_ASYNC_SUITE_TIMEOUT_MS
#define VSF_TEST_TIMER_ASYNC_SUITE_TIMEOUT_MS 10000u
#endif
#ifndef VSF_TEST_TIMER_ASYNC_TIMEOUT_MS
#define VSF_TEST_TIMER_ASYNC_TIMEOUT_MS 150
#endif

#ifndef VSF_TEST_TIMER_ASYNC_PERIOD_TIMEOUT_MS
#define VSF_TEST_TIMER_ASYNC_PERIOD_TIMEOUT_MS 200
#endif

#ifndef VSF_TEST_TIMER_ASYNC_STOP_TIMEOUT_MS
#define VSF_TEST_TIMER_ASYNC_STOP_TIMEOUT_MS 50
#endif

#ifndef VSF_TEST_TIMER_ASYNC_EXPECTED_BITLEN
#define VSF_TEST_TIMER_ASYNC_EXPECTED_BITLEN 32
#endif

#ifndef VSF_TEST_TIMER_ASYNC_MIN_CHANNEL_COUNT
#define VSF_TEST_TIMER_ASYNC_MIN_CHANNEL_COUNT 1
#endif

#ifndef VSF_TEST_TIMER_ASYNC_PRIO
#define VSF_TEST_TIMER_ASYNC_PRIO vsf_arch_prio_1
#endif

#ifndef VSF_TEST_TIMER_ASYNC_MODE
#define VSF_TEST_TIMER_ASYNC_MODE (VSF_TIMER_CHANNEL_MODE_BASE | VSF_TIMER_BASE_CONTINUES)
#endif

#ifndef VSF_TEST_TIMER_ASYNC_MAX_COUNTER
#define VSF_TEST_TIMER_ASYNC_MAX_COUNTER 255
#endif

#ifndef VSF_TEST_TIMER_ASYNC_PERIOD_US
#define VSF_TEST_TIMER_ASYNC_PERIOD_US 10000
#endif

#ifndef VSF_TEST_TIMER_ASYNC_COUNT
#define VSF_TEST_TIMER_ASYNC_COUNT 10
#endif

#ifndef VSF_TEST_TIMER_ASYNC_PARAMS_INIT
#define VSF_TEST_TIMER_ASYNC_PARAMS_INIT { .idx = 0, .timer_idx = 0, .channel = 0, .period_us = 10000 }
#endif

/*============================ TYPES =========================================*/

#if (VSF_TEST_TIMER_ASYNC_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED)
typedef struct vsf_test_timer_async_data_t {
    volatile uint8_t counter;
} vsf_test_timer_async_data_t;
#endif

typedef struct vsf_test_timer_async_params_t {
    uint8_t idx;
    uint8_t timer_idx;
    uint8_t channel;
    uint32_t period_us;
} vsf_test_timer_async_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_timer_async;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_timer_async_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_TIMER_ASYNC_H__ */
/* EOF */
