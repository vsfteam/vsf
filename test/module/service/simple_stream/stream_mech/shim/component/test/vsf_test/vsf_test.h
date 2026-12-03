#ifndef __VSF_TEST_SIMPLECASE_SHIM_H__
#define __VSF_TEST_SIMPLECASE_SHIM_H__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef void (*vsf_test_simple_case_entry_t)(void);

extern void vsf_test_add_simple_case(vsf_test_simple_case_entry_t entry, const char *name);
extern int vsf_test_simple_case_run(const char *label);
extern void vsf_test_simple_case_on_assert_fail(const char *file, int line, const char *cond);
extern void vsf_test_simple_case_on_skip(const char *file, int line, const char *reason);

#define VSF_TEST_ASSERT(__cond)                                                 \
    do {                                                                        \
        if (!(__cond)) {                                                        \
            vsf_test_simple_case_on_assert_fail(__FILE__, __LINE__, #__cond);   \
        }                                                                       \
    } while (0)

#define VSF_TEST_SKIP(__reason)                                                 \
    vsf_test_simple_case_on_skip(__FILE__, __LINE__, (__reason))

#define VSF_TEST_TRACE_ERROR(...)       printf(__VA_ARGS__)
#define VSF_TEST_TRACE_WARNING(...)     printf(__VA_ARGS__)
#define VSF_TEST_TRACE_INFO(...)        printf(__VA_ARGS__)
#define VSF_TEST_TRACE_DEBUG(...)       ((void)0)

#endif
