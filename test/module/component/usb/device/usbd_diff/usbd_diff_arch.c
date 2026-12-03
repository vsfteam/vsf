#include "hal/arch/vsf_arch.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

bool g_vsf_test_catch_assert = false;
int g_vsf_test_assert_count = 0;
const char *g_vsf_test_last_assert_expr = NULL;
const char *g_vsf_test_last_assert_file = NULL;
int g_vsf_test_last_assert_line = 0;
jmp_buf g_vsf_test_assert_jmp;

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    g_vsf_test_assert_count++;
    g_vsf_test_last_assert_expr = expr;
    g_vsf_test_last_assert_file = file;
    g_vsf_test_last_assert_line = line;
    if (g_vsf_test_catch_assert) {
        longjmp(g_vsf_test_assert_jmp, 1);
    }
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

static bool s_irq_disabled = false;

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    vsf_gint_state_t prev = !s_irq_disabled;
    s_irq_disabled = !level;
    return prev;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    vsf_gint_state_t prev = !s_irq_disabled;
    s_irq_disabled = true;
    return prev;
}

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1 << i)) == 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)(sizeof(uintalu_t) * 8); i++) {
        if ((a & ((uintalu_t)1 << i)) != 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}
