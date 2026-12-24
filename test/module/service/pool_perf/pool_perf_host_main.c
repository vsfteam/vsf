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

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#   define _POSIX_C_SOURCE 200809L
#endif

#define __VSF_POOL_CLASS_IMPLEMENT
#include "service/vsf_service.h"
#include "./vsf_test_pool_perf.h"

#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#   include <malloc.h>
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ==============================*/

static vsf_protect_t __dummy_enter(void)
{
    return 0;
}

static void __dummy_leave(vsf_protect_t orig)
{
    (void)orig;
}

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __dummy_enter,
    .leave = __dummy_leave,
};

/*============================ IMPLEMENTATION ================================*/

void *vsf_heap_malloc_aligned_imp(uint_fast32_t size, uint_fast32_t alignment)
{
    size_t align = (alignment > sizeof(void *)) ? (size_t)alignment : sizeof(void *);
    size_t req = (size > 0u) ? (size_t)size : 1u;
#if defined(_WIN32)
    void *ptr = _aligned_malloc(req, align);
    if (ptr != NULL) {
        memset(ptr, 0, req);
    }
    return ptr;
#else
    void *ptr = NULL;
    if (posix_memalign(&ptr, align, req) != 0) {
        return NULL;
    }
    memset(ptr, 0, req);
    return ptr;
#endif
}

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    return calloc(1u, (size > 0u) ? (size_t)size : 1u);
}

void vsf_heap_free_imp(void *buffer)
{
#if defined(_WIN32)
    _aligned_free(buffer);
#else
    free(buffer);
#endif
}

uint16_t vsf_test_pool_used_cnt(const vsf_pool_t *obj_ptr)
{
    const class(vsf_pool_t) *this_ptr = (const class(vsf_pool_t) *)obj_ptr;
    return this_ptr->used_cnt;
}

const vsf_pool_info_t *vsf_test_pool_stat_info(const vsf_pool_t *obj_ptr)
{
    const class(vsf_pool_t) *this_ptr = (const class(vsf_pool_t) *)obj_ptr;
    return &this_ptr->statistic;
}

#if VSF_USE_TEST == ENABLED

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_service_pool_perf);
    return vsf_test_cli_run(&engine, argc, argv);
}

#else

int main(void)
{
    return 0;
}

#endif
