#ifndef __VSF_TEST_TIMER_PERIODIC_H__
#define __VSF_TEST_TIMER_PERIODIC_H__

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

#ifndef VSF_TEST_TIMER_PERIODIC_ENABLE
#if defined(VSF_TEST_TIMER_ENABLE) && (VSF_TEST_TIMER_ENABLE == DISABLED)
#define VSF_TEST_TIMER_PERIODIC_ENABLE DISABLED
#elif defined(VSF_HAL_USE_TIMER) && (VSF_HAL_USE_TIMER == ENABLED)
#define VSF_TEST_TIMER_PERIODIC_ENABLE ENABLED
#else
#define VSF_TEST_TIMER_PERIODIC_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_CASE_COUNT
#define VSF_TEST_TIMER_PERIODIC_CASE_COUNT 1
#endif
#ifndef VSF_TEST_TIMER_PERIODIC_SUITE_TIMEOUT_MS
#define VSF_TEST_TIMER_PERIODIC_SUITE_TIMEOUT_MS 5000u
#endif
#ifndef VSF_TEST_TIMER_PERIODIC_TIMEOUT_MS
#define VSF_TEST_TIMER_PERIODIC_TIMEOUT_MS 200
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_EXPECTED_BITLEN
#define VSF_TEST_TIMER_PERIODIC_EXPECTED_BITLEN 32
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_MIN_CHANNEL_COUNT
#define VSF_TEST_TIMER_PERIODIC_MIN_CHANNEL_COUNT 1
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_PRIO
#define VSF_TEST_TIMER_PERIODIC_PRIO vsf_arch_prio_1
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_MODE
#define VSF_TEST_TIMER_PERIODIC_MODE (VSF_TIMER_CHANNEL_MODE_BASE | VSF_TIMER_BASE_CONTINUES)
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_PERIOD_US
#define VSF_TEST_TIMER_PERIODIC_PERIOD_US 10000
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_FREQ_HZ
#define VSF_TEST_TIMER_PERIODIC_FREQ_HZ 1000000u
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_COUNT
#define VSF_TEST_TIMER_PERIODIC_COUNT 5
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_CHECK_TIMING
#define VSF_TEST_TIMER_PERIODIC_CHECK_TIMING ENABLED
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_TOLERANCE_PCT
#define VSF_TEST_TIMER_PERIODIC_TOLERANCE_PCT 25u
#endif

#ifndef VSF_TEST_TIMER_PERIODIC_PARAMS_INIT
#define VSF_TEST_TIMER_PERIODIC_PARAMS_INIT { .idx = 0, .timer_idx = 0, .channel = 0, .period_us = 10000, .count = 5 }
#endif

/*============================ TYPES =========================================*/

#if (VSF_TEST_TIMER_PERIODIC_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED)
typedef struct vsf_test_timer_periodic_data_t {
    volatile uint32_t counter;
} vsf_test_timer_periodic_data_t;
#endif

typedef struct vsf_test_timer_periodic_params_t {
    uint8_t idx;
    uint8_t timer_idx;
    uint8_t channel;
    uint32_t period_us;
    uint8_t count;
} vsf_test_timer_periodic_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_timer_periodic;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_timer_periodic_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_TIMER_PERIODIC_H__ */
/* EOF */
