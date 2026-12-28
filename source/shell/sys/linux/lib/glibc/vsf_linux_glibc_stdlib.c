/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#include "../../vsf_linux_cfg.h"

#if VSF_USE_LINUX == ENABLED && VSF_LINUX_USE_SIMPLE_LIBC == ENABLED && VSF_LINUX_USE_SIMPLE_STDLIB == ENABLED

#define __VSF_LINUX_CLASS_INHERIT__
#if VSF_LINUX_CFG_RELATIVE_PATH == ENABLED
#   include "../../include/unistd.h"
#   include "../../include/errno.h"
#   include "../../include/fcntl.h"
#   include "../../include/spawn.h"
// for waitpid
#   include "../../include/sys/wait.h"
#   include "../../include/simple_libc/stdlib.h"
#   include "../../include/simple_libc/malloc.h"
#else
#   include <unistd.h>
#   include <errno.h>
#   include <fcntl.h>
#   include <spawn.h>
// for waitpid
#   include <sys/wait.h>
#   include <stdlib.h>
#   include <malloc.h>
#endif
#include <limits.h>
#include <float.h>

// for memset
#if VSF_LINUX_CFG_RELATIVE_PATH == ENABLED && VSF_LINUX_USE_SIMPLE_STRING == ENABLED
#   include "../../include/simple_libc/string.h"
#else
#   include <string.h>
#endif

#if defined(__WIN__) && !defined(_DEBUG) && VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR == ENABLED
#   warning ********windows: In release mode, malloc will be called in some system APIs,\
                and heap monitor will fail if malloc not called in vsf_linux environment ********
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ IMPLEMENTATION ================================*/

#if VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR == ENABLED
static void __vsf_linux_heap_trace_alloc(vsf_linux_process_t *process,
        vsf_liunx_heap_node_t *node, void *ptr, size_t size,
        const char *file, const char *func, int line
)
{
    node->ptr = ptr;
    node->size = size;
#   if VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR_TRACE_CALLER == ENABLED
    node->file = file;
    node->func = func;
    node->line = line;
#   endif
    vsf_dlist_init_node(vsf_liunx_heap_node_t, node, node);

    if (NULL == process) {
        process = vsf_linux_get_cur_process();
    }
    if (process != NULL) {
        vsf_protect_t orig = vsf_protect_sched();
            vsf_dlist_add_to_tail(vsf_liunx_heap_node_t, node, &process->heap_monitor.list, node);
            process->heap_monitor.usage += size;
#   if VSF_LINUX_SIMPLE_STDLIB_HEAP_MONITOR_MAX == ENABLED
            if (process->heap_monitor.usage > process->heap_monitor.max_usage) {
                process->heap_monitor.max_usage = process->heap_monitor.usage;
            }
#   endif
            process->heap_monitor.balance++;
//            vsf_trace_debug("0x%p: +%d 0x%p\n", process, node->size, ptr);
        vsf_unprotect_sched(orig);
    } else {
#ifdef __WIN__
//        __vsf_arch_trace(0, "arch: +%d 0x%p\n", node->size, ptr);
#endif
    }
}

static void __vsf_linux_heap_trace_free(vsf_linux_process_t *process, vsf_liunx_heap_node_t *node, void *ptr)
{
    if (NULL == process) {
        process = vsf_linux_get_cur_process();
    }
    if (process != NULL) {
        vsf_protect_t orig = vsf_protect_sched();
//            vsf_trace_debug("0x%p: -%d 0x%p\n", process, node->size, ptr);
            process->heap_monitor.usage -= node->size;
            process->heap_monitor.balance--;
            vsf_dlist_remove(vsf_liunx_heap_node_t, node, &process->heap_monitor.list, node);
        vsf_unprotect_sched(orig);
    } else {
#ifdef __WIN__
//        __vsf_arch_trace(0, "arch: -%d 0x%p\n", node->size, ptr);
#endif
    }
}

void __free_ex(vsf_linux_process_t *process, void *ptr)
{
    if (ptr != NULL) {
        vsf_liunx_heap_node_t *node = (vsf_liunx_heap_node_t *)((char *)ptr - sizeof(vsf_liunx_heap_node_t));
#ifdef VSF_ARCH_ALLOC_BEFORE_ENTRY
        if (node->before_entry) {
            vsf_heap_free(node);
            return;
        }
#endif
        __vsf_linux_heap_trace_free(process, node, ptr);
        vsf_linux_process_heap_free(process, (void *)node);
    }
}

void * ____malloc_ex(vsf_linux_process_t *process, size_t size,
        const char *file, const char *func, int line
)
{
    vsf_liunx_heap_node_t *node = vsf_linux_process_heap_malloc(process, size + sizeof(vsf_liunx_heap_node_t));
    if (node != NULL) {
        void *buffer = (void *)((char *)node + sizeof(vsf_liunx_heap_node_t));
        __vsf_linux_heap_trace_alloc(process, node, buffer, size, file, func, line);
#ifdef VSF_ARCH_ALLOC_BEFORE_ENTRY
        node->before_entry = __vsf_arch_before_entry();
#endif
        return buffer;
    } else {
        errno = ENOMEM;
    }
    return NULL;
}

void * ____realloc_ex(vsf_linux_process_t *process, void *p, size_t size,
        const char *file, const char *func, int line
)
{
    if (NULL == p) {
        if (size > 0) {
            return ____malloc_ex(process, size, file, func, line);
        }
        return NULL;
    } else if (0 == size) {
        if (p != NULL) {
            __free_ex(process, p);
        }
        return NULL;
    } else {
        vsf_liunx_heap_node_t *node = (vsf_liunx_heap_node_t *)((uint8_t *)p - sizeof(vsf_liunx_heap_node_t));
        size_t total_size;
        void *new_buff;

#ifdef VSF_ARCH_ALLOC_BEFORE_ENTRY
        if (node->before_entry) {
            total_size = vsf_heap_size((uint8_t *)node) - sizeof(vsf_liunx_heap_node_t);
        } else {
            total_size = vsf_linux_process_heap_size(process, node) - sizeof(vsf_liunx_heap_node_t);
        }
#else
        total_size = vsf_linux_process_heap_size(process, node) - sizeof(vsf_liunx_heap_node_t);
#endif

        if (total_size > size) {
#if VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR == ENABLED
#   ifdef VSF_ARCH_ALLOC_BEFORE_ENTRY
            if (!node->before_entry) {
#   endif
                if (NULL == process) {
                    process = vsf_linux_get_cur_process();
                }
//                vsf_trace_debug("0x%p: -%d 0x%p\n", process, node->size, p);
//                vsf_trace_debug("0x%p: +%d 0x%p\n", process, size, p);
                process->heap_monitor.usage += size - node->size;
#   ifdef VSF_ARCH_ALLOC_BEFORE_ENTRY
            }
#   endif
#endif
            node->size = size;
            new_buff = p;
        } else {
            new_buff = __malloc_ex(process, size);
            if (new_buff != NULL) {
                /* glibc semantics: preserve contents up to the old block's
                 * usable size, not just the last requested size, so slack
                 * written through malloc_usable_size survives the move. */
                size = vsf_min(size, total_size);
                memcpy(new_buff, p, size);
                __free_ex(process, p);
            }
        }
        return new_buff;
    }
}

void * ____calloc_ex(vsf_linux_process_t *process, size_t n, size_t size,
        const char *file, const char *func, int line
)
{
    size_t allsize = n * size;
    void *buf = ____malloc_ex(process, allsize, file, func, line);
    if (buf != NULL) {
        memset(buf, 0, allsize);
    }
    return buf;
}
#endif

#if VSF_LINUX_SIMPLE_LIBC_CFG_NO_MM != ENABLED
size_t malloc_usable_size(void *p)
{
    if (NULL == p) {
        return (size_t)0;
    }

#if VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR == ENABLED
    /* glibc semantics: report the block's usable size (not just the last
     * requested size); ____realloc_ex preserves this range on move. Route
     * through the same heap the block lives in, mirroring ____realloc_ex's
     * before_entry special case. */
    vsf_liunx_heap_node_t *node = (vsf_liunx_heap_node_t *)p - 1;
#   ifdef VSF_ARCH_ALLOC_BEFORE_ENTRY
    if (node->before_entry) {
        return vsf_heap_size((uint8_t *)node) - sizeof(vsf_liunx_heap_node_t);
    }
#   endif
    return vsf_linux_process_heap_size(NULL, (uint8_t *)node) - sizeof(vsf_liunx_heap_node_t);
#else
    return vsf_linux_process_heap_size(NULL, p);
#endif
}

void * aligned_alloc(size_t alignment, size_t size)
{
#if VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR == ENABLED
    VSF_LINUX_ASSERT(false);
    return NULL;
#else
    return vsf_linux_process_heap_malloc_aligned(NULL, size, alignment);
#endif
}

void free(void *p)
{
    __free_ex(NULL, p);
}
#endif

VSF_CAL_NO_RETURN void exit(int status)
{
    vsf_linux_exit_process(status, false);
}

int atexit(void (*func)(void))
{
    // atexit maybe called by c-startup in newlib, ignore if linux is not initialized
    if (vsf_linux_is_inited()) {
        vsf_linux_process_t *process = vsf_linux_get_real_process(NULL);
        VSF_LINUX_ASSERT(process != NULL);

        if (process->fn_atexit_num >= dimof(process->fn_atexit)) {
            return -1;
        }
        process->fn_atexit[process->fn_atexit_num++] = func;
    }
    return 0;
}

VSF_CAL_NO_RETURN void _Exit(int status)
{
    vsf_linux_exit_process(status, true);
}

int system(const char * cmd)
{
    if (NULL == cmd) {
        // If command is NULL, then a nonzero value if a shell is
        //    available, or 0 if no shell is available.
        return 1;
    }

    pid_t pid;
    const char *argv[] = { "sh", "-c", cmd, (const char *)NULL };
    if (    (posix_spawn(&pid, "/bin/sh", NULL, NULL, (char * const *)argv, NULL) < 0)
        ||  (pid < 0)) {
        return -1;
    }

    int result;
    if (waitpid(pid, &result, 0) < 0) {
        return -1;
    }
    return result;
}

char * mktemps(char *template, int suffixlen)
{
    static const char __letters[] =
"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";

    int len = strlen(template);
    if (    (len < (6 + suffixlen))
        ||  memcmp(&template[len - 6 - suffixlen], "XXXXXX", 6)) {
        errno = EINVAL;
        return NULL;
    }

    char *XXXXXX = &template[len - 6 - suffixlen];
    uint64_t value = vsf_systimer_get_tick(), value_tmp;
    value = value ^ bswap_64(value);

    for (int retry = 0; retry < 4; value += 7777, retry++) {
        value_tmp = value;
        XXXXXX[0] = __letters[value_tmp % dimof(__letters)];
        value_tmp /= dimof(__letters);
        XXXXXX[1] = __letters[value_tmp % dimof(__letters)];
        value_tmp /= dimof(__letters);
        XXXXXX[2] = __letters[value_tmp % dimof(__letters)];
        value_tmp /= dimof(__letters);
        XXXXXX[3] = __letters[value_tmp % dimof(__letters)];
        value_tmp /= dimof(__letters);
        XXXXXX[4] = __letters[value_tmp % dimof(__letters)];
        value_tmp /= dimof(__letters);
        XXXXXX[5] = __letters[value_tmp % dimof(__letters)];

        if (open(template, 0) < 0) {
            break;
        }
    }

    return template;
}

char * mktemp(char *template)
{
    return mktemps(template, 0);
}

int mkostemps(char *template, int suffixlen, int flags)
{
    char *name = mktemps(template, suffixlen);
    if (NULL == name) {
        return -1;
    }

    return open(name, flags | O_CREAT);
}

int mkostemp(char *template, int flags)
{
    return mkostemps(template, 0, flags);
}

int mkstemps(char *template, int suffixlen)
{
    return mkostemps(template, suffixlen, 0);
}

int mkstemp(char *template)
{
    return mkostemps(template, 0, 0);
}

char * mkdtemp(char *template)
{
    char *name = mktemp(template);
    if (NULL == name) {
        return NULL;
    }

    return (mkdir(name, 0) < 0) ? NULL : name;
}

#if !__IS_COMPILER_IAR__
int abs(int j)
{
    return (j < 0 ? -j : j);
}

long labs(long j)
{
    return (j < 0 ? -j : j);
}

long long llabs(long long j)
{
    return (j < 0 ? -j : j);
}
#endif

intmax_t imaxabs(intmax_t j)
{
    return (j < 0 ? -j : j);
}

int getloadavg(double loadavg[], int nelem)
{
    return -1;
}

#if VSF_LINUX_SIMPLE_STDLIB_USE_STRTOXX == ENABLED
static int __strtoradix(const char *str, char **endptr, int base)
{
    bool is_negative = false;
    char ch;
    VSF_LINUX_ASSERT(str != NULL);

    while (isspace(ch = *str)) { str++; }

    if (ch == '-') {
        is_negative = true;
        ch = *++str;
    } else if (ch == '+') {
        ch = *++str;
    }
    if (!(base & ~16) && (ch == '0') && (str[1] == 'x' || str[1] == 'X')) {
        str += 2;
        base = 16;
    } else if (!(base & ~2) && (ch == '0') && (str[1] == 'b' || str[1] == 'B')) {
        str += 2;
        base = 2;
    }
    if (0 == base) {
        base = ch == '0' ? 8 : 10;
    }

    if (endptr != NULL) {
        *endptr = (char *)str;
    }
    return is_negative ? -base : base;
}

static unsigned long long __strtonum(const char *str, char **endptr, int base, unsigned long long max)
{
    unsigned long long result = 0;
    const char *str_cur = str;
    unsigned char ch;
    bool is_valid = false;
    bool overflow = false;

    while (true) {
        ch = (unsigned char)*str_cur++;
        if (isdigit(ch)) {
            ch -= '0';
        } else if (isalpha(ch)) {
            ch -= ((isupper(ch) ? 'A' : 'a') - 10);
        } else {
            break;
        }
        if (ch >= base) {
            break;
        }

        is_valid = true;
        if (!overflow) {
            if ((ch > max) || (result > (max - ch) / (unsigned int)base)) {
                result = max;
                overflow = true;
            } else {
                result = result * (unsigned int)base + ch;
            }
        }
    }

    if (overflow) {
        errno = ERANGE;
    }
    if (endptr != NULL) {
        *endptr = (char *)(is_valid ? str_cur - 1 : str);
    }
    return result;
}

long strtol(const char *str, char **endptr, int base)
{
    char *str_cur;
    bool is_negative = false;
    unsigned long long max;

    base = __strtoradix(str, &str_cur, base);
    if (base < 0) {
        is_negative = true;
        base = -base;
        max = (unsigned long long)LONG_MAX + 1ULL;
    } else {
        max = LONG_MAX;
    }

    unsigned long long val = __strtonum(str_cur, endptr, base, max);
    if (is_negative) {
        if (val >= (unsigned long long)LONG_MAX + 1ULL) {
            return LONG_MIN;
        }
        return -(long)val;
    }
    return (long)val;
}

long long strtoll(const char *str, char **endptr, int base)
{
    char *str_cur;
    bool is_negative = false;
    unsigned long long max;

    base = __strtoradix(str, &str_cur, base);
    if (base < 0) {
        is_negative = true;
        base = -base;
        max = (unsigned long long)LLONG_MAX + 1ULL;
    } else {
        max = LLONG_MAX;
    }

    unsigned long long val = __strtonum(str_cur, endptr, base, max);
    if (is_negative) {
        if (val >= (unsigned long long)LLONG_MAX + 1ULL) {
            return LLONG_MIN;
        }
        return -(long long)val;
    }
    return (long long)val;
}

unsigned long strtoul(const char *str, char **endptr, int base)
{
    char *str_cur;
    unsigned long long max;

    base = __strtoradix(str, &str_cur, base);
    if (base < 0) {
        if (endptr != NULL) {
            *endptr = (char *)str;
        }
        return 0;
    } else {
        max = ULONG_MAX;
    }

    return (unsigned long)__strtonum(str_cur, endptr, base, max);
}

unsigned long long strtoull(const char *str, char **endptr, int base)
{
    char *str_cur;
    unsigned long long max;

    base = __strtoradix(str, &str_cur, base);
    if (base < 0) {
        if (endptr != NULL) {
            *endptr = (char *)str;
        }
        return 0;
    } else {
        max = ULLONG_MAX;
    }

    return __strtonum(str_cur, endptr, base, max);
}

double strtod(const char *str, char **endptr)
{
    const char *str_orig = str;
    double number = 0;
    bool is_negative;
    bool has_digits = false;
    char *str_tmp;

    while (isspace((unsigned char)*str)) { str++; }

    is_negative = false;
    switch (*str) {
    case '-':
        is_negative = true;
    case '+':
        str++;
        break;
    }

    while (isdigit((unsigned char)*str)) {
        number = number * 10.0 + (*str - '0');
        str++;
        has_digits = true;
    }
    if (*str == '.') {
        str++;
        double div = 10.0;
        while (isdigit((unsigned char)*str)) {
            number += (*str - '0') / div;
            div *= 10.0;
            str++;
            has_digits = true;
        }
    }
    if (!has_digits) {
        goto error;
    }
    if (is_negative) {
        number = -number;
    }

    if (*str == 'e' || *str == 'E') {
        const char *exp_start = str;
        bool exp_neg = false;
        switch (*++str) {
        case '-':
            exp_neg = true;
        case '+':
            str++;
            break;
        }

        int saved_errno = errno;
        unsigned long long raw_exp = __strtonum(str, &str_tmp, 10, 1000000ULL);
        errno = saved_errno;
        if (str_tmp == str) {
            str = exp_start;
        } else {
            str = str_tmp;
            if (number != 0.0) {
                while (raw_exp > 0) {
                    int step = (raw_exp > 256) ? 256 : (int)raw_exp;
                    double scale = 1.0;
                    double base = 10.0;
                    int e = step;
                    while (e) {
                        if (e & 1) {
                            scale *= base;
                        }
                        e >>= 1;
                        if (e) {
                            base *= base;
                        }
                    }
                    if (exp_neg) {
                        number /= scale;
                        if (number == 0.0) {
                            errno = ERANGE;
                            break;
                        }
                    } else {
                        number *= scale;
                        if ((number > DBL_MAX) || (number < -DBL_MAX)) {
                            errno = ERANGE;
                            break;
                        }
                    }
                    raw_exp -= (unsigned long long)step;
                }
            }
        }
    }
    if ((number > DBL_MAX) || (number < -DBL_MAX)) {
        errno = ERANGE;
    }

    // POSIX: on success *endptr points one past the last consumed char;
    // on no conversion *endptr = nptr. callers validate the parse through
    // endptr, so leaving it unset makes every valid input look invalid
    if (endptr != NULL) {
        *endptr = (char *)str;
    }
    return number;
error:
    // POSIX: no conversion -> *endptr = nptr
    if (endptr != NULL) {
        *endptr = (char *)str_orig;
    }
    errno = ERANGE;
    return 0.0;
}

float strtof(const char *str, char **endptr)
{
    return (float)strtod(str, endptr);
}

int atoi(const char *str)
{
    return strtol(str, NULL, 10);
}

long int atol(const char *str)
{
    return strtol(str, NULL, 10);
}

long long int atoll(const char *str)
{
    return strtoll(str, NULL, 10);
}

double atof(const char *str)
{
    return strtod(str, NULL);
}
#endif

char * itoa(int num, char *str, int radix)
{
    char index[] = "0123456789ABCDEF";
    unsigned unum;
    int i = 0, j, k;

    if (radix == 10 && num < 0) {
        unum = (unsigned)-num;
        str[i++] = '-';
    } else {
        unum = (unsigned)num;
    }

    do{
        str[i++] = index[unum % (unsigned)radix];
        unum /= radix;
   } while (unum);

    str[i] = '\0';
    if (str[0] == '-') {
        k = 1;
    } else {
        k = 0;
    }

    for (j = k; j <= (i - 1) / 2; j++) {
        char temp;
        temp = str[j];
        str[j] = str[i - 1 + k - j];
        str[i - 1 + k - j] = temp;
    }
    return str;
}

int posix_memalign(void **memptr, size_t alignment, size_t size)
{
    VSF_LINUX_ASSERT(memptr != NULL);
    void *ptr = memalign(alignment, size);
    if (NULL == ptr) {
        return ENOMEM;
    }
    *memptr = ptr;
    return 0;
}

#if VSF_LINUX_LIBC_USE_ENVIRON == ENABLED
int __putenv_ex(vsf_linux_process_t *process, char *string)
{
    if (NULL == process) {
        process = vsf_linux_get_cur_process();
    }
    VSF_LINUX_ASSERT(process != NULL);

    char ***__environ = &process->__environ;
    const char * str = strchr(string, '=');
    bool is_to_set = str != NULL;
    size_t namelen = is_to_set ? str - string : strlen(string);
    size_t size = 0;
    bool is_match = false;

    char **env = *__environ, **env_removed = NULL;
    if (env != NULL) {
        for (char **env_tmp = env; *env_tmp != NULL; env_tmp++, size++) {
            if (    !strncmp(string, *env_tmp, namelen)
                &&  ((*env_tmp)[namelen] == '=')) {
                is_match = true;
                __free_ex(process, *env_tmp);
                if (is_to_set) {
                    *env_tmp = string;
                    VSF_LINUX_ASSERT(*env_tmp != NULL);
                    return 0;
                } else {
                    env_removed = env_tmp;
                    *env_tmp = NULL;
                }
            }
        }
    }

    if (is_to_set) {
        VSF_LINUX_ASSERT(!is_match);
        *__environ = env = (char **)__realloc_ex(process, env, (size + 2) * sizeof(char *));
        if (NULL == env) {
            return -1;
        }
        env[size] = string;
        env[size + 1] = NULL;
    } else if (env_removed != NULL) {
        *env_removed = env[size - 1];
        env[size - 1] = NULL;
    }
    return 0;
}

char * __getenv_ex(vsf_linux_process_t *process, const char *name)
{
    if (NULL == process) {
        process = vsf_linux_get_cur_process();
    }
    VSF_LINUX_ASSERT(process != NULL);

    size_t namelen = strlen(name);
    char **env = process->__environ;

    if (NULL == env) {
        return NULL;
    }

    for (; *env != NULL; env++) {
        if (    !strncmp(name, *env, namelen)
            &&  ((*env)[namelen] == '=')) {
            return *env + namelen + 1;
        }
    }
    return NULL;
}

int __setenv_ex(vsf_linux_process_t *process, const char *name, const char *value, int replace)
{
    if (NULL == process) {
        process = vsf_linux_get_cur_process();
    }
    VSF_LINUX_ASSERT(process != NULL);

    size_t namelen = strlen(name), valuelen = strlen(value);
    if (!replace) {
        if (__getenv_ex(process, name) != NULL) {
            return 0;
        }
    }

    char *env_str = __malloc_ex(process, namelen + valuelen + 2);
    if (NULL == env_str) {
        return -1;
    }
    memcpy(env_str, name, namelen);
    env_str[namelen] = '=';
    memcpy(env_str + namelen + 1, value, valuelen);
    env_str[namelen + valuelen + 1] = '\0';
    return __putenv_ex(process, env_str);
}

int __clearenv_ex(vsf_linux_process_t *process)
{
    if (NULL == process) {
        process = vsf_linux_get_cur_process();
    }
    VSF_LINUX_ASSERT(process != NULL);

    char **env = process->__environ;

    if (env != NULL) {
        for (; *env != NULL; env++) {
            __free_ex(process, *env);
            *env = NULL;
        }
        __free_ex(process, process->__environ);
        process->__environ = NULL;
    }
    return 0;
}

int putenv(char *string)
{
    const char *str = strchr(string, '=');
    if (NULL == str) {
        return __putenv_ex(NULL, string);
    }

    int namelen = str - string;
    char name[namelen + 1];
    memcpy(name, string, namelen);
    name[namelen] = '\0';

    char *target = __getenv_ex(NULL, name);
    if (target == string + namelen + 1) {
        return 0;
    }

    string = __strdup_ex(NULL, string);
    if (NULL == string) {
        return -1;
    }
    return __putenv_ex(NULL, string);
}

char * getenv(const char *name)
{
    return __getenv_ex(NULL, name);
}

int setenv(const char *name, const char *value, int replace)
{
    return __setenv_ex(NULL, name, value, replace);
}

int unsetenv(const char *name)
{
    return putenv((char *)name);
}

int clearenv(void)
{
    return __clearenv_ex(NULL);
}
#endif

VSF_CAL_NO_RETURN void abort(void)
{
    VSF_LINUX_ASSERT(false);
    while (1);
}

char *realpath(const char *path, char *resolved_path)
{
    bool is_allocated = false;
    if (NULL == resolved_path) {
        resolved_path = malloc(PATH_MAX);
        if (NULL == resolved_path) {
            return NULL;
        }
        is_allocated = true;
    }
    if (vsf_linux_generate_path(resolved_path, PATH_MAX, NULL, (char *)path)) {
        if (is_allocated) {
            free(resolved_path);
        }
        return NULL;
    }
    return resolved_path;
}

#if     VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR == ENABLED                     \
    &&  VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR_TRACE_CALLER == ENABLED
#   undef malloc
#   undef realloc
#   undef calloc
#endif
void * malloc(size_t size)
{
    return __malloc_ex(NULL, size);
}

void * realloc(void *p, size_t size)
{
    return __realloc_ex(NULL, p, size);
}

void * calloc(size_t n, size_t size)
{
    return __calloc_ex(NULL, n, size);
}

#ifdef __WIN__
// avoid linking ucrt.debug_heap

void _CrtDumpMemoryLeaks(void){}
void _CrtSetDbgFlag(void){}
void _CrtSetDumpClient(void){}

static void *_ptds[32];

void *_malloc_dbg(size_t size, int blockType, const char *filename, int linenumber)
{
#ifndef _DEBUG
#   error Windows applications can only run in debug mode, see comments below for reason.
#endif
    // IMPORTANT: UGLY FIX FOR WINDOWS PTD
    // Windows ptd will be allocated in per_thread_data.cpp::,
    //  and freed in per_thread_data.cpp::destroy_fls.
    // On exiting linux process, per_thread_data.cpp::destroy_fls is not called,
    //  and the unfreed ptd will be freed in vsf_linux_cleanup_process, and than error
    //  will be issued in per_thread_data.cpp::destroy_fls to free the ptd again.
    // Record all ptds here, and skip free in _free_dbg, although this will cause memory leakage.
    void *result = malloc(size);
    if (strstr(filename, "per_thread_data.cpp")) {
        int i = 0;
        for (; i < dimof(_ptds); i++) {
            if (_ptds[i] == NULL) {
                _ptds[i] = result;
                break;
            }
        }
        if (i >= dimof(_ptds)) {
            // please increase size of _ptds
            VSF_LINUX_ASSERT(false);
        }
    }
    return result;
}

void * _calloc_dbg(size_t num, size_t size, int blockType, const char *filename, int linenumber)
{
    size *= num;
    void *result = _malloc_dbg(size, blockType, filename, linenumber);
    if (result != 0) {
        memset(result, 0, size);
    }
    return result;
}

void * _aligned_malloc_dbg(size_t size, size_t alignment, const char *filename, int linenumber)
{
    return aligned_alloc(alignment, size);
}

void _aligned_free_dbg(void *p)
{
    if (p != NULL) {
        for (int i = 0; i < dimof(_ptds); i++) {
            if (_ptds[i] == p) {
                _ptds[i] = NULL;
                return;
            }
        }
    }
    free(p);
}

void _free_dbg(void *p, int blockType)
{
    _aligned_free_dbg(p);
}

void * _aligned_offset_malloc_dbg(size_t size, size_t alignment, size_t offset, const char *filename, int linenumber)
{
    return _aligned_malloc_dbg(size, alignment, filename, linenumber);
}

size_t _aligned_msize_dbg(void *p, size_t alignment, size_t offset)
{
    return malloc_usable_size(p);
}

void * _realloc_dbg(void *p, size_t size, int blockType, const char *filename, int linenumber)
{
    return realloc(p, size);
}

void * _aligned_realloc_dbg(void *p, size_t size, size_t alignment, const char *filename, int linenumber)
{
    return realloc(p, size);
}

void * _aligned_offset_realloc_dbg(void *p, size_t size, size_t alignment, size_t offset, const char *filename, int linenumber)
{
    return _aligned_realloc_dbg(p, size, alignment, filename, linenumber);
}

void * _recalloc_dbg(void *p, size_t num, size_t size, int blockType, const char *filename, int linenumber)
{
    size *= num;
    void *result = _realloc_dbg(p, size, blockType, filename, linenumber);
    if (result != 0) {
        memset(result, 0, size);
    }
    return result;
}

void * _aligned_recalloc_dbg(void *p, size_t num, size_t size, size_t alignment, const char *filename, int linenumber)
{
    size *= num;
    void *result = _aligned_realloc_dbg(p, size, alignment, filename, linenumber);
    if (result != 0) {
        memset(result, 0, size);
    }
    return result;
}

void * _aligned_offset_recalloc_dbg(void *p, size_t num, size_t size, size_t alignment, size_t offset, const char *filename, int linenumber)
{
    return _aligned_recalloc_dbg(p, num * size, alignment, offset, filename, linenumber);
}

#endif

#if VSF_LINUX_APPLET_USE_LIBC_STDLIB == ENABLED && !defined(__VSF_APPLET__)

#if VSF_ARCH_USE_THREAD_REG == ENABLED
// workaround for bsearch and qsort, which will modify process_reg can call user callback
static int __compar(const void *a, const void *b)
{
    vsf_linux_thread_t *thread = vsf_linux_get_cur_thread();
    VSF_LINUX_ASSERT((thread != NULL) && (thread->process_reg_backup.tmp_ptr != NULL));
    vsf_linux_process_t *process = vsf_linux_get_cur_process();
    VSF_LINUX_ASSERT(process != NULL);

    uintptr_t orig = vsf_linux_set_process_reg(process->reg);
    int result = ((int (*)(const void *, const void *))thread->process_reg_backup.tmp_ptr)(a, b);
    vsf_linux_set_process_reg(orig);
    return result;
}

// re-implement bsearch and qsort to avoid calling compar with arch_thread_reg modified
static void * __bsearch(const void *key, const void *base, size_t nitems, size_t size, int (*compar)(const void *, const void *))
{
    vsf_linux_thread_t *thread = vsf_linux_get_cur_thread();
    VSF_LINUX_ASSERT(thread != NULL);

    thread->process_reg_backup.tmp_ptr = (void *)compar;
    void *result = bsearch(key, base, nitems, size, __compar);
    thread->process_reg_backup.tmp_ptr = NULL;

    return result;
}

static void __qsort(void *base, size_t nitems, size_t size, int (*compar)(const void *, const void*))
{
    vsf_linux_thread_t *thread = vsf_linux_get_cur_thread();
    VSF_LINUX_ASSERT(thread != NULL);
    thread->process_reg_backup.tmp_ptr = (void *)compar;
    qsort(base, nitems, size, __compar);
    thread->process_reg_backup.tmp_ptr = NULL;
}
#endif

static int __vsf_linux_rand(void)
{
    struct _reent *reent = __vsf_linux_getreent();
    if (!reent->_rand_seeded) {
        reent->_rand_state = 1;
        reent->_rand_seeded = 1;
    }
    reent->_rand_state = reent->_rand_state * 1103515245u + 12345u;
    return (int)((reent->_rand_state >> 16) & RAND_MAX);
}

static void __vsf_linux_srand(unsigned int seed)
{
    struct _reent *reent = __vsf_linux_getreent();
    reent->_rand_state = seed;
    reent->_rand_seeded = 1;
}

__VSF_VPLT_DECORATOR__ vsf_linux_libc_stdlib_vplt_t vsf_linux_libc_stdlib_vplt = {
    VSF_APPLET_VPLT_INFO(vsf_linux_libc_stdlib_vplt_t, 0, 0, true),
    VSF_APPLET_VPLT_ENTRY_MOD(libc_stdlib, vsf_linux_libc_stdlib_vplt),

#if     VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR == ENABLED
    VSF_APPLET_VPLT_ENTRY_FUNC(____malloc_ex),
    VSF_APPLET_VPLT_ENTRY_FUNC(____realloc_ex),
    VSF_APPLET_VPLT_ENTRY_FUNC(____calloc_ex),
#endif

    VSF_APPLET_VPLT_ENTRY_FUNC(malloc),
    VSF_APPLET_VPLT_ENTRY_FUNC(realloc),
    VSF_APPLET_VPLT_ENTRY_FUNC(calloc),
    VSF_APPLET_VPLT_ENTRY_FUNC(free),
    VSF_APPLET_VPLT_ENTRY_FUNC(aligned_alloc),
    VSF_APPLET_VPLT_ENTRY_FUNC(posix_memalign),
    // malloc_usable_size should be in malloc.h
    VSF_APPLET_VPLT_ENTRY_FUNC(malloc_usable_size),
#if VSF_LINUX_LIBC_USE_ENVIRON
    VSF_APPLET_VPLT_ENTRY_FUNC(putenv),
    VSF_APPLET_VPLT_ENTRY_FUNC(getenv),
    VSF_APPLET_VPLT_ENTRY_FUNC(setenv),
    VSF_APPLET_VPLT_ENTRY_FUNC(unsetenv),
    VSF_APPLET_VPLT_ENTRY_FUNC(clearenv),
#endif
    VSF_APPLET_VPLT_ENTRY_FUNC(mktemps),
    VSF_APPLET_VPLT_ENTRY_FUNC(mktemp),
    VSF_APPLET_VPLT_ENTRY_FUNC(mkstemp),
    VSF_APPLET_VPLT_ENTRY_FUNC(mkostemp),
    VSF_APPLET_VPLT_ENTRY_FUNC(mkstemps),
    VSF_APPLET_VPLT_ENTRY_FUNC(mkostemps),
    VSF_APPLET_VPLT_ENTRY_FUNC(mkdtemp),

    VSF_APPLET_VPLT_ENTRY_FUNC(div),
    VSF_APPLET_VPLT_ENTRY_FUNC(ldiv),
    VSF_APPLET_VPLT_ENTRY_FUNC(lldiv),

    VSF_APPLET_VPLT_ENTRY_FUNC(itoa),
    VSF_APPLET_VPLT_ENTRY_FUNC(atoi),
    VSF_APPLET_VPLT_ENTRY_FUNC(atol),
    VSF_APPLET_VPLT_ENTRY_FUNC(atoll),
    VSF_APPLET_VPLT_ENTRY_FUNC(atof),
    VSF_APPLET_VPLT_ENTRY_FUNC(strtol),
    VSF_APPLET_VPLT_ENTRY_FUNC(strtoul),
    VSF_APPLET_VPLT_ENTRY_FUNC(strtoll),
    VSF_APPLET_VPLT_ENTRY_FUNC(strtoull),
    VSF_APPLET_VPLT_ENTRY_FUNC(strtof),
    VSF_APPLET_VPLT_ENTRY_FUNC(strtod),
//    VSF_APPLET_VPLT_ENTRY_FUNC(strtold),

#if VSF_ARCH_USE_THREAD_REG == ENABLED
    .fn_bsearch = {
        .name = "bsearch",
        .ptr = (void *)__bsearch,
    },
    .fn_qsort = {
        .name = "qsort",
        .ptr = (void *)__qsort,
    },
#else
    VSF_APPLET_VPLT_ENTRY_FUNC(bsearch),
    VSF_APPLET_VPLT_ENTRY_FUNC(qsort),
#endif

    VSF_APPLET_VPLT_ENTRY_FUNC_EX(fn_rand, "rand", __vsf_linux_rand),
    VSF_APPLET_VPLT_ENTRY_FUNC_EX(fn_srand, "srand", __vsf_linux_srand),

    VSF_APPLET_VPLT_ENTRY_FUNC(abort),
    VSF_APPLET_VPLT_ENTRY_FUNC(system),

    VSF_APPLET_VPLT_ENTRY_FUNC(exit),
    VSF_APPLET_VPLT_ENTRY_FUNC(atexit),
    VSF_APPLET_VPLT_ENTRY_FUNC(_Exit),

    VSF_APPLET_VPLT_ENTRY_FUNC(abs),
    VSF_APPLET_VPLT_ENTRY_FUNC(labs),
    VSF_APPLET_VPLT_ENTRY_FUNC(llabs),
    VSF_APPLET_VPLT_ENTRY_FUNC(imaxabs),
    VSF_APPLET_VPLT_ENTRY_FUNC(getloadavg),
    VSF_APPLET_VPLT_ENTRY_FUNC(realpath),
};
#endif

#endif      // VSF_USE_LINUX && VSF_LINUX_USE_SIMPLE_LIBC && VSF_LINUX_USE_SIMPLE_STDLIB
