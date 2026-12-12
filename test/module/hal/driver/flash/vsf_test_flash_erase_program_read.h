/*****************************************************************************
 *   Copyright(C)2009-2024 by VSF Team                                       *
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
 *****************************************************************************/

#ifndef __TEST_FLASH_ERASE_PROGRAM_READ_H__
#define __TEST_FLASH_ERASE_PROGRAM_READ_H__

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#if defined(__has_include)
#   if __has_include("test_params_generated.h")
#       include "test_params_generated.h"
#   endif
#endif
/*============================ MACROS ========================================*/

#ifndef VSF_TEST_FLASH_ERASE_PROGRAM_READ_BUF_SIZE
#   define VSF_TEST_FLASH_ERASE_PROGRAM_READ_BUF_SIZE         512
#endif
#ifndef VSF_TEST_FLASH_ERASE_PROGRAM_READ_PATTERN_BYTE
#   define VSF_TEST_FLASH_ERASE_PROGRAM_READ_PATTERN_BYTE     0xA5
#endif

#ifndef VSF_TEST_FLASH_ERASE_PROGRAM_READ_PRIO
#   define VSF_TEST_FLASH_ERASE_PROGRAM_READ_PRIO             vsf_arch_prio_1
#endif

#ifndef VSF_TEST_FLASH_ERASE_PROGRAM_READ_CASE_COUNT
#   define VSF_TEST_FLASH_ERASE_PROGRAM_READ_CASE_COUNT       1
#endif

#ifndef VSF_TEST_FLASH_ERASE_PROGRAM_READ_SUITE_TIMEOUT_MS
#   define VSF_TEST_FLASH_ERASE_PROGRAM_READ_SUITE_TIMEOUT_MS 10000u
#endif

#ifndef VSF_TEST_FLASH_ERASE_PROGRAM_READ_PARAMS_INIT
#   define VSF_TEST_FLASH_ERASE_PROGRAM_READ_PARAMS_INIT      { .idx = 0, .offset = 0x3E0000u, .size = 512u }
#endif

#define VSF_TEST_FLASH_ERASE_EXPECTED_VALUE                   0xFF

#if VSF_TEST_FLASH_ERASE_PROGRAM_READ_ENABLE == ENABLED

#ifdef __cplusplus
extern "C" {
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_flash_erase_program_read_data_t {
    uint8_t write_buf[VSF_TEST_FLASH_ERASE_PROGRAM_READ_BUF_SIZE];
    uint8_t read_buf[VSF_TEST_FLASH_ERASE_PROGRAM_READ_BUF_SIZE];
} vsf_test_flash_erase_program_read_data_t;

typedef struct vsf_test_flash_erase_program_read_params_t {
    uint8_t  idx;
    uint32_t offset;
    uint32_t size;
} vsf_test_flash_erase_program_read_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_flash_erase_program_read;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_flash_erase_program_read_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* VSF_TEST_FLASH_ERASE_PROGRAM_READ_ENABLE == ENABLED */

#endif /* __TEST_FLASH_ERASE_PROGRAM_READ_H__ */
/* EOF */
