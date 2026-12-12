/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#ifndef __VSF_TEST_EXTI_H__
#define __VSF_TEST_EXTI_H__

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

#ifndef VSF_TEST_EXTI_ENABLE
#if defined(VSF_HAL_USE_EXTI) && (VSF_HAL_USE_EXTI == ENABLED)
#define VSF_TEST_EXTI_ENABLE ENABLED
#else
#define VSF_TEST_EXTI_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_EXTI_CASE_COUNT
#define VSF_TEST_EXTI_CASE_COUNT 1
#endif

#ifndef VSF_TEST_EXTI_SUITE_TIMEOUT_MS
#define VSF_TEST_EXTI_SUITE_TIMEOUT_MS 5000u
#endif

#ifndef VSF_TEST_EXTI_PRIO
#define VSF_TEST_EXTI_PRIO vsf_arch_prio_highest
#endif

#ifndef VSF_TEST_EXTI_WAIT_MS
#define VSF_TEST_EXTI_WAIT_MS 200u
#endif

#ifndef VSF_TEST_EXTI_PARAMS_INIT
#define VSF_TEST_EXTI_PARAMS_INIT { .idx = 0 }
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if (VSF_TEST_EXTI_ENABLE == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED)
typedef struct vsf_test_exti_data_t {
    volatile uint32_t irq_count;
    volatile vsf_exti_channel_mask_t last_mask;
} vsf_test_exti_data_t;
#endif

typedef struct vsf_test_exti_params_t {
    uint8_t idx;
} vsf_test_exti_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_exti;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_exti_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_EXTI_H__ */
/* EOF */
