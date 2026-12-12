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

#ifndef __VSF_TEST_SERVICE_STREAM_MECH_H__
#define __VSF_TEST_SERVICE_STREAM_MECH_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"

#if (VSF_USE_SIMPLE_STREAM == ENABLED) && (VSF_USE_TEST == ENABLED)

#include "component/test/vsf_test/vsf_test.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_TEST_STREAM_MECH_CASE_COUNT 10u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_service_stream_mech;

/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_SIMPLE_STREAM == ENABLED && VSF_USE_TEST == ENABLED */
#endif /* __VSF_TEST_SERVICE_STREAM_MECH_H__ */
