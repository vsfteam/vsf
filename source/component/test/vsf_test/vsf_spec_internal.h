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

#ifndef __VSF_SPEC_INTERNAL_H__
#define __VSF_SPEC_INTERNAL_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_spec_runner.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED)

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef uintptr_t vsf_spec_irq_state_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern uint32_t vsf_spec_xorshift32(vsf_spec_state_t *state);

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_CFG_SPEC_RUNNER == ENABLED */
#endif /* __VSF_SPEC_INTERNAL_H__ */
