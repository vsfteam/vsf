#include "hal/driver/driver.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct mock_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    int oas_cnt;
    int oac_cnt;
    vsf_gpio_pin_mask_t last_mask;
} mock_gpio_t;

static void mock_gpio_oas(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_t *m = (mock_gpio_t *)gpio_ptr;
    m->oas_cnt++;
    m->last_mask = pin_mask;
}

static void mock_gpio_oac(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_gpio_t *m = (mock_gpio_t *)gpio_ptr;
    m->oac_cnt++;
    m->last_mask = pin_mask;
}

static void mock_gpio_toggle(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    (void)gpio_ptr;
    (void)pin_mask;
}

int main(void)
{
    vsf_gpio_op_t op;
    memset(&op, 0, sizeof(op));
    op.toggle = NULL;
    op.output_and_set = mock_gpio_oas;
    op.output_and_clear = mock_gpio_oac;

    mock_gpio_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_gpio_t.op = &op;

    g_vsf_test_assert_count = 0;
    g_vsf_test_last_assert_expr = NULL;
    g_vsf_test_catch_assert = true;

    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_gpio_output_and_set(&dev.use_as__vsf_gpio_t, 0x1u);
    }
    if (g_vsf_test_assert_count != 0 || dev.oas_cnt != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL gpio_oas_oac_assert[oas]: asserts=%d expr=%s oas_cnt=%d\n",
                g_vsf_test_assert_count,
                g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "(none)",
                dev.oas_cnt);
        return 1;
    }

    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_gpio_output_and_clear(&dev.use_as__vsf_gpio_t, 0x2u);
    }
    if (g_vsf_test_assert_count != 0 || dev.oac_cnt != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL gpio_oas_oac_assert[oac]: asserts=%d expr=%s oac_cnt=%d\n",
                g_vsf_test_assert_count,
                g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "(none)",
                dev.oac_cnt);
        return 1;
    }

    op.toggle = mock_gpio_toggle;
    op.output_and_set = NULL;
    op.output_and_clear = NULL;

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_gpio_output_and_set(&dev.use_as__vsf_gpio_t, 0x1u);
    }
    if (g_vsf_test_assert_count != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL gpio_oas_oac_assert[null_oas]: asserts=%d\n", g_vsf_test_assert_count);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_gpio_output_and_clear(&dev.use_as__vsf_gpio_t, 0x2u);
    }
    g_vsf_test_catch_assert = false;
    if (g_vsf_test_assert_count != 1) {
        fprintf(stderr, "FAIL gpio_oas_oac_assert[null_oac]: asserts=%d\n", g_vsf_test_assert_count);
        return 1;
    }

    printf("PASS gpio_oas_oac_assert\n");
    return 0;
}
