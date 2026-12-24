#ifndef __VSF_TEST_ADC_ONESHOT_H__
#define __VSF_TEST_ADC_ONESHOT_H__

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

#ifndef VSF_TEST_ADC_ONESHOT_ENABLE
#if defined(VSF_TEST_ADC_ENABLE) && (VSF_TEST_ADC_ENABLE == DISABLED)
#define VSF_TEST_ADC_ONESHOT_ENABLE DISABLED
#elif defined(VSF_HAL_USE_ADC) && (VSF_HAL_USE_ADC == ENABLED)
#define VSF_TEST_ADC_ONESHOT_ENABLE ENABLED
#else
#define VSF_TEST_ADC_ONESHOT_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_ADC_ONESHOT_MODE
#define VSF_TEST_ADC_ONESHOT_MODE (VSF_ADC_REF_VDD_1 | VSF_ADC_DATA_ALIGN_RIGHT | VSF_ADC_SCAN_CONV_SINGLE_MODE)
#endif

#ifndef VSF_TEST_ADC_ONESHOT_CHANNEL_MODE
#define VSF_TEST_ADC_ONESHOT_CHANNEL_MODE (VSF_ADC_CHANNEL_GAIN_1 | VSF_ADC_CHANNEL_REF_VDD_1)
#endif

#ifndef VSF_TEST_ADC_ONESHOT_CASE_COUNT
#define VSF_TEST_ADC_ONESHOT_CASE_COUNT 1
#endif
#ifndef VSF_TEST_ADC_ONESHOT_SUITE_TIMEOUT_MS
#define VSF_TEST_ADC_ONESHOT_SUITE_TIMEOUT_MS 5000u
#endif

#ifndef VSF_TEST_ADC_ONESHOT_TIMEOUT_MS
#define VSF_TEST_ADC_ONESHOT_TIMEOUT_MS 500
#endif

#ifndef VSF_TEST_ADC_ONESHOT_EXPECTED_RESOLUTION_BITS
#define VSF_TEST_ADC_ONESHOT_EXPECTED_RESOLUTION_BITS 12
#endif

#ifndef VSF_TEST_ADC_ONESHOT_MAX_SAMPLE
#define VSF_TEST_ADC_ONESHOT_MAX_SAMPLE 0x0FFF
#endif

#ifndef VSF_TEST_ADC_ONESHOT_MIN_CHANNEL_COUNT
#define VSF_TEST_ADC_ONESHOT_MIN_CHANNEL_COUNT 4
#endif

#ifndef VSF_TEST_ADC_ONESHOT_CHANNEL
#define VSF_TEST_ADC_ONESHOT_CHANNEL 0
#endif

#ifndef VSF_TEST_ADC_ONESHOT_SAMPLE_CYCLES
#define VSF_TEST_ADC_ONESHOT_SAMPLE_CYCLES 0
#endif

#ifndef VSF_TEST_ADC_ONESHOT_PRIO
#if defined(VSF_ARCH_PRI_NUM) && (VSF_ARCH_PRI_NUM > 1)
#define VSF_TEST_ADC_ONESHOT_PRIO vsf_arch_prio_1
#else
#define VSF_TEST_ADC_ONESHOT_PRIO vsf_arch_prio_0
#endif
#endif

#ifndef VSF_TEST_ADC_CLOCK_HZ
#define VSF_TEST_ADC_CLOCK_HZ 48000000
#endif

#ifndef VSF_TEST_ADC_ONESHOT_PARAMS_INIT
#define VSF_TEST_ADC_ONESHOT_PARAMS_INIT { .idx = 0, .channel = 4, .expected_min = 0, .expected_max = 4095 }
#endif

/*============================ TYPES =========================================*/

#if (VSF_TEST_ADC_ONESHOT_ENABLE == ENABLED) && (VSF_HAL_USE_ADC == ENABLED)
typedef struct vsf_test_adc_oneshot_data_t {
    volatile bool completed;
} vsf_test_adc_oneshot_data_t;
#endif

typedef struct vsf_test_adc_oneshot_params_t {
    uint8_t idx;
    uint8_t channel;
    uint16_t expected_min;
    uint16_t expected_max;
} vsf_test_adc_oneshot_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_adc_oneshot;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_adc_oneshot_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_ADC_ONESHOT_H__ */
/* EOF */
