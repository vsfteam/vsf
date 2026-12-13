#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

void *host_malloc(size_t sz)
{
    return malloc(sz);
}

void *host_calloc(size_t n, size_t sz)
{
    return calloc(n, sz);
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

_Noreturn void host_abort(const char *file, int line)
{
    fprintf(stderr, "VSF_LINUX_ASSERT failed at %s:%d\n", file, line);
    abort();
}
