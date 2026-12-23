#include <stdio.h>
#include <time.h>

#define __VSF_COMPILER_STANDALONE__
#define VSF_APPLET_USE_COMPILER DISABLED
#include "utilities/compiler/x86/x86_compiler_detect.h"

#ifdef __WIN__
#   if !defined(__MINGW32__) && !defined(__MINGW64__)
typedef long long off64_t;
typedef int clockid_t;
#   endif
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

#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

static void __vsf_test_x86_type_guard_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)case_idx;
    (void)inst;
    (void)kv;
    clockid_t clk = 0;
    off64_t off = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, clk, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, off, 0);
}

const vsf_test_suite_t vsf_test_x86_type_guard_suite = {
    .name          = "unit.utilities.compiler.x86_type_guard",
    .tags          = "unit,utilities",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 1u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_x86_type_guard_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_x86_type_guard_suite);

#endif
