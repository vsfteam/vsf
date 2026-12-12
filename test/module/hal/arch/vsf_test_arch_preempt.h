#ifndef __VSF_TEST_ARCH_PREEMPT_H__
#define __VSF_TEST_ARCH_PREEMPT_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#if defined(__has_include)
#if __has_include("test_params_generated.h")
#include "test_params_generated.h"
#endif
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_ARCH_PREEMPT_CASE_COUNT
#define VSF_TEST_ARCH_PREEMPT_CASE_COUNT 2
#endif
#ifndef VSF_TEST_ARCH_PREEMPT_TIMEOUT_MS
#define VSF_TEST_ARCH_PREEMPT_TIMEOUT_MS 5000u
#endif

#ifndef VSF_TEST_ARCH_PREEMPT_WORKER_COUNT
#define VSF_TEST_ARCH_PREEMPT_WORKER_COUNT 2
#endif

#ifndef VSF_TEST_ARCH_PREEMPT_PARAMS_INIT
#define VSF_TEST_ARCH_PREEMPT_PARAMS_INIT { .idx = 0 }, { .idx = 1 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_arch_preempt_data_t {
    volatile bool done[VSF_TEST_ARCH_PREEMPT_WORKER_COUNT];
} vsf_test_arch_preempt_data_t;

typedef struct vsf_test_arch_preempt_params_t {
    uint8_t idx;
} vsf_test_arch_preempt_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_arch_preempt;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_arch_preempt_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#endif /* __VSF_TEST_ARCH_PREEMPT_H__ */
/* EOF */
