/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#include "hal/arch/vsf_arch.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

bool g_vsf_test_catch_assert = false;
int g_vsf_test_assert_count = 0;
const char *g_vsf_test_last_assert_expr = NULL;
jmp_buf g_vsf_test_assert_jmp;

static bool s_irq_disabled = false;

void vsf_vendor_test_assert_fail(const char *expr, const char *file, int line)
{
    g_vsf_test_assert_count++;
    g_vsf_test_last_assert_expr = expr;
    if (g_vsf_test_catch_assert) {
        longjmp(g_vsf_test_assert_jmp, 1);
    }
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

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

uintptr_t vsf_hal_irq_enter(void)
{
    return 0;
}

void vsf_hal_irq_leave(uintptr_t ctx)
{
    (void)ctx;
}

uint_fast32_t get_unaligned_le32(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return ((uint_fast32_t)b[0])
         | ((uint_fast32_t)b[1] << 8)
         | ((uint_fast32_t)b[2] << 16)
         | ((uint_fast32_t)b[3] << 24);
}
