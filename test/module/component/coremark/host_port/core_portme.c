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

#if !defined(_WIN32) && (defined(__linux__) || defined(__unix__) || defined(__APPLE__))
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include <stdlib.h>
#include <time.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "coremark.h"

ee_u32 default_num_contexts = MULTITHREAD;

static uint64_t __host_now_us(void)
{
#if defined(_WIN32)
    LARGE_INTEGER freq;
    LARGE_INTEGER cnt;
    if (!QueryPerformanceFrequency(&freq) || (freq.QuadPart <= 0) || !QueryPerformanceCounter(&cnt)) {
        return 0ULL;
    }
    uint64_t ticks = (uint64_t)cnt.QuadPart;
    uint64_t hz = (uint64_t)freq.QuadPart;
    return ((ticks / hz) * 1000000ULL) + (((ticks % hz) * 1000000ULL) / hz);
#elif defined(CLOCK_MONOTONIC)
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0ULL;
    }
    return ((uint64_t)ts.tv_sec * 1000000ULL) + ((uint64_t)ts.tv_nsec / 1000ULL);
#else
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) != TIME_UTC) {
        return 0ULL;
    }
    return ((uint64_t)ts.tv_sec * 1000000ULL) + ((uint64_t)ts.tv_nsec / 1000ULL);
#endif
}

static uint64_t __s_start_us = 0ULL;
static uint64_t __s_stop_us = 0ULL;

void *portable_malloc(size_t size)
{
    return malloc(size);
}

void portable_free(void *p)
{
    free(p);
}

void start_time(void)
{
    __s_start_us = __host_now_us();
}

void stop_time(void)
{
    __s_stop_us = __host_now_us();
}

CORE_TICKS get_time(void)
{
    return (__s_stop_us >= __s_start_us) ? (__s_stop_us - __s_start_us) : 0ULL;
}

secs_ret time_in_secs(CORE_TICKS ticks)
{
    return (secs_ret)ticks / 1000000.0;
}

void portable_init(core_portable *p, int *argc, char *argv[])
{
    (void)argc;
    (void)argv;
    p->portable_id = 1u;
}

void portable_fini(core_portable *p)
{
    p->portable_id = 0u;
}

/* EOF */
