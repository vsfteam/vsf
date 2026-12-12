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

#ifndef __VSF_TEST_COREMARK_H__
#define __VSF_TEST_COREMARK_H__

/*============================ INCLUDES ======================================*/

#if !defined(VSF_TEST_CFG_STANDALONE) || (VSF_TEST_CFG_STANDALONE != 1)
#include "vsf.h"
#endif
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

#if !defined(VSF_TEST_COREMARK_ENABLE)
#if (VSF_USE_TEST == ENABLED) &&                                                                                       \
    ((defined(VSF_TEST_CFG_STANDALONE) && (VSF_TEST_CFG_STANDALONE == ENABLED)) ||                                     \
     (defined(VSF_USE_COREMARK) && (VSF_USE_COREMARK == ENABLED)))
#define VSF_TEST_COREMARK_ENABLE ENABLED
#else
#define VSF_TEST_COREMARK_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_COREMARK_DEFAULT_ITERS
#if (defined(VSF_TEST_CFG_STANDALONE) && (VSF_TEST_CFG_STANDALONE == ENABLED)) || defined(_WIN32) ||                   \
    defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#define VSF_TEST_COREMARK_DEFAULT_ITERS 20000u
#else
#define VSF_TEST_COREMARK_DEFAULT_ITERS 2000u
#endif
#endif

#ifndef VSF_TEST_COREMARK_SUITE_TIMEOUT_MS
#define VSF_TEST_COREMARK_SUITE_TIMEOUT_MS 60000u
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/

#if VSF_TEST_COREMARK_ENABLE == ENABLED
extern const vsf_test_suite_t vsf_test_coremark_suite;
#endif

/*============================ PROTOTYPES ====================================*/

#if VSF_TEST_COREMARK_ENABLE == ENABLED
extern void vsf_test_coremark_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);
#endif

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_COREMARK_H__ */
/* EOF */
