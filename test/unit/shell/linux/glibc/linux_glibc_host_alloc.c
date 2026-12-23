#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <setjmp.h>

static jmp_buf *__s_trap_env = NULL;

void * vsf_linux_glibc_host_malloc(size_t size)
{
    return malloc(size > 0 ? size : 1);
}

void * vsf_linux_glibc_host_realloc(void *ptr, size_t size)
{
    return realloc(ptr, size > 0 ? size : 1);
}

void vsf_linux_glibc_host_free(void *ptr)
{
    free(ptr);
}

void vsf_linux_glibc_host_abort(void)
{
    abort();
}

int vsf_linux_glibc_host_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    return vsnprintf(buf, size, fmt, ap);
}

int vsf_linux_glibc_host_trap_run(void (*fn)(void *), void *arg)
{
    jmp_buf env;
    jmp_buf *prev = __s_trap_env;
    __s_trap_env = &env;
    int rc = setjmp(env);
    if (rc == 0) {
        fn(arg);
    }
    __s_trap_env = prev;
    return rc;
}

void vsf_linux_glibc_host_trap_jump(int code)
{
    if (__s_trap_env != NULL) {
        longjmp(*__s_trap_env, code);
    }
    abort();
}
