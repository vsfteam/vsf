/******************************************************************************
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

#ifndef __VSF_TEST_SHARED_POOL_H__
#define __VSF_TEST_SHARED_POOL_H__

#include "vsf.h"

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_SHARED_POOL_SIZE
#   define VSF_TEST_SHARED_POOL_SIZE   16384
#endif

/*============================ TYPES =========================================*/

typedef union {
    uint8_t     u8[VSF_TEST_SHARED_POOL_SIZE];
    uint16_t    u16[VSF_TEST_SHARED_POOL_SIZE / 2];
    uint32_t    u32[VSF_TEST_SHARED_POOL_SIZE / 4];
    uint64_t    u64[VSF_TEST_SHARED_POOL_SIZE / 8];
} vsf_test_shared_pool_t;

extern vsf_test_shared_pool_t vsf_test_shared_pool;

#endif
