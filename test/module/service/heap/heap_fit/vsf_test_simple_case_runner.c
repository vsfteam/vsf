#include "component/test/vsf_test/vsf_test.h"

#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>

#define VSF_TEST_SIMPLE_CASE_MAX 256

typedef struct vsf_test_simple_case_t {
    vsf_test_simple_case_entry_t entry;
    const char *name;
} vsf_test_simple_case_t;

typedef struct vsf_test_simple_case_runner_t {
    vsf_test_simple_case_t cases[VSF_TEST_SIMPLE_CASE_MAX];
    unsigned case_num;
    unsigned fail_num;
    unsigned skip_num;
    unsigned case_dropped;
    bool case_failed;
    bool case_skipped;
    jmp_buf case_abort;
} vsf_test_simple_case_runner_t;

static vsf_test_simple_case_runner_t __runner;

void vsf_test_add_simple_case(vsf_test_simple_case_entry_t entry, const char *name)
{
    if (__runner.case_num >= VSF_TEST_SIMPLE_CASE_MAX) {
        __runner.case_dropped++;
        printf("ERROR: case table full, raise VSF_TEST_SIMPLE_CASE_MAX: %s\n", name);
        return;
    }
    __runner.cases[__runner.case_num].entry = entry;
    __runner.cases[__runner.case_num].name = name;
    __runner.case_num++;
}

void vsf_test_simple_case_on_assert_fail(const char *file, int line, const char *cond)
{
    __runner.case_failed = true;
    printf("    assert failed: %s:%d  %s\n", file, line, cond);
    longjmp(__runner.case_abort, 1);
}

void vsf_test_simple_case_on_skip(const char *file, int line, const char *reason)
{
    __runner.case_skipped = true;
    printf("    skipped: %s:%d  %s\n", file, line, reason);
    longjmp(__runner.case_abort, 1);
}

int vsf_test_simple_case_run(const char *label)
{
    printf("%s: %u cases\n", label, __runner.case_num);
    for (volatile unsigned i = 0; i < __runner.case_num; i++) {
        __runner.case_failed = false;
        __runner.case_skipped = false;
        if (setjmp(__runner.case_abort) == 0) {
            __runner.cases[i].entry();
        }
        if (__runner.case_failed) {
            __runner.fail_num++;
        } else if (__runner.case_skipped) {
            __runner.skip_num++;
        }
        printf("[%2u/%2u] %-4s %s\n", i + 1, __runner.case_num,
               __runner.case_failed ? "FAIL"
                                    : (__runner.case_skipped ? "SKIP" : "PASS"),
               __runner.cases[i].name);
    }

    printf("%s: %u passed, %u failed, %u skipped, %u dropped\n", label,
           __runner.case_num - __runner.fail_num - __runner.skip_num,
           __runner.fail_num, __runner.skip_num, __runner.case_dropped);
    return (int)(__runner.fail_num + __runner.case_dropped);
}
