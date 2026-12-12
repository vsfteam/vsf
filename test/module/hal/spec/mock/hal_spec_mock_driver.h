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

#ifndef __HAL_SPEC_MOCK_DRIVER_H__
#define __HAL_SPEC_MOCK_DRIVER_H__

/*============================ INCLUDES ======================================*/

#include "component/test/vsf_test/vsf_test.h"
#include "component/test/vsf_test/vsf_spec_runner.h"
#include "vsf_test_hal_spec_flash.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum hal_spec_mock_flash_profile_t {
    HAL_SPEC_MOCK_FLASH_DEFAULT = 0,
    HAL_SPEC_MOCK_FLASH_ESP32 = 1,
    HAL_SPEC_MOCK_FLASH_AT32 = 2,
} hal_spec_mock_flash_profile_t;

typedef struct hal_spec_mock_flash_stats_t {
    uint32_t erase_calls;
    uint32_t write_one_calls;
    uint32_t write_multi_calls;
    uint32_t read_one_calls;
    uint32_t read_multi_calls;
} hal_spec_mock_flash_stats_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern void hal_spec_mock_register_all(vsf_test_t *engine, vsf_spec_runner_t *runner, vsf_spec_flash_ctx_t *flash_ctx);
extern void hal_spec_mock_set_mutant(const char *mutant_name);
extern void *hal_spec_mock_flash_get_inst(hal_spec_mock_flash_profile_t profile);
extern void hal_spec_mock_flash_get_stats(void *flash_inst, hal_spec_mock_flash_stats_t *out);
extern void hal_spec_mock_flash_reset(void *flash_inst);

#ifdef __cplusplus
}
#endif

#endif /* __HAL_SPEC_MOCK_DRIVER_H__ */
