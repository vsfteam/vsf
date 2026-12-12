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

#ifndef __VSF_TEST_HAL_SPEC_USART_H__
#define __VSF_TEST_HAL_SPEC_USART_H__

/*============================ INCLUDES ======================================*/

#include "hal/driver/driver.h"
#include "component/test/vsf_test/vsf_spec_runner.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/

#if VSF_HAL_USE_USART == ENABLED
extern const vsf_spec_ops_t vsf_test_hal_spec_usart_ops;
extern const vsf_test_suite_t vsf_test_hal_spec_usart;
extern const vsf_test_suite_t vsf_test_hal_spec_usart_link;
#endif

/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_HAL_SPEC_USART_H__ */
