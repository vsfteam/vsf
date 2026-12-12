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

/*============================ INCLUDES ======================================*/

#include "service/heap/vsf_heap.h"
#include "./vsf_test_heap_perf.h"

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#if defined(VSF_TEST_CFG_STANDALONE) && (VSF_TEST_CFG_STANDALONE == 1)

#ifndef VSF_MSB32
int_fast8_t vsf_msb32(uint_fast32_t a)
{
    uint32_t v = (uint32_t)a;
    int_fast8_t msb = -1;
    while (v != 0u) {
        v >>= 1u;
        msb++;
    }
    return msb;
}
#endif

#if (VSF_ARCH_PROVIDE_HEAP == ENABLED) && (VSF_USE_ARCH_HEAP != ENABLED)
void *vsf_arch_heap_malloc(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)size;
    (void)alignment;
    assert(0 && "vsf_arch_heap_malloc should not be called when vsf_heap_init() is used");
    return NULL;
}

void *vsf_arch_heap_realloc(void *buffer, uint_fast32_t size)
{
    (void)buffer;
    (void)size;
    assert(0 && "vsf_arch_heap_realloc should not be called when vsf_heap_init() is used");
    return NULL;
}

void vsf_arch_heap_free(void *buffer)
{
    (void)buffer;
    assert(0 && "vsf_arch_heap_free should not be called when vsf_heap_init() is used");
}

uint_fast32_t vsf_arch_heap_size(void *buffer)
{
    (void)buffer;
    assert(0 && "vsf_arch_heap_size should not be called when vsf_heap_init() is used");
    return 0u;
}
#endif

#endif /* VSF_TEST_CFG_STANDALONE == 1 */

#if VSF_USE_TEST == ENABLED

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_service_heap_perf);
    return vsf_test_cli_run(&engine, argc, argv);
}

#else

int main(void)
{
    return 0;
}

#endif
