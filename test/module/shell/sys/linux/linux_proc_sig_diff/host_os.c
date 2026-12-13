#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

void *host_malloc(size_t sz)
{
    return malloc(sz ? sz : 1);
}

void *host_calloc(size_t n, size_t sz)
{
    return calloc(n ? n : 1, sz ? sz : 1);
}

void *host_realloc(void *p, size_t sz)
{
    return realloc(p, sz ? sz : 1);
}

void host_free(void *p)
{
    free(p);
}

int host_printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vprintf(fmt, ap);
    va_end(ap);
    return r;
}

int host_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    return vsnprintf(buf, size, fmt, ap);
}

unsigned long long host_strtoull(const char *nptr, char **endptr, int base)
{
    return strtoull(nptr, endptr, base);
}

long long host_strtoll(const char *nptr, char **endptr, int base)
{
    return strtoll(nptr, endptr, base);
}

_Noreturn void host_abort(const char *file, int line)
{
    fprintf(stderr, "VSF_LINUX_ASSERT failed at %s:%d\n", file, line);
    abort();
}
