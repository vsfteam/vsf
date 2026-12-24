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

/* Host C-runtime allocator bridge for linux_fs_sut */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int __s_fail_malloc_countdown = 0;
static bool __s_poison_malloc = false;

void vsf_linux_fs_test_fail_malloc_after(int pass_count)
{
    __s_fail_malloc_countdown = pass_count;
}

void vsf_linux_fs_test_set_poison_malloc(bool enable)
{
    __s_poison_malloc = enable;
}

void * vsf_linux_fs_host_malloc(size_t size)
{
    if (__s_fail_malloc_countdown > 0) {
        if (--__s_fail_malloc_countdown == 0) {
            return NULL;
        }
    }
    size_t n = size > 0 ? size : 1;
    void *p = malloc(n);
    if (p != NULL) {
        memset(p, __s_poison_malloc ? 0xA5 : 0, n);
    }
    return p;
}

void * vsf_linux_fs_host_calloc(size_t n, size_t size)
{
    return calloc(n > 0 ? n : 1, size > 0 ? size : 1);
}

void * vsf_linux_fs_host_realloc(void *ptr, size_t size)
{
    return realloc(ptr, size);
}

void vsf_linux_fs_host_free(void *ptr)
{
    free(ptr);
}

int vsf_linux_fs_host_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    return vsnprintf(buf, size, fmt, ap);
}

unsigned long vsf_linux_fs_host_strtoul(const char *nptr, char **endptr, int base)
{
    return strtoul(nptr, endptr, base);
}
