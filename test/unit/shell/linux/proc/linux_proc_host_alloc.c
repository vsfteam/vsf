#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>

void * vsf_linux_proc_host_malloc(size_t size)
{
    return calloc(1, size > 0 ? size : 1);
}

void * vsf_linux_proc_host_realloc(void *ptr, size_t size)
{
    return realloc(ptr, size > 0 ? size : 1);
}

void vsf_linux_proc_host_free(void *ptr)
{
    free(ptr);
}

int vsf_linux_proc_host_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    return vsnprintf(buf, size, fmt, ap);
}
