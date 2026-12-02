#include "hal/driver/driver.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct vsf_mockstub_adc_t {
    vsf_adc_t use_as__vsf_adc_t;
} vsf_mockstub_adc_t;

#define VSF_ADC_CFG_IMP_PREFIX                          vsf_mockstub
#define VSF_ADC_CFG_IMP_UPCASE_PREFIX                   VSF_MOCKSTUB
#define VSF_ADC_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_ADC_CFG_REIMPLEMENT_API_GET_CONFIGURATION   DISABLED
#define VSF_ADC_CFG_REIMPLEMENT_API_CTRL                DISABLED
#define VSF_ADC_CFG_REIMPLEMENT_API_IRQ_CLEAR           DISABLED
#define VSF_ADC_CFG_IMP_EXTERN_OP                       DISABLED
#include "hal/driver/common/adc/adc_template.inc"

static int s_fini_called = 0;
static void mock_adc_fini(vsf_adc_t *adc_ptr)
{
    (void)adc_ptr;
    s_fini_called++;
}

static int test_fini_assert(void)
{
    vsf_adc_op_t op;
    memset(&op, 0, sizeof(op));
    op.init = NULL;
    op.fini = mock_adc_fini;

    vsf_adc_t dev;
    dev.op = &op;
    s_fini_called = 0;
    g_vsf_test_assert_count = 0;
    g_vsf_test_last_assert_expr = NULL;
    g_vsf_test_catch_assert = true;

    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_adc_fini(&dev);
    }
    g_vsf_test_catch_assert = false;

    if (g_vsf_test_assert_count != 0 || s_fini_called != 1) {
        fprintf(stderr, "FAIL adc_common_fini_assert: asserts=%d expr=%s fini_called=%d\n",
                g_vsf_test_assert_count,
                g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "(none)",
                s_fini_called);
        return 1;
    }
    printf("PASS adc_common_fini_assert\n");
    return 0;
}

static int test_default_stubs(void)
{
    vsf_mockstub_adc_t dev;
    vsf_adc_cfg_t cfg;
    memset(&dev, 0, sizeof(dev));
    memset(&cfg, 0, sizeof(cfg));

    g_vsf_test_catch_assert = true;

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockstub_adc_get_configuration(&dev, &cfg);
    }
    if (g_vsf_test_assert_count != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL adc_default_stubs[get_configuration]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockstub_adc_ctrl(&dev, (vsf_adc_ctrl_t)0, NULL);
    }
    if (g_vsf_test_assert_count != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL adc_default_stubs[ctrl]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockstub_adc_irq_clear(&dev, VSF_ADC_IRQ_MASK_CPL);
    }
    g_vsf_test_catch_assert = false;
    if (g_vsf_test_assert_count != 1) {
        fprintf(stderr, "FAIL adc_default_stubs[irq_clear]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    printf("PASS adc_default_stubs\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_fini_assert() | test_default_stubs();
    }
    if (strcmp(argv[1], "fini_assert") == 0) {
        return test_fini_assert();
    }
    if (strcmp(argv[1], "default_stubs") == 0) {
        return test_default_stubs();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
