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

#ifndef __VSF_TEST_CFG_H__
#define __VSF_TEST_CFG_H__

/*============================ INCLUDES ======================================*/

#ifndef ENABLED
#define ENABLED 1
#endif
#ifndef DISABLED
#define DISABLED 0
#endif

#ifndef VSF_TEST_CFG_STANDALONE
#if defined(__has_include)
#if __has_include("component/vsf_component_cfg.h")
#define VSF_TEST_CFG_STANDALONE DISABLED
#else
#define VSF_TEST_CFG_STANDALONE ENABLED
#endif
#else
#define VSF_TEST_CFG_STANDALONE DISABLED
#endif
#endif

#if VSF_TEST_CFG_STANDALONE != ENABLED
#include "component/vsf_component_cfg.h"
#include "utilities/vsf_utilities.h"
#else
#ifndef VSF_CAL_ALIGN
#if defined(__has_include) && __has_include("../../../utilities/compiler/compiler.h")
#define __VSF_COMPILER_STANDALONE__
#define __VSF_HEADER_ONLY_SHOW_COMPILER_INFO__
#if !defined(VSF_UTILITIES_REQ___CMSIS_HEADER_FILE__FROM_USR) && !__has_include("cmsis_compiler.h")
#include <stdint.h>
#define VSF_UTILITIES_REQ___CMSIS_HEADER_FILE__FROM_USR <stddef.h>
#define __VSF_TEST_UNDEF_CMSIS_HEADER_FILE__
#endif
#include "../../../utilities/compiler/compiler.h"
#ifdef __VSF_TEST_UNDEF_CMSIS_HEADER_FILE__
#undef VSF_UTILITIES_REQ___CMSIS_HEADER_FILE__FROM_USR
#undef __VSF_TEST_UNDEF_CMSIS_HEADER_FILE__
#endif
#undef __VSF_COMPILER_STANDALONE__
#endif
#endif
#ifndef VSF_CAL_ALIGN
#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#define VSF_CAL_ALIGN(__N) _Alignas(__N)
#else
#define VSF_CAL_ALIGN(__N)
#endif
#endif
#endif

/*============================ MACROS ========================================*/

#if VSF_TEST_CFG_STANDALONE == ENABLED
#ifndef VSF_USE_TEST
#define VSF_USE_TEST ENABLED
#endif
#ifndef VSF_UNUSED_PARAM
#define VSF_UNUSED_PARAM(__VAL) (void)(__VAL)
#endif
#ifndef dimof
#define dimof(__arr) (sizeof(__arr) / sizeof((__arr)[0]))
#endif
#ifndef VSF_ERR_NONE
#if !defined(__COMMON_TYPE_H__)
#define VSF_ERR_NONE 0
typedef int vsf_err_t;
#endif
#endif
#endif

#ifndef VSF_ASSERT
#include <assert.h>
#define VSF_ASSERT(__EXPR) assert(__EXPR)
#endif

#ifndef VSF_TEST_CFG_LONGJMP
#define VSF_TEST_CFG_LONGJMP ENABLED
#endif

#ifndef VSF_TEST_CFG_INTERNAL_TIMEOUT_MS
#define VSF_TEST_CFG_INTERNAL_TIMEOUT_MS 1000u
#endif

#ifndef VSF_TEST_CFG_EMIT_MARKERS
#define VSF_TEST_CFG_EMIT_MARKERS DISABLED
#endif

#ifndef VSF_TEST_MARKER_DELAY_MS
#define VSF_TEST_MARKER_DELAY_MS 2u
#endif

#ifndef VSF_TEST_CFG_BUSY_WAIT_CYCLES_PER_MS
#define VSF_TEST_CFG_BUSY_WAIT_CYCLES_PER_MS 22000u
#endif

#ifndef VSF_TEST_CFG_PORT_STDIO
#if defined(_WIN32) || defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#define VSF_TEST_CFG_PORT_STDIO ENABLED
#else
#define VSF_TEST_CFG_PORT_STDIO DISABLED
#endif
#endif

#ifndef VSF_TEST_CFG_NO_SECTION_SCAN
#if defined(VSF_CAL_LINK_SECTION_SUPPORTED) && (VSF_CAL_LINK_SECTION_SUPPORTED == 0)
#define VSF_TEST_CFG_NO_SECTION_SCAN ENABLED
#else
#define VSF_TEST_CFG_NO_SECTION_SCAN DISABLED
#endif
#endif

#ifndef VSF_TEST_CFG_USE_EDA
#if defined(VSF_USE_KERNEL) && (VSF_USE_KERNEL == ENABLED)
#define VSF_TEST_CFG_USE_EDA ENABLED
#else
#define VSF_TEST_CFG_USE_EDA DISABLED
#endif
#endif

#ifndef VSF_TEST_CFG_MAX_SUITES
#define VSF_TEST_CFG_MAX_SUITES 128u
#endif

#ifndef VSF_TEST_CFG_MAX_INSTANCES
#define VSF_TEST_CFG_MAX_INSTANCES 32u
#endif

#ifndef VSF_TEST_CFG_MAX_FAULTS
#define VSF_TEST_CFG_MAX_FAULTS 16u
#endif

#ifndef VSF_TEST_CFG_MAX_SUITE_CONFIGS
#define VSF_TEST_CFG_MAX_SUITE_CONFIGS 16u
#endif

#ifndef VSF_TEST_CFG_PARAM_BUF_SIZE
#define VSF_TEST_CFG_PARAM_BUF_SIZE 64u
#endif

#ifndef VSF_TEST_CFG_SPEC_RUNNER
#define VSF_TEST_CFG_SPEC_RUNNER DISABLED
#endif

#ifndef VSF_TEST_CFG_SPEC_SEQ
#define VSF_TEST_CFG_SPEC_SEQ DISABLED
#endif

#ifndef VSF_TEST_CFG_LINEEND
#define VSF_TEST_CFG_LINEEND "\n"
#endif

#ifndef VSF_TEST_SHELL_LINE_BUF_SIZE
#define VSF_TEST_SHELL_LINE_BUF_SIZE 256u
#endif

#ifndef VSF_TEST_SHELL_CFG_LINEEND
#define VSF_TEST_SHELL_CFG_LINEEND VSF_TEST_CFG_LINEEND
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#endif /* __VSF_TEST_CFG_H__ */
