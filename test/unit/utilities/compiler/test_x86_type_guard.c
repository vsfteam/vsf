#include <stdio.h>
#include <time.h>

#define __VSF_COMPILER_STANDALONE__
#define VSF_APPLET_USE_COMPILER DISABLED
#include "utilities/compiler/x86/x86_compiler_detect.h"

#ifdef __WIN__
typedef long long off64_t;
typedef int clockid_t;
#   if defined(TEST_MINGW32_GUARD)
#       ifndef __MINGW32__
#           define __MINGW32__ 1
#       endif
#   else
#       ifndef __MINGW64__
#           define __MINGW64__ 1
#       endif
#   endif
#endif

#include "utilities/compiler/x86/type.h"

#ifdef __WIN__
#   if !defined(ENABLED) || (ENABLED != 1)
#       error "ENABLED must be 1 for type.h guard test"
#   endif
#   ifdef __VSF_COMPILER_STDIO_H__
#       error "MinGW guard failed: __VSF_COMPILER_STDIO_H__ should not be defined"
#   endif
#   ifdef __VSF_COMPILER_TIME_H__
#       error "MinGW guard failed: __VSF_COMPILER_TIME_H__ should not be defined"
#   endif
#   ifdef ftello64
#       error "MinGW guard failed: ftello64 macro should not be defined"
#   endif
#endif

int main(void)
{
    clockid_t clk = 0;
    off64_t off = 0;
    (void)clk;
    (void)off;
    printf("PASS x86_type_mingw_guard\n");
    return 0;
}
