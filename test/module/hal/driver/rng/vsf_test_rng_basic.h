#ifndef __VSF_TEST_RNG_BASIC_H__
#define __VSF_TEST_RNG_BASIC_H__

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

#if defined(VSF_TEST_RNG_ENABLE) && (VSF_TEST_RNG_ENABLE == DISABLED)
#undef VSF_TEST_RNG_BASIC_ENABLE
#define VSF_TEST_RNG_BASIC_ENABLE DISABLED
#elif !defined(VSF_TEST_RNG_BASIC_ENABLE)
#if defined(VSF_HAL_USE_RNG) && (VSF_HAL_USE_RNG == ENABLED)
#define VSF_TEST_RNG_BASIC_ENABLE ENABLED
#else
#define VSF_TEST_RNG_BASIC_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_RNG_BASIC_BUF_SIZE
#define VSF_TEST_RNG_BASIC_BUF_SIZE 16
#endif

#ifndef VSF_TEST_RNG_BASIC_CASE_COUNT
#define VSF_TEST_RNG_BASIC_CASE_COUNT 1
#endif

#ifndef VSF_TEST_RNG_BASIC_SUITE_TIMEOUT_MS
#define VSF_TEST_RNG_BASIC_SUITE_TIMEOUT_MS 5000u
#endif

#ifndef VSF_TEST_RNG_BASIC_PARAMS_INIT
#define VSF_TEST_RNG_BASIC_PARAMS_INIT { .idx = 0, .word_count = 16 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_rng_basic_params_t {
    uint8_t idx;
    uint8_t word_count;
} vsf_test_rng_basic_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_rng_basic;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_rng_basic_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_RNG_BASIC_H__ */
/* EOF */
