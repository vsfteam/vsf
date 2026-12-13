#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

extern int trace_diff_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap);
#define vsnprintf trace_diff_vsnprintf

#include "service/trace/vsf_trace.c"
