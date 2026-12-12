#ifndef __VSF_TEST_PWM_DUAL_CHANNEL_H__
#define __VSF_TEST_PWM_DUAL_CHANNEL_H__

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

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_ENABLE
#if defined(VSF_TEST_PWM_ENABLE) && (VSF_TEST_PWM_ENABLE == DISABLED)
#define VSF_TEST_PWM_DUAL_CHANNEL_ENABLE DISABLED
#elif defined(VSF_HAL_USE_PWM) && (VSF_HAL_USE_PWM == ENABLED)
#define VSF_TEST_PWM_DUAL_CHANNEL_ENABLE ENABLED
#else
#define VSF_TEST_PWM_DUAL_CHANNEL_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_CASE_COUNT
#define VSF_TEST_PWM_DUAL_CHANNEL_CASE_COUNT 1
#endif
#ifndef VSF_TEST_PWM_DUAL_CHANNEL_SUITE_TIMEOUT_MS
#define VSF_TEST_PWM_DUAL_CHANNEL_SUITE_TIMEOUT_MS 5000u
#endif
#ifndef VSF_TEST_PWM_DUAL_CHANNEL_BUSY_WAIT_MS
#define VSF_TEST_PWM_DUAL_CHANNEL_BUSY_WAIT_MS 10
#endif

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_FREQ_HZ
#define VSF_TEST_PWM_DUAL_CHANNEL_FREQ_HZ 1000
#endif

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_CHANNEL_A
#define VSF_TEST_PWM_DUAL_CHANNEL_CHANNEL_A 0
#endif

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_CHANNEL_B
#define VSF_TEST_PWM_DUAL_CHANNEL_CHANNEL_B 1
#endif

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_PERIOD
#define VSF_TEST_PWM_DUAL_CHANNEL_PERIOD 100
#endif

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_DUTY_A
#define VSF_TEST_PWM_DUAL_CHANNEL_DUTY_A 50
#endif

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_DUTY_B
#define VSF_TEST_PWM_DUAL_CHANNEL_DUTY_B 25
#endif

#ifndef VSF_TEST_PWM_DUAL_CHANNEL_PARAMS_INIT
#define VSF_TEST_PWM_DUAL_CHANNEL_PARAMS_INIT \
    { .idx = 0,                               \
      .slice = 0,                             \
      .channel_a = 0,                         \
      .channel_b = 1,                         \
      .gpio_a = 0,                            \
      .gpio_b = 0,                            \
      .freq_hz = 1000,                        \
      .period = 100,                          \
      .pulse_a = 50,                          \
      .pulse_b = 25,                          \
      .run_ms = 10 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_pwm_dual_channel_params_t {
    uint8_t idx;
    uint8_t slice;
    uint8_t channel_a;
    uint8_t channel_b;
    uint8_t gpio_a;
    uint8_t gpio_b;
    uint32_t freq_hz;
    uint32_t period;
    uint32_t pulse_a;
    uint32_t pulse_b;
    uint32_t run_ms;
} vsf_test_pwm_dual_channel_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_pwm_dual_channel;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_pwm_dual_channel_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_PWM_DUAL_CHANNEL_H__ */
/* EOF */
