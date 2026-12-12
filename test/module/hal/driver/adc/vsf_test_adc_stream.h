#ifndef __VSF_TEST_ADC_STREAM_H__
#define __VSF_TEST_ADC_STREAM_H__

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

#ifndef VSF_TEST_ADC_STREAM_ENABLE
#if defined(VSF_TEST_ADC_ENABLE) && (VSF_TEST_ADC_ENABLE == DISABLED)
#define VSF_TEST_ADC_STREAM_ENABLE DISABLED
#elif defined(VSF_HAL_USE_ADC) && (VSF_HAL_USE_ADC == ENABLED)
#define VSF_TEST_ADC_STREAM_ENABLE ENABLED
#else
#define VSF_TEST_ADC_STREAM_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_ADC_STREAM_MODE
#define VSF_TEST_ADC_STREAM_MODE (VSF_ADC_REF_VDD_1 | VSF_ADC_DATA_ALIGN_RIGHT | VSF_ADC_SCAN_CONV_SINGLE_MODE)
#endif

#ifndef VSF_TEST_ADC_STREAM_CHANNEL_MODE
#define VSF_TEST_ADC_STREAM_CHANNEL_MODE (VSF_ADC_CHANNEL_GAIN_1 | VSF_ADC_CHANNEL_REF_VDD_1)
#endif

#ifndef VSF_TEST_ADC_STREAM_CASE_COUNT
#define VSF_TEST_ADC_STREAM_CASE_COUNT 1
#endif
#ifndef VSF_TEST_ADC_STREAM_SUITE_TIMEOUT_MS
#define VSF_TEST_ADC_STREAM_SUITE_TIMEOUT_MS 5000u
#endif
#ifndef VSF_TEST_ADC_STREAM_TIMEOUT_MS
#define VSF_TEST_ADC_STREAM_TIMEOUT_MS 500
#endif

#ifndef VSF_TEST_ADC_STREAM_RAPID_TIMEOUT_MS
#define VSF_TEST_ADC_STREAM_RAPID_TIMEOUT_MS 100
#endif

#ifndef VSF_TEST_ADC_STREAM_EXPECTED_RESOLUTION_BITS
#define VSF_TEST_ADC_STREAM_EXPECTED_RESOLUTION_BITS 12
#endif

#ifndef VSF_TEST_ADC_STREAM_MAX_SAMPLE
#define VSF_TEST_ADC_STREAM_MAX_SAMPLE 0x0FFF
#endif

#ifndef VSF_TEST_ADC_STREAM_MIN_CHANNEL_COUNT
#define VSF_TEST_ADC_STREAM_MIN_CHANNEL_COUNT 4
#endif

#ifndef VSF_TEST_ADC_STREAM_CHANNEL
#define VSF_TEST_ADC_STREAM_CHANNEL 4
#endif

#ifndef VSF_TEST_ADC_STREAM_SAMPLE_CYCLES
#define VSF_TEST_ADC_STREAM_SAMPLE_CYCLES 0
#endif

#ifndef VSF_TEST_ADC_STREAM_PRIO
#define VSF_TEST_ADC_STREAM_PRIO vsf_arch_prio_1
#endif

#ifndef VSF_TEST_ADC_CLOCK_HZ
#define VSF_TEST_ADC_CLOCK_HZ 48000000
#endif

#ifndef VSF_TEST_ADC_STREAM_SAMPLE_COUNT
#define VSF_TEST_ADC_STREAM_SAMPLE_COUNT 100
#endif

#ifndef VSF_TEST_ADC_STREAM_RAPID_COUNT
#define VSF_TEST_ADC_STREAM_RAPID_COUNT 10
#endif

#ifndef VSF_TEST_ADC_STREAM_PARAMS_INIT
#define VSF_TEST_ADC_STREAM_PARAMS_INIT { .idx = 0, .channel = 4, .sample_count = 100 }
#endif

/*============================ TYPES =========================================*/

#if (VSF_TEST_ADC_STREAM_ENABLE == ENABLED) && (VSF_HAL_USE_ADC == ENABLED)
typedef struct vsf_test_adc_stream_data_t {
    volatile bool completed;
} vsf_test_adc_stream_data_t;
#endif

typedef struct vsf_test_adc_stream_params_t {
    uint8_t idx;
    uint8_t channel;
    uint16_t sample_count;
} vsf_test_adc_stream_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_adc_stream;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_adc_stream_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_ADC_STREAM_H__ */
/* EOF */
